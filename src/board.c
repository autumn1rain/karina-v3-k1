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

#include "driver/bk4819.h"
#include "driver/eeprom.h"

#ifdef ENABLE_FMRADIO
    #include "app/fm.h"
#endif
#include "board.h"
#include "py32f071_ll_bus.h"
#include "py32f071_ll_gpio.h"
#include "py32f071_ll_rcc.h"
#include "py32f071_ll_adc.h"

#ifdef ENABLE_VOICE
#include "driver/voice.h"
#endif

#ifdef ENABLE_FMRADIO
    #include "driver/bk1080.h"
#endif

#include "driver/crc.h"
#include "driver/py25q16.h"
#include "driver/gpio.h"
#include "driver/st7565.h"
#include "frequencies.h"
#include "helper/battery.h"
#include "misc.h"
#include "settings.h"
#include "app/spectrum_api.h"


static const uint32_t gDefaultFrequencyTable[5] = {
	14550000,
	14552500,
	43350000,
	43537500,
	44609375,
};




void BOARD_GPIO_Init(void) {
  LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOA   //
                          | LL_IOP_GRP1_PERIPH_GPIOB //
                          | LL_IOP_GRP1_PERIPH_GPIOC //
                          | LL_IOP_GRP1_PERIPH_GPIOF //
  );

  LL_GPIO_InitTypeDef InitStruct;
  LL_GPIO_StructInit(&InitStruct);
  InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
  InitStruct.Pull = LL_GPIO_PULL_UP;
  InitStruct.Speed = LL_GPIO_SPEED_FREQ_VERY_HIGH;

  // ---------------------
  // Input pins

  InitStruct.Mode = LL_GPIO_MODE_INPUT;

  // Keypad rows: PB15:12
  InitStruct.Pin =
      LL_GPIO_PIN_15 | LL_GPIO_PIN_14 | LL_GPIO_PIN_13 | LL_GPIO_PIN_12;
  LL_GPIO_Init(GPIOB, &InitStruct);

  // PTT: PB10
  InitStruct.Pin = LL_GPIO_PIN_10;
  LL_GPIO_Init(GPIOB, &InitStruct);

  // -----------------------
  //  Output pins

  LL_GPIO_SetOutputPin(GPIOA, LL_GPIO_PIN_6); // LCD A0
  LL_GPIO_SetOutputPin(GPIOB, LL_GPIO_PIN_2); // LCD CS

  InitStruct.Mode = LL_GPIO_MODE_OUTPUT;

  // Keypad cols: PB6:3
  InitStruct.Pin =
      LL_GPIO_PIN_6 | LL_GPIO_PIN_5 | LL_GPIO_PIN_4 | LL_GPIO_PIN_3;
  LL_GPIO_Init(GPIOB, &InitStruct);

  // Audio PA: PA8
  // LCD A0: PA6
  // SPI flash CS: PA3
  InitStruct.Pin = LL_GPIO_PIN_8 | LL_GPIO_PIN_6 | LL_GPIO_PIN_3;
  LL_GPIO_Init(GPIOA, &InitStruct);

  // BK4829 SCK: B8
  // BK4829 SDA: B9
  // LCD CS: PB2
  InitStruct.Pin = LL_GPIO_PIN_9 | LL_GPIO_PIN_8 | LL_GPIO_PIN_2;
  LL_GPIO_Init(GPIOB, &InitStruct);

  // Flashlight: PC13
  InitStruct.Pin = LL_GPIO_PIN_13;
  LL_GPIO_Init(GPIOC, &InitStruct);

  // BK1080 SCK: PF5
  // BK1080 SDA: PF6
  InitStruct.Pin = LL_GPIO_PIN_6 | LL_GPIO_PIN_5;
  LL_GPIO_Init(GPIOF, &InitStruct);

  // Backlight: PF8
  // BK4819 CS: PF9
  InitStruct.Pin = LL_GPIO_PIN_9 | LL_GPIO_PIN_8;
  LL_GPIO_Init(GPIOF, &InitStruct);
}


void BOARD_ADC_Init(void)
{
    LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOB);
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_0 | LL_GPIO_PIN_1, LL_GPIO_MODE_ANALOG);

    LL_APB1_GRP2_EnableClock(LL_APB1_GRP2_PERIPH_ADC1);
    LL_RCC_SetADCClockSource(LL_RCC_ADC_CLKSOURCE_PCLK_DIV4);

    LL_ADC_SetCommonPathInternalCh(ADC1_COMMON, LL_ADC_PATH_INTERNAL_NONE);
    LL_ADC_SetResolution(ADC1, LL_ADC_RESOLUTION_12B);
    LL_ADC_SetDataAlignment(ADC1, LL_ADC_DATA_ALIGN_RIGHT);
    LL_ADC_SetSequencersScanMode(ADC1, LL_ADC_SEQ_SCAN_DISABLE);
    LL_ADC_REG_SetTriggerSource(ADC1, LL_ADC_REG_TRIG_SOFTWARE);
    LL_ADC_REG_SetContinuousMode(ADC1, LL_ADC_REG_CONV_SINGLE);
    LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_NONE);
    LL_ADC_REG_SetSequencerLength(ADC1, LL_ADC_REG_SEQ_SCAN_DISABLE);
    LL_ADC_REG_SetSequencerDiscont(ADC1, LL_ADC_REG_SEQ_DISCONT_DISABLE);
    LL_ADC_REG_SetSequencerDiscont(ADC1, LL_ADC_REG_SEQ_DISCONT_DISABLE);
    LL_ADC_REG_SetSequencerRanks(ADC1, LL_ADC_REG_RANK_1, LL_ADC_CHANNEL_8);
    LL_ADC_SetChannelSamplingTime(ADC1, LL_ADC_CHANNEL_8, LL_ADC_SAMPLINGTIME_41CYCLES_5);

    LL_ADC_StartCalibration(ADC1);
    while (LL_ADC_IsCalibrationOnGoing(ADC1))
        ;

    LL_ADC_Enable(ADC1);
}

void BOARD_ADC_GetBatteryInfo(uint16_t *pVoltage, uint16_t *pCurrent){
	
    LL_ADC_REG_StartConversionSWStart(ADC1);
    while (!LL_ADC_IsActiveFlag_EOS(ADC1))
        ;
    LL_ADC_ClearFlag_JEOS(ADC1);

    *pVoltage = LL_ADC_REG_ReadConversionData12(ADC1);
    *pCurrent = 0;
}





void BOARD_Init(void) {
  BOARD_GPIO_Init();
  BOARD_ADC_Init();
 #ifdef ENABLE_VOICE
    VOICE_Init();
#endif
    PY25Q16_Init();
    ST7565_Init();
	
#ifdef ENABLE_FMRADIO
	BK1080_Init(gEeprom.FM_FrequencyPlaying, false);
#endif

#if defined(ENABLE_UART) || defined(ENABLED_AIRCOPY)
    CRC_Init();
#endif
}

void BOARD_EEPROM_Init(void)
{
	uint8_t Data[16];
	uint8_t i;

	memset(Data, 0, sizeof(Data));

	// 0E70..0E77
	EEPROM_ReadBuffer(0x0E70, Data, 8);
	gEeprom.SQUELCH_LEVEL[0] = Data[1] & 0b1111;
	gEeprom.SQUELCH_LEVEL[1] = Data[1] >> 4;
	if(gEeprom.SQUELCH_LEVEL[0] > 9) gEeprom.SQUELCH_LEVEL[0] = gEeprom.SQUELCH_LEVEL[1] = 2;
	if(gEeprom.SQUELCH_LEVEL[1] == 0) gEeprom.SQUELCH_LEVEL[1] = gEeprom.SQUELCH_LEVEL[0];
	
	gEeprom.TX_TIMEOUT_TIMER = (Data[2] < 11) ? Data[2] : 1;
	gEeprom.KEY_LOCK         = (Data[4] <  2) ? Data[4] : false;
#ifdef ENABLE_VOX
	gEeprom.VOX_SWITCH       = (Data[5] <  2) ? Data[5] : false;
	gEeprom.VOX_LEVEL        = (Data[6] < 10) ? Data[6] : 0;
#endif
	gEeprom.MIC_SENSITIVITY  = (Data[7] <  6) ? Data[7] : 2;

	// 0E78..0E7F
	EEPROM_ReadBuffer(0x0E78, Data, 8);
	gEeprom.CHANNEL_DISPLAY_MODE  = (Data[1] < 4) ? Data[1] : MDF_NAME_FREQ;
	gEeprom.BATTERY_SAVE          = (Data[3] < 6) ? Data[3] : 3;
	gEeprom.DUAL_WATCH            = (Data[4] < 5) ? Data[4] : DUAL_WATCH_OFF;
	gEeprom.BACKLIGHT             = Data[5] & 0b111;
	gEeprom.BRI		              = (Data[5] >> 3) & 0b111;
	gEeprom.TAIL_NOTE_ELIMINATION = (Data[6] < 2) ? Data[6] : true;
	gEeprom.VFO_OPEN              = (Data[7] < 2) ? Data[7] : true;

	gCurrentXtal = 2;

	// 0E80..0E87
	EEPROM_ReadBuffer(0x0E80, Data, 8);
	gEeprom.ScreenChannel[0] = IS_VALID_CHANNEL(Data[0]) ? Data[0] : (FREQ_CHANNEL_FIRST + BAND6_400MHz);
	gEeprom.ScreenChannel[1] = IS_VALID_CHANNEL(Data[3]) ? Data[3] : (FREQ_CHANNEL_FIRST + BAND6_400MHz);
	gEeprom.MrChannel[0]     = IS_MR_CHANNEL(Data[1])    ? Data[1] : MR_CHANNEL_FIRST;
	gEeprom.MrChannel[1]     = IS_MR_CHANNEL(Data[4])    ? Data[4] : MR_CHANNEL_FIRST;
	gEeprom.FreqChannel[0]   = IS_FREQ_CHANNEL(Data[2])  ? Data[2] : (FREQ_CHANNEL_FIRST + BAND6_400MHz);
	gEeprom.FreqChannel[1]   = IS_FREQ_CHANNEL(Data[5])  ? Data[5] : (FREQ_CHANNEL_FIRST + BAND6_400MHz);

#if defined(ENABLE_FMRADIO)
	// 0E88..0E8F
	struct {
		uint16_t SelectedFrequency;
		uint8_t SelectedChannel;
		uint8_t IsMrMode;
		uint8_t Padding[4];
	} FM;

	EEPROM_ReadBuffer(0x0E88, &FM, 8);
	gEeprom.FM_LowerLimit = 760;
	gEeprom.FM_UpperLimit = 1080;
	if (FM.SelectedFrequency < gEeprom.FM_LowerLimit || FM.SelectedFrequency > gEeprom.FM_UpperLimit) {
		gEeprom.FM_SelectedFrequency = 1000;
	} else {
		gEeprom.FM_SelectedFrequency = FM.SelectedFrequency;
	}
	gEeprom.FM_FrequencyPlaying = gEeprom.FM_SelectedFrequency;//

	gEeprom.FM_SelectedChannel = FM.SelectedChannel;
	gEeprom.FM_IsMrMode = (FM.IsMrMode < 2) ? FM.IsMrMode : false;
	

	// 0E40..0E67
	EEPROM_ReadBuffer(0x0E40, gFM_Channels, sizeof(gFM_Channels));
	FM_ConfigureChannelState();
#endif

	// 0E90..0E97
	EEPROM_ReadBuffer(0x0E90, Data, 8);
	gEeprom.BEEP_CONTROL             = (Data[0] < 2) ? Data[0] : true;

	gEeprom.KEY_1_SHORT_PRESS_ACTION = (Data[1] < 9) ? Data[1] : 3;
	gEeprom.KEY_1_LONG_PRESS_ACTION  = (Data[2] < 9) ? Data[2] : 1;
	gEeprom.KEY_2_SHORT_PRESS_ACTION = (Data[3] < 9) ? Data[3] : 2;
	gEeprom.KEY_2_LONG_PRESS_ACTION  = (Data[4] < 9) ? Data[4] : 8;
	gEeprom.SCAN_RESUME_MODE         = (Data[5] < 3) ? Data[5] : SCAN_RESUME_CO;

	// 0E98..0E9F
	EEPROM_ReadBuffer(0x0E98, Data, 8);
	memcpy(&gEeprom.POWER_ON_PASSWORD, Data, 4);

	// 0EA0..0EA7
//	EEPROM_ReadBuffer(0x0EA0, Data, 8);		//mod1
//	gEeprom.VOICE_PROMPT = (Data[0] < 3) ? Data[0] : VOICE_PROMPT_CHINESE;

	// 0EA8..0EAF
	EEPROM_ReadBuffer(0x0EA8, Data, 8);
	gEeprom.ROGER                          = (Data[1] <  254) ? Data[1] : 1;//0
//	gEeprom.REPEATER_TAIL_TONE_ELIMINATION = (Data[2] < 11) ? Data[2] : 0;
	gEeprom.TX_VFO                     = (Data[3] <  2) ? Data[3] : 0;

#ifdef ENABLE_PTT_ID
	// 0ED0..0ED7
	EEPROM_ReadBuffer(0x0ED0, Data, 8);
//1	gEeprom.DTMF_SIDE_TONE               = (Data[0] <   2) ? Data[0] : true;
	gEeprom.DTMF_SEPARATE_CODE           = DTMF_ValidateCodes((char *)(Data + 1), 1) ? Data[1] : '*';
	gEeprom.DTMF_GROUP_CALL_CODE         = DTMF_ValidateCodes((char *)(Data + 2), 1) ? Data[2] : '#';
	gEeprom.DTMF_DECODE_RESPONSE         = (Data[3] <   4) ? Data[3] : 0;
	gEeprom.DTMF_AUTO_RESET_TIME         = (Data[4] <  61) ? Data[4] : 5;
	gEeprom.DTMF_PRELOAD_TIME            = (Data[5] < 101) ? Data[5] * 10 : 300;
	gEeprom.DTMF_FIRST_CODE_PERSIST_TIME = (Data[6] < 101) ? Data[6] * 10 : 100;
	gEeprom.DTMF_HASH_CODE_PERSIST_TIME  = (Data[7] < 101) ? Data[7] * 10 : 100;

	// 0ED8..0EDF
	EEPROM_ReadBuffer(0x0ED8, Data, 8);
	gEeprom.DTMF_CODE_PERSIST_TIME  = (Data[0] < 101) ? Data[0] * 10 : 100;
	gEeprom.DTMF_CODE_INTERVAL_TIME = (Data[1] < 101) ? Data[1] * 10 : 100;
	gEeprom.PERMIT_REMOTE_KILL      = (Data[2] <   2) ? Data[2] : true;

	// 0EE0..0EE7
	EEPROM_ReadBuffer(0x0EE0, Data, 8);
	if (DTMF_ValidateCodes((char *)Data, 8)) {
		memcpy(gEeprom.ANI_DTMF_ID, Data, 8);
	} else {
		// Original firmware overflows into the next string
		memcpy(gEeprom.ANI_DTMF_ID, "123\0\0\0\0", 8);
	}

	// 0EE8..0EEF
    // Killcode removed

	// 0EF0..0EF7
	EEPROM_ReadBuffer(0x0EF0, Data, 8);
	if (DTMF_ValidateCodes((char *)Data, 8)) {
		memcpy(gEeprom.REVIVE_CODE, Data, 8);
	} else {
		memcpy(gEeprom.REVIVE_CODE, "9DCBA\0\0", 8);
	}

	// 0EF8..0F07
	EEPROM_ReadBuffer(0x0EF8, Data, 16);
	if (DTMF_ValidateCodes((char *)Data, 16)) {
		memcpy(gEeprom.DTMF_UP_CODE, Data, 16);
	} else {
		memcpy(gEeprom.DTMF_UP_CODE, "12345\0\0\0\0\0\0\0\0\0\0", 16);
	}

	// 0F08..0F17
	EEPROM_ReadBuffer(0x0F08, Data, 16);
	if (DTMF_ValidateCodes((char *)Data, 16)) {
		memcpy(gEeprom.DTMF_DOWN_CODE, Data, 16);
	} else {
		memcpy(gEeprom.DTMF_DOWN_CODE, "54321\0\0\0\0\0\0\0\0\0\0", 16);
	}
	
#endif

	// 0F18..0F1F
	EEPROM_ReadBuffer(0x0F18, Data, 8);

	gEeprom.SCAN_LIST_DEFAULT = (Data[0] < 3) ? Data[0] : false;

	for (i = 0; i < 2; ++i) {
		uint8_t j = (i * 3) + 1;
		gEeprom.SCAN_LIST_ENABLED[i]     = (Data[j] < 2) ? Data[j] : false;
		gEeprom.SCANLIST_PRIORITY_CH1[i] = Data[j + 1];
		gEeprom.SCANLIST_PRIORITY_CH2[i] = Data[j + 2];
	}

	// 0F40..0F47
	EEPROM_ReadBuffer(0x0F40, Data, 8);
	gSetting_F_LOCK         = (Data[0] < 8) ? Data[0] : F_LOCK_FCC;

#ifdef ENABLE_MENU_TXB
	gSetting_350TX          = (Data[1] < 2) ? Data[1] : true;
	gSetting_200TX          = (Data[3] < 2) ? Data[3] : false;
	gSetting_500TX          = (Data[4] < 2) ? Data[4] : false;
#endif
	gSetting_ALL_TX          = (Data[5] < 3) ? Data[5] : 0;//def
#ifdef ENABLE_SCRAMBLER
	gSetting_ScrambleEnable = (Data[6] < 2) ? Data[6] : true;
#endif

	if (!gEeprom.VFO_OPEN) {
		gEeprom.ScreenChannel[0] = gEeprom.MrChannel[0];
		gEeprom.ScreenChannel[1] = gEeprom.MrChannel[1];
	}

	// 0D60..0E27
	EEPROM_ReadBuffer(0x0D60, gMR_ChannelAttributes, sizeof(gMR_ChannelAttributes));

	// 0F30..0F3F
	EEPROM_ReadBuffer(0x0F30, gCustomAesKey, sizeof(gCustomAesKey));

	for (i = 0; i < 4; ++i) {
		if (gCustomAesKey[i] != 0xFFFFFFFFU) {
			bHasCustomAesKey = true;
			return;
		}
	}

	bHasCustomAesKey = false;
}

void BOARD_EEPROM_LoadCalibration(void){
	uint8_t Mic;

	
	uint16_t Template[8];//4
	
	
	EEPROM_ReadBuffer(0x1FA0, &Template, 16);//0x1DF0
	if(Template[0] == 0xFFFF){
		Template[0] = 83;//17// 19= sat lna amfix //(19)83= rx3k_i 2 //
		gEeprom.TX3K = 65531; //std 62731
		gEeprom.DEV = 5496;		//1400
		gEeprom.TX300hz = 36873;//std 36873
	}
	else{
		gEeprom.TX3K = Template[1];
		gEeprom.DEV = Template[2];
		gEeprom.TX300hz = Template[3];
		
	}
	gEeprom.Sat=Template[0] & 0b1;
	gEeprom.LNA=Template[0] & 0b10;
	dyn_vol=Template[0] & 0b100;
	frand=Template[0] & 0b1000;
	gEeprom.AMFIX=Template[0] & 0b10000;
	gEeprom.RX3K_i=(Template[0] >> 5) & 0b11;
	close_call = (Template[0] >> 7) & 1;

	if(Template[5] < 0xFFFF){
		gEeprom.REG13 = Template[5];
		manAGC = true;
		gEeprom.LNA = true;
	}
	else{
		gEeprom.REG13 = UHF_LNA;
	
	}
	
	if(Template[6] < 0xFFFF){
		Turbo = Template[6] & 0b1;
		gEeprom.afc = (Template[6] >> 1) & 0b111;
	}
	else{
		Turbo = true;
		gEeprom.afc = 5;
	}
	
	gEeprom.TX3K_i=0;
	for(uint8_t i=0; i<4; ++i){
		if(TX3K[i] == gEeprom.TX3K){  gEeprom.TX3K_i = i;  }
	}
	
	BK4819_WriteRegister(0x75, RX3K[gEeprom.RX3K_i]);
	BK4819_WriteRegister(0x54, RX3H1[gEeprom.RX3K_i]);//rx
	BK4819_WriteRegister(0x55, (RX3H1[gEeprom.RX3K_i] == 36873) ? (12713) : (49200 - RX3H1[gEeprom.RX3K_i]));
	

	BK4819_WriteRegister(BK4819_REG_29, CMP[gEeprom.MIC_SENSITIVITY] );
	BK4819_WriteRegister(0x2A, CMPx[gEeprom.MIC_SENSITIVITY] );
	bool micPGA = false;
	if(gEeprom.MIC_SENSITIVITY > 2) micPGA = true;
	BK4819_WriteRegister(BK4819_REG_19, (regs_cache[BK4819_REG_19] & ~(1U << 15)) | (micPGA << 15));


#if 0
	EEPROM_ReadBuffer(0x1F40, gBatteryCalibration, 12);
	if (gBatteryCalibration[0] == 0 || gBatteryCalibration[0] >= 2000) {
		gBatteryCalibration[0] = 1555;
		gBatteryCalibration[1] = 1777;
		gBatteryCalibration[2] = 2111;
		gBatteryCalibration[3] = 2222;
		gBatteryCalibration[4] = 2333;
		gBatteryCalibration[5] = 2555;
	}
#endif

#ifdef ENABLE_VOX
	EEPROM_ReadBuffer(0x1F50 + (gEeprom.VOX_LEVEL * 2), &gEeprom.VOX1_THRESHOLD, 2);
	EEPROM_ReadBuffer(0x1F68 + (gEeprom.VOX_LEVEL * 2), &gEeprom.VOX0_THRESHOLD, 2);
#endif

	EEPROM_ReadBuffer(0x1F80 + ( (gEeprom.MIC_SENSITIVITY < 5) ? gEeprom.MIC_SENSITIVITY : 4 ), &Mic, 1);//4
	gEeprom.MIC_SENSITIVITY_TUNING = (Mic <= 63) ? Mic : 10;
	

	struct {
		int16_t BK4819_XtalFreqLow;
		uint16_t EEPROM_1F8A;
		uint16_t EEPROM_1F8C;
		uint8_t VOLUME_GAIN;
		uint8_t DAC_GAIN;
	} Misc;

	EEPROM_ReadBuffer(0x1F88, &Misc, 8);
	gEeprom.BK4819_XTAL_FREQ_LOW = Misc.BK4819_XtalFreqLow;
	

	gEeprom.VOLUME_GAIN = (Misc.VOLUME_GAIN < 64) ? Misc.VOLUME_GAIN : 0;
	gEeprom.DAC_GAIN    = (Misc.DAC_GAIN    < 16) ? Misc.DAC_GAIN : 0;
	

	BK4819_WriteRegister(BK4819_REG_3B, gEeprom.BK4819_XTAL_FREQ_LOW + 22656);
	
	BK4819_WriteRegister(BK4819_REG_7D, (regs_cache[BK4819_REG_7D] & ~0x003F) | gEeprom.MIC_SENSITIVITY_TUNING);
	BK4819_ExitSubAu();/// for poweron apply disable auto bw ctcss
	
}

void BOARD_FactoryReset(bool bIsAll)
{
	uint8_t Template[8];
	uint16_t i;

	uint32_t block; uint32_t phys;
	
#if 1
	memset(Template, 0xFF, sizeof(Template));
	for (i = 0x0C80; i < 0x1E00; i += 8) {
		if (
			!(i >= 0x0EE0 && i < 0x0F18) && // ANI ID + DTMF codes
//			!(i >= 0x0F30 && i < 0x0F50) && // AES KEY + F LOCK + Scramble Enable
			!(i >= 0x1C00 && i < 0x1E00) && // DTMF contacts
			!(i >= 0x0EB0 && i < 0x0ED0) && // Welcome strings
			!(i >= 0x0EA0 && i < 0x0EA8) && // Voice Prompt
			(bIsAll || (
				!(i >= 0x0D60 && i < 0x0E28) && // MR Channel Attributes
				!(i >= 0x0F18 && i < 0x0F30) && // Scan List
				!(i >= 0x0F50 && i < 0x1C00) && // MR Channel NAmes
				!(i >= 0x0E40 && i < 0x0E70) && // FM Channels
				!(i >= 0x0E88 && i < 0x0E90))) // FM settings
			) {
				
			phys = remap(i, &block);
			PY25Q16_WriteBuffer_WL(phys, &Template, 8, block, true);
			
		}
	}
#else


	for (uint8_t i = 0; i <= 23; i++) {
			PY25Q16_SectorErase(i << 12);//4096 byte page
	}
	
	
#endif
	
	
	if (bIsAll) {
		RADIO_InitInfo(gRxVfo, FREQ_CHANNEL_FIRST + 5, 5, 41002500);
		for (i = 0; i < 5; ++i) {
			const uint32_t Frequency = gDefaultFrequencyTable[i];

			gRxVfo->ConfigRX.Frequency = Frequency;
			gRxVfo->ConfigTX.Frequency = Frequency;
			gRxVfo->Band = FREQUENCY_GetBand(Frequency);
			SETTINGS_SaveChannel(MR_CHANNEL_FIRST + i, 0, gRxVfo, 2);
		}
	}

	
	phys = remap(0x1FA0, &block);
	PY25Q16_WriteBuffer_WL(phys, &Template, 8, block, true);
	phys = remap(0x1C00, &block);
	PY25Q16_WriteBuffer_WL(phys, &Template, 8, block, true);
	phys = remap(0x1FA8, &block);
	PY25Q16_WriteBuffer_WL(phys, &Template, 8, block, true);
}

#ifdef ENABLE_MEMPRESET
void BOARD_PRESET_INIT(){
	//MEMSHIFTADDR 0x0E78 main settings, between mic sensit and MDF
	uint8_t key = KEYBOARD_Poll();
	if(key >= KEY_0 && key <= KEY_2) memshift = key; else
	
		EEPROM_ReadBuffer(MEMSHIFTADDR, &memshift, 1);
	if(memshift > 2) memshift = 0;
}
#endif

