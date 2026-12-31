/* Copyright 2023 Dual Tachyon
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
#include "audio.h"
#if defined(ENABLE_FMRADIO)
#include "driver/bk1080.h"
#endif
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/systick.h"
#include "functions.h"
#include "misc.h"
#include "settings.h"
#include "ui/ui.h"

#include "app/app.h"

BEEP_Type_t gBeepToPlay;



void AUDIO_PlayBeep(BEEP_Type_t Beep) {
  uint16_t ToneFrequency;
  uint16_t Duration;

  if (
      !gEeprom.BEEP_CONTROL) {
    return;
  }

#if defined(ENABLE_AIRCOPY)
  if (gScreenToDisplay == DISPLAY_AIRCOPY) {
    return;
  }
#endif
  if (gCurrentFunction == FUNCTION_RECEIVE) {
    return;
  }
  if (gCurrentFunction == FUNCTION_MONITOR) {
    return;
  }

  
  monitor = true; BK4819_RX_TurnOn(); monitor = false; //fix enable dac +afdac +dacdrv2

#if defined(ENABLE_FMRADIO)
  if (gFmRadioMode) {
    BK1080_Mute(true);
  }
#endif
  switch (Beep) {
  case BEEP_TEST:
    ToneFrequency = 4000;
    break;
  case BEEP_500HZ_60MS_DOUBLE_BEEP:
    ToneFrequency = 500;
    break;
  default:
    ToneFrequency = 440;
    break;
  }
  
  BK4819_PlayTone(ToneFrequency);
  
  GPIO_EnableAudioPath();
  SYSTEM_DelayMs(60);

  switch (Beep) {
  case BEEP_500HZ_60MS_DOUBLE_BEEP:
    BK4819_ExitTxMute();
    SYSTEM_DelayMs(60);
    BK4819_EnterTxMute();
    SYSTEM_DelayMs(20);
    // Fallthrough
//  case BEEP_1KHZ_60MS_OPTIONAL:
    BK4819_ExitTxMute();
    Duration = 60;
    break;
  case BEEP_440HZ_500MS:
  default:
    BK4819_ExitTxMute();
    Duration = 500;
    break;
  }

  SYSTEM_DelayMs(Duration);
  GPIO_DisableAudioPath();

  gVoxResumeCountdown = 80;

	
	BK4819_WriteRegister(BK4819_REG_70, 0);//tones off
	BK4819_SetAF(BK4819_AF_MUTE);
	BK4819_ExitTxMute();
	BK4819_RX_TurnOn();
  
  
#if defined(ENABLE_FMRADIO)
  if (gFmRadioMode) {
    BK1080_Mute(false);
  }
#endif
  if (gCurrentFunction == FUNCTION_POWER_SAVE
			) {
    BK4819_Sleep();
  }
}


