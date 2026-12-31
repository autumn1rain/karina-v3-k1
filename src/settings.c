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
#if defined(ENABLE_FMRADIO)
#include "app/fm.h"
#endif
#include "driver/eeprom.h"
#if defined(ENABLE_UART)
#include "driver/uart.h"
#endif
#include "misc.h"
#include "settings.h"

#include "ui/menu.h"


EEPROM_Config_t gEeprom;
const uint16_t RX3K[4]={62731, 43874, 46444, 65534};//+
const uint16_t RX3H1[4]={36873, 34000, 35000, 39000};


const uint16_t TX3K[4]={62731, 65531, 44831, 37431};	//m2

const uint16_t CMP[6]={41060, 42314, 44342, 43860, 43353, 41310}; //mic k1//0x29 42496//
const uint16_t CMPx[6]={17408, 32000, 27904, 26880, 30208, 16896}; //mic k1//0x2A 20745//
//						0	   1	  2		 3		4		5
//mic 10, 40, 40, 50, 63, 63


#ifdef ENABLE_BRUT_TONE
bool brutTone = false;
bool brutOffset = false;
#endif

bool isSettingsStored = false;
bool manAGC = false;


uint8_t rxtx = false;
uint8_t ndelay = 1;
#ifdef ENABLE_AUTO_SUBTONE
bool auto_ctcss = false;
#endif
bool after_rx = true;
bool repeat_rxtx = false;
bool rxtx_nextch = false;
bool dyn_vol = false;
bool frand = false;
#ifdef ENABLE_DYN_SCR
bool dyn_scr = false;
#endif
uint16_t rxtx_rdelay = 63;
bool close_call = false;

uint8_t  reg6f = 92;
uint16_t p_rssi = 0;
#ifdef ENABLE_AUTO_SUBTONE
uint8_t t_codetype = 0;
uint8_t	t_code = 0;
#endif

#ifdef ENABLE_AUTO_BLACKLIST
bool isQRM = false;
bool QRM_comp1 = false;
bool QRM_comp2 = false;
bool QRM_comp3 = false;
#endif
uint8_t  cclvl[2] = {70,70};
bool pttHolder = false;

int32_t afc_corr[2] = {0,0};
uint8_t gCurrentXtal = 2;

#ifdef ENABLE_MEMPRESET
uint16_t memshift = 0;
#endif

bool ScheduleCheckNois = false;
bool scheduleCloseCall = false;


#if defined(ENABLE_FMRADIO)
void SETTINGS_SaveFM(void)
{
#ifdef ENABLE_ALLOWSAVE
	if(!AllowSave) return;
#endif
	uint8_t i;
	struct {
		uint16_t Frequency;
		uint8_t Channel;
		bool IsChannelSelected;
		uint8_t Padding[4];
	} State;

#if defined(ENABLE_UART)
	UART_LogSend("sFm\r\n", 5);
#endif

	memset(&State, 0xFF, sizeof(State));
	State.Frequency = gEeprom.FM_SelectedFrequency;
	State.Channel = gEeprom.FM_SelectedChannel;
	State.IsChannelSelected = gEeprom.FM_IsMrMode;

	EEPROM_WriteBuffer(0x0E88, &State);
	for (i = 0; i < 5; ++i) {
		EEPROM_WriteBuffer(0x0E40 + (i * 8), &gFM_Channels[i * 4]);
	}
}
#endif

void SETTINGS_SaveVfoIndices(void)
{
	#ifdef ENABLE_ALLOWSAVE
	if(!AllowSave) return;
	#endif
	
	uint8_t State[8];

#if defined(ENABLE_UART)
	UART_LogSend("sidx\r\n", 6);
#endif

	State[0] = gEeprom.ScreenChannel[0];
	State[1] = gEeprom.MrChannel[0];
	State[2] = gEeprom.FreqChannel[0];
	State[3] = gEeprom.ScreenChannel[1];
	State[4] = gEeprom.MrChannel[1];
	State[5] = gEeprom.FreqChannel[1];

	EEPROM_WriteBuffer(0x0E80, State);
}


void SETTINGS_SaveSettings(void)
{
	#ifdef ENABLE_ALLOWSAVE
	if(!AllowSave) return;
	#endif
	
	uint8_t State[8];
	uint32_t Password[2];

#if defined(ENABLE_UART)
	UART_LogSend("spub\r\n", 6);
#endif

	
	uint16_t Template[4];
	Template[0] = ( (close_call << 7) | (gEeprom.RX3K_i << 5) | (gEeprom.AMFIX << 4)
				| (frand << 3) | (dyn_vol << 2) | (gEeprom.LNA << 1) | gEeprom.Sat);
	Template[1] = gEeprom.TX3K;
	Template[2] = gEeprom.DEV;
	Template[3] = gEeprom.TX300hz;
	EEPROM_WriteBuffer(0x1FA0, &Template);//0x1DF0
	

//	State[0] = gEeprom.CHAN_1_CALL;
//	State[1] = gEeprom.SQUELCH_LEVEL;
	State[1] = gEeprom.SQUELCH_LEVEL[0] | (gEeprom.SQUELCH_LEVEL[1] << 4);
	State[2] = gEeprom.TX_TIMEOUT_TIMER;
//	State[3] = gEeprom.NOAA_AUTO_SCAN;
	State[4] = gEeprom.KEY_LOCK;
#ifdef ENABLE_VOX
	State[5] = gEeprom.VOX_SWITCH;
	State[6] = gEeprom.VOX_LEVEL;
#endif
	State[7] = gEeprom.MIC_SENSITIVITY;

	EEPROM_WriteBuffer(0x0E70, State);

	State[0] = 0xFF;
	State[1] = gEeprom.CHANNEL_DISPLAY_MODE;
//	State[2] = gEeprom.CROSS_BAND_RX_TX;
	State[3] = gEeprom.BATTERY_SAVE;
	State[4] = gEeprom.DUAL_WATCH;
//	State[5] = gEeprom.BACKLIGHT;
	State[5] = gEeprom.BACKLIGHT | (gEeprom.BRI << 3);
	State[6] = gEeprom.TAIL_NOTE_ELIMINATION;
	State[7] = gEeprom.VFO_OPEN;

	EEPROM_WriteBuffer(0x0E78, State);

	State[0] = gEeprom.BEEP_CONTROL;
	State[1] = gEeprom.KEY_1_SHORT_PRESS_ACTION;
	State[2] = gEeprom.KEY_1_LONG_PRESS_ACTION;
	State[3] = gEeprom.KEY_2_SHORT_PRESS_ACTION;
	State[4] = gEeprom.KEY_2_LONG_PRESS_ACTION;
	State[5] = gEeprom.SCAN_RESUME_MODE;
//	State[6] = gEeprom.AUTO_KEYPAD_LOCK;
//	State[7] = gEeprom.POWER_ON_DISPLAY_MODE;

	EEPROM_WriteBuffer(0x0E90, State);

	memset(Password, 0xFF, sizeof(Password));

	Password[0] = gEeprom.POWER_ON_PASSWORD;

	EEPROM_WriteBuffer(0x0E98, State);

	memset(State, 0xFF, sizeof(State));

//	State[0] = gEeprom.VOICE_PROMPT;

//	EEPROM_WriteBuffer(0x0EA0, State);


	State[0] = 0xFF;
	State[1] = gEeprom.ROGER;
//	State[2] = gEeprom.REPEATER_TAIL_TONE_ELIMINATION;
	State[3] = gEeprom.TX_VFO;

	EEPROM_WriteBuffer(0x0EA8, State);

#ifdef ENABLE_PTT_ID
//1	State[0] = gEeprom.DTMF_SIDE_TONE;
	State[1] = gEeprom.DTMF_SEPARATE_CODE;
	State[2] = gEeprom.DTMF_GROUP_CALL_CODE;
	State[3] = gEeprom.DTMF_DECODE_RESPONSE;
	State[4] = gEeprom.DTMF_AUTO_RESET_TIME;
	State[5] = gEeprom.DTMF_PRELOAD_TIME / 10U;
	State[6] = gEeprom.DTMF_FIRST_CODE_PERSIST_TIME / 10U;
	State[7] = gEeprom.DTMF_HASH_CODE_PERSIST_TIME / 10U;

	EEPROM_WriteBuffer(0x0ED0, State);

	memset(State, 0xFF, sizeof(State));

	State[0] = gEeprom.DTMF_CODE_PERSIST_TIME / 10U;
	State[1] = gEeprom.DTMF_CODE_INTERVAL_TIME / 10U;
	State[2] = gEeprom.PERMIT_REMOTE_KILL;

	EEPROM_WriteBuffer(0x0ED8, State);
#endif

	State[0] = gEeprom.SCAN_LIST_DEFAULT;
	State[1] = gEeprom.SCAN_LIST_ENABLED[0];
	State[2] = gEeprom.SCANLIST_PRIORITY_CH1[0];
	State[3] = gEeprom.SCANLIST_PRIORITY_CH2[0];
	State[4] = gEeprom.SCAN_LIST_ENABLED[1];
	State[5] = gEeprom.SCANLIST_PRIORITY_CH1[1];
	State[6] = gEeprom.SCANLIST_PRIORITY_CH2[1];
	State[7] = 0xFF;

	EEPROM_WriteBuffer(0x0F18, State);

	memset(State, 0xFF, sizeof(State));

	State[0] = gSetting_F_LOCK;
//	State[1] = gSetting_350TX;
	State[2] = false;
#ifdef ENABLE_MENU_TXB
	State[1] = gSetting_350TX;
	State[3] = gSetting_200TX;
	State[4] = gSetting_500TX;
#endif
	State[5] = gSetting_ALL_TX;
#ifdef ENABLE_SCRAMBLER
	State[6] = gSetting_ScrambleEnable;
#endif

	EEPROM_WriteBuffer(0x0F40, State);
}

void SETTINGS_SaveChannel(uint8_t Channel, uint8_t VFO,			VFO_Info_t *pVFO, uint8_t Mode)
{
	#ifdef ENABLE_ALLOWSAVE
	if(!AllowSave) return;
	#endif
	
#if defined(ENABLE_UART)
	UART_LogSend("schn\r\n", 6);
#endif

		uint16_t OffsetMR;
		uint16_t OffsetVFO;

		OffsetMR = 0x0000 + (Channel * 16);
		OffsetVFO = OffsetMR;
		if (!IS_MR_CHANNEL(Channel)) {
			if (VFO == 0) {
				OffsetVFO = 0x0C80 + ((Channel - FREQ_CHANNEL_FIRST) * 32);
			} else {
				OffsetVFO = 0x0C90 + ((Channel - FREQ_CHANNEL_FIRST) * 32);
			}
		}

		if (Mode == 2 || !IS_MR_CHANNEL(Channel)) {
			uint32_t State32[2];
			uint8_t State8[8];

			State32[0] = pVFO->ConfigRX.Frequency;
			State32[1] = pVFO->FREQUENCY_OF_DEVIATION;

			EEPROM_WriteBuffer(OffsetVFO + 0, State32);

			State8[0] = pVFO->ConfigRX.Code;
			State8[1] = pVFO->ConfigTX.Code;
			State8[2] = (pVFO->ConfigTX.CodeType << 4) | pVFO->ConfigRX.CodeType;
			State8[3] = (pVFO->AM_CHANNEL_MODE << 4) | pVFO->FREQUENCY_DEVIATION_SETTING;
			State8[4] = 0
				| (pVFO->BUSY_CHANNEL_LOCK << 4)
				| (pVFO->OUTPUT_POWER << 2)
				| (pVFO->CHANNEL_BANDWIDTH << 1)
				| (pVFO->FrequencyReverse << 0)
				;
				#ifdef ENABLE_PTT_ID
			State8[5] = (pVFO->DTMF_PTT_ID_TX_MODE << 1) | pVFO->DTMF_DECODING_ENABLE;
				#endif
			State8[6] = pVFO->STEP_SETTING;
#ifdef ENABLE_SCRAMBLER
			State8[7] = pVFO->SCRAMBLING_TYPE;
#endif

			EEPROM_WriteBuffer(OffsetVFO + 8, State8);
			
			pVFO->SCANLIST1_PARTICIPATION = 0; pVFO->SCANLIST2_PARTICIPATION = 0; //do not auto add slists when saving ch

			SETTINGS_UpdateChannel(Channel, pVFO, true);

			if (IS_MR_CHANNEL(Channel)) {
#ifndef ENABLE_KEEPNAMEONSAVE					
				memset(&State32, 0xFF, sizeof(State32));
				EEPROM_WriteBuffer(OffsetMR + 0x0F50, State32);
				EEPROM_WriteBuffer(OffsetMR + 0x0F58, State32);
#else				  

				
				
				if (gMenuCursor == MENU_RENAME) {	// rename
					memmove(State8, gEeprom.VfoInfo[gEeprom.TX_VFO].Name + 0, 8);
					EEPROM_WriteBuffer(0x0F50 + OffsetMR, State8);
					memset(State8, 0xFF, sizeof(State8));
					memmove(State8, gEeprom.VfoInfo[gEeprom.TX_VFO].Name + 8, 2);
					EEPROM_WriteBuffer(0x0F58 + OffsetMR, State8);
				}
#endif													 
			}
		}

}

void SETTINGS_UpdateChannel(uint8_t Channel, const VFO_Info_t *pVFO, bool bUpdate)
{
	#ifdef ENABLE_ALLOWSAVE
	if(!AllowSave) return;
	#endif
	
#if defined(ENABLE_UART)
	UART_LogSend("svalid\r\n", 8);
#endif

		uint8_t State[8];
		uint16_t Offset;
		uint8_t Attributes;

		Offset = 0x0D60 + (Channel & ~7U);
		EEPROM_ReadBuffer(Offset, State, sizeof(State));
		if (bUpdate) {
			Attributes = 0
				| (pVFO->SCANLIST1_PARTICIPATION << 7)
				| (pVFO->SCANLIST2_PARTICIPATION << 6)
				| (pVFO->Band << 0);
			if (State[Channel & 7U] == Attributes) {
				return;
			}
		} else {
			Attributes = 0xFF;
		}
		State[Channel & 7U] = Attributes;
		EEPROM_WriteBuffer(Offset, State);
		gMR_ChannelAttributes[Channel] = Attributes;
//	}
}

uint16_t gLootMenuSelect = 0;
uint16_t gLootMenuSelectOffset = 0;

#ifdef ENABLE_EMB_MENU
uint8_t a=20;
uint8_t b=40;
uint8_t c=48;
uint8_t d=32;
uint8_t e=8;
#endif

