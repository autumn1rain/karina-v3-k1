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

#ifndef UI_MENU_H
#define UI_MENU_H

#include <stdbool.h>
#include <stdint.h>

enum {
	MENU_SQL		= 0,
	MENU_STEP,
	MENU_TXP,
	MENU_R_DCS,
	MENU_R_CTCS,
	MENU_T_DCS,
	MENU_T_CTCS,
	MENU_SFT_D,
	MENU_OFFSET,
	MENU_W_N,
#ifdef ENABLE_SCRAMBLER
	MENU_SCR,
#endif
	MENU_BCL,
	MENU_MEM_CH,
	MENU_SAVE,
#ifdef ENABLE_VOX
	MENU_VOX,
#endif
	MENU_ABR,
	MENU_TDR,
//	MENU_WX,
	MENU_BEEP,
	MENU_TOT,
//	MENU_VOICE,
	MENU_SC_REV,
	MENU_MDF,
//	MENU_AUTOLK,
#ifdef ENABLE_SCANLIST_MENU
	MENU_S_ADD1,
	MENU_S_ADD2,
#endif
	MENU_STE,
//	MENU_RP_STE,
	MENU_MIC,
//	MENU_1_CALL,
	MENU_S_LIST,

//	MENU_SLIST1,
//	MENU_SLIST2,
#ifdef ENABLE_PTT_ID
//	MENU_ANI_ID,
//	MENU_UPCODE,
//	MENU_DWCODE,
//1	MENU_D_ST,
	MENU_D_RSP,
//2	MENU_D_HOLD,
//3	MENU_D_PRE,
	MENU_PTT_ID,
	MENU_D_DCD,
	MENU_D_LIST,
#endif
//	MENU_PONMSG,
	MENU_ROGER,
//	MENU_VOL,
	MENU_AM,
	MENU_AMFIX,
	MENU_AMLVL,
	MENU_LNA,
	MENU_RX3K,
	MENU_TX3K,
	MENU_DEL_CH,
	MENU_RESET,
	
	MENU_RENAME,
#ifdef ENABLE_MEMPRESET
	MENU_PRESET,
#endif
	MENU_SQL_B,
	
#ifdef ENABLE_LOOT_FREQ
	MENU_S_LOOT,
#endif

#ifdef ENABLE_MENU_TXB	
	MENU_350TX,
#endif
	MENU_F_LOCK,
#ifdef ENABLE_MENU_TXB
	MENU_200TX,
	MENU_500TX,
#endif
	MENU_ALL_TX,
#ifdef ENABLE_SCRAMBLER
//	MENU_SCREN,
#endif
	MENU_Sat,
//	MENU_DEV,

	MENU_F_CORR,

#ifdef ENABLE_CALIB_SQL
	MENU_rOpen,
	MENU_rClose,
	MENU_nOpen,
	MENU_nClose,
	MENU_gClose,
	MENU_gOpen,
#endif

#ifdef ENABLE_EMB_MENU
	MENU_a,
	MENU_b,
	MENU_c,
	MENU_d,
	MENU_e,
#endif
#ifdef ENABLE_MENU_CALIB

#endif
	
	MENU_PWR,
	
};

extern bool gIsInSubMenu;

extern uint8_t gMenuCursor;
#ifdef ENABLE_MENU_CSS_SCAN
extern int8_t gMenuScrollDirection;
#endif
extern uint32_t gSubMenuSelection;
extern uint8_t gSubSubMenuSelection;

void UI_DisplayMenu(void);

#endif

extern int16_t desired_rssi;

