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

#if defined(ENABLE_FMRADIO)
#include "app/fm.h"
#endif
#include "app/scanner.h"
#include "functions.h"
#include "helper/battery.h"
#include "misc.h"
#include "settings.h"


#include "app/spectrum_api.h"
#include "driver/bk4819.h"


#define DECREMENT_AND_TRIGGER(cnt, flag)                                       \
  do {                                                                         \
    if (cnt) {                                                                 \
      if (--cnt == 0) {                                                        \
        flag = true;                                                           \
      }                                                                        \
    }                                                                          \
  } while (0)

#define DECREMENT_IF_POSITIVE(var) if (var) var--


volatile uint32_t gGlobalSysTickCounter;
	

void SystickHandler(void); 


//spectrum





void SysTick_Handler(void) {
	++gGlobalSysTickCounter;
	 

if(!isInitialized){
	

	
	if(gRxIdleMode){//slowmode
		gGlobalSysTickCounter += 7;//+10ms
		gGlobalSysTickCounter = gGlobalSysTickCounter & ~(7U);
		//1.25 to 10ms
	}
	
  
		DECREMENT_AND_TRIGGER(gBatterySave, gBatterySaveCountdownExpired);

  
	if((gGlobalSysTickCounter & 7U) == 0){//10ms //1,25ms t
	

 /////////////////////////////////////////	 
 
	if ((gGlobalSysTickCounter & 0x1FF) == 0) {//640ms //1,25ms t //sec coef 1,5625
		gNextTimeslice500ms = true;
		DECREMENT_AND_TRIGGER(gTxTimerCountdown, gTxTimeoutReached);
		DECREMENT_IF_POSITIVE(gSerialConfigCountDown_500ms);
	}


	if ((gGlobalSysTickCounter & 31U) == 0) {//40ms// 1,25ms t
		gNextTimeslice40ms = true;
	} 
	  

	if(gCurrentFunction < FUNCTION_MONITOR
//			&& !fastscancountdown
			){	//!=FUNCTION_MONITOR != FUNCTION_TRANSMIT
		if (gScanState != SCAN_OFF || gCssScanMode == CSS_SCAN_MODE_SCANNING) {
			DECREMENT_AND_TRIGGER(ScanPauseDelayIn10msec, gScheduleScanListen);
		}
	}

	if(gCurrentFunction < FUNCTION_RECEIVE
//			&& !fastscancountdown
			){	//!= FUNCTION_RECEIVE !=FUNCTION_MONITOR != FUNCTION_TRANSMIT
		if(gEeprom.DUAL_WATCH && gScanState == SCAN_OFF && gCssScanMode == CSS_SCAN_MODE_OFF){
			DECREMENT_AND_TRIGGER(gDualWatchCountdown, gScheduleDualWatch);
		}			
#if defined(ENABLE_FMRADIO)
		if (gFM_ScanState != FM_SCAN_OFF){
			DECREMENT_AND_TRIGGER(gFmPlayCountdown, gScheduleFM);
		}
#endif
	}
	

	if (gCurrentFunction <= FUNCTION_INCOMING) {	//== FUNCTION_FOREGROUND || == FUNCTION_INCOMING
		DECREMENT_AND_TRIGGER(gBatterySaveCountdown, gSchedulePowerSave);
	}

	DECREMENT_IF_POSITIVE(gFoundCDCSSCountdown);
	DECREMENT_IF_POSITIVE(gFoundCTCSSCountdown);
	DECREMENT_IF_POSITIVE(gVoxStopCountdown);
	DECREMENT_AND_TRIGGER(gTailNoteEliminationCountdown, gFlagTteComplete);
	
	gNextTimeslice = true;
	  
	  
  }//x/2
  
	  ////
	
  
  }// !SPEC
  else{

	if ((gGlobalSysTickCounter & 127U) == 0) {//160ms //1,25ms t
		gNextTimeslice500ms = true;//spec redraw
	}
	if((gGlobalSysTickCounter & 3U) == 0){//5ms //1,25ms t
		gNextTimeslice = true;//kbd
		DECREMENT_IF_POSITIVE(gVoxStopCountdown);//checkvfo
	}

  }
  
}

