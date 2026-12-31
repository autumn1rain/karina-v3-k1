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

#include <string.h>
#if !defined(ENABLE_OVERLAY)
#include "py32f0xx.h"
#endif
#include "board.h"
#include "driver/backlight.h"
#include "driver/gpio.h"
#include "driver/keyboard.h"
#include "frequencies.h"
#include "misc.h"
#include "settings.h"
#include "app/dtmf.h"
#include "app/generic.h"

#include "app/scanner.h"
#include "ui/inputbox.h"
#include "ui/menu.h"
#include "ui/ui.h"

#include "driver/py25q16.h"
#include "driver/eeprom.h"
#include "app/spectrum_api.h"
#include "radio.h"





#ifdef ENABLE_MENU_CSS_SCAN
void MENU_StartCssScan(int8_t Direction) {
  gCssScanMode = CSS_SCAN_MODE_SCANNING;
  gMenuScrollDirection = Direction;
  RADIO_SelectVfos();
  MENU_SelectNextCode();
  ScanPauseDelayIn10msec = 50;
  gScheduleScanListen = false;
}

void MENU_StopCssScan(void) {
  gCssScanMode = CSS_SCAN_MODE_OFF;
  RADIO_SetupRegisters(true);
}
#endif

int MENU_GetLimits(uint8_t Cursor, uint8_t *pMin, uint8_t *pMax) {
  switch (Cursor) {
  case MENU_SQL:
  case MENU_SQL_B:
    *pMin = 0;
    *pMax = 9;
    break;
  case MENU_STEP:
    *pMin = 0;
    *pMax = (ARRAY_SIZE(StepFrequencyTable) - 1);
    break;
#ifdef ENABLE_LOOT_FREQ
  case MENU_S_LOOT:
	*pMin = 0;
	*pMax = ARRAY_SIZE(s_loot_table) - 1;
    break;
#endif
  case MENU_ABR:
    *pMin = 0;
    *pMax = 15;
    break;
  case MENU_F_LOCK:
  case MENU_SFT_D:
    *pMin = 0;
    *pMax = 4;
    break;
  case MENU_TDR:
  case MENU_RX3K:
  case MENU_TX3K:
  case MENU_MDF:
    *pMin = 0;
    *pMax = 3;
    break;	
  case MENU_PWR:
    *pMin = 0;
	*pMax = 200;
    break;
  case MENU_AMLVL:
    *pMin = 80;
    *pMax = 130;
    break;	
  case MENU_TXP:
  case MENU_SC_REV:

#ifdef ENABLE_MEMPRESET
	case MENU_PRESET:
#endif

  case MENU_ALL_TX:
    *pMin = 0;
    *pMax = 2;
    break;
  case MENU_F_CORR:
	*pMin = 0;
    *pMax = 255;
    break;
  case MENU_R_DCS:
  case MENU_T_DCS:
    *pMin = 0;
    *pMax = 208;
    break;
  case MENU_ROGER:
  case MENU_R_CTCS:
  case MENU_T_CTCS:
    *pMin = 0;
    *pMax = ARRAY_SIZE(CTCSS_Options);
    break;
  case MENU_BCL:
  case MENU_BEEP:
#ifdef ENABLE_SCANLIST_MENU
  case MENU_S_ADD1:
  case MENU_S_ADD2:
#endif
  case MENU_STE:
  #ifdef ENABLE_PTT_ID
  case MENU_D_DCD:
  #endif
  case MENU_RESET:
#ifdef ENABLE_MENU_TXB
  case MENU_350TX:
  case MENU_200TX:
  case MENU_500TX:
#endif

  case MENU_Sat:
  case MENU_AMFIX:
  case MENU_LNA:
	
	
  case MENU_W_N:
    *pMin = 0;
    *pMax = 1;
    break;
	

	
#ifdef ENABLE_CALIB_SQL
	case MENU_rOpen:
	case MENU_rClose:
	case MENU_nOpen:
	case MENU_nClose:
	case MENU_gClose:
	case MENU_gOpen:
	*pMin = 0;
    *pMax = 255;
	break;
#endif
	
#ifdef ENABLE_EMB_MENU
	case MENU_a:
	case MENU_b:
	case MENU_c:
	case MENU_d:
	case MENU_e:
	*pMin = 0;
    *pMax = 255;
	break;
#endif
	

	case MENU_RENAME:
	*pMin = 32;
    *pMax = 90;
    break;
	
  case MENU_AM:
    *pMin = 0;
    *pMax = ARRAY_SIZE(modulationTypeOptions) - 1;
    break;
#ifdef ENABLE_SCRAMBLER
  case MENU_SCR:
	*pMin = 0;
    *pMax = 20;
    break;
#endif
#ifdef ENABLE_VOX
  case MENU_VOX:
#endif
  case MENU_TOT:
    *pMin = 0;
    *pMax = 10;
    break;
  case MENU_MEM_CH:
  case MENU_DEL_CH:
    *pMin = 0;
    *pMax = 199;
    break;
  case MENU_SAVE:
  case MENU_MIC:
    *pMin = 0;
    *pMax = 5;
    break;
  case MENU_S_LIST:
    *pMin = 1;		
	*pMax = 3;
    break;
#ifdef ENABLE_PTT_ID
  case MENU_D_RSP:
  case MENU_PTT_ID:
    *pMin = 0;
    *pMax = 3;
    break;
//2  case MENU_D_HOLD:
//2    *pMin = 5;
//2    *pMax = 60;
//2    break;
//3  case MENU_D_PRE:
//3    *pMin = 3;
//3    *pMax = 99;
//3    break;
  case MENU_D_LIST:
    *pMin = 1;
    *pMax = 16;
    break;
#endif
  default:
    return -1;
  }

  return 0;
}

void MENU_AcceptSetting(void) {
  uint8_t Min, Max;
  uint8_t Code;
  FREQ_Config_t *pConfig = &gTxVfo->ConfigRX;

  if (!MENU_GetLimits(gMenuCursor, &Min, &Max)) {
    if (gSubMenuSelection < Min) {
      gSubMenuSelection = Min;
    } else if (gSubMenuSelection > Max) {
      gSubMenuSelection = Max;
    }
  }

#ifdef ENABLE_MEMPRESET
	uint8_t template8[8];
#endif

#ifdef ENABLE_CALIB_SQL
		uint16_t Base;
		FREQUENCY_Band_t Band;
		
#endif

	uint32_t block; uint32_t phys;
	
  switch (gMenuCursor) {
  case MENU_SQL:
	gEeprom.SQUELCH_LEVEL[0] = gSubMenuSelection;
  case MENU_SQL_B:
	gEeprom.SQUELCH_LEVEL[1] = gSubMenuSelection;
	
    gRequestSaveSettings = true;
	RADIO_ConfigureSquelchAndOutputPower(&gEeprom.VfoInfo[0]);
	RADIO_ConfigureSquelchAndOutputPower(&gEeprom.VfoInfo[1]);
	RADIO_SetupRegisters(true);
    return;
	
#ifdef ENABLE_LOOT_FREQ
  case MENU_S_LOOT:	

	if(s_loot_table[gSubMenuSelection]){
		
		
		const uint32_t freq = s_loot_table[gSubMenuSelection];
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
		gTxVfo->ConfigTX.CodeType = s_loot_codetype[gSubMenuSelection];
		gTxVfo->ConfigTX.Code = s_loot_code[gSubMenuSelection];

		gUpdateDisplay = true;
		RADIO_SetupRegisters(true);

	}
    return;
#endif

  case MENU_STEP:
      gTxVfo->STEP_SETTING = gSubMenuSelection;
      gRequestSaveChannel = 1;
      return;
    gSubMenuSelection = gTxVfo->STEP_SETTING;
    return;

  case MENU_TXP:
    gTxVfo->OUTPUT_POWER = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;

  case MENU_T_DCS:
    pConfig = &gTxVfo->ConfigTX;
    // Fallthrough
  case MENU_R_DCS:
    if (gSubMenuSelection == 0) {
      if (pConfig->CodeType != CODE_TYPE_DIGITAL &&
          pConfig->CodeType != CODE_TYPE_REVERSE_DIGITAL) {
        gRequestSaveChannel = 1;
        return;
      }
      Code = 0;
      pConfig->CodeType = CODE_TYPE_OFF;
    } else if (gSubMenuSelection < 105) {
      pConfig->CodeType = CODE_TYPE_DIGITAL;
      Code = gSubMenuSelection - 1;
    } else {
      pConfig->CodeType = CODE_TYPE_REVERSE_DIGITAL;
      Code = gSubMenuSelection - 105;
    }
    pConfig->Code = Code;
    gRequestSaveChannel = 1;
    return;

  case MENU_T_CTCS:
    pConfig = &gTxVfo->ConfigTX;
    // Fallthrough
  case MENU_R_CTCS:
    if (gSubMenuSelection == 0) {
      if (pConfig->CodeType != CODE_TYPE_CONTINUOUS_TONE) {
        gRequestSaveChannel = 1;
        return;
      }
      Code = 0;
      pConfig->CodeType = CODE_TYPE_OFF;
    } else {
      pConfig->CodeType = CODE_TYPE_CONTINUOUS_TONE;
      Code = gSubMenuSelection - 1;
    }
    pConfig->Code = Code;
    gRequestSaveChannel = 1;
    return;

  case MENU_SFT_D:
    gTxVfo->FREQUENCY_DEVIATION_SETTING = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;

  case MENU_OFFSET:
    gTxVfo->FREQUENCY_OF_DEVIATION = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;

  case MENU_W_N:
    gTxVfo->CHANNEL_BANDWIDTH = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;

#ifdef ENABLE_SCRAMBLER
  case MENU_SCR:
    gTxVfo->SCRAMBLING_TYPE = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;
#endif

  case MENU_BCL:
    gTxVfo->BUSY_CHANNEL_LOCK = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;

  case MENU_MEM_CH:
    gTxVfo->CHANNEL_SAVE = gSubMenuSelection;
    gRequestSaveChannel = 2;
#ifndef ENABLE_KEEPNAMEONSAVE
    gEeprom.MrChannel[0] = gSubMenuSelection;
#else
    gEeprom.MrChannel[gEeprom.TX_VFO] = gSubMenuSelection;
#endif
	
	reloadNames = true;
    return;

  case MENU_SAVE:
    gEeprom.BATTERY_SAVE = gSubMenuSelection;
    break;

#ifdef ENABLE_VOX
  case MENU_VOX:
    gEeprom.VOX_SWITCH = gSubMenuSelection != 0;
    if (gEeprom.VOX_SWITCH) {
      gEeprom.VOX_LEVEL = gSubMenuSelection - 1;
    }
	gRequestReloadCalibration = true;
	
    gFlagReconfigureVfos = true;
    gRequestSaveSettings = true;
    gUpdateStatus = true;
    return;
#endif

  case MENU_ABR:
	if(gSubMenuSelection < 8){
		gEeprom.BACKLIGHT = gSubMenuSelection;
		}else{
		gEeprom.BRI = gSubMenuSelection & 0b111;
	}
	if (gSubMenuSelection == 0) {
		  BACKLIGHT_TurnOff();
		  
	} 
	else { BACKLIGHT_TurnOn(); }
	
    break;

  case MENU_TDR:
    gEeprom.DUAL_WATCH = gSubMenuSelection;
    gFlagReconfigureVfos = true;
    gRequestSaveSettings = true;
    gUpdateStatus = true;
    return;

  case MENU_BEEP:
    gEeprom.BEEP_CONTROL = gSubMenuSelection;
    break;

  case MENU_TOT:
    gEeprom.TX_TIMEOUT_TIMER = gSubMenuSelection;
    break;

  case MENU_SC_REV:
    gEeprom.SCAN_RESUME_MODE = gSubMenuSelection;
    break;

  case MENU_MDF:
    gEeprom.CHANNEL_DISPLAY_MODE = gSubMenuSelection;
    break;


    break;
	
#ifdef ENABLE_SCANLIST_MENU
  case MENU_S_ADD1:
    gTxVfo->SCANLIST1_PARTICIPATION = gSubMenuSelection;
    SETTINGS_UpdateChannel(gTxVfo->CHANNEL_SAVE, gTxVfo, true);
    gVfoConfigureMode = VFO_CONFIGURE;
    gFlagResetVfos = true;
    return;

  case MENU_S_ADD2:
    gTxVfo->SCANLIST2_PARTICIPATION = gSubMenuSelection;
    SETTINGS_UpdateChannel(gTxVfo->CHANNEL_SAVE, gTxVfo, true);
    gVfoConfigureMode = VFO_CONFIGURE;
    gFlagResetVfos = true;
    return;
#endif

  case MENU_STE:
    gEeprom.TAIL_NOTE_ELIMINATION = gSubMenuSelection;
    break;



  case MENU_MIC:
    gEeprom.MIC_SENSITIVITY = gSubMenuSelection;
	gRequestReloadCalibration = true;
    gRequestSaveSettings = true;
    gFlagReconfigureVfos = true;
    return;



  case MENU_S_LIST:
    gEeprom.SCAN_LIST_DEFAULT = gSubMenuSelection - 1;
    break;


#ifdef ENABLE_PTT_ID
  case MENU_D_RSP:
    gEeprom.DTMF_DECODE_RESPONSE = gSubMenuSelection;
    break;


  case MENU_PTT_ID:
    gTxVfo->DTMF_PTT_ID_TX_MODE = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;

  case MENU_D_DCD:
    gTxVfo->DTMF_DECODING_ENABLE = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;

  case MENU_D_LIST:
    gDTMFChosenContact = gSubMenuSelection - 1;
    if (gIsDtmfContactValid) {
      GUI_SelectNextDisplay(DISPLAY_MAIN);
      gDTMF_InputMode = true;
      gDTMF_InputIndex = 3;
      memcpy(gDTMF_InputBox, gDTMF_ID, 4);
      gRequestDisplayScreen = DISPLAY_INVALID;
    }
    return;
#endif


  case MENU_ROGER:
    gEeprom.ROGER = gSubMenuSelection;
	

	
    break;

  case MENU_AM:
    gTxVfo->AM_CHANNEL_MODE = gSubMenuSelection;
    gRequestSaveChannel = 1;
    return;

  case MENU_DEL_CH:
    SETTINGS_UpdateChannel(gSubMenuSelection, NULL, false);
    gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
    gFlagResetVfos = true;
    return;

  case MENU_RESET:
    BOARD_FactoryReset(gSubMenuSelection);
    return;
#ifdef ENABLE_MENU_TXB
  case MENU_350TX:
    gSetting_350TX = gSubMenuSelection;
    break;
#endif
  case MENU_F_LOCK:
    gSetting_F_LOCK = gSubMenuSelection;
    break;
#ifdef ENABLE_MENU_TXB
  case MENU_200TX:
    gSetting_200TX = gSubMenuSelection;
    break;

  case MENU_500TX:
    gSetting_500TX = gSubMenuSelection;
    break;
#endif
  case MENU_ALL_TX:
    gSetting_ALL_TX = gSubMenuSelection;
    gRequestSaveSettings = true;
    gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
    gFlagResetVfos = true;
    return;

	
	case MENU_F_CORR:
	gEeprom.BK4819_XTAL_FREQ_LOW = (int8_t)gSubMenuSelection;
	phys = remap(0x1F88, &block);
	PY25Q16_WriteBuffer_WL(phys, &gEeprom.BK4819_XTAL_FREQ_LOW, 2, block, false);
	gRequestReloadCalibration = true;
	break;

#ifdef ENABLE_MEMPRESET
	case MENU_PRESET:
		template8[0] = gSubMenuSelection;
		memshift = 0;//always write to 0 preset
		EEPROM_WriteBuffer(MEMSHIFTADDR, &template8);
		NVIC_SystemReset();
	break;
#endif

#ifdef ENABLE_CALIB_SQL
	case MENU_rOpen:
	case MENU_rClose:
	case MENU_nOpen:
	case MENU_nClose:
	case MENU_gClose:
	case MENU_gOpen:
		Band = FREQUENCY_GetBand(gTxVfo->pRX->Frequency);
		if (Band < BAND4_174MHz) {
		Base = 0x1E60;
		} else {
		Base = 0x1E00;
		}
		Base += gEeprom.SQUELCH_LEVEL[0];
		Base += (gMenuCursor - MENU_rOpen) * 16;
		
		phys = remap(Base, &block);
		PY25Q16_WriteBuffer_WL(phys, &gSubMenuSelection, 1, block, false);
		break;
	
#endif

#ifdef ENABLE_EMB_MENU
	case MENU_a: a = gSubMenuSelection; return;
	case MENU_b: b = gSubMenuSelection; return;
	case MENU_c: c = gSubMenuSelection; return;
	case MENU_d: d = gSubMenuSelection; return;
	case MENU_e: e = gSubMenuSelection; return;
#endif
#ifdef ENABLE_MENU_CALIB

#endif
	case MENU_RENAME: gRequestSaveChannel = 2; return;
	
	case MENU_Sat:
    gEeprom.Sat = gSubMenuSelection;
	gRequestSaveSettings = true;
    return;
	case MENU_AMFIX:
    gEeprom.AMFIX = gSubMenuSelection;
	gRequestSaveSettings = true;
    return;
	case MENU_RX3K:
    gEeprom.RX3K_i = gSubMenuSelection;
	gRequestSaveSettings = true;
	gRequestReloadCalibration = true;
    return;
	
	case MENU_TX3K:
    gEeprom.TX3K = TX3K[gSubMenuSelection];
	gEeprom.TX3K_i = gSubMenuSelection;
	gRequestSaveSettings = true;
	gRequestReloadCalibration = true;
    return;
	case MENU_LNA:
    gEeprom.LNA = gSubMenuSelection;
	gRequestSaveSettings = true;
	gEeprom.REG13 = UHF_LNA;//
	manAGC = false;
    return;
		
	case MENU_PWR:
    gCurrentVfo->TXP_CalculatedSetting = gSubMenuSelection;
	WritePowerSettings();
    return;

  default:
    return;
  }



  gRequestSaveSettings = true;
}

#ifdef ENABLE_MENU_CSS_SCAN
void MENU_SelectNextCode(void) {
  uint8_t UpperLimit;

  if (gMenuCursor == MENU_R_DCS) {
    UpperLimit = 208;
  } else if (gMenuCursor == MENU_R_CTCS) {
    UpperLimit = 50;
  } else {
    return;
  }

  gSubMenuSelection = NUMBER_AddWithWraparound(
      gSubMenuSelection, gMenuScrollDirection, 1, UpperLimit);
  if (gMenuCursor == MENU_R_DCS) {
    if (gSubMenuSelection > 104) {
      gSelectedCodeType = CODE_TYPE_REVERSE_DIGITAL;
      gSelectedCode = gSubMenuSelection - 105;
    } else {
      gSelectedCodeType = CODE_TYPE_DIGITAL;
      gSelectedCode = gSubMenuSelection - 1;
    }

  } else {
    gSelectedCodeType = CODE_TYPE_CONTINUOUS_TONE;
    gSelectedCode = gSubMenuSelection - 1;
  }

  RADIO_SetupRegisters(true);

  if (gSelectedCodeType == CODE_TYPE_CONTINUOUS_TONE) {
    ScanPauseDelayIn10msec = 20;
  } else {
    ScanPauseDelayIn10msec = 30;
  }

  gUpdateDisplay = true;
}
#endif

static void MENU_ClampSelection(int8_t Direction) {
  uint8_t Min, Max;

  if (!MENU_GetLimits(gMenuCursor, &Min, &Max)) {
    uint8_t Selection = gSubMenuSelection;

    if (Selection < Min) {
      Selection = Min;
    } else if (Selection > Max) {
      Selection = Max;
    }
    gSubMenuSelection =
        NUMBER_AddWithWraparound(Selection, Direction, Min, Max);
  }
}

void MENU_ShowCurrentSetting(void) {
  switch (gMenuCursor) {
  case MENU_SQL:
    gSubMenuSelection = gEeprom.SQUELCH_LEVEL[0];
    break;
  case MENU_SQL_B:
    gSubMenuSelection = gEeprom.SQUELCH_LEVEL[1];
    break;
	
#ifdef ENABLE_LOOT_FREQ
  case MENU_S_LOOT:
	gSubMenuSelection = 0;
	break;
#endif

  case MENU_STEP:
    gSubMenuSelection = gTxVfo->STEP_SETTING;
    break;

  case MENU_TXP:
    gSubMenuSelection = gTxVfo->OUTPUT_POWER;
    break;

  case MENU_R_DCS:
    switch (gTxVfo->ConfigRX.CodeType) {
    case CODE_TYPE_DIGITAL:
      gSubMenuSelection = gTxVfo->ConfigRX.Code + 1;
      break;
    case CODE_TYPE_REVERSE_DIGITAL:
      gSubMenuSelection = gTxVfo->ConfigRX.Code + 105;
      break;
    default:
      gSubMenuSelection = 0;
      break;
    }
    break;

  case MENU_RESET:
    gSubMenuSelection = 0;
    break;

  case MENU_R_CTCS:
    if (gTxVfo->ConfigRX.CodeType == CODE_TYPE_CONTINUOUS_TONE) {
      gSubMenuSelection = gTxVfo->ConfigRX.Code + 1;
    } else {
      gSubMenuSelection = 0;
    }
    break;

  case MENU_T_DCS:
    switch (gTxVfo->ConfigTX.CodeType) {
    case CODE_TYPE_DIGITAL:
      gSubMenuSelection = gTxVfo->ConfigTX.Code + 1;
      break;
    case CODE_TYPE_REVERSE_DIGITAL:
      gSubMenuSelection = gTxVfo->ConfigTX.Code + 105;
      break;
    default:
      gSubMenuSelection = 0;
      break;
    }
    break;

  case MENU_T_CTCS:
    if (gTxVfo->ConfigTX.CodeType == CODE_TYPE_CONTINUOUS_TONE) {
      gSubMenuSelection = gTxVfo->ConfigTX.Code + 1;
    } else {
      gSubMenuSelection = 0;
    }
    break;

  case MENU_SFT_D:
    gSubMenuSelection = gTxVfo->FREQUENCY_DEVIATION_SETTING;
    break;

  case MENU_OFFSET:
    gSubMenuSelection = gTxVfo->FREQUENCY_OF_DEVIATION;
    break;

  case MENU_W_N:
    gSubMenuSelection = gTxVfo->CHANNEL_BANDWIDTH;
    break;

#ifdef ENABLE_SCRAMBLER
  case MENU_SCR:
    gSubMenuSelection = gTxVfo->SCRAMBLING_TYPE;
    break;
#endif

  case MENU_BCL:
    gSubMenuSelection = gTxVfo->BUSY_CHANNEL_LOCK;
    break;

  case MENU_MEM_CH:
#ifndef ENABLE_KEEPNAMEONSAVE
    gSubMenuSelection = gEeprom.MrChannel[0];
#else
    gSubMenuSelection = gEeprom.MrChannel[gEeprom.TX_VFO];
#endif
    break;

  case MENU_SAVE:
    gSubMenuSelection = gEeprom.BATTERY_SAVE;
    break;

#ifdef ENABLE_VOX
  case MENU_VOX:
    if (gEeprom.VOX_SWITCH) {
      gSubMenuSelection = gEeprom.VOX_LEVEL + 1;
    } else {
      gSubMenuSelection = 0;
    }
    break;
#endif

  case MENU_ABR:
    gSubMenuSelection = gEeprom.BACKLIGHT;
    break;

  case MENU_TDR:
    gSubMenuSelection = gEeprom.DUAL_WATCH;
    break;

  case MENU_BEEP:
    gSubMenuSelection = gEeprom.BEEP_CONTROL;
    break;

  case MENU_TOT:
    gSubMenuSelection = gEeprom.TX_TIMEOUT_TIMER;
    break;

  case MENU_SC_REV:
    gSubMenuSelection = gEeprom.SCAN_RESUME_MODE;
    break;

  case MENU_MDF:
    gSubMenuSelection = gEeprom.CHANNEL_DISPLAY_MODE;
    break;

#ifdef ENABLE_SCANLIST_MENU
  case MENU_S_ADD1:
    gSubMenuSelection = gTxVfo->SCANLIST1_PARTICIPATION;
    break;

  case MENU_S_ADD2:
    gSubMenuSelection = gTxVfo->SCANLIST2_PARTICIPATION;
    break;
#endif

  case MENU_STE:
    gSubMenuSelection = gEeprom.TAIL_NOTE_ELIMINATION;
    break;

//  case MENU_RP_STE:
//    gSubMenuSelection = gEeprom.REPEATER_TAIL_TONE_ELIMINATION;
//    break;

  case MENU_MIC:
    gSubMenuSelection = gEeprom.MIC_SENSITIVITY;
    break;

//  case MENU_1_CALL:
//    gSubMenuSelection = gEeprom.CHAN_1_CALL;
//    break;

  case MENU_S_LIST:
    gSubMenuSelection = gEeprom.SCAN_LIST_DEFAULT + 1;
    break;

//  case MENU_SLIST1:
//    gSubMenuSelection = RADIO_FindNextChannel(0, 1, true, 0);
//    break;

//  case MENU_SLIST2:
//    gSubMenuSelection = RADIO_FindNextChannel(0, 1, true, 1);
//    break;

#ifdef ENABLE_PTT_ID
  case MENU_D_ST:
    gSubMenuSelection = gEeprom.DTMF_SIDE_TONE;
    break;

  case MENU_D_RSP:
    gSubMenuSelection = gEeprom.DTMF_DECODE_RESPONSE;
    break;

  case MENU_D_HOLD:
    gSubMenuSelection = gEeprom.DTMF_AUTO_RESET_TIME;
    break;

  case MENU_D_PRE:
    gSubMenuSelection = gEeprom.DTMF_PRELOAD_TIME / 10;
    break;

  case MENU_PTT_ID:
    gSubMenuSelection = gTxVfo->DTMF_PTT_ID_TX_MODE;
    break;

  case MENU_D_DCD:
    gSubMenuSelection = gTxVfo->DTMF_DECODING_ENABLE;
    break;

  case MENU_D_LIST:
    gSubMenuSelection = gDTMFChosenContact + 1;
    break;
#endif

  case MENU_ROGER:
    gSubMenuSelection = gEeprom.ROGER;
    break;

  case MENU_AM:
    gSubMenuSelection = gTxVfo->AM_CHANNEL_MODE;
    break;

  case MENU_DEL_CH:
#ifndef ENABLE_KEEPNAMEONSAVE
    gSubMenuSelection =
        RADIO_FindNextChannel(gEeprom.MrChannel[0], 1, false, 1);
#else
    gSubMenuSelection = RADIO_FindNextChannel(
        gEeprom.MrChannel[gEeprom.TX_VFO], 1, false, 1);
#endif
    break;
#ifdef ENABLE_MENU_TXB
  case MENU_350TX:
    gSubMenuSelection = gSetting_350TX;
    break;
#endif
  case MENU_F_LOCK:
    gSubMenuSelection = gSetting_F_LOCK;
    break;
#ifdef ENABLE_MENU_TXB
  case MENU_200TX:
    gSubMenuSelection = gSetting_200TX;
    break;

  case MENU_500TX:
    gSubMenuSelection = gSetting_500TX;
    break;
#endif
  case MENU_ALL_TX:
    gSubMenuSelection = gSetting_ALL_TX;
    break;
	
  case MENU_F_CORR:
	gSubMenuSelection = (uint8_t)((uint16_t)gEeprom.BK4819_XTAL_FREQ_LOW);
	break;

		
#ifdef ENABLE_MEMPRESET
	case MENU_PRESET: gSubMenuSelection = memshift; break;
#endif
	
#ifdef ENABLE_CALIB_SQL
	case MENU_rOpen: gSubMenuSelection = gTxVfo->SquelchOpenRSSIThresh; break;
	case MENU_rClose: gSubMenuSelection = gTxVfo->SquelchCloseRSSIThresh; break;
	case MENU_nOpen: gSubMenuSelection = gTxVfo->SquelchOpenNoiseThresh; break;
	case MENU_nClose: gSubMenuSelection = gTxVfo->SquelchCloseNoiseThresh; break;
	case MENU_gClose: gSubMenuSelection = gTxVfo->SquelchCloseGlitchThresh; break;
	case MENU_gOpen: gSubMenuSelection = gTxVfo->SquelchOpenGlitchThresh; break;
#endif
	
#ifdef ENABLE_EMB_MENU
	case MENU_a: gSubMenuSelection = a; break;
	case MENU_b: gSubMenuSelection = b; break;
	case MENU_c: gSubMenuSelection = c; break;
	case MENU_d: gSubMenuSelection = d; break;
	case MENU_e: gSubMenuSelection = e; break;
#endif
#ifdef ENABLE_MENU_CALIB

#endif
	case MENU_RENAME:
		gSubSubMenuSelection = 0;
		gSubMenuSelection = gEeprom.VfoInfo[gEeprom.TX_VFO].Name[gSubSubMenuSelection];
		break;
	
	case MENU_Sat:
    gSubMenuSelection = gEeprom.Sat;
    break;
	case MENU_AMFIX:
    gSubMenuSelection = gEeprom.AMFIX;
    break;
	case MENU_RX3K:
    gSubMenuSelection = gEeprom.RX3K_i;
    break;
	case MENU_TX3K:
    gSubMenuSelection = gEeprom.TX3K_i;
    break;
	case MENU_PWR:
    gSubMenuSelection = gCurrentVfo->TXP_CalculatedSetting;
    return;
	case MENU_AMLVL:
	gSubMenuSelection = (160 - (desired_rssi / 2));
    return;
	case MENU_LNA:
    gSubMenuSelection = gEeprom.LNA;
    break;
  }
}

//

static void MENU_Key_DIGITS(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld) {
  uint16_t Value = 0;

  if (bKeyHeld) {
    return;
  }
  if (!bKeyPressed) {
    return;
  }

 // gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
  INPUTBOX_Append(Key);
  gRequestDisplayScreen = DISPLAY_MENU;
  if (!gIsInSubMenu) {
    switch (gInputBoxIndex) {
    case 1:
      Value = gInputBox[0];
      if (Value && Value <= gMenuListCount) {
        gMenuCursor = Value - 1;
        gFlagRefreshSetting = true;
        return;
      }
      break;
    case 2:
      gInputBoxIndex = 0;
      Value = (gInputBox[0] * 10) + gInputBox[1];
      if (Value && Value <= gMenuListCount) {
        gMenuCursor = Value - 1;
        gFlagRefreshSetting = true;
        return;
      }
      break;
    }
    gInputBoxIndex = 0;
  } else {
    if (gMenuCursor == MENU_OFFSET) {
      uint32_t Frequency;

      if (gInputBoxIndex < 6) {
        return;
      }
      gInputBoxIndex = 0;
      NUMBER_Get(gInputBox, &Frequency);
      gSubMenuSelection =
          FREQUENCY_FloorToStep(Frequency, gTxVfo->StepFrequency, 0);
      return;
    }
    if (gMenuCursor == MENU_MEM_CH || gMenuCursor == MENU_DEL_CH 
	) {
      if (gInputBoxIndex < 3) {
        gRequestDisplayScreen = DISPLAY_MENU;
        return;
      }
      gInputBoxIndex = 0;
      Value = ((gInputBox[0] * 100) + (gInputBox[1] * 10) + gInputBox[2]) - 1;
      if (IS_MR_CHANNEL(Value)) {
        gSubMenuSelection = Value;
        return;
      }
    } else {
      uint8_t Min, Max;

      if (!MENU_GetLimits(gMenuCursor, &Min, &Max)) {
        uint8_t Offset;

        if (Max < 100) {
          if (Max < 10) {
            Offset = 1;
          } else {
            Offset = 2;
          }
        } else {
          Offset = 3;
        }
        switch (gInputBoxIndex) {
        case 1:
          Value = gInputBox[0];
          break;
        case 2:
          Value = (gInputBox[0] * 10) + gInputBox[1];
          break;
        case 3:
          Value = (gInputBox[0] * 100) + (gInputBox[1] * 10) + gInputBox[2];
          break;
        }
        if (Offset == gInputBoxIndex) {
          gInputBoxIndex = 0;
        }
        if (Value <= Max) {
          gSubMenuSelection = Value;
          return;
        }
      } else {
        gInputBoxIndex = 0;
      }
    }
  }
//  gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
}

static void MENU_Key_EXIT(bool bKeyPressed, bool bKeyHeld) {
  if (!bKeyHeld && bKeyPressed) {
 //   gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
    if (gCssScanMode == CSS_SCAN_MODE_OFF) {
      if (gIsInSubMenu) {
        if (gInputBoxIndex == 0 || gMenuCursor != MENU_OFFSET) {
          gIsInSubMenu = false;
          gInputBoxIndex = 0;
          gFlagRefreshSetting = true;
          gAskForConfirmation = 0;
        } else {
          gInputBoxIndex--;
          gInputBox[gInputBoxIndex] = 10;
        }
        gRequestDisplayScreen = DISPLAY_MENU;
		
        return;
      }
      gRequestDisplayScreen = DISPLAY_MAIN;
    } else {
#ifdef ENABLE_MENU_CSS_SCAN
      MENU_StopCssScan();
#endif
      gRequestDisplayScreen = DISPLAY_MENU;
    }
    gPttWasReleased = true;
  }
}

static void MENU_Key_MENU(bool bKeyPressed, bool bKeyHeld) {
  if (!bKeyHeld && bKeyPressed) {
 //   gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
    gRequestDisplayScreen = DISPLAY_MENU;
    if (!gIsInSubMenu) {
      gAskForConfirmation = 0;
      gIsInSubMenu = true;
    } else {
      if (gMenuCursor == MENU_RESET || gMenuCursor == MENU_MEM_CH ||
          gMenuCursor == MENU_DEL_CH) {
        switch (gAskForConfirmation) {
        case 0:
          gAskForConfirmation = 1;
          break;
        case 1:
          gAskForConfirmation = 2;
          UI_DisplayMenu();
          if (gMenuCursor == MENU_RESET) {
            MENU_AcceptSetting();
            NVIC_SystemReset();
          }
          gFlagAcceptSetting = true;
          gIsInSubMenu = false;
          gAskForConfirmation = 0;
        }
      } else {
        gFlagAcceptSetting = true;
        gIsInSubMenu = false;
      }
      gCssScanMode = CSS_SCAN_MODE_OFF;
    }
    gInputBoxIndex = 0;
  }
}

static void MENU_Key_STAR(bool bKeyPressed, bool bKeyHeld) {
  if (!bKeyHeld && bKeyPressed) {
 //   gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
 
	if (gMenuCursor == MENU_RENAME) {
		++gSubSubMenuSelection;
		if(gSubSubMenuSelection > 10){  gSubSubMenuSelection = 0;  }
		gSubMenuSelection = gEeprom.VfoInfo[gEeprom.TX_VFO].Name[gSubSubMenuSelection];
		return;
	}

    RADIO_SelectVfos();
#ifdef ENABLE_MENU_CSS_SCAN
    if (//IS_NOT_NOAA_CHANNEL(gRxVfo->CHANNEL_SAVE) && 		//mod1
	!gRxVfo->ModulationType) {
      if (gMenuCursor == MENU_R_CTCS || gMenuCursor == MENU_R_DCS) {
        if (gCssScanMode == CSS_SCAN_MODE_OFF) {
          MENU_StartCssScan(1);
          gRequestDisplayScreen = DISPLAY_MENU;
        } else {
          MENU_StopCssScan();
          gRequestDisplayScreen = DISPLAY_MENU;
        }
      }
      gPttWasReleased = true;
      return;
    }
#endif
 //   gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
  }
}

static void MENU_Key_UP_DOWN(bool bKeyPressed, bool bKeyHeld,
                             int8_t Direction) {
  uint8_t VFO;
  uint8_t Channel;
  bool bCheckScanList;

  if (!bKeyHeld) {
    if (!bKeyPressed) {
      return;
    }
 //   gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
    gInputBoxIndex = 0;
  } else if (!bKeyPressed) {
    return;
  }

#ifdef ENABLE_MENU_CSS_SCAN
  if (gCssScanMode != CSS_SCAN_MODE_OFF) {
    MENU_StartCssScan(Direction);
    gPttWasReleased = true;
    gRequestDisplayScreen = DISPLAY_MENU;
    return;
  }
#endif

  if (!gIsInSubMenu) {
    gMenuCursor = NUMBER_AddWithWraparound(gMenuCursor, -Direction, 0,
                                           gMenuListCount - 1);
    gFlagRefreshSetting = true;
    gRequestDisplayScreen = DISPLAY_MENU;
    return;
  }

  if (gMenuCursor == MENU_OFFSET) {
    int32_t Offset;

    Offset = (Direction * gTxVfo->StepFrequency) + gSubMenuSelection;
    if (Offset < 99999990) {
      if (Offset < 0) {
        Offset = 99999990;
      }
    } else {
      Offset = 0;
    }
    gSubMenuSelection = FREQUENCY_FloorToStep(Offset, gTxVfo->StepFrequency, 0);
    gRequestDisplayScreen = DISPLAY_MENU;
    return;
  }

  VFO = 0;

  switch (gMenuCursor) {
  case MENU_DEL_CH:
//  case MENU_1_CALL:
//    bCheckScanList = false;
//    break;
//  case MENU_SLIST2:
//    VFO = 1;
    // Fallthrough
//  case MENU_SLIST1:
//    bCheckScanList = true;
//    break;
  default:
    MENU_ClampSelection(Direction);
    gRequestDisplayScreen = DISPLAY_MENU;
    return;
  }

  Channel = RADIO_FindNextChannel(gSubMenuSelection + Direction, Direction,
                                  bCheckScanList, VFO);
  if (Channel != 0xFF) {
    gSubMenuSelection = Channel;
  }
  gRequestDisplayScreen = DISPLAY_MENU;
}

void MENU_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld) {
  switch (Key) {
  case KEY_0:
  case KEY_1:
  case KEY_2:
  case KEY_3:
  case KEY_4:
  case KEY_5:
  case KEY_6:
  case KEY_7:
  case KEY_8:
  case KEY_9:
    MENU_Key_DIGITS(Key, bKeyPressed, bKeyHeld);
    break;
  case KEY_MENU:
    MENU_Key_MENU(bKeyPressed, bKeyHeld);
    break;
#ifdef ENABLE_HW_K1
  case KEY_UP:
    MENU_Key_UP_DOWN(bKeyPressed, bKeyHeld, 1);
    break;
  case KEY_DOWN:
    MENU_Key_UP_DOWN(bKeyPressed, bKeyHeld, -1);
    break;
#else
	case KEY_UP:
    MENU_Key_UP_DOWN(bKeyPressed, bKeyHeld, 1);
    break;
  case KEY_DOWN:
    MENU_Key_UP_DOWN(bKeyPressed, bKeyHeld, -1);
    break;
#endif
  case KEY_EXIT:
    MENU_Key_EXIT(bKeyPressed, bKeyHeld);
    break;
  case KEY_STAR:
    MENU_Key_STAR(bKeyPressed, bKeyHeld);
    break;
  case KEY_F:

    GENERIC_Key_F(bKeyPressed, bKeyHeld);
    break;
  case KEY_PTT:
    GENERIC_Key_PTT(bKeyPressed);
    break;
  default:
    if (!bKeyHeld && bKeyPressed) {
  //    gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    }
    break;
  }
}

