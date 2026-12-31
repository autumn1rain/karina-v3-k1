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

#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stdint.h>
#include "radio.h"


enum {
	F_LOCK_OFF = 0U,
	F_LOCK_FCC = 1U,
	F_LOCK_CE  = 2U,
	F_LOCK_GB  = 3U,
	F_LOCK_LPD_PMR = 4U,
};

enum {
	SCAN_RESUME_TO = 0U,
	SCAN_RESUME_CO = 1U,
	SCAN_RESUME_SE = 2U,
};

enum {
	CROSS_BAND_OFF = 0U,
	CROSS_BAND_CHAN_A = 1U,
	CROSS_BAND_CHAN_B = 2U,
};

enum {
	DUAL_WATCH_OFF = 0U,
	DUAL_WATCH_CHAN_A = 1U,
	DUAL_WATCH_CHAN_B = 2U,
};

enum {
	FREQUENCY_DEVIATION_OFF = 0U,
	FREQUENCY_DEVIATION_ADD = 1U,
	FREQUENCY_DEVIATION_SUB = 2U,
};

enum {
	OUTPUT_POWER_LOW = 0U,
	OUTPUT_POWER_MID = 1U,
	OUTPUT_POWER_HIGH = 2U,
};


enum ALARM_Mode_t {
	ALARM_MODE_SITE = 0U,
	ALARM_MODE_TONE = 1U,
};

typedef enum ALARM_Mode_t ALARM_Mode_t;

enum CHANNEL_DisplayMode_t {
	MDF_FREQUENCY,
	MDF_CHANNEL,
	MDF_NAME,
    MDF_NAME_FREQ,
};

typedef enum CHANNEL_DisplayMode_t CHANNEL_DisplayMode_t;

typedef struct {
	uint8_t ScreenChannel[2];
	uint8_t FreqChannel[2];
	uint8_t MrChannel[2];
	uint8_t RX_VFO;
	uint8_t TX_VFO;
	uint32_t POWER_ON_PASSWORD;
	uint8_t SQUELCH_LEVEL[2];
	uint8_t TX_TIMEOUT_TIMER;
	bool KEY_LOCK;
#ifdef ENABLE_VOX
	bool VOX_SWITCH;
	uint8_t VOX_LEVEL;
#endif
	bool BEEP_CONTROL;
	uint8_t CHANNEL_DISPLAY_MODE;
	bool TAIL_NOTE_ELIMINATION;
	bool VFO_OPEN;
	uint8_t DUAL_WATCH;
	uint8_t CROSS_BAND_RX_TX;
	uint8_t BATTERY_SAVE;
	uint8_t BACKLIGHT;
	uint8_t BRI;
	uint8_t SCAN_RESUME_MODE;
	uint8_t SCAN_LIST_DEFAULT;
	bool SCAN_LIST_ENABLED[2];
	uint8_t SCANLIST_PRIORITY_CH1[2];
	uint8_t SCANLIST_PRIORITY_CH2[2];
	uint16_t VOX1_THRESHOLD;
	uint16_t VOX0_THRESHOLD;
	uint16_t FM_SelectedFrequency;
	uint8_t FM_SelectedChannel;
	bool FM_IsMrMode;
	uint16_t FM_FrequencyPlaying;
	uint16_t FM_LowerLimit;
	uint16_t FM_UpperLimit;
	ALARM_Mode_t ALARM_MODE;
	uint8_t ROGER;
	uint8_t REPEATER_TAIL_TONE_ELIMINATION;
	uint8_t KEY_1_SHORT_PRESS_ACTION;
	uint8_t KEY_1_LONG_PRESS_ACTION;
	uint8_t KEY_2_SHORT_PRESS_ACTION;
	uint8_t KEY_2_LONG_PRESS_ACTION;
	uint8_t MIC_SENSITIVITY;
	uint8_t MIC_SENSITIVITY_TUNING;
#ifdef ENABLE_PTT_ID
	char ANI_DTMF_ID[8];
	char KILL_CODE[8];
	char REVIVE_CODE[8];
	char DTMF_UP_CODE[16];
	char DTMF_DOWN_CODE[16];
	char DTMF_SEPARATE_CODE;
	char DTMF_GROUP_CALL_CODE;
	uint8_t DTMF_DECODE_RESPONSE;
	uint8_t DTMF_AUTO_RESET_TIME;
	uint16_t DTMF_PRELOAD_TIME;
	uint16_t DTMF_FIRST_CODE_PERSIST_TIME;
	uint16_t DTMF_HASH_CODE_PERSIST_TIME;
	uint16_t DTMF_CODE_PERSIST_TIME;
	uint16_t DTMF_CODE_INTERVAL_TIME;
	bool DTMF_SIDE_TONE;
	bool PERMIT_REMOTE_KILL;
#endif
	int16_t BK4819_XTAL_FREQ_LOW;
	uint8_t VOLUME_GAIN;
	uint8_t DAC_GAIN;
	VFO_Info_t VfoInfo[2];
	bool Sat;
	uint16_t DEV;
	uint16_t TX3K;
	uint16_t RX3K;
	uint16_t TX300hz;
	bool AMFIX;
	uint8_t RX3K_i;
	uint8_t TX3K_i;
	bool LNA;
	uint16_t REG13;
#ifdef ENABLE_AUTO_ATT
	bool peakRssi;
	uint8_t atti;
#endif
	uint8_t afc;
} EEPROM_Config_t;

extern EEPROM_Config_t gEeprom;

extern const uint16_t RX3K[4];
extern const uint16_t RX3H1[4];
extern const uint16_t TX3K[4];

extern const uint16_t CMP[6];
extern const uint16_t CMPx[6];

#ifdef ENABLE_BRUT_TONE
extern bool brutTone;
extern bool brutOffset;
#endif



extern bool isSettingsStored;
extern bool manAGC;


extern uint8_t rxtx;
extern uint8_t ndelay;
#ifdef ENABLE_AUTO_SUBTONE
extern bool auto_ctcss;
#endif
extern bool after_rx;
extern bool repeat_rxtx;
extern bool rxtx_nextch;
extern bool dyn_vol;
extern bool frand;
#ifdef ENABLE_DYN_SCR
extern bool dyn_scr;
#endif
extern uint16_t rxtx_rdelay;
extern bool close_call;

extern uint8_t  reg6f;
extern uint16_t p_rssi;
#ifdef ENABLE_AUTO_SUBTONE
extern uint8_t t_codetype;
extern uint8_t	t_code;
#endif

#ifdef ENABLE_AUTO_BLACKLIST
extern bool isQRM;
extern bool QRM_comp1;
extern bool QRM_comp2;
extern bool QRM_comp3;
#endif
extern uint8_t  cclvl[2];
#define dwscan att_spec_on
extern bool dwscan;
extern bool pttHolder;

#define monitor monitorMode
extern bool monitor;

extern int32_t afc_corr[2];
extern uint8_t gCurrentXtal;

#ifdef ENABLE_MEMPRESET
extern uint16_t memshift;
#define MEMSHIFTADDR 0x1F90 //after calib
#endif
#define MEMSHIFTSIZE 0x2A00

extern bool ScheduleCheckNois;
extern bool scheduleCloseCall;

void SETTINGS_SaveFM(void);
void SETTINGS_SaveVfoIndices(void);
void SETTINGS_SaveSettings(void);
void SETTINGS_SaveChannel(uint8_t Channel, uint8_t VFO, 		VFO_Info_t *pVFO, uint8_t Mode);
void SETTINGS_UpdateChannel(uint8_t Channel, const VFO_Info_t *pVFO, bool bUpdate);


extern uint16_t gLootMenuSelect;
extern uint16_t gLootMenuSelectOffset;

extern volatile uint32_t gGlobalSysTickCounter;

#ifdef ENABLE_EMB_MENU
extern uint8_t a;
extern uint8_t b;
extern uint8_t c;
extern uint8_t d;
extern uint8_t e;
#endif

#endif

