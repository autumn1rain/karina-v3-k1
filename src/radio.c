/* Copyright 2025 autumn1rain https://github.com/autumn1rain
 * Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */

#include "app/dtmf.h"
#include "helper/measurements.h"
#include <string.h>
#if defined(ENABLE_FMRADIO)
#include "app/fm.h"
#endif
#include "audio.h"
#include "dcs.h"
#include "driver/bk4819.h"
#include "driver/eeprom.h"
#include "driver/gpio.h"
#include "frequencies.h"
#include "functions.h"
#include "helper/battery.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"

#include "driver/systick.h"
#include "ui/ui.h"

#include "driver/py25q16.h"


#include "ui/menu.h"
#include "am_fix.h"
#include "app/app.h"
#include "app/scanner.h"
#include "app/spectrum_api.h"


VFO_Info_t *gTxVfo;
VFO_Info_t *gRxVfo;
VFO_Info_t *gCurrentVfo;

DCS_CodeType_t gCurrentCodeType;
DCS_CodeType_t gSelectedCodeType;
uint8_t gSelectedCode;

STEP_Setting_t gStepSetting;

VfoState_t VfoState[2];

const char *modulationTypeOptions[3] = {" FM", " AM", "SSB"};
const char *vfoStateNames[] = {
    "NORMAL", "BUSY", "BAT LOW", "DISABLE", "TIMEOUT", "ALARM", "VOL HIGH",
};
const char *powerNames[] = {"LOW", "MID", "HIGH"};
const char *bwNames[3] = {"  25k", "  12.5k", "6.25k"};
const char *deviationNames[] = {"", "+", "-", "U", "S"};//prscn

bool RADIO_CheckValidChannel(uint16_t Channel, bool bCheckScanList,
                             uint8_t VFO) {
  uint8_t Attributes;
  uint8_t PriorityCh1;
  uint8_t PriorityCh2;

  if (!IS_MR_CHANNEL(Channel)) {
    return false;
  }

  // Check channel is valid
  Attributes = gMR_ChannelAttributes[Channel];
  if ((Attributes & MR_CH_BAND_MASK) > BAND7_470MHz) {
    return false;
  }

  if (bCheckScanList) {
    switch (VFO) {
    case 0:
      if ((Attributes & MR_CH_SCANLIST1) == 0) {
        return false;
      }
      PriorityCh1 = gEeprom.SCANLIST_PRIORITY_CH1[0];
      PriorityCh2 = gEeprom.SCANLIST_PRIORITY_CH2[0];
      break;
    case 1:
      if ((Attributes & MR_CH_SCANLIST2) == 0) {
        return false;
      }
      PriorityCh1 = gEeprom.SCANLIST_PRIORITY_CH1[1];
      PriorityCh2 = gEeprom.SCANLIST_PRIORITY_CH2[1];
      break;
    default:
      return true;
    }
    if (PriorityCh1 == Channel) {
      return false;
    }
    if (PriorityCh2 == Channel) {
      return false;
    }
  }

  return true;
}

uint8_t RADIO_FindNextChannel(uint8_t Channel, int8_t Direction,
                              bool bCheckScanList, uint8_t VFO) {
  uint8_t i;

  for (i = 0; i <= MR_CHANNEL_LAST; ++i) {
    if (Channel == 0xFF) {
      Channel = MR_CHANNEL_LAST;
    } else if (Channel > MR_CHANNEL_LAST
//			|| ( gSetting_F_LOCK == F_LOCK_LPD_PMR && Channel > 10)	//limit channel range 1-10 in lpd_pmr mode 
										) {
      Channel = MR_CHANNEL_FIRST;
    }
    if (RADIO_CheckValidChannel(Channel, bCheckScanList, VFO)) {
      return Channel;
    }
    Channel += Direction;
  }

  return 0xFF;
}


void RADIO_InitInfo(VFO_Info_t *pInfo, uint8_t ChannelSave, uint8_t Band,
                    uint32_t Frequency) {
  memset(pInfo, 0, sizeof(*pInfo));
  pInfo->Band = Band;
  pInfo->SCANLIST1_PARTICIPATION = true;
  pInfo->SCANLIST2_PARTICIPATION = true;
  pInfo->STEP_SETTING = STEP_25_0kHz;
  pInfo->StepFrequency = 2500;
  pInfo->CHANNEL_SAVE = ChannelSave;
  pInfo->FrequencyReverse = false;
//  pInfo->OUTPUT_POWER = OUTPUT_POWER_HIGH;
  pInfo->OUTPUT_POWER = OUTPUT_POWER_LOW;
  pInfo->ConfigRX.Frequency = Frequency;
  pInfo->ConfigTX.Frequency = Frequency;
  pInfo->pRX = &pInfo->ConfigRX;
  pInfo->pTX = &pInfo->ConfigTX;
  pInfo->FREQUENCY_OF_DEVIATION = 760000;

  RADIO_ConfigureSquelchAndOutputPower(pInfo);
}

void RADIO_ConfigureChannel(uint8_t VFO, uint32_t Arg) {
  VFO_Info_t *pRadio;
  uint8_t Channel;
  uint8_t Attributes;
  uint8_t Band;
  bool bParticipation2;
  uint16_t Base;
  uint8_t Data[8];
  uint8_t Tmp;
  uint32_t Frequency;

  pRadio = &gEeprom.VfoInfo[VFO];

  Channel = gEeprom.ScreenChannel[VFO];
  if (IS_VALID_CHANNEL(Channel)) {
    if (IS_MR_CHANNEL(Channel)) {
      Channel = RADIO_FindNextChannel(Channel, RADIO_CHANNEL_UP, false, VFO);
      if (Channel == 0xFF) {
        Channel = gEeprom.FreqChannel[VFO];
        gEeprom.ScreenChannel[VFO] = gEeprom.FreqChannel[VFO];
      } else {
        gEeprom.ScreenChannel[VFO] = Channel;
        gEeprom.MrChannel[VFO] = Channel;
      }
    }
  } else {
    Channel = 205;
  }

  Attributes = gMR_ChannelAttributes[Channel];
  if (Attributes == 0xFF) {
    uint8_t Index;

    if (IS_MR_CHANNEL(Channel)) {
      Channel = gEeprom.FreqChannel[VFO];
      gEeprom.ScreenChannel[VFO] = gEeprom.FreqChannel[VFO];
    }
    Index = Channel - FREQ_CHANNEL_FIRST;
    RADIO_InitInfo(pRadio, Channel, Index, FrequencyBandTable[Index].lower);
    return;
  }

  Band = Attributes & MR_CH_BAND_MASK;
  if (Band > BAND7_470MHz) {
    Band = BAND6_400MHz;
  }

  if (IS_MR_CHANNEL(Channel)) {
    gEeprom.VfoInfo[VFO].Band = Band;
    gEeprom.VfoInfo[VFO].SCANLIST1_PARTICIPATION =
        !!(Attributes & MR_CH_SCANLIST1);
    bParticipation2 = !!(Attributes & MR_CH_SCANLIST2);
  } else {
    Band = Channel - FREQ_CHANNEL_FIRST;
    gEeprom.VfoInfo[VFO].Band = Band;
    bParticipation2 = true;
    gEeprom.VfoInfo[VFO].SCANLIST1_PARTICIPATION = true;
  }
  gEeprom.VfoInfo[VFO].SCANLIST2_PARTICIPATION = bParticipation2;
  gEeprom.VfoInfo[VFO].CHANNEL_SAVE = Channel;

  if (IS_MR_CHANNEL(Channel)) {
    Base = Channel * 16;
  } else {
    Base = 0x0C80 + ((Channel - FREQ_CHANNEL_FIRST) * 32) + (VFO * 16);
  }

  if (Arg == 2 || Channel >= FREQ_CHANNEL_FIRST) {
    EEPROM_ReadBuffer(Base + 8, Data, 8);

    Tmp = Data[3] & 0x0F;
//			//mod1 upconv 3, scn 4
    if (Tmp > 4) {//3 //prscn
      Tmp = 0;
    }
    gEeprom.VfoInfo[VFO].FREQUENCY_DEVIATION_SETTING = Tmp;
	
    gEeprom.VfoInfo[VFO].AM_CHANNEL_MODE = (Data[3] >> 4) & 0b111;
	if(gEeprom.VfoInfo[VFO].AM_CHANNEL_MODE > 2) gEeprom.VfoInfo[VFO].AM_CHANNEL_MODE = 2;//limit modulation 0-2

    Tmp = Data[6];
//    if (Tmp > STEP_100_0kHz) {
	if (Tmp > (ARRAY_SIZE(StepFrequencyTable) - 1)) {
      Tmp = STEP_25_0kHz;
    }
    gEeprom.VfoInfo[VFO].STEP_SETTING = Tmp;
    gEeprom.VfoInfo[VFO].StepFrequency = StepFrequencyTable[Tmp];

#ifdef ENABLE_SCRAMBLER
    Tmp = Data[7];
	if (Tmp > 20) {//10
      Tmp = 0;
    }
    gEeprom.VfoInfo[VFO].SCRAMBLING_TYPE = Tmp;
#endif
    gEeprom.VfoInfo[VFO].ConfigRX.CodeType = (Data[2] >> 0) & 0x0F;
    gEeprom.VfoInfo[VFO].ConfigTX.CodeType = (Data[2] >> 4) & 0x0F;

    Tmp = Data[0];
    switch (gEeprom.VfoInfo[VFO].ConfigRX.CodeType) {
    case CODE_TYPE_CONTINUOUS_TONE:
      if (Tmp >= ARRAY_SIZE(CTCSS_Options)) {//50//55
        Tmp = 0;
      }
      break;
    case CODE_TYPE_DIGITAL:
    case CODE_TYPE_REVERSE_DIGITAL:
      if (Tmp >= 104) {
        Tmp = 0;
      }
      break;
    default:
      gEeprom.VfoInfo[VFO].ConfigRX.CodeType = CODE_TYPE_OFF;
      Tmp = 0;
      break;
    }
    gEeprom.VfoInfo[VFO].ConfigRX.Code = Tmp;

    Tmp = Data[1];
    switch (gEeprom.VfoInfo[VFO].ConfigTX.CodeType) {
    case CODE_TYPE_CONTINUOUS_TONE:
      if (Tmp >= ARRAY_SIZE(CTCSS_Options)) {//50//55
        Tmp = 0;
      }
      break;
    case CODE_TYPE_DIGITAL:
    case CODE_TYPE_REVERSE_DIGITAL:
      if (Tmp >= 104) {//optimize???
        Tmp = 0;
      }
      break;
    default:
      gEeprom.VfoInfo[VFO].ConfigTX.CodeType = CODE_TYPE_OFF;
      Tmp = 0;
      break;
    }
    gEeprom.VfoInfo[VFO].ConfigTX.Code = Tmp;

    if (Data[4] == 0xFF) {
      gEeprom.VfoInfo[VFO].FrequencyReverse = false;
      gEeprom.VfoInfo[VFO].CHANNEL_BANDWIDTH = 0;
      gEeprom.VfoInfo[VFO].OUTPUT_POWER = 2;
      gEeprom.VfoInfo[VFO].BUSY_CHANNEL_LOCK = false;
    } else {
      gEeprom.VfoInfo[VFO].FrequencyReverse = !!(Data[4] & 0x01);
      gEeprom.VfoInfo[VFO].CHANNEL_BANDWIDTH = !!(Data[4] & 0x02);
      gEeprom.VfoInfo[VFO].OUTPUT_POWER = (Data[4] >> 2) & 0x03;
      gEeprom.VfoInfo[VFO].BUSY_CHANNEL_LOCK = !!(Data[4] & 0x10);
    }
	#ifdef ENABLE_PTT_ID
    if (Data[5] == 0xFF) {
      gEeprom.VfoInfo[VFO].DTMF_DECODING_ENABLE = false;
      gEeprom.VfoInfo[VFO].DTMF_PTT_ID_TX_MODE = 0;
    } else {
      gEeprom.VfoInfo[VFO].DTMF_DECODING_ENABLE = !!(Data[5] & 1);
      gEeprom.VfoInfo[VFO].DTMF_PTT_ID_TX_MODE = (Data[5] >> 0x01) & 0x03;
    }
	#endif

    struct {
      uint32_t Frequency;
      uint32_t Offset;
    } Info;

    EEPROM_ReadBuffer(Base, &Info, 8);

    pRadio->ConfigRX.Frequency = Info.Frequency;
    if (Info.Offset >= 100000000) {
      Info.Offset = 1000000;
    }
    gEeprom.VfoInfo[VFO].FREQUENCY_OF_DEVIATION = Info.Offset;
  }

  Frequency = pRadio->ConfigRX.Frequency;

  Band = FREQUENCY_GetBand(Frequency);

  if (Frequency < FrequencyBandTable[Band].lower) {
    pRadio->ConfigRX.Frequency = FrequencyBandTable[Band].lower;
  } else if (Frequency > FrequencyBandTable[Band].upper) {
    pRadio->ConfigRX.Frequency = FrequencyBandTable[Band].upper;
  } else if (Channel >= FREQ_CHANNEL_FIRST) {
    pRadio->ConfigRX.Frequency = FREQUENCY_FloorToStep(
        pRadio->ConfigRX.Frequency, gEeprom.VfoInfo[VFO].StepFrequency,
        FrequencyBandTable[Band].lower);
  }

	  if (!IS_MR_CHANNEL(Channel)) {
    Frequency =
        FREQUENCY_FloorToStep(gEeprom.VfoInfo[VFO].FREQUENCY_OF_DEVIATION,
                              gEeprom.VfoInfo[VFO].StepFrequency, 0);
    gEeprom.VfoInfo[VFO].FREQUENCY_OF_DEVIATION = Frequency;
  }
  RADIO_ApplyOffset(pRadio);
  memset(gEeprom.VfoInfo[VFO].Name, 0, sizeof(gEeprom.VfoInfo[VFO].Name));
  if (IS_MR_CHANNEL(Channel)) {
    // 16 bytes allocated but only 12 used
    EEPROM_ReadBuffer(0x0F50 + (Channel * 0x10), gEeprom.VfoInfo[VFO].Name + 0,
                      8);
    EEPROM_ReadBuffer(0x0F58 + (Channel * 0x10), gEeprom.VfoInfo[VFO].Name + 8,
                      2);
  }

  if (!gEeprom.VfoInfo[VFO].FrequencyReverse) {
    gEeprom.VfoInfo[VFO].pRX = &gEeprom.VfoInfo[VFO].ConfigRX;
    gEeprom.VfoInfo[VFO].pTX = &gEeprom.VfoInfo[VFO].ConfigTX;
  } else {
    gEeprom.VfoInfo[VFO].pRX = &gEeprom.VfoInfo[VFO].ConfigTX;
    gEeprom.VfoInfo[VFO].pTX = &gEeprom.VfoInfo[VFO].ConfigRX;
  }

  if (gEeprom.VfoInfo[VFO].AM_CHANNEL_MODE) {
//	 if (gEeprom.VfoInfo[VFO].AM_CHANNEL_MODE && gEeprom.VfoInfo[VFO].AM_CHANNEL_MODE < 3) {
	
    gEeprom.VfoInfo[VFO].ModulationType = gEeprom.VfoInfo[VFO].AM_CHANNEL_MODE;
#ifdef ENABLE_SCRAMBLER
    gEeprom.VfoInfo[VFO].SCRAMBLING_TYPE = 0;
#endif
#ifdef ENABLE_PTT_ID
    gEeprom.VfoInfo[VFO].DTMF_DECODING_ENABLE = false;
#endif
    gEeprom.VfoInfo[VFO].ConfigRX.CodeType = CODE_TYPE_OFF;
    gEeprom.VfoInfo[VFO].ConfigTX.CodeType = CODE_TYPE_OFF;
  } else {
    gEeprom.VfoInfo[VFO].ModulationType = false;
  }

  RADIO_ConfigureSquelchAndOutputPower(pRadio);
}

void WritePowerSettings(void){
#ifdef ENABLE_ALLOWSAVE
	if(!AllowSave) return;
#endif

	FREQUENCY_Band_t Band;	
	Band = FREQUENCY_GetBand(gCurrentVfo->pTX->Frequency);
	uint8_t pwrstr[3];
	pwrstr[0] = pwrstr[1] = pwrstr[2] = gCurrentVfo->TXP_CalculatedSetting;
	uint32_t block; uint32_t phys = remap((0x1ED0 + (Band * 0x10) + (gCurrentVfo->OUTPUT_POWER * 3)), &block);
	PY25Q16_WriteBuffer_WL(phys, &pwrstr, 3, block, false);
	
}

void WriteSqlCalib(void){
	
}

void RADIO_ConfigureSquelchAndOutputPower(VFO_Info_t *pInfo) {
  uint8_t Txp[3];
  uint16_t Base;
  FREQUENCY_Band_t Band;

  Band = FREQUENCY_GetBand(pInfo->pRX->Frequency);
  if (Band < BAND4_174MHz) {
    Base = 0x1E60;
  } else {
    Base = 0x1E00;
  }

	Base += gEeprom.SQUELCH_LEVEL[(pInfo - gEeprom.VfoInfo) == 1];//sql2 down vfo, sql up vfo, with guard
	
    EEPROM_ReadBuffer(Base + 0x00, &pInfo->SquelchOpenRSSIThresh, 1);
    EEPROM_ReadBuffer(Base + 0x10, &pInfo->SquelchCloseRSSIThresh, 1);
    EEPROM_ReadBuffer(Base + 0x20, &pInfo->SquelchOpenNoiseThresh, 1);
    EEPROM_ReadBuffer(Base + 0x30, &pInfo->SquelchCloseNoiseThresh, 1);
    EEPROM_ReadBuffer(Base + 0x40, &pInfo->SquelchCloseGlitchThresh, 1);
    EEPROM_ReadBuffer(Base + 0x50, &pInfo->SquelchOpenGlitchThresh, 1);
#ifdef ENABLE_STATIC_SQL

	if (gEeprom.SQUELCH_LEVEL == 1){
		pInfo->SquelchOpenRSSIThresh = 		84;//84
		pInfo->SquelchCloseRSSIThresh = 	56;//60
		pInfo->SquelchOpenNoiseThresh = 	63;//63
		pInfo->SquelchCloseNoiseThresh = 	72;//70
		pInfo->SquelchCloseGlitchThresh = 	255;//255
		pInfo->SquelchOpenGlitchThresh = 	200;//200
	}
	
#endif


  Band = FREQUENCY_GetBand(pInfo->pTX->Frequency);
  EEPROM_ReadBuffer(0x1ED0 + (Band * 0x10) + (pInfo->OUTPUT_POWER * 3), Txp, 3);
  pInfo->TXP_CalculatedSetting = FREQUENCY_CalculateOutputPower(
      Txp[0], Txp[1], Txp[2], FrequencyBandTable[Band].lower,
      (FrequencyBandTable[Band].upper - FrequencyBandTable[Band].lower) / 2,
      FrequencyBandTable[Band].upper, pInfo->pTX->Frequency);
}

uint32_t GetOffsetedF(VFO_Info_t *pInfo, uint32_t f) {
  switch (pInfo->FREQUENCY_DEVIATION_SETTING) {
  case FREQUENCY_DEVIATION_OFF:
    break;
  case FREQUENCY_DEVIATION_ADD:
    f += pInfo->FREQUENCY_OF_DEVIATION;
    break;
  case FREQUENCY_DEVIATION_SUB:
    f -= pInfo->FREQUENCY_OF_DEVIATION;
    break;
  }

  return Clamp(f, FrequencyBandTable[0].lower,
               FrequencyBandTable[ARRAY_SIZE(FrequencyBandTable) - 1].upper);
}

void RADIO_ApplyOffset(VFO_Info_t *pInfo) {
  pInfo->ConfigTX.Frequency = GetOffsetedF(pInfo, pInfo->ConfigRX.Frequency);
}


void RADIO_SelectVfos(void) {
	  if (gEeprom.DUAL_WATCH == DUAL_WATCH_CHAN_B) {
    gEeprom.TX_VFO = 1;
  } else if (gEeprom.DUAL_WATCH == DUAL_WATCH_CHAN_A) {
    gEeprom.TX_VFO = 0;
  }

  gTxVfo = &gEeprom.VfoInfo[gEeprom.TX_VFO];
    gEeprom.RX_VFO = gEeprom.TX_VFO;

  gRxVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO];
  
  gCurrentVfo = gRxVfo;
}




void RADIO_SetupRegisters(bool bSwitchToFunction0) {

	gScheduleScanListen = false;
		
  BK4819_FilterBandwidth_t Bandwidth;
  uint16_t InterruptMask;
  uint32_t Frequency;  
  
  RADIO_disableTX();	//m2


#if 1
	if( gCurrentFunction != FUNCTION_MONITOR
		&& ( 0
			|| (regs_cache[BK4819_REG_30] & 0b1) == 0//дсп было отключено
			|| (BK4819_ReadRegister(0x65) & 0b1111111) < (NOISLVL - SENSIT) // 0 - дсб было сброшено, ~1-50 был сигнал до переключения
			|| gEeprom.ROGER == 20 //rog20 test
	)){ g_SquelchLost = true; }//reset rx dsp

#endif

  


	
	
	if(!monitor
#ifdef ENABLE_FMRADIO
//				&& !gFmRadioMode
				&& gScreenToDisplay != DISPLAY_FM
#endif
				&& isListening
				){
		GPIO_DisableAudioPath();
		
		
		isListening = false;
		

#ifdef ENABLE_SPI_SPEED
		
		spispeed(0);//0 
#endif
		g_SquelchLost = true;//сброс дсп если был прием
		bSwitchToFunction0 = true;
		
		
	}

	
	t_codetype = 0;
	
	BK4819_WriteRegister(BK4819_REG_48, regs_cache[BK4819_REG_48] | (1 << 10));//плавное приглушение громкости.
	
	   
	if (bSwitchToFunction0 && !monitor) {
		FUNCTION_Select(FUNCTION_FOREGROUND);
	}
  

  Bandwidth = gRxVfo->CHANNEL_BANDWIDTH;
  if (Bandwidth != BK4819_FILTER_BW_WIDE) {
    Bandwidth = BK4819_FILTER_BW_NARROW;
  }
  


//  while (1) {
uint8_t count = 255;
  while (count--) {

	if ((BK4819_ReadRegister(BK4819_REG_0C) & 1U) == 0) {
      break;
    }

#ifdef ENABLE_REG_CACHE
	regs_cache[BK4819_REG_02] = 1;
#endif
    BK4819_WriteRegister(BK4819_REG_02, 0);
	
	
	SYSTICK_DelayUs(10);//100
	
	g_SquelchLost = true;//сброс дсп если найдены старые прерывания
	
  }
  
	bool denois = true;
	if(denois) BK4819_WriteRegister(BK4819_REG_37, regs_cache[BK4819_REG_37] & ~(1 << 3));//rf dis
	
	BK4819_SetFilterBandwidth(Bandwidth);
  
  
  
  Frequency = gRxVfo->pRX->Frequency;

		gEeprom.VfoInfo[gEeprom.RX_VFO].mode_att = 0;
		uint8_t len = ARRAY_SIZE(s_loot_table) - 1;
		for(uint8_t i=0; i<=len; ++i){
			if(!s_loot_table[i]) break;
			if(att_vfo_table[i] && s_loot_table[i] == (Frequency)){
				
				gEeprom.VfoInfo[gEeprom.RX_VFO].mode_att = att_vfo_table[i];//первый найденный параметр от начала
				break;
			}
		}		

	if( (Frequency == 43550000 || Frequency == 13650000) ){
			xtal_set(1);
	}

	uint8_t currentxtal = (regs_cache[0x3C] >> 6) & 0b11;
	int16_t xtalfcorr[4] = {-847,-282,0,282};//bw wide
	Frequency += xtalfcorr[currentxtal];//xtal freq corr
	
	
	BK4819_SetFrequency(Frequency);
	BK4819_SetAGC(gRxVfo->ModulationType, Frequency);

		
		////////
		uint8_t gopen, gclose, nopen, nclose, ropen, rclose;
		ropen = gRxVfo->SquelchOpenRSSIThresh;
		rclose = gRxVfo->SquelchCloseRSSIThresh;
		nopen = gRxVfo->SquelchOpenNoiseThresh;
		nclose = gRxVfo->SquelchCloseNoiseThresh;
		gclose = gRxVfo->SquelchCloseGlitchThresh;
		gopen = gRxVfo->SquelchOpenGlitchThresh;
		

		
		if( gRxVfo->Band == BAND4_174MHz ||  
			 gRxVfo->ModulationType){
			 if(gEeprom.SQUELCH_LEVEL[gEeprom.RX_VFO] < 3){
				gopen = 255;
			 }
			if(Bandwidth){
				nclose += 5;
			}
			
			if(!gRxVfo->ModulationType && gEeprom.LNA){//sat fm
				ropen -= 10;
			}
		}
		else if(Bandwidth){
			nclose += 4;//
		}

//
		
		if( !gEeprom.LNA 
#ifdef ENABLE_AUTO_ATT
			|| gEeprom.peakRssi	//auto att3
#endif
								){

		}
		
		if(gEeprom.VfoInfo[gEeprom.RX_VFO].mode_att > 2){// att > 2 //blacklisted
			ropen = 250;//
		}

		{

		uint8_t rssi_correction = 0;
		if(((Frequency + 1000U) % 1300000) <= 2000U){//13mhz +- 10k
			rssi_correction = 126;
		}


		




		
		if(ropen <= rssi_correction) ropen = rssi_correction + 2;
		if(rclose <= rssi_correction) rclose = rssi_correction;

		
		}
		
		if(nclose > 127) nclose = 127;
		if(nopen > 127) nopen = 127;
	  
  if(gScreenToDisplay != DISPLAY_FM) BK4819_SelectFilter(Frequency);//fix fmradio filters


  BK4819_ToggleGpioOut(BK4819_GPIO0_PIN28_RX_ENABLE, true);

  InterruptMask = 0 | BK4819_REG_3F_SQUELCH_FOUND | BK4819_REG_3F_SQUELCH_LOST;
  
	BK4819_SetAF(BK4819_AF_MUTE);

    if (!gRxVfo->ModulationType) {
      uint8_t CodeType;
      uint8_t Code;
	  uint16_t tailToneDetect = 409; //409 = 62.0 // 189 = 134.4

      CodeType = gSelectedCodeType;
      Code = gSelectedCode;
      if (gCssScanMode == CSS_SCAN_MODE_OFF) {
        CodeType = gRxVfo->pRX->CodeType;
        Code = gRxVfo->pRX->Code;
      }
      switch (CodeType) {
      case CODE_TYPE_DIGITAL:
      case CODE_TYPE_REVERSE_DIGITAL:
        BK4819_SetCDCSSCodeWord(DCS_GetGolayCodeWord(CodeType, Code));
//		BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC3 | (189U << BK4819_REG_07_SHIFT_FREQUENCY));//ctc3 134.4
		tailToneDetect = 189;
        InterruptMask = 0 | BK4819_REG_3F_CxCSS_TAIL |
                        BK4819_REG_3F_CDCSS_FOUND | BK4819_REG_3F_CDCSS_LOST |
                        BK4819_REG_3F_SQUELCH_FOUND |
                        BK4819_REG_3F_SQUELCH_LOST;
        break;
      case CODE_TYPE_CONTINUOUS_TONE:
        BK4819_SetCTCSSFrequency(CTCSS_Options[Code]);
//		BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC3 | (409 << BK4819_REG_07_SHIFT_FREQUENCY));//ctc3 62.0
        InterruptMask = 0 | BK4819_REG_3F_CxCSS_TAIL |
                        BK4819_REG_3F_CTCSS_FOUND | BK4819_REG_3F_CTCSS_LOST |
                        BK4819_REG_3F_SQUELCH_FOUND |
                        BK4819_REG_3F_SQUELCH_LOST;
        break;
      default:
//		BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC3 | (409 << BK4819_REG_07_SHIFT_FREQUENCY));//ctc3 62.0
        InterruptMask = 0 | BK4819_REG_3F_CxCSS_TAIL |
                        BK4819_REG_3F_SQUELCH_FOUND |
                        BK4819_REG_3F_SQUELCH_LOST;
        break;
      }
#ifdef ENABLE_SCRAMBLER
      if (gRxVfo->SCRAMBLING_TYPE == 0 || !gSetting_ScrambleEnable
				|| gRxVfo->SCRAMBLING_TYPE > 10	//scr20
				) {
        BK4819_DisableScramble();
      } else {
        BK4819_EnableScramble(gRxVfo->SCRAMBLING_TYPE - 1);
      }
#endif

	if(gEeprom.TAIL_NOTE_ELIMINATION && gRxVfo->pRX->CodeType == CODE_TYPE_OFF
	  && (gRxVfo->pTX->CodeType == CODE_TYPE_DIGITAL || gRxVfo->pTX->CodeType == CODE_TYPE_REVERSE_DIGITAL)) tailToneDetect = 189;
	  
	BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC3 | (tailToneDetect << BK4819_REG_07_SHIFT_FREQUENCY));//ctc3 62.0 or 134.4

    }


	
  if (true		//vox all modulation
#ifdef ENABLE_VOX
	  && gEeprom.VOX_SWITCH
#endif
#if defined(ENABLE_FMRADIO)
      && !gFmRadioMode
#endif
	  ) {
    BK4819_EnableVox(gEeprom.VOX1_THRESHOLD, gEeprom.VOX0_THRESHOLD);
    InterruptMask |= 0 | BK4819_REG_3F_VOX_FOUND | BK4819_REG_3F_VOX_LOST;
  } else {
    BK4819_DisableVox();
  }
#ifdef ENABLE_PTT_ID
  if (gRxVfo->ModulationType || !gRxVfo->DTMF_DECODING_ENABLE) {
    BK4819_DisableDTMF();
  } else {
    BK4819_EnableDTMF();
    InterruptMask |= BK4819_REG_3F_DTMF_5TONE_FOUND;
  }
  
#else
	BK4819_DisableDTMF();
#endif



	
  BK4819_WriteRegister(BK4819_REG_3F, InterruptMask);
  


	passcounter = 0;
	errcount = 0;
	recovcount = 0;



	
	gBatterySaveCountdownExpired = false; gScheduleDualWatch = false; ScheduleCheckNois = false;

	
	if(g_SquelchLost){//тайминги для стандартного сброса дсп
		if(!monitor){
			BK4819_WriteRegister(BK4819_REG_30, 0x3DF0); //disable: vco, rx dsp, af dac
			if(gCurrentFunction == FUNCTION_POWER_SAVE){  gBatterySave = SAVEADELAY; } //std 10/ min 8/
			if(gEeprom.DUAL_WATCH){ gDualWatchCountdown = DWMEASURESTD; }	//dw alter std (10)//
#ifdef ENABLE_LNA_ADAPTIVE
			if(gEeprom.ROGER == 8) ScheduleLnaAdaptive = 2;
#endif
		}
		
	}
	else{//тайминги для быстрого режима без сброса дсп
		
		
		if(gScanState && !dwscan){
			ScanPauseDelayIn10msec = SCANDELAYFAST;
			ScheduleCheckNois = true;
		}
		if(gCurrentFunction == FUNCTION_POWER_SAVE){
			
			gBatterySave = SAVEDELAYFAST;//std 10/ min 8/ //min 2

			ScheduleCheckNois = true;
		}
		if(gEeprom.DUAL_WATCH) {
			gDualWatchCountdown = DWMEASUREMIN;	//dw alter std (10)//
			if(gEeprom.DUAL_WATCH == 3){
				if(gEeprom.BATTERY_SAVE == 0) gDualWatchCountdown += 2;
				if(gEeprom.BATTERY_SAVE) ScheduleCheckNois = true;
			}
		}
#ifdef ENABLE_LNA_ADAPTIVE
		if(gEeprom.ROGER == 8) ScheduleLnaAdaptive = 1;
#endif
		
	}

  FUNCTION_Init();//тут сброс g_SquelchLost
  
  BK4819_RX_TurnOn();
  
  BK4819_SetupSquelch(
		  ropen,
		  rclose,
		  nopen,
		  nclose,
		  gclose,
		  gopen
		  );
  
	
	
	
	AM_fix_reset(gEeprom.RX_VFO);
	
	
	
  
    if ( monitor
				) {
	
    APP_StartListening(FUNCTION_MONITOR, false);
	
  }
	
	uint16_t tmpdev = (1 << 12) | 1400;
	
	if(rxtx && gEeprom.SQUELCH_LEVEL[gEeprom.RX_VFO] == 0){
		if( rxtx == 3 ){//rxtx12
			BK4819_WriteRegister(0x73, 0x4000 | (1 << 0) | (0 << 11) | (0 << 5) | (0 << 4) );
			BK4819_WriteRegister(BK4819_REG_43, 0b0111111110101000 );
			tmpdev = 1500 | (1 << 12);
			BK4819_WriteRegister(BK4819_REG_7B, 65501);
			
		}
		
	}
	
	BK4819_WriteRegister(0x40, tmpdev);
	
	
}











void RADIO_enableTX(void) {
	
//	RADIO_disableRX();

	BK4819_DisableDTMF(); //фикс тихой модуляции
	
	BK4819_ToggleGpioOut(BK4819_GPIO0_PIN28_RX_ENABLE, false);
	BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_RED, true);
	GPIO_DisableAudioPath();
	
#ifdef ENABLE_CMPTX

	if(gEeprom.MIC_SENSITIVITY == 5) BK4819_WriteRegister(0x31, (regs_cache[BK4819_REG_31]) | (1 << 3));	//cmp on
#endif

		BK4819_WriteRegister(BK4819_REG_58, regs_cache[BK4819_REG_58] & ~(0b1 << 0)); //disable fsk (enable mic)
	
  BK4819_FilterBandwidth_t Bandwidth;
  uint32_t Frequency;
  uint8_t ModulationType;

  
  
  //spectrum
  if(isInitialized){
	  
	  Frequency = fTx;
	  ModulationType = MOD_FM;
  }
  else{
	  ModulationType = gTxVfo->ModulationType;
	  Frequency = gCurrentVfo->pTX->Frequency;	  
	  
	  int32_t afctxcor = afc_corr[gEeprom.TX_VFO];
	  if(gEeprom.ROGER == 6){
				int32_t k = gRxVfo->ConfigTX.Frequency / (gRxVfo->ConfigRX.Frequency >> 15);
				afctxcor = (int32_t)((afctxcor * k) >> 15);
				Frequency -= afctxcor;
			}
	  else if(gEeprom.ROGER == 7) Frequency += afctxcor;
	  
	  
	  
	  
	  ///
	  
	  if (Bandwidth != BK4819_FILTER_BW_WIDE) {
		Bandwidth = BK4819_FILTER_BW_NARROW;
	  }
	   xtal_set(2);
  }
  Bandwidth = gCurrentVfo->CHANNEL_BANDWIDTH;
  
  
  BK4819_SetFilterBandwidth(Bandwidth);
 
  
  BK4819_WriteRegister(BK4819_REG_3E, 
		(Frequency > FrequencyBandTable[BAND7_470MHz].lower) ? 0xA9FB : 0x8E6A);// //set BST
//		(Frequency > FrequencyBandTable[BAND7_470MHz].lower) ? 0xA9FB : 0xA037);
  
  uint16_t dev;
  uint16_t txfilt;
  if(ModulationType == MOD_AM){ 	//	freq -15k, dev 2100 (100k), txfilt 2
	
	dev = 6196;
	txfilt = 44831;
  }
  else if(ModulationType == MOD_USB){ 	//  dev 600 (6k), txfilt 3
	
	dev = 4696;
	txfilt = 37431;
  }
  else{
	  
	  dev = (gEeprom.TX3K_i > 1) ? (gEeprom.DEV - (gEeprom.TX3K_i * 120)) : gEeprom.DEV;
	  txfilt = gEeprom.TX3K;
	  ///3-1070 2-1130 0-1450
  }
	BK4819_WriteRegister(0x40, dev);
	BK4819_WriteRegister(0x74, txfilt);


  uint32_t f = Frequency;

	uint32_t rand = ((gGlobalSysTickCounter << 7) ^ gFlashLightBlinkCounter) >> 9;
  if(frand){
	  f = (  (Frequency - 32) + (( rand ) & 63U)  );
  }
  
  BK4819_SetFrequency(f);
  
  BK4819_PrepareTransmit();
  
  BK4819_SelectFilter(Frequency);
  

  

	BK4819_SetupPowerAmplifier(
	( (frand) ? 
        (uint8_t)(
            (uint16_t)gCurrentVfo->TXP_CalculatedSetting - 
            (((uint16_t)gCurrentVfo->TXP_CalculatedSetting * (rand & 0b1111)) / 100)
        )
        : gCurrentVfo->TXP_CalculatedSetting
    ), 
    Frequency
);

	
  switch (gCurrentVfo->pTX->CodeType) {
  case CODE_TYPE_CONTINUOUS_TONE:
    BK4819_SetCTCSSFrequency(CTCSS_Options[gCurrentVfo->pTX->Code]);
    break;
  case CODE_TYPE_DIGITAL:
  case CODE_TYPE_REVERSE_DIGITAL:
    BK4819_SetCDCSSCodeWord(DCS_GetGolayCodeWord(gCurrentVfo->pTX->CodeType, gCurrentVfo->pTX->Code));
    break;
  default:
    BK4819_ExitSubAu();
    break;
  }
  
  
  BK4819_ToggleGpioOut(BK4819_GPIO1_PIN29_PA_ENABLE, true);	
  
}

void RADIO_disableTX(void){
	BK4819_ToggleGpioOut(BK4819_GPIO1_PIN29_PA_ENABLE, false);
	BK4819_SetupPowerAmplifier(0, 0);  //
//	BK4819_WriteRegister(BK4819_REG_36, 0);
	BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_RED, false);
	BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_GREEN, false);
	
}

void RADIO_SetVfoState(VfoState_t State) {
  if (State == VFO_STATE_NORMAL) {
    VfoState[0] = VFO_STATE_NORMAL;
    VfoState[1] = VFO_STATE_NORMAL;

  } else {
    if (State == VFO_STATE_VOL_HIGH) {
      VfoState[0] = VFO_STATE_VOL_HIGH;
      VfoState[1] = VFO_STATE_TX_DISABLE;
    } else {
      uint8_t Channel;

        Channel = gEeprom.RX_VFO;
      VfoState[Channel] = State;
    }
	
  }
  gUpdateDisplay = true;
}

void RADIO_PrepareTX(void) {
  if (gEeprom.DUAL_WATCH != DUAL_WATCH_OFF) {
	gDualWatchCountdown = 20;//360
    gScheduleDualWatch = false;
	
	gRxVfoIsActive = false;	////// tx to rx vfo dw
	
    if (!gRxVfoIsActive) {
      gEeprom.RX_VFO = gEeprom.TX_VFO;
      gRxVfo = &gEeprom.VfoInfo[gEeprom.TX_VFO];
    }
    gRxVfoIsActive = true;
  }
  gCurrentVfo = gRxVfo;	/////////// tx to rx vfo dw
  
#if defined(ENABLE_TX1750)
  if (gAlarmState == ALARM_STATE_OFF
      || gAlarmState == ALARM_STATE_TX1750
  ) {
#else
  if (1) {
#endif
    VfoState_t State;

    if (FREQUENCY_Check(gCurrentVfo)  
		&&  gTxVfo->FREQUENCY_DEVIATION_SETTING != 3		//m2	upconv
														) {
      if (gCurrentVfo->BUSY_CHANNEL_LOCK &&
          gCurrentFunction == FUNCTION_RECEIVE) {
        State = VFO_STATE_BUSY;
	  } else if (gBatteryDisplayLevel == 0 && gMenuListCount < MENU_PWR) {
        State = VFO_STATE_BAT_LOW;
      } else if (gBatteryDisplayLevel == 6) {
        State = VFO_STATE_VOL_HIGH;
      } else {
        goto Skip;
      }
    } else {
      State = VFO_STATE_TX_DISABLE;
    }
    RADIO_SetVfoState(State);
#if defined(ENABLE_TX1750)
    gAlarmState = ALARM_STATE_OFF;
#endif
//    AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);		//mod1
#ifdef ENABLE_PTT_ID
    gDTMF_ReplyState = DTMF_REPLY_NONE;
#endif
    return;
  }

Skip:
#ifdef ENABLE_PTT_ID
  if (gDTMF_ReplyState == DTMF_REPLY_ANI) {
    if (gDTMF_CallMode == DTMF_CALL_MODE_DTMF) {
      gDTMF_IsTx = true;
      gDTMF_CallState = DTMF_CALL_STATE_NONE;
      gDTMF_TxStopCountdown = 6;
    } else {
      gDTMF_CallState = DTMF_CALL_STATE_CALL_OUT;
      gDTMF_IsTx = false;
    }
  }
#endif
  FUNCTION_Select(FUNCTION_TRANSMIT);
#if defined(ENABLE_TX1750)
  if (gAlarmState == ALARM_STATE_OFF) {
    gTxTimerCountdown = gEeprom.TX_TIMEOUT_TIMER * 120;
  } else {
    gTxTimerCountdown = 0;
  }
#else
  gTxTimerCountdown = gEeprom.TX_TIMEOUT_TIMER * 120;
#endif
  gTxTimeoutReached = false;
  gFlagEndTransmission = false;
//  gRTTECountdown = 0;
#ifdef ENABLE_PTT_ID
  gDTMF_ReplyState = DTMF_REPLY_NONE;
#endif
}

#ifdef ENABLE_PTT_ID
void RADIO_EnableCxCSS(void) {
  switch (gCurrentVfo->pTX->CodeType) {
  case CODE_TYPE_DIGITAL:
  case CODE_TYPE_REVERSE_DIGITAL:
    BK4819_EnableCDCSS();
    SYSTEM_DelayMs(200);
    break;
  case CODE_TYPE_CONTINUOUS_TONE:
    BK4819_EnableCTCSS();
    SYSTEM_DelayMs(200);
    break;
  default:
    break;
  }
}


void RADIO_PrepareCssTX(void) {
  RADIO_PrepareTX();
  SYSTEM_DelayMs(200);
  RADIO_EnableCxCSS();
  RADIO_SetupRegisters(true);
}
#endif

void RADIO_SendEndOfTransmission(void) {
#ifdef ENABLE_CMPTX
	BK4819_WriteRegister(0x31, (regs_cache[BK4819_REG_31]) & ~(1 << 3)); //cmp off
#endif
	
    BK4819_PlayRoger();
#ifdef ENABLE_PTT_ID
  if (gDTMF_CallState == DTMF_CALL_STATE_NONE &&
      (gCurrentVfo->DTMF_PTT_ID_TX_MODE == PTT_ID_EOT ||
       gCurrentVfo->DTMF_PTT_ID_TX_MODE == PTT_ID_BOTH)) {
    BK4819_EnterDTMF_TX(gEeprom.DTMF_SIDE_TONE);
    BK4819_PlayDTMFString(
        gEeprom.DTMF_DOWN_CODE, 0, gEeprom.DTMF_FIRST_CODE_PERSIST_TIME,
        gEeprom.DTMF_HASH_CODE_PERSIST_TIME, gEeprom.DTMF_CODE_PERSIST_TIME,
        gEeprom.DTMF_CODE_INTERVAL_TIME);
    GPIO_DisableAudioPath();
  }
#endif
  BK4819_ExitDTMF_TX(true);
}

