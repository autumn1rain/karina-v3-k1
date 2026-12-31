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

#include "ui/menu.h"
#include "app/dtmf.h"
#include "bitmaps.h"
#include "dcs.h"
#include "driver/st7565.h"
#include "external/printf/printf.h"
#include "frequencies.h"
#include "helper/measurements.h"
#include "misc.h"
#include "settings.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/ui.h"
#include <string.h>

#include "driver/bk4819-regs.h"
#include "driver/bk4819.h"
#include "app/spectrum_api.h"



static const char MenuList[][8] = {
        // 0x00
    "Sql",
    "Step",
    "Power",
    "R_DCS",
    "R_CTCS",
    "T_DCS",
    "T_CTCS",
    "Shift",
    // 0x08
    "Offs",
    "W/N",
#ifdef ENABLE_SCRAMBLER
    "Scrambl",
#endif
    "BusyCL",
    "Mem_ch",
    "Save",
    "VOX",
    "Light",
    // 0x10
    "DW",
//    "XBand",
    "Beep",
    "TxTime",
//    "Voice",
    "Scan",
    "Name",
//    "KeyLock",
    // 0x18
#ifdef ENABLE_SCANLIST_MENU
    "ScAdd1",
    "ScAdd2",
#endif
    "STE",
//    "RP STE",
    "Mic",
//    "1 Call",
    "SList",

  //  "SList1",
    // 0x20
  //  "SList2",
#ifdef ENABLE_PTT_ID
//    "ANI ID",
//    "UPCode",
//    "DWCode",
//1    "D ST",
    "D Resp",
//2    "D Hold",
    // 0x28
//3    "D Prel",
    "PTT ID",
    "D Decd",
    "D List",
#endif
//    "PonMsg",
    "Roger",
//    "Voltage",
    "Modulat",
	"AM_fix",
	"AMf_lvl",
	"LNA_hi",
	"rx_filt",
	"tx_filt",
// 0x30
    "Del_ch",
    "Reset",
	
	"Rename",
#ifdef ENABLE_MEMPRESET	
	"Preset",
//	"MemSlot",
#endif	
	"Sql2",
	
#ifdef ENABLE_LOOT_FREQ
	"Loot",
#endif

#ifdef ENABLE_MENU_TXB
    "Tx 350",
#endif
    "F Lock",
#ifdef ENABLE_MENU_TXB
    "Tx 200",
    "Tx 500",
#endif
    "Tx All",
    // 0x38
#ifdef ENABLE_SCRAMBLER
//    "ScramEn",
#endif
	"Sat",
//	"Dev",
	"F_Corr",

#ifdef ENABLE_CALIB_SQL
	"r.Open",
	"r.Close",
	"n.Open",
	"n.Close",
	"g.Close",
	"g.Open",
#endif

#ifdef ENABLE_EMB_MENU
	"a",
	"b",
	"c",
	"d",
	"e",
#endif

#ifdef ENABLE_MENU_CALIB

#endif
	
	"PWR",
	
};

static const char gSubMenu_TXP[3][5] = {
    "LOW",
    "MID",
    "HIGH",
};

static const char gSubMenu_SFT_D[5][4] = {//prscn
    "OFF",
    "+",
    "-",
	"upc",
	"scn",//prscn
};



static const char gSubMenu_SAVE[6][4] = {
	"OFF", "1:1", "1:2", "1:3", "1:4", "MAX",
};


static const char gSubMenu_CHAN[4][5] = {
    "OFF",
	"CH_A",
    "CH_B",
	"SCAN",
};


static const char gSubMenu_SC_REV[3][3] = {
    "TO",
    "CO",
    "SE",
};

static const char gSubMenu_MDF[4][7] = {"FREQ", "CHAN", "NAME", "NAME+F"};

#ifdef ENABLE_PTT_ID
static const char gSubMenu_D_RSP[4][6] = {
    "NULL",
    "RING",
    "REPLY",
    "BOTH",
};

static const char gSubMenu_PTT_ID[4][5] = {
    "OFF",
    "BOT",
    "EOT",
    "BOTH",
};
#endif


static const char gSubMenu_RESET[2][4] = {
    "VFO",
    "ALL",
};

static const char gSubMenu_F_LOCK[5][7] = {
    "OFF", "FCC", "CE", "GB", "LPDPMR",
};

const char gSubMenuBacklight[8][4] = {"OFF",  "KEY", "2s", "5s", "10s", "20s", "2m", "ON"};

static const char *defaultEnableDisable[3] = {"DEFAULT", "ENABLE", "DISABLE"};
static const char *offOn[3] = {"OFF", "ON"};

bool gIsInSubMenu;

uint8_t gMenuCursor;
#ifdef ENABLE_MENU_CSS_SCAN
int8_t gMenuScrollDirection;
#endif
uint32_t gSubMenuSelection;
uint8_t gSubSubMenuSelection;

void UI_DisplayMenu(void) {
  char String[16];
  #ifdef ENABLE_PTT_ID
  char Contact[16];
  #endif
  uint8_t i;

  memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

  uint8_t offset = Clamp(gMenuCursor - 2, 0, gMenuListCount - 6);
  for (i = 0; i < 6; ++i) {
    const char *s = MenuList[i + offset];
    bool isCurrent = gMenuCursor == i + offset;
    if (isCurrent) {
      UI_PrintStringSmallBold(s, 0, 0, i);
    } else {
      UI_PrintStringSmall(s, 0, 0, i);
    }
  }

  uint8_t menuScrollbarPosY =
      ConvertDomain(gMenuCursor, 0, gMenuListCount, 0, 7 * 8 - 3);

  for (i = 0; i < 7; ++i) {
    gFrameBuffer[i][49] = 0xFF;
  }

  for (uint8_t a = 0; a < 3; ++a) {
    PutPixel(48, menuScrollbarPosY + a, true);
    PutPixel(50, menuScrollbarPosY + a, true);
  }

  sprintf(String, "%03u", gMenuCursor + 1);
  UI_PrintStringSmallest(String, 36, 49, false, true);
  if (gIsInSubMenu) {
    memcpy(gFrameBuffer[0] + 50, BITMAP_CurrentIndicator,
           sizeof(BITMAP_CurrentIndicator));
  }

  memset(String, 0, sizeof(String));

  switch (gMenuCursor) {

  case MENU_AMLVL:
	desired_rssi = ((160 - gSubMenuSelection) * 2);
  case MENU_SQL:
  case MENU_SQL_B:
  case MENU_ROGER://

#ifdef ENABLE_MEMPRESET
	case MENU_PRESET:
#endif

#ifdef ENABLE_CALIB_SQL
	case MENU_rOpen:
	case MENU_rClose:
	case MENU_nOpen:
	case MENU_nClose:
	case MENU_gClose:
	case MENU_gOpen:
#endif  

#ifdef ENABLE_EMB_MENU
	case MENU_a:
	case MENU_b:
	case MENU_c:
	case MENU_d:
	case MENU_e:
		
#endif
#ifdef ENABLE_MENU_CALIB

#endif
  

  case MENU_RX3K:
  case MENU_TX3K:
  case MENU_PWR:
  case MENU_MIC:
    sprintf(String, "%d", gSubMenuSelection);
    break;
	
  case MENU_RENAME:
    gEeprom.VfoInfo[gEeprom.TX_VFO].Name[gSubSubMenuSelection] = gSubMenuSelection;
    memmove(String, gEeprom.VfoInfo[gEeprom.TX_VFO].Name, 10);
	String[11] = 0;
	break;

  case MENU_STEP:
    sprintf(String, "%d.%02dKHz", StepFrequencyTable[gSubMenuSelection] / 100,
            StepFrequencyTable[gSubMenuSelection] % 100);
    break;
#ifdef ENABLE_LOOT_FREQ
  case MENU_S_LOOT:
    sprintf(String, "%u.%05u", s_loot_table[gSubMenuSelection] / 100000,
            s_loot_table[gSubMenuSelection] % 100000);

    break;
#endif

  case MENU_TXP:
    strcpy(String, gSubMenu_TXP[gSubMenuSelection]);
    break;
	
  case MENU_F_CORR:
	sprintf(String, "%d%s", ((~(int8_t)gSubMenuSelection + 1) * 855 / 100), "0hz");
	
	BK4819_WriteRegister(BK4819_REG_3B, (int16_t)((int8_t)gSubMenuSelection) + 22656);
	BK4819_WriteRegister(BK4819_REG_30, regs_cache[BK4819_REG_30] & ~BK4819_REG_30_ENABLE_VCO_CALIB);
	BK4819_WriteRegister(BK4819_REG_30, regs_cache[BK4819_REG_30] | BK4819_REG_30_ENABLE_VCO_CALIB);
	break;

  case MENU_R_DCS:
  case MENU_T_DCS:
    if (gSubMenuSelection == 0) {
      strcpy(String, "OFF");
    } else if (gSubMenuSelection < 105) {
      sprintf(String, "D%03oN", DCS_Options[gSubMenuSelection - 1]);
    } else {
      sprintf(String, "D%03oI", DCS_Options[gSubMenuSelection - 105]);
    }
    break;

  case MENU_R_CTCS:
  case MENU_T_CTCS:
    if (gSubMenuSelection == 0) {
      strcpy(String, "OFF");
    } else {
      sprintf(String, "%d.%dHz", CTCSS_Options[gSubMenuSelection - 1] / 10,
              CTCSS_Options[gSubMenuSelection - 1] % 10);
    }
    break;

  case MENU_SFT_D:
    strcpy(String, gSubMenu_SFT_D[gSubMenuSelection]);
    break;

  case MENU_OFFSET:
    if (!gIsInSubMenu || gInputBoxIndex == 0) {
      sprintf(String, "%d.%05d", gSubMenuSelection / 100000, gSubMenuSelection % 100000);
      break;
    }
    for (i = 0; i < 3; ++i) {
      if (gInputBox[i] == 10) {
        String[i] = '-';
      } else {
        String[i] = gInputBox[i] + '0';
      }
    }
    String[3] = '.';
    for (i = 3; i < 6; ++i) {
      if (gInputBox[i] == 10) {
        String[i + 1] = '-';
      } else {
        String[i + 1] = gInputBox[i] + '0';
      }
    }
    String[7] = '-';
    String[8] = '-';
    String[9] = 0;
    String[10] = 0;
    String[11] = 0;
    break;

  case MENU_W_N:
    strcpy(String, bwNames[gSubMenuSelection]);
    break;

#ifdef ENABLE_SCRAMBLER
  case MENU_SCR:
#endif
#ifdef ENABLE_VOX
  case MENU_VOX:
    if (gSubMenuSelection == 0) {
      strcpy(String, "OFF");
    } else {
      sprintf(String, "%d", gSubMenuSelection);
    }
    break;
#endif

  case MENU_ABR:
		if(gSubMenuSelection < 8){
			strcpy(String, gSubMenuBacklight[gSubMenuSelection]);
		}else{
			sprintf(String, "%d bri", (gSubMenuSelection & 0b111));
		}
    break;

  case MENU_ALL_TX:
    strcpy(String, defaultEnableDisable[gSubMenuSelection]);
    break;

	case MENU_LNA:
		if(manAGC){ strcpy(String, "MAN"); break; }
		
  case MENU_BCL:
  case MENU_BEEP:
#ifdef ENABLE_SCANLIST_MENU
  case MENU_S_ADD1:
  case MENU_S_ADD2:
#endif
  #ifdef ENABLE_PTT_ID
  case MENU_D_DCD:
  #endif
#ifdef ENABLE_MENU_TXB
  case MENU_350TX:
  case MENU_200TX:
  case MENU_500TX:
#endif
  
  case MENU_Sat:
  case MENU_AMFIX:
  case MENU_STE:
    strcpy(String, offOn[gSubMenuSelection]);
    break;
  case MENU_AM:
    strcpy(String, modulationTypeOptions[gSubMenuSelection]);
    break;

  case MENU_MEM_CH:
  case MENU_DEL_CH:
    UI_GenerateChannelStringEx(
        String, RADIO_CheckValidChannel((uint16_t)gSubMenuSelection, false, 0),
        (uint8_t)gSubMenuSelection);
    break;

  case MENU_SAVE:
    strcpy(String, gSubMenu_SAVE[gSubMenuSelection]);
    break;

  case MENU_TDR:
    strcpy(String, gSubMenu_CHAN[gSubMenuSelection]);
    break;

  case MENU_TOT:
    if (gSubMenuSelection == 0) {
      strcpy(String, "OFF");
    } else {
      sprintf(String, "%dmin", gSubMenuSelection);
    }
    break;


  case MENU_SC_REV:
    strcpy(String, gSubMenu_SC_REV[gSubMenuSelection]);
    break;

  case MENU_MDF:
    strcpy(String, gSubMenu_MDF[gSubMenuSelection]);
    break;


  case MENU_S_LIST:
    sprintf(String, "LIST%d", gSubMenuSelection);
    break;
#ifdef ENABLE_PTT_ID
  case MENU_ANI_ID:
    strcpy(String, gEeprom.ANI_DTMF_ID);
    break;

  case MENU_UPCODE:
    strcpy(String, gEeprom.DTMF_UP_CODE);
    break;

  case MENU_DWCODE:
    strcpy(String, gEeprom.DTMF_DOWN_CODE);
    break;

  case MENU_D_RSP:
    strcpy(String, gSubMenu_D_RSP[gSubMenuSelection]);
    break;

  case MENU_D_HOLD:
    sprintf(String, "%ds", gSubMenuSelection);
    break;

  case MENU_D_PRE:
    sprintf(String, "%d*10ms", gSubMenuSelection);
    break;

  case MENU_PTT_ID:
    strcpy(String, gSubMenu_PTT_ID[gSubMenuSelection]);
    break;

  case MENU_D_LIST:
    gIsDtmfContactValid =
        DTMF_GetContact((uint8_t)gSubMenuSelection - 1, Contact);
    if (!gIsDtmfContactValid) {
      // Ghidra being weird again...
      memcpy(String, "NULL\0\0\0", 8);
    } else {
      memcpy(String, Contact, 8);
    }
    break;
#endif


  case MENU_RESET:
    strcpy(String, gSubMenu_RESET[gSubMenuSelection]);
    break;

  case MENU_F_LOCK:
    strcpy(String, gSubMenu_F_LOCK[gSubMenuSelection]);
    break;
  }



#ifdef ENABLE_CALIB_SQL
	
  switch(gMenuCursor){
	case MENU_rOpen: gTxVfo->SquelchOpenRSSIThresh = gSubMenuSelection; break;
	case MENU_rClose: gTxVfo->SquelchCloseRSSIThresh = gSubMenuSelection; break;
	case MENU_nOpen: gTxVfo->SquelchOpenNoiseThresh = gSubMenuSelection; break;
	case MENU_nClose: gTxVfo->SquelchCloseNoiseThresh = gSubMenuSelection; break;
	case MENU_gClose: gTxVfo->SquelchCloseGlitchThresh = gSubMenuSelection; break;
	case MENU_gOpen: gTxVfo->SquelchOpenGlitchThresh = gSubMenuSelection; break;
	case MENU_PWR: 
					BK4819_SetupPowerAmplifier(gSubMenuSelection, gTxVfo->pTX->Frequency);
					break;
  }
  if(gMenuCursor >= MENU_rOpen && gMenuCursor <= MENU_gOpen){
	  BK4819_SetupSquelch(gTxVfo->SquelchOpenRSSIThresh, gTxVfo->SquelchCloseRSSIThresh, gTxVfo->SquelchOpenNoiseThresh,
		gTxVfo->SquelchCloseNoiseThresh, gTxVfo->SquelchCloseGlitchThresh, gTxVfo->SquelchOpenGlitchThresh);
  }
#endif


  UI_PrintString(String, 50, 127, 2, 8, true);

  if (gMenuCursor == MENU_OFFSET) {
    UI_PrintString("MHz", 50, 127, 4, 8, true);
  }

  if ((gMenuCursor == MENU_RESET || gMenuCursor == MENU_MEM_CH ||
       gMenuCursor == MENU_DEL_CH) &&
      gAskForConfirmation) {

	strcpy(String, (gAskForConfirmation == 1) ? "SURE?" : "WAIT!");
	
    UI_PrintString(String, 50, 127, 4, 8, true);
  }

  if ((gMenuCursor == MENU_R_CTCS || gMenuCursor == MENU_R_DCS) &&
      gCssScanMode != CSS_SCAN_MODE_OFF) {
    UI_PrintString("SCAN", 50, 127, 4, 8, true);
  }

/*  if (gMenuCursor == MENU_UPCODE) {
    if (strlen(gEeprom.DTMF_UP_CODE) > 8) {
      UI_PrintString(gEeprom.DTMF_UP_CODE + 8, 50, 127, 4, 8, true);
    }
  }
  if (gMenuCursor == MENU_DWCODE) {
    if (strlen(gEeprom.DTMF_DOWN_CODE) > 8) {
      UI_PrintString(gEeprom.DTMF_DOWN_CODE + 8, 50, 127, 4, 8, true);
    }
  }*/

#ifdef ENABLE_PTT_ID
  if (gMenuCursor == MENU_D_LIST && gIsDtmfContactValid) {
    Contact[11] = 0;
    memcpy(&gDTMF_ID, Contact + 8, 4);
    sprintf(String, "ID:%s", Contact + 8);
    UI_PrintString(String, 50, 127, 4, 8, true);
  }
#endif

  if (gMenuCursor == MENU_R_CTCS || gMenuCursor == MENU_T_CTCS ||
      gMenuCursor == MENU_R_DCS || gMenuCursor == MENU_T_DCS 
	  #ifdef ENABLE_PTT_ID
	  ||  gMenuCursor == MENU_D_LIST
	  #endif
	  #ifdef ENABLE_LOOT_FREQ
	  ||  gMenuCursor == MENU_S_LOOT
	  #endif
	  ) {
    uint8_t Offset;

    NUMBER_ToDigits((uint8_t)gSubMenuSelection, String);
	#ifdef ENABLE_PTT_ID
    Offset = (gMenuCursor == MENU_D_LIST) ? 2 : 3;
	#else
	Offset = 3;
	#endif
    UI_DisplaySmallDigits(Offset, String + (9 - Offset), 105, 0);
	
#ifdef ENABLE_LOOT_TONE
	if(gMenuCursor == MENU_S_LOOT){
		///
		
		
		
		findNames(&s_loot_table[gSubMenuSelection]);
		if(currentChan){
			sprintf(String, "%u %s", currentChan + 1, currentName);
			UI_PrintStringSmallest(String, 55, 10, false, true);
		}

		
		if(s_lasttime[gSubMenuSelection]){
			uint16_t minutes_global = (uint16_t)(gGlobalSysTickCounter / 800 / 60) + 1;
			uint16_t minutes_ago = minutes_global - s_lasttime[gSubMenuSelection];
			uint16_t hours = minutes_ago / 60;
			uint16_t minutes = minutes_ago % 60;
			sprintf(String, "%02u:%02um ago", hours, minutes);
			UI_PrintStringSmallest(String, 62, 2, false, true);
		}
		
		
		
		if(s_loot_codetype[gSubMenuSelection] == 1){
			sprintf(String, "%d.%d", CTCSS_Options[(s_loot_code[gSubMenuSelection])] / 10,
			CTCSS_Options[(s_loot_code[gSubMenuSelection])] % 10);
		}
		else if(s_loot_codetype[gSubMenuSelection] == 2){
			sprintf(String, "D%03o", DCS_Options[(s_loot_code[gSubMenuSelection])]);
		}
		else{
			goto Skip2;
		}
		UI_PrintString(String, 50, 127, 4, 8, true);
		
		
	}
#endif
	
  }
  
  if(gMenuCursor == MENU_RENAME){
	  UI_PrintStringSmall("up/down/*", 57, 127, 5);
  }
  
	Skip2:

  ST7565_BlitFullScreen();
}

