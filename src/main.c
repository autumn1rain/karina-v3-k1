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

#include "app/app.h"
#include "app/dtmf.h"
#include "audio.h"
#if defined(ENABLE_AM_FIX)
#include "am_fix.h"
#endif
#include "board.h"
#include "driver/backlight.h"
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/systick.h"

#if defined(ENABLE_UART)
#include "driver/uart.h"
#endif
#include "helper/battery.h"
#include "helper/boot.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#include "ui/lock.h"
#include "ui/welcome.h"
#include "version.h"

#include "ui/menu.h"

#include "driver/py25q16.h"

#include <stdint.h>

#include <stdio.h>     // NULL
#include "external/printf/printf.h"

#include "driver/eeprom.h"
#include "app/spectrum_api.h"


#ifdef ENABLE_USB
#include "driver/vcp.h"
#endif


void _init(void){}

void _putchar(char c) {
#if defined(ENABLE_UART)
  UART_Send((uint8_t *)&c, 1);
#endif
}


/*void randpwm(void){
	static uint8_t bperiod = 0;
	if(bperiod || gCurrentFunction == FUNCTION_TRANSMIT){
		bperiod = (bperiod + 1) & 0x07;//8 lvls
		uint8_t tri;
		if(bperiod & 1) tri = 7 - (bperiod >> 1); else tri = bperiod >> 1;
		PWM_PLUS0_PERIOD = (1023 - (tri << 5) );		
	}
}*/


int main(void) {


  SYSTICK_Init();
  BOARD_Init();

#if defined(ENABLE_UART)
  UART_Init();
  UART_Send(UART_Version, 17);
#endif
//	 printf("kkk\n");

#ifdef ENABLE_USB
    VCP_Init();
#endif


  // Not implementing authentic device checks

  memset(&gEeprom, 0, sizeof(gEeprom));
#ifdef ENABLE_PTT_ID
  memset(gDTMF_String, '-', sizeof(gDTMF_String));
  gDTMF_String[14] = 0;
#endif

#ifdef ENABLE_MEMPRESET 
	BOARD_PRESET_INIT();
#endif
	EEPROM_ReadBuffer(0x1F40, gBatteryCalibration, 12);
	if (gBatteryCalibration[0] == 0 || gBatteryCalibration[0] >= 2000) {
		gBatteryCalibration[0] = 1790;//~6.11
		gBatteryCalibration[1] = 1950;//~6.62
		gBatteryCalibration[2] = 2111;
		gBatteryCalibration[3] = 2222;//calib
		gBatteryCalibration[4] = 2333;
		gBatteryCalibration[5] = 2555;
	}

	BOOT_Mode_t BootMode;
	BootMode = BOOT_GetMode();

	
 
  


  for (uint8_t i = 0; i < 4; ++i) {
    BOARD_ADC_GetBatteryInfo(&gBatteryVoltages[i], &gBatteryCurrent);
  }
	
  BATTERY_GetReadings(false);
#ifdef ENABLE_AM_FIX
  AM_fix_init();
#endif
#ifdef ENABLE_BACKLIGHT_PWM
	BACKLIGHT_InitHardware();
#endif

	BK4819_Init();
	xtal_set(2);

  if (!gChargingWithTypeC && !gBatteryDisplayLevel
		&& !BootMode
		) {
	BK4819_Sleep();
	BACKLIGHT_TurnOff();
	
    gReducedService = true;
	
	for (uint16_t i = 0; i < 1600; ++i) { __WFI(); }
	
  } else {
	  


	if(BootMode == 3){
		GPIO_TogFl();
		uint32_t i = 0;
		
 #ifdef ENABLE_MEMPRESET
		uint8_t sectors = (MEMSHIFTSIZE / 512);// 0x2A00 / 512 = 21

		i = (sectors * memshift);
		sectors = i + sectors;
 #endif
		for (; i < sectors; i++) {
			PY25Q16_SectorErase(i << 12);//4096 byte page
			
		}
		while(BOOT_GetMode() == 3){}
		NVIC_SystemReset();
	}

	  
	  
	

  BOARD_EEPROM_Init();
  BOARD_EEPROM_LoadCalibration();
  
  RADIO_ConfigureChannel(0, 2);
  RADIO_ConfigureChannel(1, 2);
  RADIO_SelectVfos();


    UI_DisplayWelcome();
    BACKLIGHT_TurnOn();
	gMenuListCount = MENU_S_LOOT + 1;
	


	if(gEeprom.TX300hz != 36873){
		BK4819_WriteRegister(0x44, gEeprom.TX300hz);
		BK4819_WriteRegister(0x45, 49200 - gEeprom.TX300hz);
	}

	
	BK4819_WriteRegister(
      BK4819_REG_48,
  //    (0b0 << 12) |    // ??? .. 0 to 15, doesn't seem to make any difference		0x0660
//          (0b01 << 10) | // AF Rx Gain-1
//		  (gEeprom.AMFIX << 10) | // AF Rx Gain-1
          (gEeprom.VOLUME_GAIN << 4) | // AF Rx Gain-2
          (gEeprom.DAC_GAIN << 0));    // AF DAC Gain (after Gain-1 and Gain-2)
	
	
	for(uint8_t i=0; i<2; ++i){
		SYSTEM_DelayMs(700);	//boot screen delay
		AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP);
	}
	
	


    if (gEeprom.POWER_ON_PASSWORD < 1000000) {
      bIsInLockScreen = true;
      UI_DisplayLock();
      bIsInLockScreen = false;
    }

    BOOT_ProcessMode(BootMode);

    gUpdateStatus = true;
	
	isListening = true; g_SquelchLost = true;
	RADIO_SetupRegisters(true);
	
  }

  while (1) {

#if 1
	if(!gNextTimeslice)__WFI();//slowmode
#endif
	
	 
	
    if (gNextTimeslice) {
	  gNextTimeslice = false;
      APP_TimeSlice10ms();
    }
	
    if (gNextTimeslice500ms) {
      APP_TimeSlice500ms();
      gNextTimeslice500ms = false;
    }
	
	APP_Update();
	
	
	
	
  }//while(1)
  
}

