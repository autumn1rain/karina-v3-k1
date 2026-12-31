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

#include "driver/eeprom.h"

#include "settings.h"

#include "driver/py25q16.h"



// src, len, dst
// dst >= 0x2000: размер WL-блока равен len, иначе 512
static const uint16_t map[][3] = {
	{0x0E80, 0x008, 0x2600},	// selected vfo/mr channels, high used
	{0x0E40, 0x030, 0x0C80},	// fm channels
	{0x0E88, 0x008, 0x0CB0},	// fm vfo
	{0x0F50, 0xC80, 0x0E00},	// mr names
	{0x0D60, 0x0D0, 0x2800},	// mr chan attributes
	{0x0C80, 0x080, 0x2000},	// vfo bands (chan)
	{0x0D00, 0x060, 0x2200},	// vfo bands (chan)
	{0x0E70, 0x0E0, 0x2400},	// main settings
};

/// 0x1FFF -> 0xF000 max std addr with 512 block hop

uint32_t remap(uint32_t addr, uint32_t *block){
	*block = 512;

	for(unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++){
		uint32_t off = addr - map[i][0];	// при addr < src уходит в большое число
		if(off < map[i][1]){
			if(map[i][2] >= 0x2000) *block = map[i][1];
			addr = map[i][2] + off;
			break;
		}
	}

#ifdef ENABLE_MEMPRESET
	if(memshift) addr += (MEMSHIFTSIZE * memshift);
#endif

	return ((addr & ~511u) << 3) | (addr & 511u);
}

void EEPROM_ReadBuffer(uint32_t addr, void *pBuffer, uint8_t Size){
	uint32_t block; uint32_t phys = remap(addr, &block);

	PY25Q16_ReadBuffer_WL(phys, pBuffer, Size, block);
}

void EEPROM_WriteBuffer(uint32_t addr, const void *pBuffer){
	uint32_t block; uint32_t phys = remap(addr, &block);
	
	bool Append = (addr >= 0x1C00 && addr <= 0x1CFF);	// spec presets and blacklists

	PY25Q16_WriteBuffer_WL(phys, pBuffer, 8, block, Append);
}

