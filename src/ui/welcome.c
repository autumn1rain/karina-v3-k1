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

#include "ui/welcome.h"
#include "driver/eeprom.h"
#include "driver/st7565.h"
#include "ui/helper.h"
#include "version.h"
#include <string.h>



void UI_DisplayWelcome(void) {
  memset(gStatusLine, 0, sizeof(gStatusLine));
  memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

    char WelcomeString0[16];
    char WelcomeString1[16];

      EEPROM_ReadBuffer(0x0EB0, WelcomeString0, 16);
      EEPROM_ReadBuffer(0x0EC0, WelcomeString1, 16);
 
	WelcomeString0[15] = WelcomeString1[15] = 0;
	if(WelcomeString0[0] > 127 || WelcomeString1[0] > 127){
		strcpy(WelcomeString0, "System");
		strcpy(WelcomeString1, "activated");
	}
 
    UI_PrintString(WelcomeString0, 0, 127, 1, 10, true);
    UI_PrintString(WelcomeString1, 0, 127, 3, 10, true);
	
	
	UI_PrintStringSmallest(UART_Version, 24, 50, false, true);

    ST7565_BlitStatusLine();
    ST7565_BlitFullScreen();
	
}

