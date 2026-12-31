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

#ifndef APP_APP_H
#define APP_APP_H

#include <stdbool.h>
#include "functions.h"
#include "radio.h"

#include "driver/keyboard.h"

#ifdef ENABLE_SPI_SPEED
void spispeed(uint8_t s);
#endif
void s_loot_add(uint32_t f);
void reset_rxtx(void);
void rxtxapp2(void);
#ifdef ENABLE_AUTO_ATT
void autoAtt(void);
#endif
void close_call_app(void);
void change_DAC(uint8_t vol);
void dyn_vol_app(void);
void print_code(uint8_t wpix);
void get_code(void);



void APP_EndTransmission(void);
void CHANNEL_Next(bool bFlag, int8_t Direction);

#ifdef ENABLE_S_GEN
void freq_jam2(void);
#endif

void APP_StartListening(FUNCTION_Type_t Function, const bool resetAmFix);
void APP_SetFrequencyByStep(VFO_Info_t *pInfo, int8_t Step);

void APP_Update(void);
void APP_TimeSlice10ms(void);
void APP_TimeSlice500ms(void);


#ifdef ENABLE_LOOT_V2
void UI_DisplayLoot(void);
void ApplyLoot(uint8_t num);
void LOOT_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld);
#endif
#ifdef ENABLE_MESSENGER
void UI_DisplayMessenger(void);

void Messenger_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld);
#endif


#include <stdint.h>
extern bool fskEcho;
extern uint8_t errcount;
extern uint8_t fskmode;
extern uint8_t passcounter;
extern uint8_t recovcount;
void DUALWATCH_Alternate(void);
void DtmfReceive(void);
void FskReceive(void);
void MR_NextChannel(void);
void initFsk(void);
void sendfskmsg(void);

#endif

