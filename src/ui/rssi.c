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

#include "ui/rssi.h"
#include "driver/st7565.h"
#include "external/printf/printf.h"
#include "helper/measurements.h"
#include "misc.h"
#include "settings.h"
#include "ui/helper.h"
#include <string.h>

#include "driver/bk4819.h"
#include "am_fix.h"

void UI_DisplayRSSIBar() {
	
	int32_t afc_signed = (int32_t)BK4819_ReadRegister(0x6D);
	if (afc_signed & 0x8000) { // Если старший бит установлен
		afc_signed |= 0xFFFF0000; // Расширяем знак (эквивалент вычитания 65536)
	}
	uint8_t coef = 57 / (gRxVfo->CHANNEL_BANDWIDTH + 1);//bk4829 //57
	afc_signed = (afc_signed * coef) / 500;
	afc_corr[gEeprom.RX_VFO] = afc_signed;
	
	

	
	int16_t rssi = regs_cache[BK4819_REG_67] & 0x01FF;


	
  if(gRxVfo->ModulationType != MOD_FM
#ifdef ENABLE_LNA_ADAPTIVE
	|| gEeprom.ROGER == 8
#endif
		)
	rssi -= rssi_gain_diff[gEeprom.RX_VFO];
	
	
  char String[16];

  const uint8_t LINE = 3;
  const uint8_t BAR_LEFT_MARGIN = 24;

  int dBm = Rssi2DBm(rssi);
  uint8_t s = DBm2S(dBm);
  uint8_t *line = gFrameBuffer[LINE];
  

  for (int i = BAR_LEFT_MARGIN, sv = 1; i < BAR_LEFT_MARGIN + s * 4;
       i += 4, sv++) {
    line[i] = line[i + 2] = 0b00111110;
    line[i + 1] = sv > 9 ? 0b00100010 : 0b00111110;
  }

	
  sprintf(String, "%d", dBm);
  UI_PrintStringSmallest(String, 110, 25, false, true);
  if (s < 10) {
    sprintf(String, "S%u", s);
  } else {
    sprintf(String, "S9+%u0", s - 9);
  }
  UI_PrintStringSmallest(String, 3, 25, false, true);

}

