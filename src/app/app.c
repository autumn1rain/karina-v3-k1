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

#include "app/action.h"
#include <string.h>
#if defined(ENABLE_AIRCOPY)
#include "app/aircopy.h"
#endif
#if defined(ENABLE_AM_FIX)
#include "am_fix.h"
#endif
#include "app/app.h"

#if defined(ENABLE_FMRADIO)
#include "app/fm.h"
#endif
#include "app/generic.h"
#include "app/main.h"
#include "app/menu.h"
#include "app/scanner.h"
#if defined(ENABLE_UART)
#include "app/uart.h"
#endif

#include "audio.h"
#include "board.h"
#include "driver/backlight.h"
#if defined(ENABLE_FMRADIO)
#include "driver/bk1080.h"
#endif
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/keyboard.h"
#include "driver/st7565.h"
#include "app/dtmf.h"
#include "external/printf/printf.h"
#include "frequencies.h"
#include "functions.h"
#include "helper/battery.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"


#include "ui/battery.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/menu.h"

#include "ui/status.h"
#include "ui/ui.h"




#include "driver/systick.h"

#include "app/spectrum_api.h"




bool CheckNois(){
	return ((BK4819_ReadRegister(0x65) & 0b1111111) >= gRxVfo->SquelchOpenNoiseThresh);
}


#ifdef ENABLE_SPI_SPEED
#include "py32f071_ll_spi.h"
void spispeed(uint8_t s){
	
	if(s == 0) LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV2);//spec scan ok
	else if(s == 1) LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV4);
	else if(s == 2) LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV8);
	else if(s == 3) LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV16);//144-153 ok
	else if(s == 4) LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV32);
	else if(s == 5) LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV64);
	else if(s == 6) LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV128);
	else LL_SPI_SetBaudRatePrescaler(SPI1, LL_SPI_BAUDRATEPRESCALER_DIV256);
}
#endif


#ifdef ENABLE_LOOT_FREQ

void loot_clear_d(){
	uint8_t len = ARRAY_SIZE(s_loot_table) - 1;
	uint8_t i;

	bool found = false;
	for(i=1; i<len; ++i){
		  if( !found
			&& s_loot_table[0] == s_loot_table[i]
			&& s_loot_codetype[0] == s_loot_codetype[i]
			&& s_loot_code[0] == s_loot_code[i]
			){ 
				found = true;
		   }
			if(found){
				s_loot_table[i] = s_loot_table[i+1];
				s_loot_codetype[i] = s_loot_codetype[i+1];
				s_loot_code[i] = s_loot_code[i+1];
				att_vfo_table[i] = att_vfo_table[i+1];
				s_lasttime[i] = s_lasttime[i+1];
				
				if(s_loot_table[i] == 0) break;
			}
		}
		s_loot_table[i] = 0;

}

void s_loot_add(uint32_t f){

	uint8_t t_vfo = 0;
	
	if(isInitialized){
		
	}
	else{
		if(f == gRxVfo->ConfigRX.Frequency){
			t_vfo = gEeprom.RX_VFO;
		}
		else{
			t_vfo = gEeprom.TX_VFO;
		}
	}
	

	uint8_t len = ARRAY_SIZE(s_loot_table) - 1;
	uint8_t i = len;

	while(i){
		i--;
		s_loot_table[i+1] = s_loot_table[i];
		s_loot_codetype[i+1] = s_loot_codetype[i];
		s_loot_code[i+1] = s_loot_code[i];
		att_vfo_table[i+1] = att_vfo_table[i];
		s_lasttime[i+1] = s_lasttime[i];
	}
	s_loot_table[0] = f;
	t_codetype = 0;
	t_code = 0;
	s_loot_codetype[0] = t_codetype;
	s_loot_code[0] = t_code;
	att_vfo_table[0] = gEeprom.VfoInfo[t_vfo].mode_att;
	
	s_lasttime[0] = (uint16_t)(gGlobalSysTickCounter / 800 / 60) + 1;//minutes

	loot_clear_d();

}

#endif

void reset_rxtx(void){
	if(rxtx 
		){
			rxtx = false; repeat_rxtx = false; 
			rxtx_nextch = false; after_rx = true; rxtx_rdelay = 63;
			gUpdateStatus = true;
		#ifdef ENABLE_BRUT_TONE
			brutTone = false;
			brutOffset = false;
		#endif

		RADIO_SetupRegisters(true);
	}
}



void rxtxapp2(void){
	if (gScreenToDisplay == DISPLAY_MENU || gWasFKeyPressed) return;
	BK4819_EnableRX();
			BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_GREEN, false);

			if(!repeat_rxtx)
				gCurrentVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO]; //?? switch current vfo to rxvfo //tx to rxvfo
		
		
	if(rxtx_nextch){
#ifdef ENABLE_BRUT_TONE
		if(brutOffset){
			if(gCurrentVfo->FREQUENCY_OF_DEVIATION > gCurrentVfo->StepFrequency){
				gCurrentVfo->FREQUENCY_OF_DEVIATION -= gCurrentVfo->StepFrequency;
			}
			else{
				reset_rxtx();
			}
		} else
#endif
		if (IS_MR_CHANNEL(gTxVfo->CHANNEL_SAVE)){
			
			
			
			gScanState = 1;
			gCurrentScanList = 3;//без приоритетных каналов (0-1)
			MR_NextChannel();  
			gScanState = 0;
		}
		else{
			APP_SetFrequencyByStep(gTxVfo, 1);
		}
		RADIO_ApplyOffset(gCurrentVfo);
	}
#ifdef ENABLE_BRUT_TONE
	else if(brutTone){
		++gTxVfo->ConfigTX.Code;
		switch (gTxVfo->ConfigTX.CodeType) {
			case CODE_TYPE_CONTINUOUS_TONE:
					if(gTxVfo->ConfigTX.Code > 53){ gTxVfo->ConfigTX.CodeType = CODE_TYPE_DIGITAL; gTxVfo->ConfigTX.Code = 0; }//50
					break;
			case CODE_TYPE_DIGITAL:
					if(gTxVfo->ConfigTX.Code > 105){ gTxVfo->ConfigTX.CodeType = CODE_TYPE_REVERSE_DIGITAL; gTxVfo->ConfigTX.Code = 0; }
					break;
			case CODE_TYPE_REVERSE_DIGITAL:
					if(gTxVfo->ConfigTX.Code > 105){ reset_rxtx(); gTxVfo->ConfigTX.CodeType = 0; }
					break;
			default:
					gTxVfo->ConfigTX.CodeType = CODE_TYPE_CONTINUOUS_TONE;
					gTxVfo->ConfigTX.Code = 0;
					break;					
		}
	}
#endif		
		
			
			RADIO_enableTX();
			BK4819_EnterTxMute();
			uint16_t ms = 0;
			uint8_t dH = 0;
			uint8_t dL = 0;
			uint16_t count = 0;
			uint16_t tone = 0;
			switch(rxtx){
				case 1: 
							tone = 1453;
							ms = 800;
							if(gEeprom.TX_TIMEOUT_TIMER) ms = 40 << gEeprom.TX_TIMEOUT_TIMER;
							break;
				case 32:	
							tone = 1750;
				case 2: 
#ifdef ENABLE_BRUT_TONE
							if(brutTone) ms = (gTxVfo->ConfigTX.CodeType) ? 240 : 80; else 
#endif
							{
							dH=44; dL=11; count=500 / (dH+dL);
							if(gEeprom.TX_TIMEOUT_TIMER) count = (55 << gEeprom.TX_TIMEOUT_TIMER) / (dH+dL);
							}
							break;
				case 3:
							dH=3; dL=6; 
							count=((gEeprom.TX_TIMEOUT_TIMER) ? (gEeprom.TX_TIMEOUT_TIMER * 2000) : 1000) / (dH+dL);
							tone = 2400;
							break;
			case 4:		//1+1
							BK4819_ExitTxMute();
							ms = 16000;//20sec //1,25ms wfi
							if(gEeprom.TX_TIMEOUT_TIMER) ms = gEeprom.TX_TIMEOUT_TIMER * 8000;
							break;
			case 8:		//2+2
							ms = 1600;
							break;
			case 12:		
							
							break;
			
				default: 
										break;
			}
			
			if(tone) BK4819_TransmitTone(tone);
			if(dH) burst_bias(dH,dL,count);
			
			while(ms--){
				uint8_t key = KEYBOARD_Poll();
				if( key != 255 ){
					gNextTimeslice = true;
					break;
				}
				__WFI();
			}
			
			g_SquelchLost = true;
			APP_EndTransmission();//
			
		if(rxtx != 3)
			gUpdateDisplay = true;

		
		if(gScanState != SCAN_OFF) {
			ScanPauseDelayIn10msec = 10;
		}


	if(!after_rx) gBatterySaveCountdown = 2000;
}


#ifdef ENABLE_AUTO_ATT
//auto att 4lvl lnas
void autoAtt(void){
	
	static const uint8_t detectT = 2;
	static const uint8_t maxlvl = 75;
	uint8_t tmp = gEeprom.atti;
	gEeprom.peakRssi = false;
	
	if(gEeprom.ROGER == 4
	&& gCurrentFunction != FUNCTION_INCOMING){
		
		for(int i=3; i>0; i--){//3-1
			gEeprom.atti = i;
			BK4819_SetAGC(gRxVfo->ModulationType, gRxVfo->ConfigRX.Frequency);
			SYSTEM_DelayMs(detectT);
			if((BK4819_ReadRegister(0x62) & 0xFF) < maxlvl) break;
			gEeprom.peakRssi = true;

		}		
		if(gEeprom.atti != tmp) gUpdateDisplay = true;
	}
}
#endif


#if 1 //peak 8
void close_call_app(void){
	if (gScreenToDisplay != DISPLAY_MAIN || g_SquelchLost) return;
	
	
	uint8_t detectT = 5;
	uint32_t freq = 87002500; // 145 * 3 = 435 * 2 = 870
	
	bool currentuhf = ( regs_cache[BK4819_REG_33] & (0x40 >> BK4819_GPIO3_PIN31_UHF_LNA) );

	BK4819_SetFrequency(freq);

	uint8_t signalfound = 0;
	uint8_t cc_peak = 0;
	uint8_t tmp = 0;
	static bool currentvhf = false;

	bool found = false;
	uint16_t lna = regs_cache[BK4819_REG_13];
	
	
	if(gEeprom.ROGER == 3){
		BK4819_SelectFilter( (currentvhf) ? 0 : freq);
		currentvhf = !currentvhf;
		signalfound = 1;
	}else{		
		
		for(uint8_t i = 0; i <= 1; i++){//<2
			
			if(i) SYSTEM_DelayMs(detectT);
			if(!cclvl[currentuhf])SYSTEM_DelayMs(40);
			
			cc_peak = BK4819_ReadRegister(0x62) & 0xFF;
			
			if(cc_peak == 0 || cc_peak == 255) goto Skip1; //error lvl
		
			uint8_t minlvl = 64;//58 ?

			
			
			uint8_t maxlvl = (currentuhf) ? 81 : 76; uint8_t difflvl = 3;
			
			if(cc_peak < minlvl) cc_peak = minlvl - cc_peak; //invert scale
			
			if(!cclvl[currentuhf]){
				if(cc_peak < minlvl) cclvl[currentuhf] = minlvl + 1; else
				cclvl[currentuhf] = (cc_peak <= (maxlvl - difflvl)) ? (cc_peak + difflvl) : (maxlvl);
			}
			else if(cc_peak >= cclvl[currentuhf]){
				signalfound = 1;
			}
			
			if(i && (tmp < (cc_peak + 4) || cc_peak >= maxlvl) ) break;//if vhf, higher or vhf overwlow - dont switch filter to uhf

			tmp = cc_peak;
			currentuhf = !currentuhf;
			BK4819_SelectFilter( (currentuhf) ? freq : 0 );
			
		}		
		
	}
Skip1:

	
	if( signalfound ){
		BK4819_WriteRegister(0x73, regs_cache[0x73] | (1U << 4)); //dis afc
		BK4819_WriteRegister(BK4819_REG_13, 0x03BF); //0x03BF 3537
//		BK4819_WriteRegister(BK4819_REG_7E, 0xB029); //off agc
		BK4819_WriteRegister(BK4819_REG_7E, regs_cache[BK4819_REG_7E] &~ (1 << 15)); //off agc

	//one attemp
		if(signalfound){
			BK4819_EnableFrequencyScan();
			
			for(uint8_t i=0; i<23; ++i){//<10 //bk4829 22 * 10ms //
				if( KEYBOARD_Poll() != 255 ){  break; }
				
				SYSTEM_DelayMs(10);//
				
				if( BK4819_GetFrequencyScanResult(&gScanFrequency) ){
					if(gScanFrequency < 11000000){ break; }

					
					Calculate_Delta();
					
					BK4819_TuneTo(gScanFrequency, false);
					SYSTEM_DelayMs(8);
					bool pass = ((BK4819_ReadRegister(0x65) & 0b1111111) <= (NOISLVL - SENSIT));
					if(!pass) break;
					
					freq = gScanFrequency;
					uint8_t bandt = FREQUENCY_GetBand(freq);
					uint8_t step = gStepSetting;

					gRxVfo = &gEeprom.VfoInfo[!gEeprom.TX_VFO]; // switch rxvfo to !txvfo
					gEeprom.RX_VFO = !gEeprom.TX_VFO;
					
					gRxVfo->ConfigRX.Frequency = freq;
					gRxVfo->ConfigTX.Frequency = freq;
					gRxVfo->STEP_SETTING = step;
					gRxVfo->StepFrequency = StepFrequencyTable[step];								
					gRxVfo->Band = bandt;
					gRxVfo->CHANNEL_SAVE = gEeprom.ScreenChannel[gEeprom.RX_VFO] = 
							gEeprom.FreqChannel[gEeprom.RX_VFO] =
							bandt + FREQ_CHANNEL_FIRST;
					gRxVfo->FREQUENCY_DEVIATION_SETTING = 0;
					gRxVfo->OUTPUT_POWER = 0;
					gRxVfo->ModulationType = MOD_FM;	
					gRxVfo->pRX->CodeType = 0;

					if(!gEeprom.DUAL_WATCH) gEeprom.DUAL_WATCH = gEeprom.TX_VFO + 1;

					gUpdateDisplay = true;
					
					g_SquelchLost = true;
					found = true;
					
					break;
				}
				
			}//for

			BK4819_DisableFrequencyScan();
		}//if

		
		
		if(gEeprom.ROGER != 3){
			AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP);
		}
	}//peakfound

		
		
	if(found || (gCurrentFunction == FUNCTION_FOREGROUND && !gEeprom.DUAL_WATCH)) RADIO_SetupRegisters(found);
	else BK4819_WriteRegister(BK4819_REG_13, lna);//set prev value
		
}
#endif



void change_DAC(uint8_t vol){

uint8_t current_vol = (regs_cache[BK4819_REG_48] & 0b1111); //dac
	
	if(vol>current_vol){			//++gain
		for(uint8_t i=1; i<=(vol - current_vol); ++i){
			SYSTEM_DelayMs(1);
			
			BK4819_WriteRegister(BK4819_REG_48, (regs_cache[BK4819_REG_48] & ~0b1111) | (current_vol + i));
		}
	}
	else if(vol<current_vol){		//--gain
		for(uint8_t i=1; i<=(current_vol - vol); ++i){
			SYSTEM_DelayMs(1);
			
			BK4819_WriteRegister(BK4819_REG_48, (regs_cache[BK4819_REG_48] & ~0b1111) | (current_vol - i));
			
		}
	}
}




void dyn_vol_app(void){
		uint8_t tmp = BK4819_ReadRegister(0x6F) & 0b11111111; 
		if(ndelay){--ndelay;}
		tmp -= gRxVfo->ModulationType;
		
		if(tmp > 148){ reg6f = tmp; }
		else{ reg6f = (reg6f + tmp) / 2; }	

		if(!gRxVfo->ModulationType){
			if(gEeprom.RX3K_i == 1) reg6f += 3;
			if(gEeprom.RX3K_i == 2) reg6f += 5;
			if(gEeprom.RX3K_i == 3) reg6f -= 4;
		}
		
		if(reg6f >= 147 	//максимальный уровень звука (шум)

		){
							
					change_DAC(5);
					ndelay=4;
				
				
		}
		else if(!ndelay){
			
				
			if( reg6f > 138 && !gRxVfo->ModulationType ){
					change_DAC(8);
			}
			else if(reg6f > 80){
					change_DAC(10);
			}
			else if(reg6f <= 80){
					change_DAC(15);
			}	
			ndelay=12;
			
			
		}
		

	
}

#ifdef ENABLE_AUTO_SUBTONE
void print_code(uint8_t wpix){
	
	if (!t_codetype) {
       return;
	}
	
	
	
	char String[6];
	if (t_codetype == BK4819_CSS_RESULT_CDCSS) {        
		  sprintf(String, "D%03o", DCS_Options[t_code]);	  	
      } 
	  else if(t_codetype == BK4819_CSS_RESULT_CTCSS) {
		  sprintf(String, "%d.%d", CTCSS_Options[t_code] / 10, CTCSS_Options[t_code] % 10);	
      }

		UI_PrintStringSmallest(String, wpix, 0, true, true);
		
		ST7565_BlitStatusLine();
}


void get_code(void){
	#ifdef ENABLE_LOOT_TONE

	if (t_codetype) {
       return;
	}
	#endif
	uint32_t Result = 0;
    BK4819_CssScanResult_t ScanResult = 0;
    uint16_t CtcssFreq = 0;
		
      ScanResult = BK4819_GetCxCSSScanResult(&Result, &CtcssFreq);
	  
 	
	  uint8_t Code = 0xFF;
      if (ScanResult == BK4819_CSS_RESULT_CDCSS) {     
        Code = DCS_GetCdcssCode(Result);	
      }
	  else if (ScanResult == BK4819_CSS_RESULT_CTCSS) {

			Code = DCS_GetCtcssCode(CtcssFreq);
      }

	if (Code != 0xFF) {

			
		
#ifdef ENABLE_LOOT_TONE
		if(t_code != Code){ t_code = Code; return; }

#ifdef ENABLE_AUTO_SUBTONE
		  if(auto_ctcss){
				gCurrentVfo->pTX->CodeType = ScanResult;
				gCurrentVfo->pTX->Code = Code;
			}
#endif
		
		t_codetype = ScanResult;
		
		s_loot_codetype[0] = t_codetype;
		s_loot_code[0] = t_code;
		loot_clear_d();

#endif

	#ifdef ENABLE_RSSIBAR_HYST
	if(!isInitialized) print_code(0);
	#endif
	}
}
#endif





static void APP_ProcessKey(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld);


static void APP_CheckForIncoming(void) {
  if (!g_SquelchLost) return;
  
  if (gScanState == SCAN_OFF) {
    if (gCssScanMode != CSS_SCAN_MODE_OFF && gRxReceptionMode == RX_MODE_NONE) {
      ScanPauseDelayIn10msec = 100;
      gScheduleScanListen = false;
      gRxReceptionMode = RX_MODE_DETECTED;
    }
	
    if (gEeprom.DUAL_WATCH == DUAL_WATCH_OFF) goto Skip;
	else{

	gDualWatchCountdown = 5;
	if(gRxVfo->pRX->CodeType) gDualWatchCountdown = (gRxVfo->pRX->CodeType == CODE_TYPE_CONTINUOUS_TONE) ? 30 : 50; //min 18 : 28
    gScheduleDualWatch = false;
	}

	

	
  } else {

    ScanPauseDelayIn10msec = 20;
    gScheduleScanListen = false;
  }
  
  if (gRxReceptionMode != RX_MODE_NONE) goto Skip;
  
  gRxReceptionMode = RX_MODE_DETECTED;

  Skip:
  
  FUNCTION_Select(FUNCTION_INCOMING);
}



static void APP_HandleIncoming(void) {
  bool bFlag;

  if (!g_SquelchLost) {
    FUNCTION_Select(FUNCTION_FOREGROUND);	
 
    gUpdateDisplay = true;
    return;
  }

  bFlag = (gScanState == SCAN_OFF && gCurrentCodeType == CODE_TYPE_OFF);
  if (g_CTCSS_Lost && gCurrentCodeType == CODE_TYPE_CONTINUOUS_TONE) {
    bFlag = true;
    gFoundCTCSS = false;
  }
  if (g_CDCSS_Lost && gCDCSSCodeType == CDCSS_POSITIVE_CODE &&
      (gCurrentCodeType == CODE_TYPE_DIGITAL ||
       gCurrentCodeType == CODE_TYPE_REVERSE_DIGITAL)) {
    gFoundCDCSS = false;
  } else if (!bFlag) {
	  
    return;
  }
#ifdef ENABLE_PTT_ID
  DTMF_HandleRequest();


  if (gScanState == SCAN_OFF && gCssScanMode == CSS_SCAN_MODE_OFF &&
      gRxVfo->DTMF_DECODING_ENABLE && gDTMF_CallState == DTMF_CALL_STATE_NONE) {
    if (gRxReceptionMode == RX_MODE_DETECTED) {
      gDualWatchCountdown = 500;
      gScheduleDualWatch = false;
      gRxReceptionMode = RX_MODE_LISTENING;
    }
    return;
  }
#endif

	

  APP_StartListening(FUNCTION_RECEIVE, false);
  
  
  
}

static void APP_HandleReceive(void) {
  uint8_t Mode;

#define END_OF_RX_MODE_SKIP 0
#define END_OF_RX_MODE_END 1
#define END_OF_RX_MODE_TTE 2

  Mode = END_OF_RX_MODE_SKIP;

  if (gFlagTteComplete) {
    Mode = END_OF_RX_MODE_END;
    goto Skip;
  } else if (gScanState != SCAN_OFF && IS_FREQ_CHANNEL(gNextMrChannel)) {
    if (g_SquelchLost) {
      return;
    }
    Mode = END_OF_RX_MODE_END;
    goto Skip;
  }
  switch (gCurrentCodeType) {
  case CODE_TYPE_CONTINUOUS_TONE:
    if (gFoundCTCSS && gFoundCTCSSCountdown == 0) {
      gFoundCTCSS = false;
      gFoundCDCSS = false;
      Mode = END_OF_RX_MODE_END;
      goto Skip;
    }
    break;
  case CODE_TYPE_DIGITAL:
  case CODE_TYPE_REVERSE_DIGITAL:
    if (gFoundCDCSS && gFoundCDCSSCountdown == 0) {
      gFoundCTCSS = false;
      gFoundCDCSS = false;
      Mode = END_OF_RX_MODE_END;
      goto Skip;
    }
    break;
  default:
    break;
  }

  if (g_SquelchLost) {
    if (!gEndOfRxDetectedMaybe
	&& gNextTimeslice40ms
	) {
      switch (gCurrentCodeType) {
      case CODE_TYPE_OFF:
          if (g_CxCSS_TAIL_Found) {
            Mode = END_OF_RX_MODE_TTE;
            g_CxCSS_TAIL_Found = false;
          }
        break;

      case CODE_TYPE_CONTINUOUS_TONE:
        if (g_CTCSS_Lost) {
          gFoundCTCSS = false;
        } else if (!gFoundCTCSS) {
          gFoundCTCSS = true;
 //         gFoundCTCSSCountdown = 100;	//таймер потери цтцс во время рх 1 сек?
		  gFoundCTCSSCountdown = 128;
		   
        }
        if (g_CxCSS_TAIL_Found) {
          Mode = END_OF_RX_MODE_TTE;
          g_CxCSS_TAIL_Found = false;
        }
        break;

      case CODE_TYPE_DIGITAL:
      case CODE_TYPE_REVERSE_DIGITAL:
        if (g_CDCSS_Lost && gCDCSSCodeType == CDCSS_POSITIVE_CODE) {
          gFoundCDCSS = false;
        } else if (!gFoundCDCSS) {
          gFoundCDCSS = true;
		  gFoundCDCSSCountdown = 128;
        }
        if (g_CxCSS_TAIL_Found) {
            Mode = END_OF_RX_MODE_TTE;
          g_CxCSS_TAIL_Found = false;
        }
        break;

      default:
        break;
      }
    }
	else gNextTimeslice40ms = false;
  } else {
    Mode = END_OF_RX_MODE_END;
  }



Skip:
  switch (Mode) {
  case END_OF_RX_MODE_END:
  
  if(rxtx && after_rx && !repeat_rxtx){ rxtxapp2();  }	//rxtx after rx end
  
  
  if(fskEcho && (passcounter)){ sendfskmsg();  }
  


	g_SquelchLost = true;
	RADIO_SetupRegisters(true);

	gUpdateDisplay = true;

	ndelay=1;	  reg6f = 92;

	
    if (gScanState != SCAN_OFF) {
      switch (gEeprom.SCAN_RESUME_MODE) {
      case SCAN_RESUME_CO:
		ScanPauseDelayIn10msec = 50;	//0,5s
        gScheduleScanListen = false;
        break;
      case SCAN_RESUME_SE:
        SCANNER_Stop();
        break;
      }
    }
    break;
  case END_OF_RX_MODE_TTE:
	if (gCurrentCodeType || gEeprom.TAIL_NOTE_ELIMINATION) {
      GPIO_DisableAudioPath();
      gTailNoteEliminationCountdown = 20;
      gFlagTteComplete = false;
      gEndOfRxDetectedMaybe = true;
    }
    break;
  }
}

static void APP_HandleFunction(void) {
  switch (gCurrentFunction) {

  case FUNCTION_FOREGROUND:
  case FUNCTION_POWER_SAVE:
    if (!gRxIdleMode) {
      APP_CheckForIncoming();
    }
    break;

  case FUNCTION_INCOMING:
    APP_HandleIncoming();
    break;
  case FUNCTION_RECEIVE:
    APP_HandleReceive();
    break;
  default:
    break;
  }
}

void APP_StartListening(FUNCTION_Type_t Function, const bool resetAmFix) {
#ifdef ENABLE_SPI_SPEED
	spispeed(3);//7
#endif
	
	BK4819_WriteRegister(BK4819_REG_4D, 0xA000 | 255); //set glitch close 255

#ifdef ENABLE_VOLTMOD
	BK4819_WriteRegister(BK4819_REG_37, 0x9F1F);//dsp 1
#endif
	

	if(1 && 
			!monitor){
		uint16_t regg4e = regs_cache[BK4819_REG_4E];
		BK4819_WriteRegister(BK4819_REG_4E, ((0b00001111 << 8) | 255) );
		BK4819_EnableScramble(0);
		BK4819_DisableScramble();

		if(
		  gEeprom.ROGER == 5 && //rog5 test
		  gRxVfo->ModulationType && gCurrentXtal == 2){
			if(gEeprom.AMFIX) AM_fix_10ms(gEeprom.RX_VFO);
			xtal_set(3);
			uint32_t Frequency = regs_cache[BK4819_REG_38] | (regs_cache[BK4819_REG_39] << 16);
			Frequency += (gRxVfo->CHANNEL_BANDWIDTH == BK4819_FILTER_BW_WIDE) ? 282 : 141;//xtal 3 w/n freq corr
			BK4819_TuneTo(Frequency, false);
		}else{
			xtal_set(gCurrentXtal);
		}
		
		
		SYSTEM_DelayMs(8);//8-14?
		BK4819_WriteRegister(BK4819_REG_4E, regg4e );
	}
	


#ifdef ENABLE_FMRADIO
  if (gFmRadioMode){
	  BK1080_Init(gEeprom.FM_FrequencyPlaying, false);
	  BK4819_SelectFilter(gRxVfo->pRX->Frequency);//fix fmradio filters
  }
#endif


  BACKLIGHT_TurnOn();

  if (gScanState != SCAN_OFF) {
    switch (gEeprom.SCAN_RESUME_MODE) {
    case SCAN_RESUME_TO:
      if (!gScanPauseMode) {
        ScanPauseDelayIn10msec = 500;
        gScheduleScanListen = false;
        gScanPauseMode = true;
      }
      break;

    case SCAN_RESUME_CO:
    case SCAN_RESUME_SE:
      ScanPauseDelayIn10msec = 0;
      gScheduleScanListen = false;
      break;
    }

  }

  if (gCssScanMode != CSS_SCAN_MODE_OFF)
    gCssScanMode = CSS_SCAN_MODE_FOUND;

  if (gScanState == SCAN_OFF && gCssScanMode == CSS_SCAN_MODE_OFF &&
      gEeprom.DUAL_WATCH != DUAL_WATCH_OFF) {

	gDualWatchCountdown = 30;
    gScheduleDualWatch = false;

    gRxVfoIsActive = true;

    gUpdateStatus = true;
  }

#ifdef ENABLE_AM_FIX

	
	
	isListening = true;
  
	if(gRxVfo->ModulationType != MOD_FM && !gEeprom.AMFIX && !manAGC) BK4819_SetAGC(gRxVfo->ModulationType, gRxVfo->ConfigRX.Frequency);
  
#endif

	

	BK4819_SetModulation(gRxVfo->ModulationType);


  FUNCTION_Select(Function);

#ifdef ENABLE_FMRADIO
  if (gFmRadioMode)
#else
  if (Function == FUNCTION_MONITOR)
#endif
  {                                       // squelch is disabled
      GUI_SelectNextDisplay(DISPLAY_MAIN);
  } else{
    gUpdateDisplay = true;
#ifdef ENABLE_BRUT_TONE
	if( brutTone || brutOffset){ reset_rxtx(); }
#endif
  }

  gUpdateStatus = true;
  
  s_loot_add(gRxVfo->ConfigRX.Frequency);

  
  
  
  #ifdef ENABLE_DYN_VOL
	if(dyn_vol && gRxVfo->ModulationType == MOD_FM){
#ifdef ENABLE_AUTO_BLACKLIST
														isQRM = true;
#endif
														}
#else
#endif

	BK4819_EnableAFDAC();
	

	
	GPIO_EnableAudioPath();
	
	BK4819_WriteRegister(BK4819_REG_48, regs_cache[BK4819_REG_48] & ~(1 << 10));//плавное включение громкости.
	
	if(!dyn_vol || gRxVfo->ModulationType != MOD_FM) change_DAC(15);

	if(gRxVfo->SCRAMBLING_TYPE == 0){
		BK4819_EnableDTMF();
		BK4819_WriteRegister(BK4819_REG_3F, regs_cache[BK4819_REG_3F] | BK4819_REG_3F_DTMF_5TONE_FOUND);
	}
	
}

void APP_SetFrequencyByStep(VFO_Info_t *pInfo, int8_t Step) {
  uint32_t Frequency;

  if (gWasFKeyPressed) {
    Frequency = pInfo->ConfigRX.Frequency + Step * 100000;
  } else {
    Frequency = pInfo->ConfigRX.Frequency + (Step * pInfo->StepFrequency);
  }

  if (pInfo->StepFrequency == 833) {
    const uint32_t Lower = FrequencyBandTable[pInfo->Band].lower;
    const uint32_t Delta = Frequency - Lower;
    uint32_t Base = (Delta / 2500) * 2500;
    const uint32_t Index = ((Delta - Base) % 2500) / 833;

    if (Index == 2) {
      ++Base;
    }

    Frequency = Lower + Base + (Index * 833);
  }


	if((gEeprom.TX_VFO == 0) && gScanState && (gRestoreFrequency < gEeprom.VfoInfo[1].pRX->Frequency)){
			if (Frequency > gEeprom.VfoInfo[1].pRX->Frequency) {
			Frequency = pInfo->ConfigRX.Frequency =
			gRestoreFrequency;
			} else if (Frequency < gRestoreFrequency) {
			Frequency = pInfo->ConfigRX.Frequency = FREQUENCY_FloorToStep(
			gEeprom.VfoInfo[1].pRX->Frequency, pInfo->StepFrequency,
			gRestoreFrequency);
			} else {
			pInfo->ConfigRX.Frequency = Frequency;
			}
		
	}
	else


  if (Frequency > FrequencyBandTable[pInfo->Band].upper) {
    Frequency = pInfo->ConfigRX.Frequency =
        FrequencyBandTable[pInfo->Band].lower;
  } else if (Frequency < FrequencyBandTable[pInfo->Band].lower) {
    Frequency = pInfo->ConfigRX.Frequency = FREQUENCY_FloorToStep(
        FrequencyBandTable[pInfo->Band].upper, pInfo->StepFrequency,
        FrequencyBandTable[pInfo->Band].lower);
  } else {
    pInfo->ConfigRX.Frequency = Frequency;
  }

}

static void FREQ_NextChannel(void) {
  APP_SetFrequencyByStep(gRxVfo, gScanState);
  RADIO_ApplyOffset(gRxVfo);
 
 #ifdef ENABLE_FASTER_CHANNEL_SCAN
  ScanPauseDelayIn10msec = CHSCANDELAY; 
#else
  ScanPauseDelayIn10msec = 10;
#endif

  RADIO_SetupRegisters(true);

	if(gScreenToDisplay == DISPLAY_MAIN) gUpdateDisplay = true;
  

}

void MR_NextChannel(void) {
	
  uint8_t Ch1 = gEeprom.SCANLIST_PRIORITY_CH1[gEeprom.SCAN_LIST_DEFAULT];
  uint8_t Ch2 = gEeprom.SCANLIST_PRIORITY_CH2[gEeprom.SCAN_LIST_DEFAULT];
  uint8_t PreviousCh, Ch;
  bool bEnabled;
  uint8_t prscn = 0;
  static uint32_t PreviousFreq = 0;
  
  if(gRxVfo->FREQUENCY_DEVIATION_SETTING == 4 && gScanState){
	  prscn = 1;
	  if(gRxVfo->ConfigRX.Frequency >= gRxVfo->FREQUENCY_OF_DEVIATION) prscn = 2;
  }


  PreviousCh = gNextMrChannel;
  bEnabled = gEeprom.SCAN_LIST_ENABLED[gEeprom.SCAN_LIST_DEFAULT];
  
	
       
  

	bool scanall = false;
	if(gEeprom.SCAN_LIST_DEFAULT == 2){	///scan all
		scanall = true;
		prscn = 0;
		bEnabled = 0;
	}

	
  if (bEnabled && gCurrentScanList < 3) {
    if (gCurrentScanList == 0) {
      gPreviousMrChannel = gNextMrChannel;
      if (RADIO_CheckValidChannel(Ch1, false, 0)) {
        gNextMrChannel = Ch1;
      } else {
        gCurrentScanList = 1;
      }
    }
    if (gCurrentScanList == 1) {
      if (RADIO_CheckValidChannel(Ch2, false, 0)) {
        gNextMrChannel = Ch2;
      } else {
        gCurrentScanList = 2;
      }
    }
	if(PreviousFreq && prscn != 2 && gCurrentScanList == 2){
	  prscn = 1;
	}
	
    if (gCurrentScanList == 2) {
      gNextMrChannel = gPreviousMrChannel;
    } else {
	  if(prscn && !PreviousFreq){ PreviousFreq = gRxVfo->ConfigRX.Frequency; prscn = 0; }
      goto Skip;
    }
  }
 
	if(prscn == 1){ Ch = gNextMrChannel; } else
	Ch = RADIO_FindNextChannel(gNextMrChannel + gScanState, gScanState, !scanall, gEeprom.SCAN_LIST_DEFAULT);

							 
  if (Ch == 0xFF) {
    return;
  }

  gNextMrChannel = Ch;

Skip:


  if (PreviousCh != gNextMrChannel || prscn == 1) {
	  
	if(prscn != 1 || gCurrentScanList == 2){//применяем канал только при выходе из приорити каналов
		
		gEeprom.MrChannel[gEeprom.RX_VFO] = gNextMrChannel;
		gEeprom.ScreenChannel[gEeprom.RX_VFO] = gNextMrChannel;
		RADIO_ConfigureChannel(gEeprom.RX_VFO, 2);
		
		if(prscn == 1 && gCurrentScanList == 2 && PreviousFreq){
			gRxVfo->ConfigRX.Frequency = PreviousFreq;
			PreviousFreq = 0;
		}
	}

	if(prscn == 1){
		if(gRxVfo->ConfigRX.Frequency < gRxVfo->FREQUENCY_OF_DEVIATION)
			gRxVfo->ConfigRX.Frequency += gRxVfo->StepFrequency; 
		
		RADIO_ApplyOffset(gRxVfo);
	}  //prscn
	
#ifdef ENABLE_FASTER_CHANNEL_SCAN
  ScanPauseDelayIn10msec = MRSCANDELAY; 
#else
  ScanPauseDelayIn10msec = 20;
#endif

	
	RADIO_SetupRegisters(gCurrentFunction != FUNCTION_POWER_SAVE);
	
	if(gScreenToDisplay == DISPLAY_MAIN) gUpdateDisplay = true;

  }
  else{ 
	  ScanPauseDelayIn10msec = MRSCANDELAY;
	  if(gEeprom.DUAL_WATCH) gDualWatchCountdown = DWMEASURESTD;
  }




  if (bEnabled || gCurrentScanList < 4) {
    ++gCurrentScanList;
	if (gCurrentScanList > ((dwscan) ? 4 : 15)) {
      gCurrentScanList = 0;
    }
  }
}


void DUALWATCH_Alternate(void) {
	
#ifdef ENABLE_AUTO_ATT
	if(gEeprom.RX_VFO == gEeprom.TX_VFO && gCurrentFunction != FUNCTION_POWER_SAVE) autoAtt();
#endif
	
	if(close_call && gEeprom.RX_VFO == gEeprom.TX_VFO 
			&& gCurrentFunction == FUNCTION_FOREGROUND
			){
							
	}
		
	

	gEeprom.RX_VFO = !gEeprom.RX_VFO;
	
	gRxVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO];
	
		/// dual watch dw with scanlist. dw-scan
			if(gEeprom.DUAL_WATCH == 3 
		  &&	gEeprom.RX_VFO != gEeprom.TX_VFO
												){

				gScanState = 1;
				
				dwscan=true;
				MR_NextChannel();	
			
				dwscan=false;
				gScanState = false;
			}else{
	
				RADIO_SetupRegisters((gCurrentFunction == FUNCTION_RECEIVE) ? true : false);
			}
}

void APP_CheckRadioInterrupts(void) {

		
	if (
		 gRxIdleMode ||
		 gScreenToDisplay == DISPLAY_SCANNER) {	return;	}
		 
	 
  if(rxtx){
	if( rxtx == 3 && !after_rx && !gCurrentVfo->pRX->CodeType){
		uint16_t t_rssi = BK4819_GetRSSI();
		if(t_rssi > (gRxVfo->SquelchOpenRSSIThresh)) goto Skip;
		if(gEeprom.DUAL_WATCH){
			gEeprom.RX_VFO = !gEeprom.RX_VFO;
			gRxVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO];
			BK4819_TuneTo(gRxVfo->ConfigRX.Frequency, false);
		}
		
		return;
	}
  }

	
	
uint8_t count = 255;
  while (count--) {

	BK4819_ReadRegister(BK4819_REG_0C);

	if((regs_cache[BK4819_REG_0C] & 1U) == 0){
		break;
	}


	regs_cache[BK4819_REG_02] = 1;
    BK4819_WriteRegister(BK4819_REG_02, 0);

	
	const uint16_t Mask = BK4819_ReadRegister(BK4819_REG_02);
#ifdef ENABLE_PTT_ID
    if (Mask & BK4819_REG_02_DTMF_5TONE_FOUND) {
      gDTMF_RequestPending = true;
      gDTMF_RecvTimeout = 5;
      if (gDTMF_WriteIndex > 15) {
        uint8_t i;
        for (i = 0; i < sizeof(gDTMF_Received) - 1; ++i) {
          gDTMF_Received[i] = gDTMF_Received[i + 1];
        }
        gDTMF_WriteIndex = 15;
      }
      gDTMF_Received[gDTMF_WriteIndex++] =
          DTMF_GetCharacter(BK4819_GetDTMF_5TONE_Code());
      if (gCurrentFunction == FUNCTION_RECEIVE) {
        DTMF_HandleRequest();
      }
    }
#endif
	if (Mask & BK4819_REG_02_DTMF_5TONE_FOUND) {
		DtmfReceive();
		
	}
    if (Mask & BK4819_REG_02_CxCSS_TAIL
				) {
      g_CxCSS_TAIL_Found = true;
    }
    if (Mask & BK4819_REG_02_CDCSS_LOST) {
      g_CDCSS_Lost = true;
      gCDCSSCodeType = BK4819_GetCDCSSCodeType();
    }
    if (Mask & BK4819_REG_02_CDCSS_FOUND) {
      g_CDCSS_Lost = false;
    }
    if (Mask & BK4819_REG_02_CTCSS_LOST) {
      g_CTCSS_Lost = true;
    }
    if (Mask & BK4819_REG_02_CTCSS_FOUND) {
      g_CTCSS_Lost = false;
    }
	#ifdef ENABLE_VOX
    if (Mask & BK4819_REG_02_VOX_LOST) {
      g_VOX_Lost = true;
      gVoxPauseCountdown = 10;//10
      if (gEeprom.VOX_SWITCH) {
        if (gCurrentFunction == FUNCTION_POWER_SAVE && !gRxIdleMode) {
          gBatterySave = 20 << 3;
          gBatterySaveCountdownExpired = 0;
        }
        if (gEeprom.DUAL_WATCH != DUAL_WATCH_OFF &&
            (gScheduleDualWatch || gDualWatchCountdown < 20)) {
          gDualWatchCountdown = 20;
          gScheduleDualWatch = false;
        }
      }
    }
    if (Mask & BK4819_REG_02_VOX_FOUND) {
      g_VOX_Lost = false;
      gVoxPauseCountdown = 0;
    }
	#endif
    if (Mask & BK4819_REG_02_SQUELCH_LOST) {
#ifdef ENABLE_RSSIBAR_HYST
	  p_rssi = 0;
#endif

      g_SquelchLost = true;
      BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_GREEN, true);

    }
    if (Mask & BK4819_REG_02_SQUELCH_FOUND) {
      g_SquelchLost = false;
      BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_GREEN, false);
    }
	 

#if defined(ENABLE_AIRCOPY)
    if (Mask & BK4819_REG_02_FSK_FIFO_ALMOST_FULL &&
        gScreenToDisplay == DISPLAY_AIRCOPY &&
        gAircopyState == AIRCOPY_TRANSFER && gAirCopyIsSendMode == 0) {
      uint8_t i;

      for (i = 0; i < 4; ++i) {
        g_FSK_Buffer[gFSKWriteIndex++] = BK4819_ReadRegister(BK4819_REG_5F);
      }
      AIRCOPY_StorePacket();
    }
#endif
	
	if(Mask & BK4819_REG_02_MASK_FSK_RX_FINISHED){
		FskReceive();
	}

 }


	
	if(!( 	rxtx && !after_rx && !repeat_rxtx
			&& ((gCurrentVfo->pRX->CodeType && (g_CDCSS_Lost || g_CTCSS_Lost)) || (!gCurrentVfo->pRX->CodeType && g_SquelchLost))
			))return;
	Skip:
	rxtxapp2();
}

void APP_EndTransmission(void) {
  RADIO_SendEndOfTransmission();
    if (gEeprom.TAIL_NOTE_ELIMINATION) {
		if(gCurrentVfo->pTX->CodeType > CODE_TYPE_CONTINUOUS_TONE){
			BK4819_EnableCDCSS();
		}else
			BK4819_EnableCTCSS();
		SYSTEM_DelayMs(300);
		BK4819_WriteRegister(BK4819_REG_52, 0x0BC4);

	}
	
  RADIO_SetupRegisters((rxtx && repeat_rxtx) ? false : true);
  

}

static void APP_HandleVox(void) {
  if (gVoxResumeCountdown == 0) {
    if (gVoxPauseCountdown) {
      return;
    }
  } else {
    g_VOX_Lost = false;
    gVoxPauseCountdown = 0;
  }
  if (gCurrentFunction != FUNCTION_RECEIVE &&
      gCurrentFunction != FUNCTION_MONITOR && gScanState == SCAN_OFF &&
      gCssScanMode == CSS_SCAN_MODE_OFF
#if defined(ENABLE_FMRADIO)
      && !gFmRadioMode
#endif
  ) {
    if (gVOX_NoiseDetected
						) {
      if (g_VOX_Lost) {
        gVoxStopCountdown = 100;
      } else if (gVoxStopCountdown == 0) {
        gVOX_NoiseDetected = false;
      }
      if (gCurrentFunction == FUNCTION_TRANSMIT && !gPttIsPressed &&
          !gVOX_NoiseDetected) {
        if (gFlagEndTransmission) {
          FUNCTION_Select(FUNCTION_FOREGROUND);
        } else {
          APP_EndTransmission();
            FUNCTION_Select(FUNCTION_FOREGROUND);

        }
        gUpdateDisplay = true;
        gFlagEndTransmission = false;
        return;
      }
    } else if (g_VOX_Lost
							&& gScreenToDisplay != DISPLAY_MENU
							) {
      gVOX_NoiseDetected = true;
      if (gCurrentFunction == FUNCTION_POWER_SAVE) {
        FUNCTION_Select(FUNCTION_FOREGROUND);
      }
      if (gCurrentFunction != FUNCTION_TRANSMIT) {
		  #ifdef ENABLE_PTT_ID
        gDTMF_ReplyState = DTMF_REPLY_NONE;
		#endif
        RADIO_PrepareTX();
        gUpdateDisplay = true;
      }
    }
  }
}

void APP_Update(void) {
	
#ifdef ENABLE_USB
    if (UART_IsCommandAvailable(UART_PORT_VCP)) {
        UART_HandleCommand(UART_PORT_VCP);
    }
#endif
	
#ifdef ENABLE_UART
    if (UART_IsCommandAvailable(UART_PORT_UART)) {
        UART_HandleCommand(UART_PORT_UART);
    }
#endif

	  
	APP_CheckRadioInterrupts();



	if (gCurrentFunction == FUNCTION_TRANSMIT) {
		if(!pttHolder && !GPIO_IsPttPressed()){
			gNextTimeslice = true;	//ускоренный переход к проверке кей и выкл тх
		}
		
		
		if(gTxTimeoutReached){
			gTxTimeoutReached = false;
			gFlagEndTransmission = true;
			APP_EndTransmission();
			RADIO_SetVfoState(VFO_STATE_TIMEOUT);
			GUI_DisplayScreen();
		}    
  }
	

	
  if (gReducedService) {
    return;
  }
  

  
  if (gCurrentFunction != FUNCTION_TRANSMIT) {
    APP_HandleFunction();
  }
#if defined(ENABLE_FMRADIO)
  if (gFmRadioCountdown) {
    return;
  }
#endif
	
	
#ifdef ENABLE_LNA_ADAPTIVE
//|| (!gEeprom.DUAL_WATCH && gCurrentFunction == FUNCTION_FOREGROUND && (gFlashLightBlinkCounter & 31U) == 0)))
			if(ScheduleLnaAdaptive > 0){
				ScheduleLnaAdaptive--;
				if(ScheduleLnaAdaptive == 0){
					AM_fix_reset(gEeprom.RX_VFO);
					AM_fix_10ms(gEeprom.RX_VFO);
					uint8_t Band = FREQUENCY_GetBand(gRxVfo->ConfigRX.Frequency);
					GainTableAdaptive[Band] = regs_cache[BK4819_REG_13];
				}
			}
#endif
	

#if 1	
	if(ScheduleCheckNois && !gRxIdleMode){
		uint8_t type = 0;
		if(gCurrentFunction == FUNCTION_POWER_SAVE && gBatterySave <= (SAVEDELAYFAST - SAVEDELAYFASTER)) type = 1;
		else if(gScanState && gCurrentFunction == FUNCTION_FOREGROUND && ScanPauseDelayIn10msec < SCANDELAYFAST ) type = 2;
		else if(gCurrentFunction == FUNCTION_FOREGROUND && gEeprom.DUAL_WATCH && gDualWatchCountdown < DWMEASUREMIN ) type = 3;
		
		if(type){
			ScheduleCheckNois = false;
			if(CheckNois() == true){
				if(type == 1){ gBatterySave = 0; gBatterySaveCountdownExpired = true; } // force sleep 
				else if(type == 2){ ScanPauseDelayIn10msec = 0; gScheduleScanListen = true; } // force scan
				else if(type == 3){ gDualWatchCountdown = 0; gScheduleDualWatch = true; } // force dw
			}
		}

	}
#endif

	
	
#if 1
  if (gScreenToDisplay != DISPLAY_SCANNER && gScanState != SCAN_OFF &&
      gScheduleScanListen && !gPttIsPressed) {//scan next chan 
    if (gCurrentFunction == FUNCTION_INCOMING) {
        APP_StartListening(FUNCTION_RECEIVE, true);
    } else {
		if (IS_FREQ_CHANNEL(gNextMrChannel)) {
			FREQ_NextChannel();
		} else {
		  MR_NextChannel();
		}
		
	}
    gScanPauseMode = false;
    gRxReceptionMode = RX_MODE_NONE;
    gScheduleScanListen = false;
  }
#endif
  
    
 

#ifdef ENABLE_MENU_CSS_SCAN
  if (gCssScanMode == CSS_SCAN_MODE_SCANNING && gScheduleScanListen) {
    MENU_SelectNextCode();
    gScheduleScanListen = false;
  }
#endif

  if (gScreenToDisplay != DISPLAY_SCANNER &&
      gEeprom.DUAL_WATCH != DUAL_WATCH_OFF) {
    if (gScheduleDualWatch) {
      if (gScanState == SCAN_OFF && gCssScanMode == CSS_SCAN_MODE_OFF) {
        if (!gPttIsPressed
#if defined(ENABLE_FMRADIO)
            && !gFmRadioMode
#endif
			&& !( rxtx == 3 && !after_rx) //rxtx12
#ifdef ENABLE_PTT_ID
            && gDTMF_CallState == DTMF_CALL_STATE_NONE 
#endif
          &&  gCurrentFunction != FUNCTION_POWER_SAVE) {
          DUALWATCH_Alternate();
          if (gRxVfoIsActive && gScreenToDisplay == DISPLAY_MAIN) {
            GUI_SelectNextDisplay(DISPLAY_MAIN);
			/////
          }
          gRxVfoIsActive = false;
          gScanPauseMode = false;
          gRxReceptionMode = RX_MODE_NONE;
          gScheduleDualWatch = false;
        }
      }
    }
  }

#if defined(ENABLE_FMRADIO)
  if (gFM_ScanState != FM_SCAN_OFF && gScheduleFM &&
      gCurrentFunction != FUNCTION_MONITOR &&
      gCurrentFunction != FUNCTION_RECEIVE &&
      gCurrentFunction != FUNCTION_TRANSMIT) {
    FM_Play();
    gScheduleFM = false;
  }
#endif
#ifdef ENABLE_VOX
  if (gEeprom.VOX_SWITCH) {
    APP_HandleVox();
  }
#endif

  if (gSchedulePowerSave) {
    if (gEeprom.BATTERY_SAVE == 0 || gScanState != SCAN_OFF ||
        gCssScanMode != CSS_SCAN_MODE_OFF
#if defined(ENABLE_FMRADIO)
        || gFmRadioMode
#endif
        || gPttIsPressed || gScreenToDisplay != DISPLAY_MAIN || gKeyBeingHeld 
#ifdef ENABLE_PTT_ID
        || gDTMF_CallState != DTMF_CALL_STATE_NONE
#endif
#ifdef ENABLE_BRUT_TONE
		|| (rxtx && brutTone)
#endif
						) {
      gBatterySaveCountdown = 2000;
    } else {
        FUNCTION_Select(FUNCTION_POWER_SAVE);
    }
    gSchedulePowerSave = false;
  }

  if (gBatterySaveCountdownExpired	&& gCurrentFunction == FUNCTION_POWER_SAVE) {
    if (gRxIdleMode) {
		
		///Wake??
		
		
      BK4819_EnableRX();
	  
		
	  #ifdef ENABLE_VOX
      if (gEeprom.VOX_SWITCH) {
        BK4819_EnableVox(gEeprom.VOX1_THRESHOLD, gEeprom.VOX0_THRESHOLD);
      }
	  #endif
	  
	  gBatterySave = SAVEADELAY;
	  
      if (gEeprom.DUAL_WATCH != DUAL_WATCH_OFF && gScanState == SCAN_OFF &&
          gCssScanMode == CSS_SCAN_MODE_OFF) {
			
			gUpdateRSSI = false;
		
      }else{
		  
	  }
	  
	  if(rxtx == 3 && !after_rx){//rxtx12
		gBatterySave = 2 << 3;
		gUpdateRSSI = true;//один заход даже если дв вкл
	  }else{
		if(gEeprom.DUAL_WATCH == 3) RADIO_SelectVfos();
		RADIO_SetupRegisters(false);//modwake
	  }
	  

///


    } else if (gEeprom.DUAL_WATCH == DUAL_WATCH_OFF || gScanState != SCAN_OFF ||
               gCssScanMode != CSS_SCAN_MODE_OFF || gUpdateRSSI) {
				   

					if(scheduleCloseCall){
						scheduleCloseCall = false;
						close_call_app();
						if(gCurrentFunction == FUNCTION_FOREGROUND){ gBatterySaveCountdown = 255; return; }
					}


#ifdef ENABLE_AUTO_ATT
						autoAtt();
#endif
		 
	  gBatterySave = (gEeprom.BATTERY_SAVE * 10); //slowmode
	  
	  if(gEeprom.BATTERY_SAVE == 5){

			gBatterySave = 120;//1200ms ? //slowmode
		}
	

      BK4819_DisableVox();

      BK4819_Sleep();
	  	
	  
      // Authentic device checked removed
    } else {
		

		
		gBatterySave = SAVEBDELAY;
		
      DUALWATCH_Alternate();
      gUpdateRSSI = true;
	 
	  
    }
    gBatterySaveCountdownExpired = false;
  }
}

#define KEY_HOLD_TIME 50


void APP_CheckKeys(void) {
  KEY_Code_t Key;

#if defined(ENABLE_AIRCOPY)
  if (gScreenToDisplay == DISPLAY_AIRCOPY && gAircopyState != AIRCOPY_READY) {
    return;
  }
#endif

  if (gPttIsPressed) {
	 
	uint8_t releaseT = 100;//антидребезг
	while(!GPIO_IsPttPressed() && --releaseT){}
	if(releaseT == 0 ){//если птт не нажата
		if(!pttHolder){
			APP_ProcessKey(KEY_PTT, false, false);
			gPttIsPressed = false;
			if(gKeyReading1 != KEY_INVALID){
				gPttWasReleased = true;
			}
			BACKLIGHT_TurnOn();//
		}
	}else{ pttHolder = false; }
	  

	
  } else {
    if (GPIO_IsPttPressed()) {
      gPttDebounceCounter = gPttDebounceCounter + 1;
      if (gPttDebounceCounter > 4) {
        gPttIsPressed = true;
        APP_ProcessKey(KEY_PTT, true, false);
      }
    } else {
      gPttDebounceCounter = 0;
    }
  }
  
  
  Key = KEYBOARD_Poll();
  
  
  if (gKeyReading0 != Key) {
    if (gKeyReading0 != KEY_INVALID && Key != KEY_INVALID) {
      APP_ProcessKey(gKeyReading1, false, gKeyBeingHeld);
    }
    gKeyReading0 = Key;
    gDebounceCounter = 0;
    return;
  }
  ++gDebounceCounter;
  if (gDebounceCounter == 3) {//2
    if (Key == KEY_INVALID) {
      if (gKeyReading1 != KEY_INVALID) {
        APP_ProcessKey(gKeyReading1, false, gKeyBeingHeld);
        gKeyReading1 = KEY_INVALID;
      }
    } else {
      gKeyReading1 = Key;
      APP_ProcessKey(Key, true, false);
    }
    gKeyBeingHeld = false;
  } else if (gDebounceCounter == KEY_HOLD_TIME) {
    // NOTE: Here keys to process hold start
    if (Key == KEY_STAR || Key == KEY_F || Key == KEY_SIDE2 ||
        Key == KEY_SIDE1 || Key == KEY_UP || Key == KEY_DOWN ||
        Key == KEY_MENU) {
      gKeyBeingHeld = true;
      APP_ProcessKey(Key, true, true);
    }
  } else if (gDebounceCounter > KEY_HOLD_TIME) {
    // NOTE: Here keys to process hold continue
    if (Key == KEY_UP || Key == KEY_DOWN
			|| (gScreenToDisplay == DISPLAY_LOOT
			|| gScreenToDisplay == DISPLAY_MESSENGER
			)
		) {
      gKeyBeingHeld = true;
      if ((gDebounceCounter & 15) == 0) {
        APP_ProcessKey(Key, true, true);
      }
    }
    if (gDebounceCounter != 0xFFFF) {
      return;
    }
    gDebounceCounter = KEY_HOLD_TIME;
  }
}




uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

uint32_t Get_Random_In_Range(uint8_t min, uint8_t max) {
    uint32_t random_num = xorshift32(&gFlashLightBlinkCounter);
    return min + (random_num % (max - min + 1));
	
}


void randTXP(){
	
	const uint8_t rTXP = (uint8_t)(xorshift32(&gFlashLightBlinkCounter) % (gTxVfo->TXP_CalculatedSetting));
	
	BK4819_SetupPowerAmplifier(rTXP, gTxVfo->pTX->Frequency);
}

void APP_TimeSlice10ms(void) {
	
  

  if (gReducedService) {
    return;
  }
  
  ++gFlashLightBlinkCounter;


  

	if ( scheduleCloseCall && gCurrentFunction == FUNCTION_FOREGROUND && gScanState == SCAN_OFF ){
		scheduleCloseCall = false;
		close_call_app();
	}


	 if( rxtx
		  && repeat_rxtx	
		  && (gFlashLightBlinkCounter & rxtx_rdelay) == 0
		  && (
				gCurrentFunction != FUNCTION_RECEIVE || !after_rx	//
			 ) 
		){
		rxtxapp2();
		}

#ifdef ENABLE_LNA_ADAPTIVE
	if(gEeprom.ROGER == 8 && !gEeprom.DUAL_WATCH && gCurrentFunction == FUNCTION_FOREGROUND 
		&& (gFlashLightBlinkCounter & 31U) == 0) ScheduleLnaAdaptive = 1;
#endif


  if ( (gFlashLightBlinkCounter & 31U) == 0 && gScreenToDisplay == DISPLAY_MAIN && !gKeypadLocked ) {		// 31U 150ms //15U

    if (gCurrentFunction == FUNCTION_INCOMING ||
        gCurrentFunction == FUNCTION_RECEIVE ||
        gCurrentFunction == FUNCTION_MONITOR) {
			
			////
#ifdef ENABLE_RSSIBAR_HYST
	
			if (!gRxVfo->ModulationType){//fm
				get_code();
			}
				
				 uint16_t l_rssi = regs_cache[BK4819_REG_67];
				 uint16_t t_rssi = BK4819_GetRSSI();
				 if(t_rssi < l_rssi) p_rssi = t_rssi;
				
				
				 uint8_t diff = RSSIBARHYST;//5
				if(t_rssi > (p_rssi + diff) || t_rssi < (p_rssi - diff)
					|| (gFlashLightBlinkCounter & 63U) == 0
					){
					p_rssi = t_rssi;
					gUpdateDisplay = true;
					
					print_code(0);
					
					
				if(rxtx == 8){
					gRxVfo->ConfigTX.CodeType = CODE_TYPE_DIGITAL;
					
					t_rssi = (t_rssi >> 1) - 40;
					if(t_rssi <= 105)
						gRxVfo->ConfigTX.Code = t_rssi;
				}
				}
				

#else
	
			BK4819_GetRSSI(); gUpdateDisplay = true;
			

	#ifdef ENABLE_AUTO_SUBTONE
			get_code();
			print_code(0);
	#endif
#endif
    }
	


	}



#ifdef ENABLE_FMRADIO
	if( gScreenToDisplay == DISPLAY_FM ){//eco mode for fm raio 
		uint16_t coun = gFlashLightBlinkCounter & 31U ;
		uint8_t pwoff = 3;//15
		if( coun == 0 ){
			if(gRxIdleMode){
				BK4819_EnableRX();				
				gRxIdleMode = false;
			}
			if(gEeprom.DUAL_WATCH) DUALWATCH_Alternate();
			BK4819_ToggleGpioOut(BK4819_GPIO4_PIN32_VHF_LNA, true);
		}
		else if( coun == pwoff ){
			if(!g_SquelchLost){

				BK4819_Sleep(); SYSTICK_DelayUs(1);
				BK4819_ToggleGpioOut(BK4819_GPIO0_PIN28_RX_ENABLE, true);//
			}
		}
	}
#endif



if((gCurrentFunction == FUNCTION_RECEIVE || gCurrentFunction == FUNCTION_MONITOR)) {
	
	#ifdef ENABLE_AM_FIX
  if ( (gRxVfo->ModulationType != MOD_FM && gEeprom.AMFIX)
#ifdef ENABLE_LNA_ADAPTIVE
		|| gEeprom.ROGER == 8
#endif
		) { // AM RX mode
    AM_fix_10ms(gEeprom.RX_VFO);
  } 
	  if(dyn_vol && gRxVfo->ModulationType == MOD_FM){  dyn_vol_app();  }
 #else
 if(dyn_vol && gRxVfo->ModulationType == MOD_FM){  dyn_vol_app();  }

#endif
}

else if(gCurrentFunction == FUNCTION_TRANSMIT) {

	if(brutTone && !rxtx && 
		(gFlashLightBlinkCounter & 3U) == 0 &&
	frand){		
		randTXP();
  }
  	

	
}




    if (gUpdateStatus) {
      UI_DisplayStatus();
      gUpdateStatus = false;
    }
	if (gUpdateDisplay && (gFlashLightBlinkCounter & 15U) == 0 ) {//15*10ms=6fps all
		bool denois = (gScreenToDisplay == DISPLAY_MAIN && (gCurrentFunction == FUNCTION_FOREGROUND || gCurrentFunction == FUNCTION_POWER_SAVE));
		if(denois) BK4819_WriteRegister(BK4819_REG_37, regs_cache[BK4819_REG_37] & ~(1 << 3));//rf dis
		
      GUI_DisplayScreen();
      gUpdateDisplay = false;
	  
		if(denois) BK4819_WriteRegister(BK4819_REG_37, regs_cache[BK4819_REG_37] | (1 << 3)); //rf enab
    }


  // Skipping authentic device checks

#if defined(ENABLE_FMRADIO)
  if (gFmRadioCountdown) {
    return;
  }
#endif


  if (gVoxResumeCountdown) {
    --gVoxResumeCountdown;
  }
  
  if (gVoxPauseCountdown) {
    --gVoxPauseCountdown;
  }

  
#if defined(ENABLE_FMRADIO)

  if (gFmRadioMode && gFM_RestoreCountdown
	) {
    --gFM_RestoreCountdown;
    if (gFM_RestoreCountdown == 0) {
      FM_Start();
      GUI_SelectNextDisplay(DISPLAY_FM);
    }
  }
#endif
  if (gScreenToDisplay == DISPLAY_SCANNER) {
    uint32_t Result;
    int32_t Delta;
    BK4819_CssScanResult_t ScanResult;
    uint16_t CtcssFreq;

    if (gScanDelay) {
      --gScanDelay;
      APP_CheckKeys();
      return;
    }
    if (gScannerEditState != 0) {
      APP_CheckKeys();
      return;
    }

    switch (gScanCssState) {
    case SCAN_CSS_STATE_OFF:
	  BK4819_ReadRegister(BK4819_REG_68);
      if (!BK4819_GetFrequencyScanResult(&Result)) {
		  
        break;
      }

      Delta = Result - gScanFrequency;
      gScanFrequency = Result;
      if (Delta < 0) {
        Delta = -Delta;
      }
      if (Delta < 80) {//100//
        ++gScanHitCount;
      } else {
        gScanHitCount = 0;
      }
      BK4819_DisableFrequencyScan();
      if (gScanHitCount < 3) {
        BK4819_EnableFrequencyScan();
      } else {
        BK4819_SetScanFrequency(gScanFrequency);
        gScanCssResultCode = 0xFF;
        gScanCssResultType = 0xFF;
        gScanHitCount = 0;
        gScanUseCssResult = false;
        gScanProgressIndicator = 0;
        gScanCssState = SCAN_CSS_STATE_SCANNING;
        GUI_SelectNextDisplay(DISPLAY_SCANNER);
		
		BACKLIGHT_TurnOn();
		AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP);
		
      }
      gScanDelay = 21;
      break;

    case SCAN_CSS_STATE_SCANNING:
		
      ScanResult = BK4819_GetCxCSSScanResult(&Result, &CtcssFreq);
      if (ScanResult == BK4819_CSS_RESULT_NOT_FOUND) {
        break;
      }
	  BK4819_StopScan();
	  
      if (ScanResult == BK4819_CSS_RESULT_CDCSS) {
        uint8_t Code;

        Code = DCS_GetCdcssCode(Result);
        if (Code != 0xFF) {
          gScanCssResultCode = Code;
          gScanCssResultType = CODE_TYPE_DIGITAL;
          gScanCssState = SCAN_CSS_STATE_FOUND;
          gScanUseCssResult = true;
        }
      } else if (ScanResult == BK4819_CSS_RESULT_CTCSS) {
        uint8_t Code;

        Code = DCS_GetCtcssCode(CtcssFreq);
        if (Code != 0xFF) {
          if (Code == gScanCssResultCode &&
              gScanCssResultType == CODE_TYPE_CONTINUOUS_TONE) {
            ++gScanHitCount;
            if (gScanHitCount >= 2) {
              gScanCssState = SCAN_CSS_STATE_FOUND;
              gScanUseCssResult = true;
            }
          } else {
            gScanHitCount = 0;
          }
          gScanCssResultType = CODE_TYPE_CONTINUOUS_TONE;
          gScanCssResultCode = Code;
        }
      }
      if (gScanCssState < SCAN_CSS_STATE_FOUND) {
        BK4819_SetScanFrequency(gScanFrequency);
        gScanDelay = 21;
        break;
      }
      GUI_SelectNextDisplay(DISPLAY_SCANNER);
      break;
    default:
      break;
    }
  }

#if defined(ENABLE_AIRCOPY)
  if (gScreenToDisplay == DISPLAY_AIRCOPY &&
      gAircopyState == AIRCOPY_TRANSFER && gAirCopyIsSendMode == 1) {
    if (gAircopySendCountdown) {
      --gAircopySendCountdown;
      if (gAircopySendCountdown == 0) {
        AIRCOPY_SendMessage();
        GUI_DisplayScreen();
      }
    }
  }
#endif

  APP_CheckKeys();

}

void APP_TimeSlice500ms(void) {
  // Skipped authentic device check
  

	if(close_call) scheduleCloseCall = true;//640ms
  

  if (gKeypadLocked) {
    --gKeypadLocked;
    if (!gKeypadLocked) {
      gUpdateDisplay = true;
    }
  }

  // Skipped authentic device check

#if defined(ENABLE_FMRADIO)
  if (gFmRadioCountdown) {
    --gFmRadioCountdown;
    return;
  }
#endif

  if (gReducedService) {
    BOARD_ADC_GetBatteryInfo(&gBatteryCurrentVoltage, &gBatteryCurrent);
    if (gBatteryCurrent > 500 ||
        gBatteryCalibration[3] < gBatteryCurrentVoltage) {

      NVIC_SystemReset();
	  
    }
    return;
  }



  ++gBatteryCheckCounter;

  // Skipped authentic device check

  if (gCurrentFunction != FUNCTION_TRANSMIT) {
	  

#ifdef ENABLE_AUTO_ATT
	if(gCurrentFunction != FUNCTION_POWER_SAVE) autoAtt();
#endif
	  
    if ((gBatteryCheckCounter & 1) == 0) {
      BOARD_ADC_GetBatteryInfo(&gBatteryVoltages[gBatteryVoltageIndex++],
                               &gBatteryCurrent);
      if (gBatteryVoltageIndex > 3) {
        gBatteryVoltageIndex = 0;
      }
      BATTERY_GetReadings(true);
    }
    if (
#if defined(ENABLE_FMRADIO)
        (gFM_ScanState == FM_SCAN_OFF || gAskToSave) &&
#endif
        gCssScanMode == CSS_SCAN_MODE_OFF) {
      if (gBacklightCountdown 
			&& gCurrentFunction != FUNCTION_RECEIVE && gCurrentFunction != FUNCTION_MONITOR
#ifdef ENABLE_LOOT_V2
			&& gScreenToDisplay != DISPLAY_LOOT
#endif
#ifdef ENABLE_MESSENGER
			&& gScreenToDisplay != DISPLAY_MESSENGER
#endif
					) {
		--gBacklightCountdown;
        if (gBacklightCountdown == 0) {
		  BACKLIGHT_TurnOff();

//		  force sleep after backlight off 
		  if(gCurrentFunction != FUNCTION_POWER_SAVE
				){ 
				gBatterySaveCountdown = 20;
				}
        }
      }
      if (gScanState == SCAN_OFF
#if defined(ENABLE_AIRCOPY)
          && gScreenToDisplay != DISPLAY_AIRCOPY
#endif
          && (gScreenToDisplay != DISPLAY_SCANNER ||
              (gScanCssState >= SCAN_CSS_STATE_FOUND))) {

		
        if (gVoltageMenuCountdown) {
          --gVoltageMenuCountdown;
          if (gVoltageMenuCountdown == 0) {
#ifdef ENABLE_PTT_ID
            if (gInputBoxIndex || gDTMF_InputMode ||
                gScreenToDisplay == DISPLAY_MENU) {
            }
#endif
            if (gScreenToDisplay == DISPLAY_SCANNER) {
              BK4819_StopScan();
              RADIO_ConfigureChannel(0, 2);
              RADIO_ConfigureChannel(1, 2);
              RADIO_SetupRegisters(true);
            }
			if(!frand){gWasFKeyPressed = false;}
            gUpdateStatus = true;
            gInputBoxIndex = 0;
#ifdef ENABLE_PTT_ID
            gDTMF_InputMode = false;
            gDTMF_InputIndex = 0;
#endif
            gAskToSave = false;
            gAskToDelete = false;
#if defined(ENABLE_FMRADIO)
            if (gFmRadioMode && gCurrentFunction != FUNCTION_RECEIVE &&
                gCurrentFunction != FUNCTION_MONITOR &&
                gCurrentFunction != FUNCTION_TRANSMIT)
              GUI_SelectNextDisplay(DISPLAY_FM);
            else
#endif
#if defined(ENABLE_NOSCANTIMEOUT)
                if (gScreenToDisplay != DISPLAY_SCANNER)
#endif
              GUI_SelectNextDisplay(DISPLAY_MAIN);
          }
        }
      }
    }
	
  }




  if (gLowBattery) {
    gLowBatteryBlink = ++gLowBatteryCountdown & 1;
    UI_DisplayBattery(gLowBatteryBlink);
    if (gCurrentFunction != FUNCTION_TRANSMIT) {
	  const uint16_t batnotif = 468; //300sec = 300*1,5625 = 468 //1,25ms
	  if (gLowBatteryCountdown < batnotif) {
        if (gLowBatteryCountdown == batnotif - 1 && !gChargingWithTypeC) {
          AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP);
        }
      } else {
        gLowBatteryCountdown = 0;
        if (!gChargingWithTypeC) {
          AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP);
		  if (gBatteryDisplayLevel == 0 && gMenuListCount < MENU_PWR) {
            gReducedService = true;
            FUNCTION_Select(FUNCTION_POWER_SAVE);
				BACKLIGHT_TurnOff();
          }
        }
      }
    }
  }

  if (gScreenToDisplay == DISPLAY_SCANNER && gScannerEditState == 0 &&
      gScanCssState < SCAN_CSS_STATE_FOUND) {
    ++gScanProgressIndicator;
#ifndef ENABLE_NOSCANTIMEOUT
    if (gScanProgressIndicator > 32) {
      if (gScanCssState == SCAN_CSS_STATE_SCANNING && !gScanSingleFrequency) {
        gScanCssState = SCAN_CSS_STATE_FOUND;
      } else {
        gScanCssState = SCAN_CSS_STATE_FAILED;
      }
    }
#endif


	
    gUpdateDisplay = true;
  }

#ifdef ENABLE_PTT_ID
  if (gDTMF_CallState != DTMF_CALL_STATE_NONE &&
      gCurrentFunction != FUNCTION_TRANSMIT &&
      gCurrentFunction != FUNCTION_RECEIVE) {
    if (gDTMF_AUTO_RESET_TIME) {
      --gDTMF_AUTO_RESET_TIME;
      if (gDTMF_AUTO_RESET_TIME == 0) {
        gDTMF_CallState = DTMF_CALL_STATE_NONE;
        gUpdateDisplay = true;
      }
    }
    if (gDTMF_DecodeRing && gDTMF_DecodeRingCountdown) {
      --gDTMF_DecodeRingCountdown;
      if ((gDTMF_DecodeRingCountdown % 3) == 0) {
 //       AUDIO_PlayBeep(BEEP_440HZ_500MS);
      }
      if (gDTMF_DecodeRingCountdown == 0) {
        gDTMF_DecodeRing = false;
      }
    }
  }

  if (gDTMF_IsTx && gDTMF_TxStopCountdown) {
    --gDTMF_TxStopCountdown;
    if (gDTMF_TxStopCountdown == 0) {
      gDTMF_IsTx = false;
      gUpdateDisplay = true;
    }
  }

  if (gDTMF_RecvTimeout) {
    --gDTMF_RecvTimeout;
    if (gDTMF_RecvTimeout == 0) {
      gDTMF_WriteIndex = 0;
      memset(gDTMF_Received, 0, sizeof(gDTMF_Received));
    }
  }
#endif
}


#if defined(ENABLE_TX1750)
static void ALARM_Off(void) {
  gAlarmState = ALARM_STATE_OFF;
  GPIO_DisableAudioPath();
  if (gEeprom.ALARM_MODE == ALARM_MODE_TONE) {
    RADIO_SendEndOfTransmission();
    RADIO_EnableCxCSS();
  }
  gVoxResumeCountdown = 0x50;
  SYSTEM_DelayMs(5);
  RADIO_SetupRegisters(true);
  gRequestDisplayScreen = DISPLAY_MAIN;
}
#endif

void CHANNEL_Next(bool bBackup, int8_t Direction) {
  RADIO_SelectVfos(); 

  gNextMrChannel = gRxVfo->CHANNEL_SAVE;
  gCurrentScanList = 0;
  gScanState = Direction;
  if (IS_MR_CHANNEL(gNextMrChannel)) {
    if (bBackup) {
      gRestoreMrChannel = gNextMrChannel;
    }
    MR_NextChannel();
  } else {
    if (bBackup) {
      gRestoreFrequency = gRxVfo->ConfigRX.Frequency;
    }
    FREQ_NextChannel();
  }
  ScanPauseDelayIn10msec = 30;
  gScheduleScanListen = false;
  gRxReceptionMode = RX_MODE_NONE;
  gScanPauseMode = false;
}


#ifdef ENABLE_S_GEN

 void freq_jam2(void){
	gWasFKeyPressed = false;
				KEY_Code_t Key;
				uint8_t dH=2; //high t
				uint8_t dL=2; //low t
				uint16_t tdev = gEeprom.DEV;
				uint8_t Step = 12;
				
				BACKLIGHT_TurnOff();

				SYSTEM_DelayMs(2400);
				RADIO_enableTX();
				BK4819_SetFilterBandwidth(BK4819_FILTER_BW_WIDE);
				
				BK4819_EnterTxMute();
//				xtal_set(2);

				while(true)
				{	
			
					if(gNextTimeslice500ms){
						gNextTimeslice500ms = false;
						BOARD_ADC_GetBatteryInfo(&gBatteryVoltages[0], &gBatteryCurrent);
						if(gBatteryVoltages[0] < gBatteryCalibration[2]) goto Skip; //batt low
					}
					
					burst_bias(dH,dL,1+burstvfo);
					SYSTEM_DelayMs(Step);
					
					Key = KEY_INVALID;
					while(gNextTimeslice){
						KEY_Code_t tmpkey = KEYBOARD_Poll();
						if(tmpkey == KEY_INVALID ){ gNextTimeslice = false; break; }
						Key = tmpkey;
						SYSTEM_DelayMs(10);
					}
					
					
					if(Key != KEY_INVALID){
					switch (Key) {
						
					case KEY_EXIT:
									goto Skip; 
									break;
					case KEY_STAR: 
									dH=11;
									break;
					case KEY_0: 	
									BK4819_TransmitTone(2400);
									break;
					case KEY_UP:	++dL;
									break;
					case KEY_DOWN:	if(dL > 0) --dL;
									break;
					case KEY_F:   

									if(gEeprom.VfoInfo[0].Band == gEeprom.VfoInfo[1].Band){
										burstvfo = !burstvfo;
									}
									
									break;
					case KEY_1:    dH=1;	 	break;
					case KEY_2:    dH=2;	 	break;
					case KEY_3:    dH=3;	 	break;
					
					
					case KEY_4:    Step=6;	break;
					case KEY_5:    Step=9;	break;
					case KEY_6:    Step=31;	break;
					case KEY_7:    tdev=4196; break;
					case KEY_8:    tdev=6396; break;
					case KEY_9:    tdev=6896 + (gCurrentVfo->pTX->Frequency / 100000); break;
					
					default: Key = KEY_INVALID; break;
					}//switch
					
					if(
							(Key > 6 && Key < 10) //кнопки 7-8-9
									){		
											BK4819_WriteRegister(0x40, tdev);
											BK4819_EnterTxMute();
					}
					}//key != inv

					
					
				}
				Skip:
				
				RADIO_SetupRegisters(true);
				burstvfo = false;
}

#endif





static void APP_ProcessKey(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld) {
  bool bFlag;

  if (gCurrentFunction == FUNCTION_POWER_SAVE) {
    FUNCTION_Select(FUNCTION_FOREGROUND);
  }
  

  if (!bKeyPressed) {
    if (gFlagSaveVfo) {
//	if (gFlagSaveVfo && AllowSave) {
      SETTINGS_SaveVfoIndices();
      gFlagSaveVfo = false;
    }
    if (gFlagSaveSettings) {
//	if (gFlagSaveSettings && AllowSave) {
      SETTINGS_SaveSettings();
      gFlagSaveSettings = false;
    }
#if defined(ENABLE_FMRADIO)
    if (gFlagSaveFM) {
      SETTINGS_SaveFM();
      gFlagSaveFM = false;
    }
#endif
    if (gFlagSaveChannel) {
//	if (gFlagSaveChannel && AllowSave) {
      SETTINGS_SaveChannel(gTxVfo->CHANNEL_SAVE, gEeprom.TX_VFO, gTxVfo, gFlagSaveChannel);
      gFlagSaveChannel = false;
      RADIO_ConfigureChannel(gEeprom.TX_VFO, 1);
      RADIO_SetupRegisters(true);
      GUI_SelectNextDisplay(DISPLAY_MAIN);
    }
  } else {
    if (Key != KEY_PTT) {
      gVoltageMenuCountdown = 0x80; //0x40 30s, 0x10 8s, 0xF0 150s
	  if (Key != KEY_SIDE1 && Key != KEY_SIDE2 && gEeprom.BACKLIGHT == 1) {
#ifdef ENABLE_BACKLIGHT_PWM
			gBacklightCountdown = 8;
			BACKLIGHT_SetBrightness(gEeprom.BRI);
#endif
	  }
    }
    BACKLIGHT_TurnOn();
#ifdef ENABLE_PTT_ID
    if (gDTMF_DecodeRing) {
      gDTMF_DecodeRing = false;
//      AUDIO_PlayBeep(BEEP_1KHZ_60MS_OPTIONAL);
      if (Key != KEY_PTT) {
        gPttWasReleased = true;
        return;
      }
    }
#endif
  }

  if (gEeprom.KEY_LOCK && gCurrentFunction != FUNCTION_TRANSMIT &&
      Key != KEY_PTT) {
    if (Key == KEY_F) {
      if (!bKeyHeld) {
        if (!bKeyPressed) {
          return;
        }
        if (bKeyHeld) {
          return;
        }
 //       AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
        gKeypadLocked = 4;
        gUpdateDisplay = true;
        return;
      }
      if (!bKeyPressed) {
        return;
      }
//    } else if (Key != KEY_SIDE1 && Key != KEY_SIDE2) {
	} else if (1) {
      if (!bKeyPressed) {
        return;
      }
      if (bKeyHeld) {
        return;
      }
//      AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
      gKeypadLocked = 4;
      gUpdateDisplay = true;
      return;
    }
  }

  if ((gScanState != SCAN_OFF && Key != KEY_PTT && Key != KEY_UP &&
       Key != KEY_DOWN && Key != KEY_EXIT && Key != KEY_STAR) ||
      (gCssScanMode != CSS_SCAN_MODE_OFF && Key != KEY_PTT && Key != KEY_UP &&
       Key != KEY_DOWN && Key != KEY_EXIT && Key != KEY_STAR)) {
    if (!bKeyPressed || bKeyHeld) {
      return;
    }
//    AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
    return;
  }

  bFlag = false;

  if (gPttWasPressed && Key == KEY_PTT) {
    bFlag = bKeyHeld;
    if (!bKeyPressed) {
      bFlag = true;
      gPttWasPressed = false;
    }
  }

  if (gPttWasReleased && Key != KEY_PTT) {
    if (bKeyHeld) {
      bFlag = true;
    }
    if (!bKeyPressed) {
      bFlag = true;
      gPttWasReleased = false;
    }
  }

  if (gWasFKeyPressed && Key > KEY_9 && Key != KEY_F && Key != KEY_STAR &&
      Key != KEY_UP && Key != KEY_DOWN &&
	  Key != KEY_PTT && Key != KEY_SIDE2 && Key != KEY_SIDE1) {
    gWasFKeyPressed = false;
    gUpdateStatus = true;
  }

  
  if (gF_LOCK) {
    if (Key == KEY_PTT || Key == KEY_SIDE2 || Key == KEY_SIDE1) {
      return;
    }
  }

  if (!bFlag) {
    if (gCurrentFunction == FUNCTION_TRANSMIT
		&& (gScreenToDisplay == DISPLAY_MAIN || Key == KEY_PTT)
			) {
#if defined(ENABLE_TX1750)
      if (gAlarmState == ALARM_STATE_OFF) {
#else
      if (1) {
#endif
        if (Key == KEY_PTT) {
          GENERIC_Key_PTT(bKeyPressed);

        } else {
          char Code;
		  
		  //тх без звука
		if(gWasFKeyPressed){
			BK4819_EnterTxMute();
			gUpdateStatus = true;
		}
		  
		  if (Key == KEY_SIDE1 && !after_rx){ pttHolder = true; SYSTEM_DelayMs(1000); }	
		  
          if (Key == KEY_SIDE2) {
            Code = 0xFE;
		  } else {
            Code = DTMF_GetCharacter(Key);
            if (Code == 0xFF) {
              goto Skip;
            }
          }

          if (bKeyHeld || !bKeyPressed) {
            if (!bKeyPressed) {
              GPIO_DisableAudioPath();
			  if(!pttHolder)
				BK4819_ExitDTMF_TX(false);
#ifdef ENABLE_SCRAMBLER
              if (gCurrentVfo->SCRAMBLING_TYPE == 0 ||
                  !gSetting_ScrambleEnable) {
                BK4819_DisableScramble();
              } else {
                BK4819_EnableScramble(gCurrentVfo->SCRAMBLING_TYPE - 1);
              }
#endif
            }
          } else {
#ifdef ENABLE_SCRAMBLER
            BK4819_DisableScramble();
#endif
            if (Code == 0xFE) {
		   
				#ifdef ENABLE_PTT_ID
				BK4819_TransmitTone(1050); ///сток тональник
				#else
				BK4819_TransmitTone(1750);
				#endif
			
			} else {
#ifdef ENABLE_PTT_ID
              BK4819_PlayDTMFEx(gEeprom.DTMF_SIDE_TONE, Code);   ///выкл тона
#else
			  BK4819_PlayDTMFEx(false, Code);
#endif
            }
			
				  
			
			SYSTEM_DelayMs(100);
          }
        
		}
		   
		   
		   
		   
        
      } else if (!bKeyHeld && bKeyPressed) {
#if defined(ENABLE_TX1750)
        ALARM_Off();
          FUNCTION_Select(FUNCTION_FOREGROUND);
		  
        if (Key == KEY_PTT) {
          gPttWasPressed = true;
        } else {
          gPttWasReleased = true;
        }
#endif
      }
    } else if (Key != KEY_SIDE1 && Key != KEY_SIDE2) {
      switch (gScreenToDisplay) {
      case DISPLAY_MAIN:
        MAIN_ProcessKeys(Key, bKeyPressed, bKeyHeld);
        break;
#if defined(ENABLE_FMRADIO)
      case DISPLAY_FM:
        FM_ProcessKeys(Key, bKeyPressed, bKeyHeld);
        break;
#endif
      case DISPLAY_MENU:
        MENU_ProcessKeys(Key, bKeyPressed, bKeyHeld);
        break;
      case DISPLAY_SCANNER:
        SCANNER_ProcessKeys(Key, bKeyPressed, bKeyHeld);
        break;
#if defined(ENABLE_AIRCOPY)
      case DISPLAY_AIRCOPY:
        AIRCOPY_ProcessKeys(Key, bKeyPressed, bKeyHeld);
        break;
#endif
#ifdef ENABLE_LOOT_V2
	  case DISPLAY_LOOT:
        LOOT_ProcessKeys(Key, bKeyPressed, bKeyHeld);
        break;
#endif
#ifdef ENABLE_MESSENGER
	  case DISPLAY_MESSENGER:
        Messenger_ProcessKeys(Key, bKeyPressed, bKeyHeld);
        break;
#endif
		
      default:
        break;
      }
    } else if (gScreenToDisplay != DISPLAY_SCANNER
#if defined(ENABLE_AIRCOPY)
               && gScreenToDisplay != DISPLAY_AIRCOPY
#endif
    ) {
      ACTION_Handle(Key, bKeyPressed, bKeyHeld);
    } else if (!bKeyHeld && bKeyPressed) {
 //     gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    }
  }

Skip:


  if (gFlagAcceptSetting) {
    MENU_AcceptSetting();
    gFlagRefreshSetting = true;
    gFlagAcceptSetting = false;
  }
  if (gFlagStopScan) {
    BK4819_StopScan();
    gFlagStopScan = false;
  }
  if (gRequestSaveSettings
//		&& AllowSave
		) {
//	   
    if (bKeyHeld == 0) {
      SETTINGS_SaveSettings();
//
	  RADIO_SetupRegisters(false);

    } else {
      gFlagSaveSettings = 1;
    }
    gRequestSaveSettings = false;
    gUpdateStatus = true;
	
  }
  
  	if(gRequestReloadCalibration){
		BOARD_EEPROM_LoadCalibration();
		gRequestReloadCalibration = false;
	}
	
#if defined(ENABLE_FMRADIO)
  if (gRequestSaveFM) {
    if (!bKeyHeld) {
      SETTINGS_SaveFM();
    } else {
      gFlagSaveFM = true;
    }
    gRequestSaveFM = false;
  }
#endif
  if (gRequestSaveVFO
//		&& AllowSave
		) {
    if (!bKeyHeld) {
      SETTINGS_SaveVfoIndices();
    } else {
      gFlagSaveVfo = true;
    }
    gRequestSaveVFO = false;
  }
  if (gRequestSaveChannel) {
#ifdef ENABLE_ALLOWSAVE
   if(AllowSave){
#endif
    if (!bKeyHeld) {
      SETTINGS_SaveChannel(gTxVfo->CHANNEL_SAVE, gEeprom.TX_VFO, gTxVfo,
                           gRequestSaveChannel);
      if (gScreenToDisplay != DISPLAY_SCANNER) {
        gVfoConfigureMode = VFO_CONFIGURE;
      }
    } else {
      gFlagSaveChannel = gRequestSaveChannel;
      if (gRequestDisplayScreen == DISPLAY_INVALID) {
        gRequestDisplayScreen = DISPLAY_MAIN;
      }
    }
#ifdef ENABLE_ALLOWSAVE
   }else{

	   gTxVfo->StepFrequency = StepFrequencyTable[gTxVfo->STEP_SETTING];
	   RADIO_ApplyOffset(gTxVfo);
	   RADIO_ConfigureSquelchAndOutputPower(gTxVfo);
	   
	   uint8_t VFO = gEeprom.TX_VFO;
	   if (!gEeprom.VfoInfo[VFO].FrequencyReverse) {
		gEeprom.VfoInfo[VFO].pRX = &gEeprom.VfoInfo[VFO].ConfigRX;
		gEeprom.VfoInfo[VFO].pTX = &gEeprom.VfoInfo[VFO].ConfigTX;
	  } else {
		gEeprom.VfoInfo[VFO].pRX = &gEeprom.VfoInfo[VFO].ConfigTX;
		gEeprom.VfoInfo[VFO].pTX = &gEeprom.VfoInfo[VFO].ConfigRX;
	  }
	   
	   RADIO_SetupRegisters(true);
	   gUpdateDisplay = true;
   }
#endif
    gRequestSaveChannel = 0;
   
  }

  if (gVfoConfigureMode != VFO_CONFIGURE_NONE) {
    if (gFlagResetVfos) {
      RADIO_ConfigureChannel(0, gVfoConfigureMode);
      RADIO_ConfigureChannel(1, gVfoConfigureMode);
    } else {
      RADIO_ConfigureChannel(gEeprom.TX_VFO, gVfoConfigureMode);
    }
    if (gRequestDisplayScreen == DISPLAY_INVALID) {
      gRequestDisplayScreen = DISPLAY_MAIN;
    }
    gFlagReconfigureVfos = true;
    gVfoConfigureMode = VFO_CONFIGURE_NONE;
    gFlagResetVfos = false;
  }

  if (gFlagReconfigureVfos) {
    RADIO_SelectVfos();
    RADIO_SetupRegisters(true);
	#ifdef ENABLE_PTT_ID
    gDTMF_AUTO_RESET_TIME = 0;
    gDTMF_CallState = DTMF_CALL_STATE_NONE;
    gDTMF_TxStopCountdown = 0;
    gDTMF_IsTx = false;
	#endif
	
    gFlagReconfigureVfos = false;
	
	if(gEeprom.DUAL_WATCH) gDualWatchCountdown = 50;
  }

  if (gFlagRefreshSetting) {
    MENU_ShowCurrentSetting();
    gFlagRefreshSetting = false;
  }
  if (gFlagStartScan) {
    SCANNER_Start();
    gRequestDisplayScreen = DISPLAY_SCANNER;
    gFlagStartScan = false;
  }
  if (gFlagPrepareTX) {
    RADIO_PrepareTX();
    gFlagPrepareTX = false;
  }
  GUI_SelectNextDisplay(gRequestDisplayScreen);
  gRequestDisplayScreen = DISPLAY_INVALID;
}


#ifdef ENABLE_LOOT_V2

void UI_DisplayLoot(void){
	char String[32];
	uint8_t i;
	
	
	
	
	
	uint16_t minutes_global = (uint16_t)(gGlobalSysTickCounter / 800 / 60) + 1;

	memset(gFrameBuffer, 0, sizeof(gFrameBuffer));
	
	for(i = gLootMenuSelect; i < (gLootMenuSelect + 7); i++){
		if(!s_loot_table[i] || i >= (ARRAY_SIZE(s_loot_table) - 1)) break;
		
		findNames(&s_loot_table[i]);
		
		uint16_t minutes_ago = minutes_global - s_lasttime[i];
		uint16_t hours = minutes_ago / 60;
		uint16_t minutes = minutes_ago % 60;
		
		char codestr[6] = {"     "};;
		if (s_loot_codetype[i] == BK4819_CSS_RESULT_CDCSS) {        
		  sprintf(codestr, "D%03o ", DCS_Options[s_loot_code[i]]);	  	
		} 
		if(s_loot_codetype[i] == BK4819_CSS_RESULT_CTCSS) {
		  sprintf(codestr, "%3d.%1d", CTCSS_Options[s_loot_code[i]] / 10, CTCSS_Options[s_loot_code[i]] % 10);	
		}
		
		
		if( (!isInitialized && att_vfo_table[i] > 2)
			|| (isInitialized && isBlacklisted(s_loot_table[i]))
		){//blacklisted
			sprintf(codestr, "*Lock");
		}
		
		sprintf(String, "%4d.%03d %s %-9.9s  %2d:%02u",
			s_loot_table[i] / 100000,
			(s_loot_table[i] % 100000) / 100,
			codestr,
			
			(currentChan) ? currentName : "",
			hours,
			minutes
			);
		UI_PrintStringSmallest(String, 0, (i - gLootMenuSelect) * 8 + 2, false, true);

		
		currentChan = 0;
	}//for
	
	DrawHHLine(1, 127, gLootMenuSelectOffset * 8, true);//0-7
	if(gLootMenuSelectOffset < 6)
		DrawHHLine(1, 127, gLootMenuSelectOffset * 8 + 8, true);
	
	
	
	ST7565_BlitFullScreen();
	
}

void ApplyLoot(uint8_t num){
	if(s_loot_table[num]){
		
#if 1
	if (!gWasFKeyPressed) {
		
		
		findNames(&s_loot_table[num]);
		if(currentChan){
//			currentChan -= 1;
			if (currentChan != 0xFF) {
				gEeprom.ScreenChannel[gEeprom.TX_VFO] = currentChan;
				gRequestSaveVFO = true;
				gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
				return;
			}
		}
	}
#endif
		
		const uint32_t freq = s_loot_table[num];
		const uint8_t bandt = FREQUENCY_GetBand(freq);
		uint8_t step = 0;
		if( (freq % 500) == 0 ) step = 5;
		else if( (freq % 625) == 0 ) step = 6;
		
		gTxVfo->ConfigRX.Frequency = freq;
		gTxVfo->ConfigTX.Frequency = freq;
		gTxVfo->STEP_SETTING = step;
		gTxVfo->StepFrequency = StepFrequencyTable[step];								
		gTxVfo->Band = bandt;
		gTxVfo->CHANNEL_SAVE = gEeprom.ScreenChannel[gEeprom.TX_VFO] = 
				gEeprom.FreqChannel[gEeprom.TX_VFO] = bandt + FREQ_CHANNEL_FIRST;
		gTxVfo->FREQUENCY_DEVIATION_SETTING = 0;
//		gTxVfo->OUTPUT_POWER = 0;
		gTxVfo->ModulationType = MOD_FM;
		if(gTxVfo->Band == 1) gTxVfo->ModulationType = MOD_AM;		
		gTxVfo->pRX->CodeType = 0;
		gTxVfo->ConfigTX.CodeType = s_loot_codetype[num];
		gTxVfo->ConfigTX.Code = s_loot_code[num];

		RADIO_SetupRegisters(true);
	}
}

void LOOT_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld){
	
	
	if (bKeyPressed) {
			switch (Key) {
				
				case KEY_0:
					if(bKeyHeld){
						if(!isInitialized)
							memset(att_vfo_table, 0x00, ARRAY_SIZE(att_vfo_table));
						blinkRed();
					}
					break;
				
				case KEY_UP:
					if(gLootMenuSelectOffset > 0)gLootMenuSelectOffset--;
					else if(gLootMenuSelect > 0) gLootMenuSelect--;
					break;
				case KEY_4:
					if(isInitialized) break;
					att_vfo_table[gLootMenuSelect + gLootMenuSelectOffset] ^= (1U << 2);
//					break;
				case KEY_DOWN:
					if(!s_loot_table[gLootMenuSelect + gLootMenuSelectOffset + 1]) break;
					if(gLootMenuSelectOffset < 6) gLootMenuSelectOffset++;
					else if(gLootMenuSelect < (ARRAY_SIZE(s_loot_table) - 1) - 7) gLootMenuSelect++;
					break;
				
				case KEY_1:
					if(!isInitialized) gWasFKeyPressed = true;
				case KEY_MENU:
					if(!isInitialized)
						ApplyLoot(gLootMenuSelect + gLootMenuSelectOffset);
					else{
						ApplyLootSpectrum(gLootMenuSelect + gLootMenuSelectOffset);
						break;
					}
				case KEY_EXIT:
					GUI_SelectNextDisplay(DISPLAY_MAIN);
					gKeyReading1 = KEY_INVALID;

					gLootMenuSelect = 0;
					gLootMenuSelectOffset = 0;
					break;
				
				
				default: break;
			}
		}
//	}
	
	if(Key != KEY_INVALID && bKeyPressed) gUpdateDisplay = true;
}

#endif


//



#ifdef ENABLE_MESSENGER


uint8_t passcounter = 0;
uint8_t errcount = 0;
uint8_t recovcount = 0;

#define fskrwbytes 16
#define errorsymbol 255
#define msgendsymbol 0

uint8_t fskmode = 0;
uint8_t fskcodmode = 0;
bool fskEcho = false;
uint16_t starttxdelay = 200;
uint8_t packetdelay = 3;
uint8_t repeatcount = 4;
bool fskcrc = true;
bool fskscr = true;

uint8_t precount = 1;
uint8_t synccount = 0;
uint8_t tone2Gain = 70;
uint8_t pretype = 0;



////////////////////////////////v2


uint16_t fm0_encode(uint8_t byte){
	int level = 1;
    uint16_t encoded = 0;

    for (int i = 7; i >= 0; i--){
        int bit = (byte >> i) & 1;

        // Обязательный переход в начале периода
        level = 1 - level;
        encoded = (encoded << 1) | level;

        // Дополнительный переход, если бит данных == 0
        if (bit == 0)
            level = 1 - level;

        encoded = (encoded << 1) | level;
    }

    return encoded;
}

uint8_t fm0_decode(uint16_t encoded){
	int level = 1;
    uint8_t byte = 0;

    for (int i = 15; i >= 0; i -= 2){
        int first  = (encoded >> i) & 1;
        int second = (encoded >> (i - 1)) & 1;

        if (first == level) return errorsymbol; // ошибка

        level = first;

        // Бит данных: переход в середине = 0, нет перехода = 1
        int bit = (second == level) ? 1 : 0;

        if (bit == 0)
            level = second;

        byte = (byte << 1) | bit;
    }

    return byte;
}

/* ====================== ENCODE ====================== */
uint16_t hamming_encode(uint8_t data)
{
    uint16_t code = 0;

    /* Размещаем 8 бит данных */
    code |= ((uint16_t)((data >> 0) & 1)) << 2;   /* d0 → pos 3  (bit 2) */
    code |= ((uint16_t)((data >> 1) & 1)) << 4;   /* d1 → pos 5  (bit 4) */
    code |= ((uint16_t)((data >> 2) & 1)) << 5;   /* d2 → pos 6  (bit 5) */
    code |= ((uint16_t)((data >> 3) & 1)) << 6;   /* d3 → pos 7  (bit 6) */
    code |= ((uint16_t)((data >> 4) & 1)) << 8;   /* d4 → pos 9  (bit 8) */
    code |= ((uint16_t)((data >> 5) & 1)) << 9;   /* d5 → pos 10 (bit 9) */
    code |= ((uint16_t)((data >> 6) & 1)) << 10;  /* d6 → pos 11 (bit 10) */
    code |= ((uint16_t)((data >> 7) & 1)) << 11;  /* d7 → pos 12 (bit 11) */

    /* 4 бита чётности Хэмминга (even parity) */
    uint16_t p1 = ((code >> 2) & 1) ^ ((code >> 4) & 1) ^ ((code >> 6) & 1) ^
                  ((code >> 8) & 1) ^ ((code >> 10) & 1);
    code |= p1 << 0;

    uint16_t p2 = ((code >> 2) & 1) ^ ((code >> 5) & 1) ^ ((code >> 6) & 1) ^
                  ((code >> 9) & 1) ^ ((code >> 10) & 1);
    code |= p2 << 1;

    uint16_t p4 = ((code >> 4) & 1) ^ ((code >> 5) & 1) ^ ((code >> 6) & 1) ^
                  ((code >> 11) & 1);
    code |= p4 << 3;

    uint16_t p8 = ((code >> 8) & 1) ^ ((code >> 9) & 1) ^ ((code >> 10) & 1) ^
                  ((code >> 11) & 1);
    code |= p8 << 7;

    /* Overall parity (bit 12) — SECDED */
    uint16_t overall = 0;
    uint16_t t = code & 0x0FFF;
    for (int i = 0; i < 12; i++) {
        overall ^= (t & 1);
        t >>= 1;
    }
    code |= overall << 12;

    return code;
}

/* ====================== DECODE ====================== */
uint8_t hamming_decode(uint16_t received, int *error)
{
    if (error) *error = 0;

    /* Вычисляем syndrome (позиция ошибки в 12-битном коде Хэмминга) */
    uint8_t syndrome = 0;

    uint8_t c1 = ((received >> 0) & 1) ^ ((received >> 2) & 1) ^ ((received >> 4) & 1) ^
                 ((received >> 6) & 1) ^ ((received >> 8) & 1) ^ ((received >> 10) & 1);
    if (c1) syndrome |= 1;

    uint8_t c2 = ((received >> 1) & 1) ^ ((received >> 2) & 1) ^ ((received >> 5) & 1) ^
                 ((received >> 6) & 1) ^ ((received >> 9) & 1) ^ ((received >> 10) & 1);
    if (c2) syndrome |= 2;

    uint8_t c4 = ((received >> 3) & 1) ^ ((received >> 4) & 1) ^ ((received >> 5) & 1) ^
                 ((received >> 6) & 1) ^ ((received >> 11) & 1);
    if (c4) syndrome |= 4;

    uint8_t c8 = ((received >> 7) & 1) ^ ((received >> 8) & 1) ^ ((received >> 9) & 1) ^
                 ((received >> 10) & 1) ^ ((received >> 11) & 1);
    if (c8) syndrome |= 8;

    /* Overall parity check (все 13 бит) */
    uint8_t overall_check = 0;
    uint16_t r = received & 0x1FFF;
    for (int i = 0; i < 13; i++) {
        overall_check ^= (r & 1);
        r >>= 1;
    }

    uint16_t corrected = received;

    if (syndrome == 0 && overall_check == 0) {
        /* Нет ошибок */
    }
    else if (syndrome != 0 && overall_check == 1) {
        /* Одиночная ошибка в одном из 12 бит */
        if (syndrome >= 1 && syndrome <= 12) {
            corrected ^= (uint16_t)1 << (syndrome - 1);
            if (error){ *error = 1; recovcount++; }  /* исправлено */
        } else {
            if (error){ *error = 2;  }
        }
    }
    else if (syndrome == 0 && overall_check == 1) {
        /* Одиночная ошибка в бите overall parity */
        corrected ^= (uint16_t)1 << 12;
        if (error){ *error = 1; recovcount++; }      /* исправлено */
    }
    else {
        /* Двойная ошибка — НЕ исправляем! */
        if (error){ *error = 2;  }
    }

    /* Извлекаем 8 бит данных из corrected */
    uint8_t data = 0;
    data |= ((corrected >> 2) & 1) << 0;
    data |= ((corrected >> 4) & 1) << 1;
    data |= ((corrected >> 5) & 1) << 2;
    data |= ((corrected >> 6) & 1) << 3;
    data |= ((corrected >> 8) & 1) << 4;
    data |= ((corrected >> 9) & 1) << 5;
    data |= ((corrected >> 10) & 1) << 6;
    data |= ((corrected >> 11) & 1) << 7;

    return data;
}

void DtmfReceive(){
	char symbol = DTMF_GetCharacter(BK4819_GetDTMF_5TONE_Code());
	
	uint8_t rcvfskmode = fskmode;
	if(symbol == 'B') rcvfskmode = 0;
	if(symbol == 'C') rcvfskmode = 2;
	if(recovcount == 0){
		memset(g_FSK_Buffer, msgendsymbol, ARRAY_SIZE(g_FSK_Buffer));
			fskmode = rcvfskmode;
			initFsk();
	}
	for(uint8_t i=0; i < (ARRAY_SIZE(g_FSK_Buffer) - 1); i++){
		if(g_FSK_Buffer[i] == msgendsymbol){
			g_FSK_Buffer[i] = symbol;
			recovcount++;
			break;
		}
	}
	if(gScreenToDisplay == DISPLAY_MESSENGER) gUpdateDisplay = true;
}

void FskReceive(){
	
	if(passcounter == 0){
		memset(g_FSK_Buffer, errorsymbol, ARRAY_SIZE(g_FSK_Buffer)); g_FSK_Buffer[31] = msgendsymbol;
		
		spispeed(0);//0
	}
	
	int err = 0;
	
	if(fskcrc && ((BK4819_ReadRegister(0x0B) >> 4) & 1) == 0) err = 2;

	BK4819_ReadRegister(BK4819_REG_5F);//первые два байта мусор. нужно при работе на быстрой скорости

	if(err == 0){
		uint8_t gFSKWriteIndex = 0;
		
		for(uint8_t count = 0; count < fskrwbytes / 2; count++){
			
			if(gFSKWriteIndex >= ARRAY_SIZE(g_FSK_Buffer)) break;
			
			if(fskcodmode == 0){
				uint16_t byte = BK4819_ReadRegister(BK4819_REG_5F);
				if(count == 0){
					gFSKWriteIndex = byte >> 8;
					if(gFSKWriteIndex >= ARRAY_SIZE(g_FSK_Buffer)){ errcount += fskrwbytes; break; }
				}else{
					g_FSK_Buffer[gFSKWriteIndex++] = byte >> 8;
				}
				g_FSK_Buffer[gFSKWriteIndex++] = byte & 0xFF;
				passcounter++;passcounter++;
			}
			else if(fskcodmode == 1){
				uint8_t byte = fm0_decode(BK4819_ReadRegister(BK4819_REG_5F));//
				if(count == 0){
					if(byte == errorsymbol || byte >= ARRAY_SIZE(g_FSK_Buffer)){ errcount += (fskrwbytes / 2); break; }
					gFSKWriteIndex = byte;
					passcounter++;
				}
				else if(byte != errorsymbol){
					g_FSK_Buffer[gFSKWriteIndex++] = byte; passcounter++;
				}
				else{
					gFSKWriteIndex++;
					errcount++;
				}
			}
			else if(fskcodmode == 2){
				uint8_t byte = hamming_decode(BK4819_ReadRegister(BK4819_REG_5F), &err);//
				if(count == 0){
					if(err > 0 || byte >= ARRAY_SIZE(g_FSK_Buffer)){ errcount += (fskrwbytes / 2); break; }
					gFSKWriteIndex = byte;
					passcounter++;
				}
				else if(err == 0 || (err == 1 && g_FSK_Buffer[gFSKWriteIndex] == errorsymbol) ){
					g_FSK_Buffer[gFSKWriteIndex++] = byte; passcounter++; 
				}
				else{
					gFSKWriteIndex++;
					errcount++;
				}
			}
		}
	}
	else{
		if(fskcodmode == 0) errcount += fskrwbytes; else errcount += (fskrwbytes / 2);
	}
	BK4819_WriteRegister(BK4819_REG_59, (regs_cache[BK4819_REG_59] & ~(1 << 12)) | (1 << 14));//clear rx fifo
//	BK4819_WriteRegister(BK4819_REG_59, (regs_cache[BK4819_REG_59] & ~(1 << 14)) | (1 << 12));//back to rx
	BK4819_WriteRegister(BK4819_REG_59, regs_cache[BK4819_REG_59] & ~(1 << 14));
	BK4819_WriteRegister(BK4819_REG_59, regs_cache[BK4819_REG_59] | (1 << 12));
	
	if(gScreenToDisplay == DISPLAY_MESSENGER) gUpdateDisplay = true;
}

void sendfskmsg(){//v2
	
	if(gScreenToDisplay != DISPLAY_MESSENGER) gCurrentVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO];//отправка в рх вфо
	passcounter = 0;
	
	
	RADIO_enableTX();
	
	BK4819_EnterTxMute();
	
	SYSTEM_DelayMs(starttxdelay);
	
	char dtmfcode = 'B';
	
//	if(fskmode == 0) dtmfcode = 'B';
	if(fskmode == 1) dtmfcode = 'D';
	if(fskmode == 2) dtmfcode = 'C';
	BK4819_EnableDTMF();
	BK4819_WriteRegister(BK4819_REG_70, 0xC6C6);
	BK4819_EnableTXLink();
	BK4819_PlayDTMF(dtmfcode);
	BK4819_ExitTxMute();
	  
	SYSTEM_DelayMs(7 * 10);
	BK4819_DisableDTMF();
	BK4819_EnterTxMute();
	SYSTEM_DelayMs(4);//
	
	BK4819_WriteRegister(BK4819_REG_51, (regs_cache[BK4819_REG_51] & ~BK4819_REG_51_MASK_CxCSS_TX_GAIN1)
				| (20 << BK4819_REG_51_SHIFT_CxCSS_TX_GAIN1)); // tx subtone gain 20 (std 72)
	BK4819_ExitTxMute();
	
	initFsk();
	
	
	BK4819_WriteRegister(BK4819_REG_59, regs_cache[BK4819_REG_59] & ~(1 << 12));// fsk rx off
	BK4819_WriteRegister(BK4819_REG_3F, 0);
	uint8_t count = 255;
	while (count--) {
		regs_cache[BK4819_REG_02] = 1;
		BK4819_WriteRegister(BK4819_REG_02, 0);
		
		if ((BK4819_ReadRegister(BK4819_REG_0C) & 1U) == 0) {
		  break;
		}
		SYSTICK_DelayUs(100);
	}
	
	BK4819_WriteRegister(BK4819_REG_3F, BK4819_REG_3F_FSK_TX_FINISHED);
	
	if(!fskEcho){
		memset(g_FSK_Buffer, 0, ARRAY_SIZE(g_FSK_Buffer));
		for(uint8_t bb = 0; bb < 28; bb++){
				g_FSK_Buffer[bb] = bb + 63;
		}
	}
	
	uint8_t gFSKWriteIndex = 0;
	uint8_t repeat = repeatcount;
	
	while(repeat){
		
		BK4819_WriteRegister(BK4819_REG_59, (regs_cache[BK4819_REG_59] ) | (1 << 15));//cl tx fifo
		BK4819_WriteRegister(BK4819_REG_59, regs_cache[BK4819_REG_59] & ~(1 << 15));//

		for(uint8_t count = 0; count < (fskrwbytes / 2); count++){
			uint16_t data = msgendsymbol;
			
			if(gFSKWriteIndex < ARRAY_SIZE(g_FSK_Buffer)){
			if(fskcodmode == 0){
				if(count == 0){
					data = gFSKWriteIndex;
				}else{
					data = g_FSK_Buffer[gFSKWriteIndex++];
				}
				data <<= 8;
				data |= g_FSK_Buffer[gFSKWriteIndex++];
			}
			else if(fskcodmode == 1){
				if(count == 0){
					data = fm0_encode(gFSKWriteIndex);
				}else{
					data = fm0_encode(g_FSK_Buffer[gFSKWriteIndex++]);
				}
			}
			else if(fskcodmode == 2){
				if(count == 0){
					data = hamming_encode(gFSKWriteIndex);
				}else{
					data = hamming_encode(g_FSK_Buffer[gFSKWriteIndex++]);
				}
			}
			passcounter++; if(fskcodmode == 0) passcounter++;
			}//size
			else{
				gFSKWriteIndex += 2;
			}
			
			regs_cache[BK4819_REG_5F] = 1;
			if(data == 1) regs_cache[BK4819_REG_5F] = 0;
			BK4819_WriteRegister(BK4819_REG_5F, data);//
		}
		
		if(gFSKWriteIndex >= (ARRAY_SIZE(g_FSK_Buffer))
			|| g_FSK_Buffer[gFSKWriteIndex] == msgendsymbol
		){ repeat--; gFSKWriteIndex = 0; }//конец строки
			
			
		SYSTEM_DelayMs(1);
		BK4819_WriteRegister(BK4819_REG_59, regs_cache[BK4819_REG_59] | (1 << 11));//старт отправки пакета
		
		uint16_t Timeout = 1000;//1sec
		while (Timeout--) {
			SYSTEM_DelayMs(1);
			if (BK4819_ReadRegister(BK4819_REG_0C) & 1U) {
				break;
			}
		}
		BK4819_WriteRegister(BK4819_REG_59, (regs_cache[BK4819_REG_59] & ~(1 << 11)));//стоп отправки
		
		regs_cache[BK4819_REG_02] = 1;
		BK4819_WriteRegister(BK4819_REG_02, 0); //сброс индикатора прерывания
		SYSTEM_DelayMs(packetdelay);
	}

	RADIO_SetupRegisters(true);
}//v2


void initFsk(){

	//mode: 0 - FSK1200/2400 (p2p)   1 - FFSK1800 (p2p/sat)   2 - FFSK 1200 (p2p/sat/rep)
	uint16_t tones[3] = {53687, 18584, 12389};//5200, 1800, 1200

	uint8_t PreLength[3] = {0, 0, 0};
	bool fskrxinvert[3] = {true, false, false};

	uint8_t DataLength = fskrwbytes - 1; //15
	uint8_t fskmodetx[3] =   {0b000, 0b011, 0b001};
	uint8_t fskmoderx[3] =   {0b000, 0b100, 0b111};
	uint8_t fskmoderxbw[3] = {0b100, 0b100, 0b001};
	uint8_t fscrxgain = 0;
	
	uint8_t mode = fskmode;
	if(mode > 2) mode = 0;
	
	BK4819_WriteRegister(BK4819_REG_70, 0x0080 | tone2Gain );
	BK4819_WriteRegister(BK4819_REG_71, tones[mode]); // Tone1 scr
	BK4819_WriteRegister(BK4819_REG_72, tones[mode]); // Tone2 fsk
	BK4819_WriteRegister(BK4819_REG_58, 0x00E1 | (fskmodetx[mode] << 13) | (fskmoderx[mode] << 10) | (fskmoderxbw[mode] << 1) | (fscrxgain << 8)
	| (pretype << 4));
	BK4819_WriteRegister(BK4819_REG_5C, 0x5624 | (fskcrc << 6));
//	BK4819_WriteRegister(BK4819_REG_5A, 0x5966); // First two sync bytes
//	BK4819_WriteRegister(BK4819_REG_5A, 0xA5E5);//0xA5E5 //0xE7E7
	BK4819_WriteRegister(BK4819_REG_5A, 0x9935); //fm0, hamm
	BK4819_WriteRegister(BK4819_REG_5D, 0x0000 | (DataLength << 8));
	
	uint16_t reg59 = 0 | (fskscr << 13) | (fskrxinvert[mode] << 10) | ((PreLength[mode] + precount) << 4) | (synccount << 3);
	BK4819_WriteRegister(BK4819_REG_59, 0 | (1 << 14) | reg59);//cl rx fifo
	BK4819_WriteRegister(BK4819_REG_59, 0 | (1 << 12) | reg59);//start rx
	
	BK4819_WriteRegister(BK4819_REG_3F, regs_cache[BK4819_REG_3F] | BK4819_REG_3F_FSK_RX_FINISHED);
	
#if 0
	BK4819_WriteRegister(0x40, (1 << 12) | 1400); //dev 1400
	BK4819_WriteRegister(0x73, 0x4001 | (5 << 11) | (48 << 5) | (0 << 4) );//en slow afc
#endif
}





void UI_DisplayMessenger(void){
	
	char String[32] = {0};
	
	memset(gFrameBuffer, 0, sizeof(gFrameBuffer));	

	sprintf(String, "%s", g_FSK_Buffer);
	UI_PrintStringSmallest(String, (0), (0) * 8 + 2, false, true);
	
	sprintf(String, "Pass/Recov/Err bytes %d/%d/%d", passcounter, recovcount, errcount);
	UI_PrintStringSmallest(String, (0), (2) * 8 + 2, false, true);
	
	const char* namecodmode[] = {"NONE", "FM0 ", "HAMM"};
	
	sprintf(String, "M%1d    %s    R%d      ECHO%d", fskmode, namecodmode[fskcodmode], repeatcount, fskEcho);
	UI_PrintStringSmallest(String, 0, (4) * 8 + 1 , false, true);
	sprintf(String, "CRC%d  SCR%d    SD%03d   PD%02d", fskcrc, fskscr, starttxdelay, packetdelay);
	UI_PrintStringSmallest(String, 0, (5) * 8 + 1 , false, true);
	sprintf(String, "PT%1d   PRE%02d   SYNC%1d   G:%02d",  pretype, precount, synccount, tone2Gain);
	UI_PrintStringSmallest(String, 0, (6) * 8 + 2 , false, true);

	ST7565_BlitFullScreen();
	
}


void Messenger_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld){
	if(Key == KEY_INVALID) return;

	if (bKeyPressed) {
		if (!gWasFKeyPressed) {
			switch (Key) {
				
				case KEY_1:
					fskmode++; if(fskmode > 2) fskmode = 0;
					break;
				case KEY_2:
					fskcodmode++; if(fskcodmode > 2) fskcodmode = 0;
					if(fskcodmode == 0) fskcrc = true; else fskcrc = false;
					if(fskcodmode == 1) fskscr = false; else fskscr = true;
					break;
				case KEY_3:
					repeatcount += 1; if(repeatcount > 6) repeatcount = 1;
					break;
				case KEY_STAR:
					fskEcho = !fskEcho;
					break;
				
				case KEY_4:
					fskcrc = !fskcrc;
					break;
				case KEY_5:
					fskscr = !fskscr;
					break;
				case KEY_6:
					starttxdelay += 400; if(starttxdelay > 999) starttxdelay = 100;
					break;
				case KEY_0:
					packetdelay += 5; if(packetdelay > 31) packetdelay = 2;
					break;
				
				case KEY_7:
					pretype += 1; if(pretype > 3) pretype = 0;
					break;
				case KEY_8:
					precount += 1; if(precount > 15) precount = 0;
					break;
				case KEY_9:
					synccount += 1; if(synccount > 1) synccount = 0;
					break;
				
					
				
				case KEY_UP:
					if(tone2Gain < 90) tone2Gain += 10;
					break;
				case KEY_DOWN:
					if(tone2Gain > 1) tone2Gain -= 10;
					break;
				
				case KEY_F:
				case KEY_MENU:
					sendfskmsg();
					break;
						
				case KEY_EXIT:
					GUI_SelectNextDisplay(DISPLAY_MAIN);
					gKeyReading1 = KEY_INVALID;
					RADIO_SetupRegisters(true);
					break;
				
				
				default: 
				
					break;
			}
		}
	}
	initFsk();//
	gUpdateDisplay = true;
}


#endif

