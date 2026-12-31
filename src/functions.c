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
#include <string.h>
#if defined(ENABLE_FMRADIO)
#include "app/fm.h"
#endif
#include "dcs.h"
#if defined(ENABLE_FMRADIO)
#include "driver/bk1080.h"
#endif
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "functions.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#include "ui/status.h"
#include "ui/ui.h"


#include "driver/systick.h"
#include "driver/keyboard.h"







FUNCTION_Type_t gCurrentFunction;

void FUNCTION_Init(void) {
    gCurrentCodeType = gSelectedCodeType;
    if (gCssScanMode == CSS_SCAN_MODE_OFF) {
      if (gRxVfo->ModulationType) {
        gCurrentCodeType = CODE_TYPE_OFF;
      } else {
        gCurrentCodeType = gRxVfo->pRX->CodeType;
      }
    }

#ifdef ENABLE_PTT_ID
  gDTMF_RequestPending = false;
  gDTMF_WriteIndex = 0;
  memset(gDTMF_Received, 0, sizeof(gDTMF_Received));
#endif
  g_CxCSS_TAIL_Found = false;
  g_CDCSS_Lost = false;
  g_CTCSS_Lost = false;
  g_VOX_Lost = false;
  g_SquelchLost = false;
  gTailNoteEliminationCountdown = 0;
  gFlagTteComplete = false;
  gFoundCTCSS = false;
  gFoundCDCSS = false;
  gFoundCTCSSCountdown = 0;
  gFoundCDCSSCountdown = 0;
  gEndOfRxDetectedMaybe = false;
}

void FUNCTION_Select(FUNCTION_Type_t Function) {
  FUNCTION_Type_t PreviousFunction;
  bool bWasPowerSave;

  PreviousFunction = gCurrentFunction;
  bWasPowerSave = (PreviousFunction == FUNCTION_POWER_SAVE);
  gCurrentFunction = Function;

  if (bWasPowerSave) {
    if (Function != FUNCTION_POWER_SAVE) {
		///Wake??
		
      BK4819_EnableRX();
      UI_DisplayStatus();
    }
  }

  switch (Function) {
  case FUNCTION_FOREGROUND:
  
	
	
	xtal_set(gCurrentXtal);
	BK4819_SetAGC(gRxVfo->ModulationType, gRxVfo->ConfigRX.Frequency);
			
  
#ifdef ENABLE_PTT_ID
    if (gDTMF_ReplyState != DTMF_REPLY_NONE) {
      RADIO_PrepareCssTX();
    }
#endif
    if (PreviousFunction == FUNCTION_TRANSMIT) {
    } 
	else if (PreviousFunction != FUNCTION_RECEIVE) {
		return;
      break;
    }
	
#if defined(ENABLE_FMRADIO)
    if (gFmRadioMode) {
      gFM_RestoreCountdown = 63;//
    }
#endif
#ifdef ENABLE_PTT_ID
    if (gDTMF_CallState == DTMF_CALL_STATE_CALL_OUT ||
        gDTMF_CallState == DTMF_CALL_STATE_RECEIVED) {
      gDTMF_AUTO_RESET_TIME = 1 + (gEeprom.DTMF_AUTO_RESET_TIME * 2);
    }
#endif
    return;

  case FUNCTION_INCOMING:
  
  BK4819_SetAGC(gRxVfo->ModulationType, gRxVfo->ConfigRX.Frequency);
  
  
	
	if(PreviousFunction == FUNCTION_POWER_SAVE){	
		gBatterySaveCountdown = 5;
		if(gRxVfo->pRX->CodeType) gBatterySaveCountdown = (gRxVfo->pRX->CodeType == CODE_TYPE_CONTINUOUS_TONE) ? 30 : 50;
	} // time to back powersave if subtone not detect
	
	return;
	break;

  case FUNCTION_MONITOR:
  
  break;
  
  case FUNCTION_RECEIVE:
  

	
    break;

  case FUNCTION_POWER_SAVE:

    GUI_SelectNextDisplay(DISPLAY_MAIN);
	gBatterySaveCountdownExpired = true;
    gUpdateStatus = true;
	
    return;

  case FUNCTION_TRANSMIT:
#if defined(ENABLE_FMRADIO)
    if (gFmRadioMode) {
	  BK1080_Init(gEeprom.FM_FrequencyPlaying, false);
    }
#endif

    GUI_DisplayScreen();
    RADIO_enableTX();
	
	if(gScreenToDisplay == DISPLAY_MENU) gUpdateDisplay = true; //для применения настроек налету
	
	if(gWasFKeyPressed && frand){BK4819_EnterTxMute(); }	

#ifdef ENABLE_PTT_ID
    DTMF_Reply();
#endif

#if defined(ENABLE_TX1750)
    if (gAlarmState != ALARM_STATE_OFF) {
      if (gAlarmState == ALARM_STATE_TX1750) {
		BK4819_TransmitTone(1750);
      }
      SYSTEM_DelayMs(2);
      GPIO_EnableAudioPath();
      break;
    }
#endif
#ifdef ENABLE_SCRAMBLER
    if (gCurrentVfo->SCRAMBLING_TYPE && gSetting_ScrambleEnable) {
      BK4819_EnableScramble(gCurrentVfo->SCRAMBLING_TYPE - 1U);
    } else {
      BK4819_DisableScramble();
    }
#endif
    break;
  }
  
  gBatterySaveCountdown = 2000;	
  gSchedulePowerSave = false;

#if defined(ENABLE_FMRADIO)
  gFM_RestoreCountdown = 0;
#endif
}


