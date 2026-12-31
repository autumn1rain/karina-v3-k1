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
#include "app/app.h"
#include "app/finput.h"
#include <string.h>
#if defined(ENABLE_FMRADIO)
#include "app/fm.h"
#endif
#include "app/dtmf.h"
#include "frequencies.h"
#include "app/generic.h"
#include "app/main.h"
#include "misc.h"
#include "radio.h"
#include "app/scanner.h"
#include "settings.h"
#include "ui/inputbox.h"
#include "ui/ui.h"

#include "ui/menu.h"
#include "py32f0xx.h"//c
#include "driver/bk4819.h"
#include "app/spectrum_api.h"
#include "driver/keyboard.h"
#include "ui/main.h"











		void SwitchActiveVFO() {
  uint8_t Vfo = gEeprom.TX_VFO;

	  if (gEeprom.DUAL_WATCH == DUAL_WATCH_CHAN_A) {
    gEeprom.DUAL_WATCH = DUAL_WATCH_CHAN_B;
  } else if (gEeprom.DUAL_WATCH == DUAL_WATCH_CHAN_B) {
    gEeprom.DUAL_WATCH = DUAL_WATCH_CHAN_A;
  } else {
    gEeprom.TX_VFO = (Vfo == 0);
  }
  gRequestSaveSettings = true;
  gFlagReconfigureVfos = true;
  gRequestDisplayScreen = DISPLAY_MAIN;
//  gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
}


void MAIN_ApplyFreq() {
	bool upconv = 0;
	uint32_t upfreq = 0;

   if(gTxVfo->FREQUENCY_DEVIATION_SETTING == 3){
	   tempFreq += gTxVfo->FREQUENCY_OF_DEVIATION;
	   }		//upconv
   
  if(tempFreq > FrequencyBandTable[BAND7_470MHz].upper || tempFreq < FrequencyBandTable[BAND1_50MHz].lower)  return;
  
  uint8_t Vfo = gEeprom.TX_VFO;  
  uint8_t Band = FREQUENCY_GetBand(tempFreq);


      if (gTxVfo->Band != Band) {		
		  
        gTxVfo->Band = Band;
        gEeprom.ScreenChannel[Vfo] = Band + FREQ_CHANNEL_FIRST;
        gEeprom.FreqChannel[Vfo] = gEeprom.ScreenChannel[Vfo];
        SETTINGS_SaveVfoIndices();
        RADIO_ConfigureChannel(Vfo, 2);
		
		if(upconv){
			gTxVfo->FREQUENCY_DEVIATION_SETTING = 3;
			gTxVfo->FREQUENCY_OF_DEVIATION = upfreq;
		}	//upconv
		else if(gTxVfo->FREQUENCY_DEVIATION_SETTING == 3){
			gTxVfo->FREQUENCY_DEVIATION_SETTING = 0;
		}
      }
	  
	gTxVfo->ConfigRX.Frequency = tempFreq;
	  
      gRequestSaveChannel = 1;
      FreqInput();
  
}

static void MAIN_Key_UP_DOWN(bool bKeyPressed, bool bKeyHeld,
                             int8_t Direction) {
  uint8_t Channel;

  Channel = gEeprom.ScreenChannel[gEeprom.TX_VFO];
  if (bKeyHeld || !bKeyPressed) {
    if (gInputBoxIndex) {
      return;
    }
    if (!bKeyPressed) {
      if (!bKeyHeld) {
        return;
      }
      if (IS_FREQ_CHANNEL(Channel)) {
        return;
      }
      return;
    }
  } else {
    if (gInputBoxIndex) {
      //gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
      return;
    }
    //gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
  }
  

  if (gScanState == SCAN_OFF) {
	  if(gEeprom.DUAL_WATCH){
		RADIO_SelectVfos();
	  }
	  
//    if (IS_NOT_NOAA_CHANNEL(Channel)) {		

      uint8_t Next;

      if (IS_FREQ_CHANNEL(Channel)) {
        APP_SetFrequencyByStep(gTxVfo, Direction);
        gRequestSaveChannel = 1;
        return;
      }
      Next = RADIO_FindNextChannel(Channel + Direction, Direction, false, 0);
      if (Next == 0xFF) {
        return;
      }
      if (Channel == Next) {
        return;
      }
      gEeprom.MrChannel[gEeprom.TX_VFO] = Next;
      gEeprom.ScreenChannel[gEeprom.TX_VFO] = Next;
//    }
    gRequestSaveVFO = true;
    gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
    return;
  }
  CHANNEL_Next(false, Direction);
  gPttWasReleased = true;
  
  
  
}

 void MAIN_Key_DIGITS(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld) {
	
  uint8_t Vfo = gEeprom.TX_VFO;
	VFO_Info_t *vfoInfo = &gEeprom.VfoInfo[Vfo];
  
  
  uint16_t i=0;
  if(!bKeyHeld){
	  while(Key == (KEYBOARD_Poll()) ){
		__WFI();
		i++;
		if(i > ((gWasFKeyPressed) ? 3200 : 400)){ bKeyHeld=1; break; }//1,25ms t

	  }	  
  }
  
  

  if (bKeyHeld) {
	if(bKeyPressed && !gWasFKeyPressed){
		goto Skip1;
	}
	else{
		RADIO_SetupRegisters(0);
		blinkRed();

	switch(Key){
#ifdef ENABLE_BRUT_TONE
		case KEY_9: brutTone = true;
					repeat_rxtx = true;
			
			break;
#endif
		
		
		case KEY_1:
		case KEY_2:
		case KEY_3:
					if(rxtx == Key) rxtx = rxtx << 2; else
					rxtx = Key;
					RADIO_SetupRegisters(true);
					break;
		case KEY_0:	auto_ctcss = !auto_ctcss; break;
		case KEY_4:	after_rx=false; rxtx_rdelay = 1; break;
		case KEY_5:	if(repeat_rxtx){ rxtx_rdelay = (rxtx_rdelay << 2) + 3;
		
									if(rxtx_rdelay < 63) rxtx_rdelay = 63;} repeat_rxtx = true;  break;
		case KEY_6:	//rxtx_nextch=true; 
#ifdef ENABLE_BRUT_TONE
					if(rxtx_nextch){
						brutOffset = true;
						if(gTxVfo->ConfigTX.CodeType == 0) rxtx_rdelay = 7;
					}
#endif
					rxtx_nextch=true; 
					break;
		case KEY_7:	
					freq_jam2(); break;
		case KEY_8:	frand = !frand; gRequestSaveSettings = true; break;
		default: break;
		}
		
		
		
		
		gUpdateStatus = true;
		return; 		
		}
	///
	bKeyHeld=0;
  }
  
  
  
  if (!bKeyPressed) {
    return;
  }

  

  if (!gWasFKeyPressed) {		//mod1	normal f key
    gRequestDisplayScreen = DISPLAY_MAIN;
    if (IS_MR_CHANNEL(gTxVfo->CHANNEL_SAVE)) {
      uint16_t Channel;

      INPUTBOX_Append(Key);

      if (gInputBoxIndex != 3) {
        gRequestDisplayScreen = DISPLAY_MAIN;
        return;
      }
      gInputBoxIndex = 0;
      Channel = ((gInputBox[0] * 100) + (gInputBox[1] * 10) + gInputBox[2]) - 1;
      if (!RADIO_CheckValidChannel(Channel, false, 0)) {
 //       gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
		gWasFKeyPressed = false;	///
		gUpdateStatus = true; ///
        return;
      }
      gEeprom.MrChannel[Vfo] = (uint8_t)Channel;
      gEeprom.ScreenChannel[Vfo] = (uint8_t)Channel;
      gRequestSaveVFO = true;
      gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
	  gWasFKeyPressed = false;
	  gUpdateStatus = true;
      return;
    }

	
	  UpdateFreqInput(Key);
      return;
	
  }
  Skip1:
  switch (Key) {
  case KEY_0:

#ifdef ENABLE_ALLOWSAVE
	if(gWasFKeyPressed){
		AllowSave = !AllowSave;
//		if(AllowSave){ gRequestSaveVFO = true; gRequestSaveChannel = 1; gRequestSaveSettings = true; }
		
/*		if(AllowSave){
		
		BK4819_WriteRegister(0x2b,0x600);
        BK4819_WriteRegister(0x2f,0x9990);
		}else{
		BK4819_WriteRegister(0x3D, 0x2AAB);
			}*/
		
		break;
	}
#endif
//	if(!gWasFKeyPressed){
//		++vfoInfo->AM_CHANNEL_MODE;
//		if (vfoInfo->AM_CHANNEL_MODE > MOD_USB) //  (==) (>)
//		  vfoInfo->AM_CHANNEL_MODE = MOD_FM;
//		break;
//	 }
  
#if defined(ENABLE_FMRADIO)
    ACTION_FM();
#endif

    break;

  case KEY_1:
/*   if(!gWasFKeyPressed){
    if (!IS_FREQ_CHANNEL(gTxVfo->CHANNEL_SAVE)) {
//      gWasFKeyPressed = false;
//      gUpdateStatus = true;
 //     gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
      return;
    }
    Band = gTxVfo->Band + 1;
    if (BAND7_470MHz < Band) {
      Band = BAND1_50MHz;
    }
    gTxVfo->Band = Band;
    gEeprom.ScreenChannel[Vfo] = FREQ_CHANNEL_FIRST + Band;
    gEeprom.FreqChannel[Vfo] = FREQ_CHANNEL_FIRST + Band;
    gRequestSaveVFO = true;
    gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
//    gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
    gRequestDisplayScreen = DISPLAY_MAIN;
    break;		//mod1
   }
   else{*/
   
#ifndef ENABLE_SCANLIST_MENU
  if(gWasFKeyPressed){

	
	RADIO_SelectVfos();
	bool add = false;
	if(gEeprom.SCAN_LIST_DEFAULT == 0){
		gTxVfo->SCANLIST1_PARTICIPATION = !gTxVfo->SCANLIST1_PARTICIPATION;
		add = gTxVfo->SCANLIST1_PARTICIPATION;
	}
	else if(gEeprom.SCAN_LIST_DEFAULT == 1){
		gTxVfo->SCANLIST2_PARTICIPATION = !gTxVfo->SCANLIST2_PARTICIPATION;
		add = gTxVfo->SCANLIST2_PARTICIPATION;
	}
	else
		break;
	
	const bool sl = gEeprom.SCAN_LIST_ENABLED[gEeprom.SCAN_LIST_DEFAULT];
	gEeprom.SCAN_LIST_ENABLED[gEeprom.SCAN_LIST_DEFAULT] = false;
	
	SETTINGS_UpdateChannel(gTxVfo->CHANNEL_SAVE, gTxVfo, true);
	
	if(gRxVfo->FREQUENCY_DEVIATION_SETTING == 4) add = true;
	
	////перелистывание на следующий канал
	if(add){	/////пополнение сканлиста
		MAIN_Key_UP_DOWN(1, 1, 1);	///next mr chan
	}
	else{	///исключение из сканлиста
		gNextMrChannel = gTxVfo->CHANNEL_SAVE;
		gCurrentScanList = 3;
		gScanState = 1;
		
		MR_NextChannel();	//next mr scanlisted
		gScanState = 0;
	}
	gVoltageMenuCountdown = 2;//
	gEeprom.SCAN_LIST_ENABLED[gEeprom.SCAN_LIST_DEFAULT] = sl;
	return;
  }
#endif

   
   
   
   
    if(close_call)
		cclvl[0] = cclvl[1] = 0;
	close_call = !close_call;
	gRequestSaveSettings = true;
#ifdef ENABLE_AUTO_SUBTONE
	auto_ctcss = false;
#endif
	gUpdateStatus = true;
	break;

  case KEY_2:
    SwitchActiveVFO();
    break;

  case KEY_3:
 
    if (gEeprom.VFO_OPEN
	) {
      uint8_t Channel;

      if (IS_MR_CHANNEL(gTxVfo->CHANNEL_SAVE)) {
		  
		///////copy mr to vfo	//mr2vfo
		if(gWasFKeyPressed){
			gTxVfo->CHANNEL_SAVE = FREQ_CHANNEL_FIRST + gTxVfo->Band;//vfo from 200 to 206
			gEeprom.ScreenChannel[Vfo] = gEeprom.FreqChannel[Vfo] = gTxVfo->CHANNEL_SAVE;
			gUpdateDisplay = true;
		}else{
		
			gEeprom.ScreenChannel[Vfo] = gEeprom.FreqChannel[Vfo];
			gRequestSaveVFO = true;
			gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
		}
        break;
      }
      Channel =
          RADIO_FindNextChannel(gEeprom.MrChannel[gEeprom.TX_VFO], 1, false, 0);
      if (Channel != 0xFF) {
        gEeprom.ScreenChannel[Vfo] = Channel;
        gRequestSaveVFO = true;
        gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
        break;
      }
    }
//    gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    break;

  case KEY_4:
  
  
	if(!gWasFKeyPressed){
		gRequestDisplayScreen = DISPLAY_LOOT;
		gDebounceCounter = 4;
		break;
	}
  
    gUpdateStatus = true;
//    gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
    gFlagStartScan = true;
    gScanSingleFrequency = false;
    break;

  case KEY_5:
	monitor = false;

	RADIO_SelectVfos();
	
	RADIO_SetupRegisters(true);
    APP_RunSpectrum();
	RADIO_SetupRegisters(true);
	
    gRequestDisplayScreen = DISPLAY_MAIN;
    break;

  case KEY_6:
    ACTION_Power();
    break;

  case KEY_7:
	 if(gWasFKeyPressed){
		 gTxVfo->CHANNEL_BANDWIDTH = !gTxVfo->CHANNEL_BANDWIDTH;
	 }
	 else{
#ifdef ENABLE_ALLOWSAVE
		if(!AllowSave){ gTxVfo->ModulationType++; if(gTxVfo->ModulationType > MOD_USB) gTxVfo->ModulationType = MOD_FM;} else{
#endif
		
		++vfoInfo->AM_CHANNEL_MODE;
		if (vfoInfo->AM_CHANNEL_MODE > MOD_USB)
		  vfoInfo->AM_CHANNEL_MODE = MOD_FM;
#ifdef ENABLE_ALLOWSAVE
		}
#endif
	 }
	
    gRequestSaveChannel = 1;
    gRequestDisplayScreen = gScreenToDisplay;
    break;

  case KEY_8:
    gTxVfo->FrequencyReverse = gTxVfo->FrequencyReverse == false;
    gRequestSaveChannel = 1;
    break;

  case KEY_9:

  
	if(gWasFKeyPressed){//
		
		gEeprom.SCAN_LIST_ENABLED[gEeprom.SCAN_LIST_DEFAULT] = true;
		if(gEeprom.SCANLIST_PRIORITY_CH1[gEeprom.SCAN_LIST_DEFAULT] == 0xFF)
			gEeprom.SCANLIST_PRIORITY_CH1[gEeprom.SCAN_LIST_DEFAULT] = gEeprom.ScreenChannel[Vfo];
		else if(gEeprom.SCANLIST_PRIORITY_CH2[gEeprom.SCAN_LIST_DEFAULT] == 0xFF)
			gEeprom.SCANLIST_PRIORITY_CH2[gEeprom.SCAN_LIST_DEFAULT] = gEeprom.ScreenChannel[Vfo];
		else{
			gEeprom.SCANLIST_PRIORITY_CH1[gEeprom.SCAN_LIST_DEFAULT] = 0xFF;
			gEeprom.SCANLIST_PRIORITY_CH2[gEeprom.SCAN_LIST_DEFAULT] = 0xFF;
			gEeprom.SCAN_LIST_ENABLED[gEeprom.SCAN_LIST_DEFAULT] = false;
		}
		gCurrentScanList = 2;
	}
	else{
		dyn_vol = !dyn_vol;
	}
  
	gRequestSaveSettings = true;
  
  
  
  
    break;

  case KEY_F:
    break;

  default:
    break;
  }
  
  gWasFKeyPressed = false;
  gUpdateStatus = true;
  

}

static void MAIN_Key_EXIT(bool bKeyPressed, bool bKeyHeld) {
  if (!bKeyHeld && bKeyPressed) {
    //gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
#if defined(ENABLE_FMRADIO)
    if (gFmRadioMode) {
      ACTION_FM();
      return;
    }
#endif
    if (gScanState == SCAN_OFF) {
      if (freqInputIndex) {
        UpdateFreqInput(KEY_EXIT);
      } else if (gInputBoxIndex != 0) {
//        gInputBoxIndex--;
//        gInputBox[gInputBoxIndex] = 10;
		gInputBoxIndex = 0;
        gInputBox[gInputBoxIndex] = 10;
      }
	  else if(gEeprom.DUAL_WATCH){
		  DUALWATCH_Alternate();
		  scheduleCloseCall = false;
	  }
	  
    } else {
      SCANNER_Stop();
    }
	reset_rxtx();
	afc_corr[0] = afc_corr[1] = 0;
	
    
  }
	

  gRequestDisplayScreen = DISPLAY_MAIN;
}

static void MAIN_Key_MENU(bool bKeyPressed, bool bKeyHeld) {
  if (!bKeyPressed && !bKeyHeld) {
    if (freqInputIndex > 0) {
      MAIN_ApplyFreq();
      gRequestDisplayScreen = DISPLAY_MAIN;
      return;
    } else {

      // SHORT PRESS
      //gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
      if (gInputBoxIndex) {
        gInputBoxIndex = 0;
        gRequestDisplayScreen = DISPLAY_MAIN;
      } else {
        gFlagRefreshSetting = true;
        gRequestDisplayScreen = DISPLAY_MENU;
      }
      return;
    }
  }

  if (bKeyHeld && bKeyPressed) {
    // LONG PRESS menu
	
#ifdef ENABLE_MESSENGER
	gRequestDisplayScreen = DISPLAY_MESSENGER;
	gDebounceCounter = 4;
#endif
	
    return;
  }
}


static void MAIN_Key_STAR(bool bKeyPressed, bool bKeyHeld) {
  if (freqInputIndex) {
    UpdateFreqInput(KEY_STAR);
    gRequestDisplayScreen = DISPLAY_MAIN;
    return;
  }
  if (gInputBoxIndex) {
    if (!bKeyHeld && bKeyPressed) {
      //gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    }
    return;
  }
  if (bKeyHeld || !bKeyPressed) {
    if (bKeyHeld || bKeyPressed) {
      if (!bKeyHeld) {
        return;
      }
      if (!bKeyPressed) {
        return;
      }
      ACTION_Scan(false);
      return;
    }
	
#ifdef ENABLE_VFO_ATT
	
	uint8_t t_vfo;
	if(gCurrentFunction != FUNCTION_RECEIVE){

		t_vfo = gEeprom.TX_VFO;
	}
	else {
		t_vfo = gEeprom.RX_VFO;
	}
	gEeprom.VfoInfo[t_vfo].mode_att++;
	if(gEeprom.VfoInfo[t_vfo].mode_att > 2){  gEeprom.VfoInfo[t_vfo].mode_att = 0; }
	s_loot_add(gEeprom.VfoInfo[t_vfo].pRX->Frequency);
	
	gRxVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO];
	RADIO_SetupRegisters(false);
	
	GUI_DisplayScreen();
	 
#endif
    if (gScanState == SCAN_OFF 
	) {
#ifdef ENABLE_PTT_ID
      gDTMF_InputMode = true;
      memcpy(gDTMF_InputBox, gDTMF_String, 15);
      gDTMF_InputIndex = 0;
      gRequestDisplayScreen = DISPLAY_MAIN;
#endif
      return;
    }
  } else {
    //gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
    if (!gWasFKeyPressed) {
      //gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
      return;
    }
    gWasFKeyPressed = false;
    gUpdateStatus = true;
      gFlagStartScan = true;
      gScanSingleFrequency = true;
    gPttWasReleased = true;
  }
}


void MAIN_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld) {
#if defined(ENABLE_FMRADIO)
  if (gFmRadioMode && Key != KEY_PTT && Key != KEY_EXIT) {
    if (!bKeyHeld && bKeyPressed) {
      //gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    }
    return;
  }
#endif

if(gSetting_F_LOCK == F_LOCK_LPD_PMR 
	&& gMenuListCount < MENU_PWR
	&& Key != KEY_UP && Key != KEY_DOWN
	&& Key != KEY_PTT
	){return;}	///m2 lock keyboard pmr mode

#ifdef ENABLE_PTT_ID
  if (gDTMF_InputMode && !bKeyHeld && bKeyPressed) {
    char Character = DTMF_GetCharacter(Key);
    if (Character != 0xFF) {
      //gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;
      DTMF_Append(Character);
      gRequestDisplayScreen = DISPLAY_MAIN;
      gPttWasReleased = true;
      return;
    }
  }
#endif
  // TODO: ???
  if (KEY_PTT < Key) {
    Key = KEY_SIDE2;
  }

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
    MAIN_Key_DIGITS(Key, bKeyPressed, bKeyHeld);
    break;
  case KEY_MENU:

    MAIN_Key_MENU(bKeyPressed, bKeyHeld);
    break;
  case KEY_UP:
    MAIN_Key_UP_DOWN(bKeyPressed, bKeyHeld, 1);
	return;
  case KEY_DOWN:
    MAIN_Key_UP_DOWN(bKeyPressed, bKeyHeld, -1);
	return;
  case KEY_EXIT:
    MAIN_Key_EXIT(bKeyPressed, bKeyHeld);
    break;
  case KEY_STAR:
    MAIN_Key_STAR(bKeyPressed, bKeyHeld);
    break;
  case KEY_F:
    if (freqInputIndex > 0) {
      MAIN_ApplyFreq();
      return;
    }
    GENERIC_Key_F(bKeyPressed, bKeyHeld);
    break;
  case KEY_PTT:
    if (freqInputIndex > 0) {
      MAIN_ApplyFreq();
      return;
    }
    GENERIC_Key_PTT(bKeyPressed);
    break;
  default:
    if (!bKeyHeld && bKeyPressed) {
      //gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
    }
    break;
  }
  
	if(gEeprom.DUAL_WATCH && Key != KEY_EXIT){ gDualWatchCountdown = 20;	  }
	
}

