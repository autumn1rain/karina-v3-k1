/* Copyright 2025 autumn1rain https://github.com/autumn1rain
 * Copyright 2023 fagci
 * https://github.com/fagci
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

#ifndef SPECTRUM_H
#define SPECTRUM_H

#include "am_fix.h"
#include "board.h"
#include "driver/bk4819-regs.h"
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/keyboard.h"
#include "driver/st7565.h"
#include "driver/systick.h"
#include "external/printf/printf.h"
#include "frequencies.h"
#include "helper/battery.h"
#include "helper/measurements.h"
#include "radio.h"
#include "ui/battery.h"
#include "ui/helper.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>



#include "app/spectrum_api.h"

typedef enum StepsCount {
  STEPS_128,
  STEPS_64,
  STEPS_32,
  STEPS_16,
} StepsCount;

typedef STEP_Setting_t ScanStep;

typedef struct SpectrumSettings {
  StepsCount stepsCount;
  ScanStep scanStepIndex;
  uint32_t frequencyChangeStep;
  uint16_t rssiTriggerLevel;

  bool backlightState;
  BK4819_FilterBandwidth_t listenBw;
  ModulationType modulationType;
  uint16_t delayUS;
} SpectrumSettings;

typedef struct KeyboardState {
  KEY_Code_t current;
  KEY_Code_t prev;
  uint8_t counter;
} KeyboardState;

typedef struct ScanInfo {
  uint16_t rssi;
  uint8_t rssiMin, rssiMax;
  
  uint8_t i, iPeak;
  uint32_t f, fPeak;
  uint32_t scanStep;
  uint8_t measurementsCount;
  bool gotRssi;
} ScanInfo;

typedef struct PeakInfo {
  uint16_t t;
  uint16_t rssi;
  
  uint8_t i;
  uint32_t f;
} PeakInfo;

typedef struct MovingAverage {
  uint8_t mean[128];
  uint8_t buf[3][128];
  uint8_t min, mid, max;
} MovingAverage;



typedef struct FreqPreset {
const  char name[5];
  uint32_t fStart;
  uint32_t fEnd;
//  StepsCount stepsCountIndex;
  uint8_t stepSizeIndex;
  ModulationType modulationType;
  BK4819_FilterBandwidth_t listenBW;
//  uint8_t double_steps;
} FreqPreset;

 FreqPreset freqPresets[] = {

{"",   2489000, 2499000, STEP_5_0kHz, MOD_USB, BK4819_FILTER_BW_NARROWER},
    {"CB", 		  2697500, 2799990, STEP_5_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
    {"10m",   2800000, 2920000, STEP_5_0kHz, MOD_USB, BK4819_FILTER_BW_NARROWER},
	{"7m", 	  4000000, 4300000, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
	
    {"6m", 	  5000000, 5200000, STEP_12_5kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
    {"Air", 11500000, 14000000, STEP_50_0kHz, MOD_AM, BK4819_FILTER_BW_WIDE},     
	{"2m", 	14400000, 14600000, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
	{"Rail", 15175000, 15495000, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
	
    {"Sea", 	15602500, 15922500, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
    {"Sat", 	24000000, 24380000, STEP_5_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
    {"Riv1", 	30001250, 30051250, STEP_12_5kHz, MOD_FM, BK4819_FILTER_BW_WIDE},//n
    {"Riv2", 	33601250, 33681250, STEP_12_5kHz, MOD_FM, BK4819_FILTER_BW_WIDE},//n
	
	{"402", 	40200000, 40360000, STEP_12_5kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
	{"430", 	43000000, 43300000, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},	//128x6 (-1)
    {"LPD", 	43307500, 43499900, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},	
	{"435", 	43500000, 44599900, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
	
    {"PMR", 	44600000, 44699900, STEP_6_25kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
//	{"450-471", 46200000, 47100000, STEP_12_5kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
	{"450", 	45000000, 46199900, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
	{"462", 46200000, 47100000, STEP_12_5kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
//	{"462", 46000000, 46300000, STEP_25_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
//  {"467", 46710000, 46800000, STEP_12_5kHz, MOD_FM, BK4819_FILTER_BW_NARROW},
    {"LoRa", 	 86402500, 86900000, STEP_50_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
	
    {"GSMu", 	 89002500, 91500000, STEP_100_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},	
    {"GSMd",  	 93502500, 96000000, STEP_100_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},
    {"23cm", 	124000000, 130000000, STEP_100_0kHz, MOD_FM, BK4819_FILTER_BW_WIDE},


};

#ifdef ENABLE_ALL_REGISTERS
static const RegisterSpec hiddenRegisterSpecs[] = {
    {},
	{"agc_rssi", 0x62, 8, 0xFF, 1},
    {"lna_peak_rssi", 0x62, 0, 0xFF, 1},
    {"rssi_sq", 0x67, 0, 0xFF, 1},
	{"rssi_rel", 0x65, 8, 0xFF, 1},
	
	{"RX dsp en", 0x30, 0, 1, 1},
	{"TX dsp en", 0x30, 1, 1, 1},
};
#endif

void APP_RunSpectrum(void);
bool HandleUserInput();

#endif /* ifndef SPECTRUM_H */

