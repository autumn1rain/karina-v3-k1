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

#include "app/spectrum.h"
#include "app/finput.h"
#include <string.h>

#define F_MIN FrequencyBandTable[0].lower
#define F_MAX FrequencyBandTable[ARRAY_SIZE(FrequencyBandTable) - 1].upper

#include "driver/backlight.h"
#include "driver/eeprom.h"


#include "app/app.h"

#include "misc.h"

#include "app/spectrum_api.h"
#include "settings.h"



const uint16_t RSSI_MAX_VALUE = 65535;

static const uint8_t DrawingEndY = 40;

static char String[32];

bool isInitialized = false;
bool monitorMode = false;
bool redrawStatus = true;//true
bool redrawScreen = false;
bool newScanStart = true;
bool preventKeypress = true;

bool isListening = false;
bool isTransmitting = false;

State currentState = SPECTRUM, previousState = SPECTRUM;

PeakInfo peak;
ScanInfo scanInfo;
KeyboardState kbd = {KEY_INVALID, KEY_INVALID, 0};

const char *bwOptions[] = {"  25k", "12.5k", "6.25k"};
const uint8_t modulationTypeTuneSteps[] = {100, 50, 10};



uint8_t double_steps=0;
bool m_spec_Exp = 0;

#ifdef ENABLE_SPEC_STILL_LOOT
uint8_t s_loot_i=0;
#endif


#ifdef ENABLE_SPEC_ATT
bool att_spec_on = false;
uint8_t att_diffHistory[128] = {0};
uint8_t att_spec_lvl = 0;	//60 = -130db //160 //0
#endif


uint8_t stillrssiTriggerLevel = 85;
uint32_t Presets_to_scan = 0x7F040; //22 0x6F004 0x3FFFFF
uint8_t Combo_Preset_index = 0;
uint8_t currentPreset = 0;

#ifdef ENABLE_SPEC_BLACKLIST2

static uint32_t fBlacklist[128] = {0};//loot3
#endif
static uint8_t lastRssiMin;
#ifdef ENABLE_SPEC_FREQ_RANGE
uint8_t freqTarget = 0;
#endif
#ifdef ENABLE_SPEC_SCR
bool scr = false;
#endif
bool sMenuOn = false;
uint8_t sMenu = 0;
bool Turbo = true;//false

const char *sNames[9] = {

	"Mult",
	"ATT",
	"Turbo",
	"SQ",
	"Delay",
	"Lna",
	"EXP",
	"SAVE",
#ifdef ENABLE_SPEC_ECO
	"ECO",
#endif

	
};
uint8_t hSQ = 4;//3//4

#ifdef ENABLE_SPEC_ECO
bool ecoMode = false;
#endif

uint8_t remainder;
uint8_t remainderStep;

bool listeningvfo = false;
BK4819_FilterBandwidth_t tmpBw;
ModulationType tmpMod;



SpectrumSettings settings = {
    .stepsCount = STEPS_128,
    .scanStepIndex = STEP_25_0kHz,
    .frequencyChangeStep = 80000,
    .rssiTriggerLevel = 150,
    .backlightState = true,
    .listenBw = BK4819_FILTER_BW_WIDE,
    .modulationType = MOD_FM,
	.delayUS = 900,//2200

};

 uint32_t fMeasure = 0;
 uint32_t fTx = 0;
 uint32_t currentFreq;
 uint8_t rssiHistory[128] = {0};
 bool blacklist[128] = {false};
 uint32_t lastFreq;
 uint8_t lastIndex;


char currentName[10] = {0};

static
 const RegisterSpec registerSpecs[] = {
    {},
#ifdef ENABLE_USERSPEC


	{"AFCR", 0x73, 11, 0b111, 1},//
	
	
	{"XTAL", 0x3C, 6, 0b11, 1},
	{"LNAs", 0x13, 8, 0b11, 1},
	{"LNA", 0x13, 5, 0b111, 1},
	{"MIX", 0x13, 3, 0b11, 1},
	{"PGA", 0x13, 0, 0b111, 1},
	
	{"DEV", 0x40, 0, 0xFFF, 1},
	
//	{"SCR", BK4819_REG_71, 0, 0xFFFF, 10},
	{"Tx3k", 0x74, 0, 0xFFFF, 1},
	{"0.3t", 0x44, 0, 0xFFFF, 2},


//	{"n", 0x65, 0, 0xFF, 1},
//	{"g", 0x63, 0, 0xFF, 1},
	{"p", 0x62, 0, 0xFF, 1},
	

#else
	


#if 1
	{"H49", 0x49, 7, 0b1111111, 1},
	{"L49", 0x49, 0, 0b1111111, 1},
//	{"x49", 0x49, 14, 0b11, 1},
//	{"AGCi", 0x7E, 12, 0b111, 1},
	{"AGCf", 0x7E, 15, 0b1, 1},
#endif	

#if 1
	{"7e9", 0x7E, 11, 0b1, 1},//?
	{"7e6", 0x7E, 6, 0b11111, 1},//?
	{"7eDc", 0x7E, 0, 0b111, 1},//?
#endif




#if 1
	{"AFCR", 0x73, 11, 0b111, 1},//
	
//	{"XTAL", 0x3C, 6, 0b11, 1},
	{"LNAs", 0x13, 8, 0b11, 1},
//	{"LNA", 0x13, 5, 0b111, 1},
	
	{"DEV", 0x40, 0, 0xFFF, 1},
	{"0.3t", 0x44, 0, 0xFFFF, 2},
//	{"p", 0x62, 0, 0xFF, 1},
	
#endif





#endif

};





static MovingAverage mov = {{128}, {}, 255, 128, 0};
static const uint8_t MOV_N = ARRAY_SIZE(mov.buf);

uint8_t menuState = 0;
#ifdef ENABLE_ALL_REGISTERS
uint8_t hiddenMenuState = 0;
#endif


uint16_t batteryUpdateTimer = 0;
bool isMovingInitialized = false;
uint8_t lastStepsCount = 0;

VfoState_t txAllowState;


uint16_t currentChan = 0;
bool reloadNames = true;
void findNames(uint32_t *f){
	uint16_t OffsetMR = 0;//200chan * 16 byte
	uint32_t mfreq;
	static uint32_t memFreq[200] = {0};
	
	if(reloadNames){
		while(OffsetMR < 3200){
			EEPROM_ReadBuffer(OffsetMR, &mfreq, 4);
			memFreq[OffsetMR / 16] = mfreq;
			OffsetMR += 16;
		}
		reloadNames = false;
	}
		
	OffsetMR = 0;
	while(OffsetMR < 200){//проверка на первое совпадение +- 2кгц
		if(*f < (memFreq[OffsetMR] + 200) && *f > (memFreq[OffsetMR] - 200)) break;
		OffsetMR += 1;
	}
	
	if(currentChan == OffsetMR) return;
	
	if(OffsetMR < 200){
		EEPROM_ReadBuffer(0x0F50 + (OffsetMR * 16), &currentName, 9);
		currentChan = OffsetMR;
	}
	else
		currentChan = 0;
}

static void UpdateRegMenuValue(RegisterSpec s, bool add) {
  uint16_t v = BK4819_GetRegValue(s);

	uint8_t inc = s.inc;
	if(kbd.counter > 90) inc *= 10;

	if (add && v <= s.mask - inc) {
		v += inc;
	} else if (!add && v >= 0 + inc) {
		v -= inc;
	}


  BK4819_SetRegValue(s, v);
  redrawScreen = true;
  
#ifdef ENABLE_SPEC_SCR
  if(s.num == BK4819_REG_71 && !scr){
	BK4819_WriteRegister(BK4819_REG_31, regs_cache[BK4819_REG_31] | 2);
	scr = true;
  }
#endif
if(s.num == 0x3C //&& s.offset == 6
		){ 
	xtal_set(v);
	gCurrentXtal = v;
}
else if(s.num == 0x54 || s.num == 0x44){
	BK4819_WriteRegister( (s.num + 1), (49200 - v) );
	if(s.num == 0x44) gEeprom.TX300hz = v;
}



else if(s.num == 0x73
				&& s.offset == 11
				
					){
		gEeprom.afc = v;
	BK4819_SetAGC(settings.modulationType, fMeasure);
}

else if(s.num == 0x74)
	gEeprom.TX3K = v;
else if(s.num == 0x40)
	gEeprom.DEV = v | (1 << 12);

}


KEY_Code_t GetKey() {
  KEY_Code_t btn = KEYBOARD_Poll();
	
  if (btn == KEY_INVALID && GPIO_IsPttPressed()) {
    btn = KEY_PTT;
  }
  return btn;
}

static void SetState(State state) {
  previousState = currentState;
  currentState = state;
  redrawScreen = true;
  redrawStatus = true;
}

// Radio functions



bool isBlacklisted(uint32_t f){
	
	if ( m_spec_Exp && blacklist[scanInfo.i] ) return true;

	if(((f + 1000U) % 1300000) <= 2000U){
		return true;
	}

	
/////

	uint8_t i = 0;
	uint8_t size = ARRAY_SIZE(fBlacklist);
	uint32_t low  = f - 620U;
	uint32_t high = f + 620U;
	while(i < size && fBlacklist[i]){
		if( fBlacklist[i] > (low) && fBlacklist[i] < (high) ){ return true; }
		i++;
	}
	return false;
	
}




#ifdef ENABLE_SPEC_ECO
static void ecoDelay(){
	if( 
		(1
#ifndef ENABLE_USERSPEC
				&& !settings.backlightState //no sleep STILL
#endif
					)//
			){
	BK4819_Sleep();

	uint16_t sleep5ms = 20;//by 10ms
	if(currentState != STILL) sleep5ms += (((double_steps + 1) * settings.delayUS * 128) >> 13);//by 10ms
	while(sleep5ms--){
		__WFI();
		if(gNextTimeslice){
			gNextTimeslice = false;
			if(GetKey() != KEY_INVALID) break;
		}
	}
	BK4819_EnableRX();
	gNextTimeslice500ms = false;
	}	
}
#endif

static void SetF(uint32_t f, bool precise) {

	
	if(currentState != SPECTRUM){
		BK4819_SetAGC(settings.modulationType, f);
	}
	else{
		if(Turbo && isBlacklisted(f)) return;
	}


	BK4819_TuneTo(fMeasure = f, precise);

	

}




static bool IsPeakOverLevel() {
	if(currentState == STILL){ return (peak.rssi + (2 * isListening)) >= stillrssiTriggerLevel; }
	return peak.rssi >= settings.rssiTriggerLevel;
}

static void ResetPeak() {
  peak.t = 0;
  peak.rssi = 0;

}

bool IsCenterMode() { return settings.scanStepIndex < STEP_1_0kHz; }
uint8_t GetStepsCount() { return 128 >> settings.stepsCount; }
uint32_t GetScanStep() { return StepFrequencyTable[settings.scanStepIndex]; }
uint32_t GetBW() { return GetScanStep() * GetStepsCount(); }
uint32_t GetFStart() {
  return IsCenterMode() ? currentFreq - ((GetBW() * (double_steps + 1)) >> 1) : currentFreq;
}
uint32_t GetFEnd() {
	if( currentPreset && settings.scanStepIndex == freqPresets[currentPreset].stepSizeIndex ){
		return freqPresets[currentPreset].fEnd;
	}
	
	if(double_steps){	return currentFreq + (GetBW() * (double_steps + 1)); 	}
	return currentFreq + GetBW(); 
	
	}
	


static void MovingCp(uint8_t *dst, uint8_t *src) {
  memcpy(dst, src, (GetStepsCount()));
}

static void ResetMoving() {
  for (uint8_t i = 0; i < MOV_N; ++i) {
    MovingCp(mov.buf[i], rssiHistory);
  }
}


static void MoveHistory() {
  mov.min = 255;  
  mov.max = DrawingEndY + 4;
  
  if (lastStepsCount < scanInfo.i) {
    ResetMoving();
	lastStepsCount = scanInfo.i;
  }
  const uint8_t XN = lastStepsCount;
  
  if(scanInfo.i == lastStepsCount)
  for (uint8_t i = MOV_N - 1; i > 0; --i) {
    MovingCp(mov.buf[i], mov.buf[i - 1]);
  }
  MovingCp(mov.buf[0], rssiHistory);


  for (uint8_t x = 0; x < XN; ++x) {
#ifndef ENABLE_SPEC_BLACKLIST2
    if (blacklist[x]) {
      ++skipped;
      continue;
    }
#endif
    uint32_t sum = 0;
    for (uint8_t i = 0; i < MOV_N; ++i) {
      sum += mov.buf[i][x];
	  if(!mov.buf[i][x]){
		  if(m_spec_Exp){
				sum += mov.max;
		  }
		  else{
				sum += mov.mid;
		  }
	  }
    }

	uint8_t pointV = mov.mean[x] = sum / MOV_N;
	
		mov.mid = pointV;
	pointV = (pointV + (mov.mid * 6)) / 7;

    if (pointV > mov.max) {
      mov.max = pointV;
    }

    if (pointV < mov.min) {
      mov.min = pointV;
    }
  }
}


static uint16_t GetBWRegValueForScan() {

	
	if(Turbo) return 0b0001000000101000;
	return 0b0011000000111000;
}




static void ResetRSSI() {//rx only!
if(Turbo){ SYSTEM_DelayMs(6); return; }
	BK4819_WriteRegister(BK4819_REG_30, 0x3FF0); // reset rx-dsp bit <0> and vco bit <15>

  BK4819_WriteRegister(BK4819_REG_30, 0xBFF1);	//rx turn on
}


#if 1
static uint8_t GetRssi() {

	uint16_t rssi16 = 0;
	uint8_t i = 1;
	uint16_t us = SPECDRSSI;
	
	if(currentState == SPECTRUM){
		{ i = settings.delayUS >> 6; //rssi16 = BK4819_GetRSSI(); 
		}


	}
	
	
	while(i){
		SYSTICK_DelayUs(us);
		BK4819_GetRSSI();
		
		if(regs_cache[BK4819_REG_67] == (rssi16)){ i--; }
		rssi16 = regs_cache[BK4819_REG_67];
		if(i) i--;
	}
	
	

	if (rssi16 > 255) rssi16 = 255;	//compact to 8bit

  return (uint8_t)rssi16;
}
#endif





#if 1
static uint8_t GetNois() {
  uint16_t nois = 0;
  uint8_t i = 1;
  uint16_t us = 8000; // !turbo
  uint8_t err = 8;//5-6
  
	if (currentState == SPECTRUM && !isListening) {
		if(Turbo){ us >>= 1; i = us >> 7; us = SPECDNOIS; //122 //nois = BK4819_ReadRegister(0x65); //125
		}
	}
	
	while(i){
		SYSTICK_DelayUs(us);
		BK4819_ReadRegister(0x65);
		if(--i == 0) break;
		else if((regs_cache[0x65] & 0b1111111) > (NOISLVL + 1)){ if(--err == 0){ //GPIO_TurnOnFlashlight(); 
					break;} }
		
	}
	nois = regs_cache[0x65] & 0b1111111;
  
  
  return (uint8_t)nois;
}
#endif


static void Combo_Preset(void){
	
	while(Combo_Preset_index){
		
		if( (Presets_to_scan >> Combo_Preset_index) & 1 ){
			
			break;
		}		
		++Combo_Preset_index;
		if(Combo_Preset_index > 30){
			newScanStart = true;
			return;
		}
		
	}
	
	FreqPreset p = freqPresets[Combo_Preset_index];
		
			scanInfo.f = p.fStart;
			currentFreq = p.fStart;
			settings.scanStepIndex = p.stepSizeIndex;
			settings.listenBw = p.listenBW;
			settings.modulationType = p.modulationType;
	
	
			scanInfo.scanStep = GetScanStep();
			
			currentPreset = Combo_Preset_index;
			redrawStatus = true;

				SetF(currentFreq, false);//без вылетающего пика в начале пресета
#ifdef ENABLE_SPEC_RESET_VCO
				BK4819_WriteRegister(BK4819_REG_30, 0x3DF1);	//rx on + reset <15> bit vco calib + afdac off
#endif

			
			BK4819_SetAGC(settings.modulationType, scanInfo.f);
			BK4819_WriteRegister(BK4819_REG_43, GetBWRegValueForScan());

			++Combo_Preset_index;

}

//




static bool IsSignalPass() {
						
					
					if ( 
							( 
							!hSQ

							||		(GetNois() <  NOISLVL - ( (peak.rssi >= 140) ? 14 : (hSQ << 1) ) )
//											
							)
					  ){	
						  
							return true;}
					else{
						scanInfo.rssiMax = scanInfo.rssiMin;
						return false;
					}
}


static void TuneToPeak() {
  scanInfo.f = peak.f;
  scanInfo.rssi = peak.rssi;
  scanInfo.i = peak.i;
  SetF(scanInfo.f, true);
  

}


static void ToggleTX(bool);
static void ToggleRX(bool);

static void ToggleRX(bool on) {
  if (isListening == on) {
    return;
  }
  
  redrawScreen = true; // HACK: to show when we listening actually or not
  

  isListening = on;

	if(!listeningvfo) BK4819_SetAGC(settings.modulationType, fMeasure);
	
  if (on) {
#ifdef ENABLE_SPI_SPEED
	  spispeed(3);//7
#endif
    ToggleTX(false);
	
#ifdef ENABLE_VOLTMOD
	BK4819_WriteRegister(BK4819_REG_37, 0x9F1F);//dsp 1
#endif
	
	BK4819_SetAF(BK4819_AF_MUTE);//?
	BK4819_SetModulation(settings.modulationType);

  }
  else{
#ifdef ENABLE_SPI_SPEED
	  spispeed(0);//0
#endif
	  GPIO_DisableAudioPath();
	  BK4819_WriteRegister(BK4819_REG_48, regs_cache[BK4819_REG_48] | (1 << 10));//плавное приглушение громкости.
	  

	BK4819_RX_TurnOn();
  }
	
  
  BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_GREEN, on);
  
  
  BK4819_EnableAFDAC();

  if(on){
	  SYSTEM_DelayMs(12);//10
	  GPIO_EnableAudioPath();
	  BK4819_WriteRegister(BK4819_REG_48, regs_cache[BK4819_REG_48] & ~(1 << 10));//плавное усиление громкости.
  }
#ifdef ENABLE_DYN_VOL
	if((!dyn_vol) || (settings.modulationType != MOD_FM)){  change_DAC(15);  }

#endif
  
  
  ///
  
  

  if (on) {
	  
	  if( currentState != STILL && peak.f	){
		s_loot_add(peak.f);
	}
	  
	gFlashLightBlinkCounter = 30;
	
	
	BK4819_SetFilterBandwidth(settings.listenBw);


	redrawStatus = true;
		
	batteryUpdateTimer = 4096;



	if(currentState == SPECTRUM){
		findNames(&peak.f);
	}

  } else {
	  
	
    BK4819_WriteRegister(BK4819_REG_43, GetBWRegValueForScan());

	
	
	if((settings.modulationType != MOD_FM)
		&& gEeprom.AMFIX
		){
		AM_fix_reset(0);
		
	}
	if(dyn_vol){
		ndelay=1;
		reg6f = 92;
	}
	///
	
	peak.t = 0;
	
	if(listeningvfo){
		scanInfo.f = lastFreq;
		settings.listenBw = tmpBw;
		settings.modulationType = tmpMod;
		listeningvfo = false;
	}


	if(currentState == SPECTRUM){
		scanInfo.i = lastIndex;
		scanInfo.f = lastFreq;
		scanInfo.rssiMax = settings.rssiTriggerLevel - 1;//
		peak.rssi = scanInfo.rssiMax;//
		
		if(Turbo){
			SetF(scanInfo.f, false); SYSTEM_DelayMs(2);
			
			if (scanInfo.i < scanInfo.measurementsCount) NextScanStep();
		}
	}
	
  }
  peak.t = 0;
  
  t_codetype = 0;
  	ResetMoving();
	

	
}


static void ToggleTX(bool on) {
  if (isTransmitting == on) {
    return;
  }
  isTransmitting = on;
  if (on) {
    ToggleRX(false);
  }


  if (on) {
	
	fTx = fMeasure;
	if(gCurrentVfo->pRX->Frequency == fMeasure) fTx = GetOffsetedF(gCurrentVfo, fMeasure);
	RADIO_enableTX();
	
	BK4819_SetFilterBandwidth(settings.listenBw);

							 
  } else {
    RADIO_SendEndOfTransmission();	//roger

	RADIO_disableTX();

	BK4819_ToggleGpioOut(BK4819_GPIO0_PIN28_RX_ENABLE, !on);


	BK4819_EnterTxMute();

	BK4819_RX_TurnOn();//////


    SetF(fMeasure, true);


  }
}

// Scan info

static void ResetScanStats() {
  scanInfo.rssi = 0;
  scanInfo.rssiMax = DrawingEndY;
  scanInfo.iPeak = 0;
  scanInfo.fPeak = 0;
  scanInfo.rssiMin = 255;	//
}

static uint16_t GetStepsRange(void){
	return ((freqPresets[currentPreset].fEnd - freqPresets[currentPreset].fStart) 
					/ (StepFrequencyTable[freqPresets[currentPreset].stepSizeIndex])) + 1;
}

static void calculateStepsRange(void){
	uint16_t s_count = 0;
	if(Combo_Preset_index){
		for(uint8_t i=1; i<30; ++i){
			if((Presets_to_scan >> i) & 1){
				currentPreset = i;
				s_count += GetStepsRange();
			}
		}
	}
	else{
		s_count = GetStepsRange();
	}
		double_steps = s_count / 128;
	settings.stepsCount = STEPS_128;
	
	if(!double_steps){
		
		if(s_count < 128){
		  for(int i=0; i<4; ++i){
			  if( (128 >> i) <= s_count ){
				  settings.stepsCount = i;
				  break;
			  }
		  }
	  }
		remainder =  s_count - GetStepsCount();
		remainderStep = GetStepsCount() / remainder;
	}
	scanInfo.measurementsCount = GetStepsCount();
}


static void InitScan() {
	
	
	BK4819_WriteRegister(BK4819_REG_43, GetBWRegValueForScan());


if(Turbo && currentState == SPECTRUM){ 
	
}


  if(Combo_Preset_index){
	  Combo_Preset_index = 1;
	  calculateStepsRange();////
	  Combo_Preset();
	  
  }

	
	lastRssiMin = (mov.min + lastRssiMin) / 2;

  ResetScanStats();
  scanInfo.i = 0;
  scanInfo.f = GetFStart();



		
  scanInfo.scanStep = GetScanStep();
  scanInfo.measurementsCount = GetStepsCount();

  
  	if(currentPreset){
		if(Combo_Preset_index){
		}
		else{
			remainder =  GetStepsRange() - (GetStepsCount() * (double_steps + 1));
			remainderStep = GetStepsCount() / remainder;
		}
	}
	
	
  
}

static void ResetBlacklist() {
	memset(blacklist, false, 128);
}


static void RelaunchScan() {
	gNextTimeslice500ms = false;

	currentPreset = 0;

		BK4819_SetAGC(settings.modulationType, currentFreq);

	ToggleRX(false);
	
  InitScan();
	lastRssiMin = DrawingEndY;
	mov.mid = DrawingEndY;
  
  ResetPeak();
  lastStepsCount = 0;
#ifdef SPECTRUM_AUTOMATIC_SQUELCH
	if( (kbd.prev != KEY_UP && kbd.prev != KEY_DOWN ) 
			|| kbd.counter > 50
			|| sMenuOn
			)
	settings.rssiTriggerLevel = RSSI_MAX_VALUE;
  
#endif
	if(kbd.counter < 50)
	memset(rssiHistory, false, 128);
  preventKeypress = true;
  redrawStatus = true;
  
  if(m_spec_Exp || IsCenterMode() ){  
	settings.rssiTriggerLevel = RSSI_MAX_VALUE - 1;
	}
  ResetMoving();

att_spec_on = false;


remainder = 0;

}


#ifdef ENABLE_SPEC_ATT
static uint8_t att_spec_calc3(uint8_t t_rssi){
	if(	!Turbo && isBlacklisted(scanInfo.f) ) return false;

	if(att_spec_on && currentState == SPECTRUM){
		if(t_rssi > att_diffHistory[scanInfo.i] && att_diffHistory[scanInfo.i]){
			t_rssi = t_rssi - (att_diffHistory[scanInfo.i] //- 2
			);
		}else{
			t_rssi = 0;
		}
		t_rssi += att_spec_lvl;
	}
	if(isListening) t_rssi -= 2;
	
	return t_rssi;
}

#endif



static void UpdateScanInfo() {

  
  if (scanInfo.rssi > scanInfo.rssiMax) {
    scanInfo.rssiMax = scanInfo.rssi;
    scanInfo.fPeak = scanInfo.f;
    scanInfo.iPeak = scanInfo.i;
	
	if(Turbo){
		scanInfo.fPeak -= scanInfo.scanStep;
		if(settings.delayUS <= 600) scanInfo.fPeak -= scanInfo.scanStep;
	}
  }

  if (scanInfo.rssi < scanInfo.rssiMin) {
		if(scanInfo.rssi)
    scanInfo.rssiMin = scanInfo.rssi;
  }
}

static void AutoTriggerLevel() {
  if (settings.rssiTriggerLevel == RSSI_MAX_VALUE) {
	  
	  if(
					att_spec_on)
		settings.rssiTriggerLevel = Clamp(scanInfo.rssiMin + 6, 0, RSSI_MAX_VALUE);
	  else
		settings.rssiTriggerLevel = Clamp(mov.mid + 6, 0, RSSI_MAX_VALUE);//+6 //
  }
}

static void UpdatePeakInfoForce() {
  peak.t = 0;
  peak.rssi = scanInfo.rssiMax;
  if(!m_spec_Exp && !IsCenterMode()){
  peak.f = scanInfo.fPeak;
  peak.i = scanInfo.iPeak;
  }
  currentChan = 0;
}

static void UpdatePeakInfo() {
  if (peak.f == 0 || peak.t >= 2048 || peak.rssi < scanInfo.rssiMax //2048
				)
    UpdatePeakInfoForce();
}

static bool rxcheck(){

	if( scanInfo.rssiMax > settings.rssiTriggerLevel &&
		( scanInfo.f >= (scanInfo.fPeak + 625) || scanInfo.i == GetStepsCount() ) //&&
	){
		
		
		
			
			UpdatePeakInfoForce();

#ifdef ENABLE_SPEC_AFC
	uint16_t tmpafc = 0;
#endif
				
				
	if(Turbo){
	 if(isBlacklisted(scanInfo.fPeak)) goto Skip;

#ifdef ENABLE_SPEC_AFC	
	uint8_t afcspeed = 0; uint8_t afclvl = gEeprom.afc; bool disableafc = false; tmpafc = regs_cache[0x73];
	if(gEeprom.afc < 7 && settings.modulationType != MOD_USB)
		BK4819_WriteRegister(0x73, 0x4005 | (afclvl << 11) | (afcspeed << 5) | (disableafc << 4) );//turn afc on
#endif
	}


			
				SetF(scanInfo.fPeak, false);

				lastIndex = scanInfo.i;
				lastFreq = scanInfo.f;
				
				
				if(IsSignalPass()){
					
					scanInfo.f = peak.f;
					scanInfo.rssi = peak.rssi;
					scanInfo.i = peak.i;
					rssiHistory[scanInfo.i] = scanInfo.rssi;



					ToggleRX(true);
					SYSTEM_DelayMs(2);//8
					return true;
				}
				else{
#ifdef ENABLE_SPEC_AFC
					if(Turbo)BK4819_WriteRegister(0x73, tmpafc);//turn afc off
#endif
				}
					
					scanInfo.i = lastIndex;
					scanInfo.f = lastFreq;
					
					if(Turbo){
							SetF(scanInfo.fPeak + scanInfo.scanStep, false);
						SYSTICK_DelayUs(500);//400//600
					}
				Skip:
				scanInfo.rssiMax = settings.rssiTriggerLevel - 1;//
				peak.rssi = scanInfo.rssiMax;//
				
				
			}
	return false;
}


static void Measure() {

bool checked = false;
if(currentState == SPECTRUM){

	scanInfo.rssi = att_spec_calc3(GetRssi());
#ifdef ENABLE_SPEC_RESET_VCO
	if(Turbo) BK4819_WriteRegister(BK4819_REG_30, regs_cache[BK4819_REG_30] & ~BK4819_REG_30_ENABLE_VCO_CALIB);
#endif
	
		if((double_steps || remainder) && !isListening){
		UpdateScanInfo();
		
		int i=1;
		if(remainder && (scanInfo.i % remainderStep ) == 0){
				--remainder;
			}
		for(; i<=double_steps; ++i){
			
			
			scanInfo.f += scanInfo.scanStep;
				SetF(scanInfo.f, !Turbo);

			uint8_t tmp = GetRssi();
#ifdef ENABLE_SPEC_RESET_VCO
			if(Turbo) BK4819_WriteRegister(BK4819_REG_30, regs_cache[BK4819_REG_30] & ~BK4819_REG_30_ENABLE_VCO_CALIB);
#endif 
			if(tmp > scanInfo.rssi){
				scanInfo.rssi = att_spec_calc3(tmp);
				UpdateScanInfo();
			}

			++peak.t; 
			checked = true;
			if(rxcheck()){
				lastFreq += (double_steps + 1 - i) * scanInfo.scanStep;
				lastIndex += 1;
				
				break;
			}
			if(currentPreset && scanInfo.f > freqPresets[currentPreset].fEnd) break;
			
			if(gNextTimeslice && kbd.counter < 50){
				gNextTimeslice = false;
				HandleUserInput();
			}
			

		}
		if(gNextTimeslice500ms && scanInfo.i){
			gNextTimeslice500ms = false;
			redrawScreen = true;
			if(peak.t >= 15) preventKeypress = false;
			MoveHistory();
			UpdatePeakInfo();//2008
			if(settings.rssiTriggerLevel == RSSI_MAX_VALUE && scanInfo.i >= 8) AutoTriggerLevel();
		}
	}


	if(m_spec_Exp
		){
		if(scanInfo.rssi > rssiHistory[scanInfo.i]){
				rssiHistory[scanInfo.i] = scanInfo.rssi;
		}
	}
	else 
					{
		rssiHistory[scanInfo.i] = scanInfo.rssi;
	}


	if(!double_steps && !checked)
		rxcheck();
}
else{
	scanInfo.rssi = GetRssi();
	
	if(isListening && settings.modulationType){
		scanInfo.rssi -= rssi_gain_diff[0];
		scanInfo.rssi += 17;
	}
	
	peak.rssi = scanInfo.rssi;
	
}

}



static void UpdateRssiTriggerLevel(bool inc) {
	
	if(currentState == SPECTRUM){
		if(settings.rssiTriggerLevel == RSSI_MAX_VALUE){  return;  }
		if( (m_spec_Exp || IsCenterMode()) ){
				if( inc && peak.i < GetStepsCount() ) ++peak.i;
				else if(peak.i > 0) --peak.i;
				
				if(currentPreset)
					peak.f = GetFStart() + (peak.i * ((GetFEnd() - GetFStart()) / GetStepsCount())  );
				else
					peak.f = GetFStart() + (GetScanStep() * (peak.i * ((double_steps) ? (double_steps + 1) : 1)));
			
		}
	
		  else if (inc) settings.rssiTriggerLevel += 2;
		  else settings.rssiTriggerLevel -= 2;
	}
	else{
		if(inc){ if(stillrssiTriggerLevel < 250) stillrssiTriggerLevel += 4; }
		else if(stillrssiTriggerLevel > 4) stillrssiTriggerLevel -= 4;
	}
  
  
  
  
  
    
  redrawScreen = true;
  SYSTEM_DelayMs(10);
}


static void ApplyPreset() {
  
  currentFreq = freqPresets[currentPreset].fStart;
  settings.scanStepIndex = freqPresets[currentPreset].stepSizeIndex;
  settings.listenBw = freqPresets[currentPreset].listenBW;
  settings.modulationType = freqPresets[currentPreset].modulationType;
  
calculateStepsRange();
  
  redrawScreen = true;
  
  
  UpdateFreqChangeStep(true);

	Combo_Preset_index = 0;

}


static void SelectNearestPreset(bool inc) {
	uint8_t i;
  const uint8_t SZ = ARRAY_SIZE(freqPresets) - 1;
   if(currentPreset && currentPreset < (SZ)) {
	  if(inc)i = currentPreset + 1;
	  else i = currentPreset - 1;
  }else{
  if (inc) {
	for (i = 0; i < (SZ); ++i) {
      if (currentFreq < freqPresets[i].fStart
	  || (currentFreq > freqPresets[i].fStart && currentFreq <= freqPresets[i].fEnd)  //m2 
									) {
       break;
      }
    }
  } else {
    for (i = SZ; i > 0; --i) {
      if (currentFreq > freqPresets[i].fEnd 
	  || (currentFreq > freqPresets[i].fStart && currentFreq <= freqPresets[i].fEnd)  //m2 
									) {
        break;
      }
    }
  }
  }

	currentPreset = i; 
  ApplyPreset();
  RelaunchScan();

  currentPreset = i;  

  double_steps = (GetStepsRange() / 128);
  
  if(double_steps) --double_steps;
	newScanStart = true;
	

}


static void UpdateScanStep(bool inc) {
	
  if (inc && settings.scanStepIndex < (ARRAY_SIZE(StepFrequencyTable) - 1) ) {
    ++settings.scanStepIndex;
	if(settings.scanStepIndex == STEP_1_0kHz) settings.rssiTriggerLevel = RSSI_MAX_VALUE;
  } else if (!inc && settings.scanStepIndex > 0) {
    --settings.scanStepIndex;
	if(settings.scanStepIndex == STEP_0_5kHz) settings.rssiTriggerLevel = RSSI_MAX_VALUE - 1;
  } else {
    return;
  }
  
  UpdateFreqChangeStep(true);
  newScanStart = true;
  redrawScreen = true;
}

static void UpdateCurrentFreq(bool inc) {
  if (inc && currentFreq < F_MAX) {
    currentFreq += settings.frequencyChangeStep;
  } else if (!inc && currentFreq > F_MIN) {
    currentFreq -= settings.frequencyChangeStep;
  } else {
    return;
  }
  RelaunchScan();
  redrawScreen = true;
}

static void UpdateCurrentFreqStill(bool inc) {
  uint8_t offset = modulationTypeTuneSteps[settings.modulationType];
  uint32_t f = fMeasure;
  if (inc && f < F_MAX) {
    f += offset;
  } else if (!inc && f > F_MIN) {
    f -= offset;
  }
  SetF(f, false);
  SYSTEM_DelayMs(10);
  redrawScreen = true;
}

void UpdateFreqChangeStep(bool inc) {
	
	if(settings.frequencyChangeStep < GetScanStep()){
		inc = true;	//back to max step after min step
	}
  
  uint32_t tBW = (GetBW() * (double_steps + 1) ) / 2;
 
  if (inc 
				)
  {
	  settings.frequencyChangeStep = (tBW * 2); 						//max ch step
  } 
 else if (!inc 
	 )
  {
	  if(!inc && settings.frequencyChangeStep > (tBW))
	  {
		 settings.frequencyChangeStep = (tBW); 			// mid ch step
	  }
	  else
	  {
		settings.frequencyChangeStep = (GetScanStep() / 2);
	  }
  }
  
    
  SYSTEM_DelayMs(100);
  redrawScreen = true;
 
}

static void ToggleModulation() {
  if (settings.modulationType == MOD_USB) {
    settings.modulationType = MOD_FM;
  } else {
    ++settings.modulationType;
  }
  BK4819_SetModulation(settings.modulationType);
  redrawScreen = true;
  
  if (currentState == SPECTRUM) {

  }
	BK4819_SetAGC(settings.modulationType, currentFreq);
  
}

static void ToggleListeningBW() {
  if (settings.listenBw == BK4819_FILTER_BW_NARROWER) {
    settings.listenBw = BK4819_FILTER_BW_WIDE;
  } else {
    ++settings.listenBw;
  }

  redrawScreen = true;

	if(currentState == STILL) BK4819_SetFilterBandwidth(settings.listenBw);
}

static void ToggleBacklight() {
  settings.backlightState = !settings.backlightState;
  if (settings.backlightState) {
#ifdef ENABLE_BACKLIGHT_PWM
	if(gEeprom.BACKLIGHT == 1) BACKLIGHT_SetBrightness(5);//
	else//
		BACKLIGHT_TurnOn();
#else
	GPIO_TurnOnBacklight();
#endif
  } else {
	BACKLIGHT_TurnOff();
	
  }
}


#if 1
static void writePresetsSettings(uint8_t erase){
  uint8_t i = ARRAY_SIZE(freqPresets) - 1;
  uint32_t tmp[2];
  uint16_t addr = 0x1C00;  //вместо дтмф кодов, над калибровками .
  uint32_t fStart, fEnd;
  uint8_t  stepSizeIndex;

  if(erase == 2){//read
    EEPROM_ReadBuffer(addr, &tmp, 8);
    addr += 8;

    if( (tmp[0] & 0xFF) == 0xAA ){

      isSettingsStored = true;

      hSQ = (tmp[0] >> 8) & 0xFF;
      settings.delayUS = (tmp[0] >> 16);

      if(!settings.delayUS){//???
        hSQ = 4;
        settings.delayUS = 1400;//2200
      }

      EEPROM_ReadBuffer(addr, &Presets_to_scan, 4);
      addr += 8;

      while(i) {
        EEPROM_ReadBuffer(addr, &tmp, 8);

        fStart        = tmp[0] & 0x0FFFFFFF;
        fEnd          = ((tmp[0] >> 28) & 0xF) | ((tmp[1] & 0x00FFFFFF) << 4);
        stepSizeIndex = (tmp[1] >> 24) & 0xFF;

        freqPresets[i].fStart        = fStart;
        freqPresets[i].fEnd          = fEnd;
        freqPresets[i].stepSizeIndex = stepSizeIndex;

        addr += 8;
        --i;
      }

      ///read blacklist 16 items
//loot3
      i = 0;
      addr = 0x1CC0;//0x1FB0 вконце калибровок.//0x1CC0 в конфиге после пресетов.
      while(i < 16){
        EEPROM_ReadBuffer(addr, &tmp, 8);
        addr += 8;
        if(tmp[0] == 0xFFFFFFFF) break;
        fBlacklist[i]   = tmp[0];
        fBlacklist[i+1] = tmp[1];
        i += 2;
      }

      ///
    }
    return;
  }

///
  if(manAGC){
    tmp[0] = gEeprom.REG13 << 16;
  }
  else{
    tmp[0] = 0xFFFFFFFF;
  }

  tmp[1] = Turbo | (gEeprom.afc << 1);
  EEPROM_WriteBuffer(0x1FA8, &tmp);  //после калибр
///

  if(erase){
    tmp[0] = (0xFF & 0xFF);  //is_not_stored flag
    isSettingsStored = false;
  }
  else{
    tmp[0] = ( (settings.delayUS << 16) | (hSQ << 8) | 0xAA );
    tmp[1] = 0;
    isSettingsStored = true;
  }

  EEPROM_WriteBuffer(addr, &tmp);
  addr += 8;
  EEPROM_WriteBuffer(addr, &Presets_to_scan);
  addr += 8;

  while(i) {
    fStart        = freqPresets[i].fStart & 0x0FFFFFFF;
    fEnd          = freqPresets[i].fEnd   & 0x0FFFFFFF;
    stepSizeIndex = freqPresets[i].stepSizeIndex;

    tmp[0] = fStart | ((fEnd & 0xF) << 28);
    tmp[1] = (fEnd >> 4) | ((uint32_t)stepSizeIndex << 24);

    EEPROM_WriteBuffer(addr, &tmp);
    addr += 8;
    --i;
  }

  ///write blacklist 16 items
//loot3
  i = 0;
  addr = 0x1CC0;
  while(i < 16){
    tmp[0] = fBlacklist[i];
    tmp[1] = fBlacklist[i+1];
    EEPROM_WriteBuffer(addr, &tmp);
    addr += 8;
    i += 2;
  }
  ///

  SETTINGS_SaveSettings();
}
#endif


static void ToggleStepsCount(bool inc) {

  if (settings.stepsCount == STEPS_128) {
	
	if(inc) ++double_steps;
	else --double_steps;
	
	if(double_steps > 9)  {
			if(inc) double_steps += 4;
			else double_steps -= 4;
		}
	
	if(double_steps > 80 || !double_steps)  {
		++settings.stepsCount;
		double_steps = 0;
	}
  } else {
	  if(inc) --settings.stepsCount;
	  else if(settings.stepsCount < STEPS_16)++settings.stepsCount;
  }
  
  UpdateFreqChangeStep(true);
  

  RelaunchScan();
  redrawScreen = true;
  
}


//loot3
static void Blacklist() {
	
  if(m_spec_Exp && currentState == SPECTRUM){
	  blacklist[peak.i] = true;

	rssiHistory[peak.i] = mov.min;
	return;
  }

	
	if(!isBlacklisted(peak.f)){
	
		uint8_t i = ARRAY_SIZE(fBlacklist) - 1;//
		while(i){
			fBlacklist[i] = fBlacklist[i-1];
			--i;
		}
		fBlacklist[i] = peak.f;
		blinkRed();
	}

  
  scanInfo.rssi = scanInfo.rssiMax = scanInfo.rssiMin;
  
  
  if(currentState == STILL){
	  goto Skip2;
  }
  ResetPeak();
  
  rssiHistory[peak.i] = 0;
  

  
  if(double_steps){
		ResetMoving();
		if(isListening){
			scanInfo.i = lastIndex;
			scanInfo.f = lastFreq;
		}
  }
  else {
	  newScanStart = true;
  }
  Skip2:
  ToggleRX(false);
  redrawScreen = true;
  SYSTEM_DelayMs(100);
}


static uint8_t Rssi2Y(uint16_t rssi) {
	if(!rssi){
		rssi = lastRssiMin;
		if(m_spec_Exp) 
			rssi = mov.min;
	}

 return DrawingEndY - ConvertDomain(rssi, mov.min - 1,
                                     mov.max + 22 + (mov.max - mov.min) / 2,
									 0, DrawingEndY);
}


static void DrawSpectrum() {
  for (uint8_t x = 0; x < LCD_WIDTH; ++x) {
    uint8_t i = x >> settings.stepsCount;
#ifndef ENABLE_SPEC_BLACKLIST2
    if (blacklist[i]) {
      continue;
    }
#endif
	uint8_t rssi = rssiHistory[i];
    DrawHLine(Rssi2Y(rssi), DrawingEndY, x, true);
  }
}

static void UpdateBatteryInfo() {
  for (uint8_t i = 0; i < 4; ++i) {
    BOARD_ADC_GetBatteryInfo(&gBatteryVoltages[i], &gBatteryCurrent);
  }

  uint16_t voltage = Mid(gBatteryVoltages, ARRAY_SIZE(gBatteryVoltages));
  gBatteryDisplayLevel = 0;
  
 

  for (int i = ARRAY_SIZE(gBatteryCalibration) - 1; i >= 0; --i) {
    if (gBatteryCalibration[i] < voltage) {
      gBatteryDisplayLevel = i + 1;
      break;
    }
  }
}

static void DrawStatus() {

  if (currentState == SPECTRUM) {
  

#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      RegisterSpec s = hiddenRegisterSpecs[hiddenMenuState];
      sprintf(String, "%x %s: %u", s.num, s.name, BK4819_GetRegValue(s));
      UI_PrintStringSmallest(String, 0, 0, true, true);
    } else {
#endif
 
	  if(currentPreset){
			sprintf(String, "%s %s", freqPresets[currentPreset].name,
						(sMenuOn && !sMenu) ? ( ((Presets_to_scan >> currentPreset) & 1) ? "fc" : "" ) : "");
		  UI_PrintStringSmallest(String, 0, 0, true, true);
	  }


    
  if(sMenuOn){
	if(sMenu == 3)
		sprintf(String, "%s:%u", sNames[sMenu], hSQ);
	else if(sMenu == 4){
		sprintf(String, "%s:%u", sNames[sMenu], settings.delayUS);
	}
	else{
		bool pr = false;
		static
		const char *offOn[2] = {"OFF", "ON"};
		switch(sMenu){
			case 0: pr = Combo_Preset_index != 0; break;
			case 1: pr = att_spec_on; break;
			case 5: pr = gEeprom.LNA; break;
			case 6: pr = m_spec_Exp; break;
			case 7: pr = isSettingsStored; break;
#ifdef ENABLE_SPEC_ECO
			case 8: pr = ecoMode; break;
#endif
			case 2: pr = Turbo; break;
			default: break;
		}
		sprintf(String, "%s: %s", sNames[sMenu], offOn[pr]);
	}
	UI_PrintStringSmallest(String, 48, 0, true, true);
  }

}//spectrum

	

  UI_DisplayBattery(gBatteryDisplayLevel);
}

static void DrawF(uint32_t f) {
  UI_PrintStringSmallest(modulationTypeOptions[settings.modulationType], 116, 2, false, true);
  UI_PrintStringSmallest(bwOptions[settings.listenBw], 108, 8, false, true);

  if (currentState == SPECTRUM && !f) {
    return;
  }

 
  
	
  if(gTxVfo->FREQUENCY_DEVIATION_SETTING == 3){
	sprintf(String, "u %u.%05u", (f - gTxVfo->FREQUENCY_OF_DEVIATION) / 100000,
	(f - gTxVfo->FREQUENCY_OF_DEVIATION) % 100000);			
  }
  else{
	  sprintf(String, "%u.%05u", f / 100000, f % 100000);
	  }

  if (currentState == STILL && kbd.current == KEY_PTT) {
    if (txAllowState) {
      sprintf(String, vfoStateNames[txAllowState]);
    } else if (isTransmitting) {
	  f = fTx;
      sprintf(String, "TX %u.%05u", f / 100000, f % 100000);
    }
  }
  UI_PrintStringSmall(String, 8, 127, 0);

	if (currentState == SPECTRUM){
		if(currentChan){
			sprintf(String, "%u %s", currentChan + 1, currentName);
			UI_PrintStringSmallest(String, 32, 8, false, true);
		}
	}

#ifdef ENABLE_LAST_FREQ_DRAW
  if (currentState == SPECTRUM){ 
	sprintf(String, "%u.%05u", s_loot_table[0] / 100000, s_loot_table[0] % 100000);
	UI_PrintStringSmallest(String, 54, 0, false, true);
  }
#endif
#ifdef ENABLE_SPEC_STILL_LOOT
  if (currentState == STILL && s_loot_i) {
    sprintf(String, "L %u", s_loot_i);
    UI_PrintStringSmallest(String, 1, 2, false, true);
  }
#endif

}

static void DrawNums() {
  if (currentState == SPECTRUM) {
	sprintf(String, "%ux%u", GetStepsCount(), (double_steps + 1));
    UI_PrintStringSmallest(String, 0, 2, false, true);
    sprintf(String, "%u.%02uk", GetScanStep() / 100, GetScanStep() % 100);
    UI_PrintStringSmallest(String, 0, 8, false, true);
  }

  if (IsCenterMode()
	  || Combo_Preset_index
		) {
    sprintf(String, "%u.%05u \xB1%u.%02uk", currentFreq / 100000,
            currentFreq % 100000, settings.frequencyChangeStep / 100,
            settings.frequencyChangeStep % 100);
    UI_PrintStringSmallest(String, 36, 49, false, true);
	
  }
  else {
    sprintf(String, "%u.%05u", GetFStart() / 100000, GetFStart() % 100000);
    UI_PrintStringSmallest(String, 0, 49, false, true);

    sprintf(String, "\xB1%uk", settings.frequencyChangeStep / 100);
    UI_PrintStringSmallest(String, 52, 49, false, true);

    sprintf(String, "%u.%05u", GetFEnd() / 100000, GetFEnd() % 100000);
	UI_PrintStringSmallest(String, 89, 49, false, true);
  }
}

static void DrawRssiTriggerLevel() {
  if (settings.rssiTriggerLevel == RSSI_MAX_VALUE || monitorMode)
    return;
  uint8_t y = Rssi2Y(settings.rssiTriggerLevel);
  for (uint8_t x = 0; x < LCD_WIDTH; ++x) {
    PutPixel(x, y, 2);
  }
}

static void DrawTicks() {
  uint32_t f = GetFStart() % 100000;
  uint16_t step = GetScanStep();
  for (uint8_t x = 0; x < LCD_WIDTH;
       x += (1 << settings.stepsCount), f += step) {
    uint8_t barValue = 0b00000001;
    (f % 10000) < step && (barValue |= 0b00000010);
    (f % 50000) < step && (barValue |= 0b00000100);
    (f % 100000) < step && (barValue |= 0b00011000);

    gFrameBuffer[5][x] |= barValue;
  }

  // center
  if (IsCenterMode()) {
    gFrameBuffer[5][62] = 0x80;
    gFrameBuffer[5][63] = 0x80;
    gFrameBuffer[5][64] = 0xff;
    gFrameBuffer[5][65] = 0x80;
    gFrameBuffer[5][66] = 0x80;
  } else {
    gFrameBuffer[5][0] = 0xff;
    gFrameBuffer[5][1] = 0x80;
    gFrameBuffer[5][2] = 0x80;
    gFrameBuffer[5][3] = 0x80;
    gFrameBuffer[5][124] = 0x80;
    gFrameBuffer[5][125] = 0x80;
    gFrameBuffer[5][126] = 0x80;
    gFrameBuffer[5][127] = 0xff;
  }
}

static void DrawArrow(uint8_t x) {
  for (signed i = -2; i <= 2; ++i) {
    signed v = x + i;
    uint8_t a = i > 0 ? i : -i;
    if (!(v & LCD_WIDTH)) {
      gFrameBuffer[5][v] |= (0b01111000 << a) & 0b01111000;
    }
  }
  
  if( settings.rssiTriggerLevel == (RSSI_MAX_VALUE - 1) )
  DrawHLine(1, 55, x, true);
}

static void DeInitSpectrum() {  
  isInitialized = false;
   double_steps = 0;
   m_spec_Exp = 0;
   ResetBlacklist();
   

}




static void sMenuProcess(bool inc){
	SYSTEM_DelayMs(100);
	switch(sMenu){

#ifdef ENABLE_SPEC_ECO
		case 8: ecoMode = !ecoMode; break;
#endif
		case 3:
			if(inc){ if(hSQ < 15)hSQ++;}
			else{ if(hSQ) --hSQ;}
			break;
		case 4:

			if(inc) settings.delayUS += 100; else if(settings.delayUS > 100) settings.delayUS -= 100;
			
			break;
		case 6:
			m_spec_Exp = inc;
			ResetBlacklist();
			settings.rssiTriggerLevel = RSSI_MAX_VALUE - inc;
			newScanStart = true;
			break;
		case 1:
			if(inc){
				if (settings.rssiTriggerLevel != RSSI_MAX_VALUE) {
					
						memcpy(att_diffHistory, rssiHistory, 128);
						att_spec_lvl = scanInfo.rssiMin;
						att_spec_on = true;
						m_spec_Exp = false;
						ResetBlacklist();
						
					
				}
			}
			else {
				att_spec_on = false;
				}
			newScanStart = true;
			
			settings.rssiTriggerLevel = RSSI_MAX_VALUE;
			
			break;
		case 2: Turbo = inc; 
				if(inc){
					settings.delayUS = 1100;//900
				}
				else{
					settings.delayUS = 2400;//2200
				}
				goto Skip0;

		case 5:
			manAGC = false;
			gEeprom.LNA = inc;
			
			gEeprom.REG13 = UHF_LNA;

			Skip0:
			newScanStart = true;
			settings.rssiTriggerLevel = RSSI_MAX_VALUE;
			BK4819_SetAGC(settings.modulationType, currentFreq);
			
			break;
		case 0:
			if(inc && Presets_to_scan){
				RelaunchScan();
				Combo_Preset_index = 1;
				newScanStart = true;
			}
			else{ Combo_Preset_index = 0; double_steps = 0;}
			break;
			
		case 7: writePresetsSettings(!inc);
				sMenuOn = 0;
				sMenu = 0;
				break;
		default: break;
	}
	lastStepsCount = 0;
	ResetMoving();
	
	redrawStatus = true;
	
}


static void OnKeyDown(uint8_t key) {
  switch (key) {
  case KEY_3:
	SelectNearestPreset(true);
    SYSTEM_DelayMs(100);
    redrawStatus = true;
    break;
  case KEY_9:
	SelectNearestPreset(false);
    SYSTEM_DelayMs(100);
    redrawStatus = true;
    break;
  case KEY_1:
    UpdateScanStep(true);
    break;
  case KEY_7:
    UpdateScanStep(false);
    break;
  case KEY_2:
#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      if (hiddenMenuState <= 1) {
        hiddenMenuState = ARRAY_SIZE(hiddenRegisterSpecs) - 1;
      } else {
        --hiddenMenuState;
      }
      redrawStatus = true;
      break;
    }
#endif
	ToggleStepsCount(true);
    break;
  case KEY_8:
#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      if (hiddenMenuState == ARRAY_SIZE(hiddenRegisterSpecs) - 1) {
        hiddenMenuState = 1;
      } else {
        ++hiddenMenuState;
      }
      redrawStatus = true;
      break;
    }
#endif
	ToggleStepsCount(false);
    break;
  case KEY_UP:
		if(sMenuOn){
			sMenuProcess(true);
			break;
		}
#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      UpdateRegMenuValue(hiddenRegisterSpecs[hiddenMenuState], true);
      redrawStatus = true;
      break;
    }
#endif
    UpdateCurrentFreq(true);
    break;
  case KEY_DOWN:
		if(sMenuOn){
			sMenuProcess(false);
			break;
		}
#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      UpdateRegMenuValue(hiddenRegisterSpecs[hiddenMenuState], false);
      redrawStatus = true;
      break;
    }
#endif
    UpdateCurrentFreq(false);
    break;
  case KEY_SIDE1:
#if 1//loot3
	if(kbd.counter == 50){
		blinkRed();
		memset(fBlacklist, false, ARRAY_SIZE(fBlacklist) * 4);
		break;
	}
#else
	if(kbd.counter == 50){
	}
#endif
	else if(kbd.counter > 50) break;
#ifdef ENABLE_ALL_REGISTERS
    if (settings.rssiTriggerLevel != RSSI_MAX_VALUE - 1) {
      settings.rssiTriggerLevel = RSSI_MAX_VALUE - 1;
    } else {
      settings.rssiTriggerLevel = RSSI_MAX_VALUE;
    }
    redrawScreen = true;
#else
    Blacklist();
#endif
    break;
  case KEY_STAR:
    UpdateRssiTriggerLevel(true);
    break;
  case KEY_F:
    UpdateRssiTriggerLevel(false);
    break;
  case KEY_5:
    FreqInput();
    SetState(FREQ_INPUT);
    break;
  case KEY_0:
	
    ToggleModulation();
    break;
  case KEY_6:
    ToggleListeningBW();
    break;
  case KEY_4:

	if(sMenuOn && !sMenu){
		Presets_to_scan ^= (1 << currentPreset);
		if(kbd.counter > 50){ Presets_to_scan = 0; Combo_Preset_index = 0; }
		sMenuProcess(Combo_Preset_index);
		redrawStatus = true;
		break;
	}else

	if(kbd.counter == 50){
		ToggleRX(false);
		SetState(LOOT);
		gUpdateDisplay = true;
		redrawScreen = true;
		break;
	}else
		
		UpdateFreqChangeStep(false);
    break;
  case KEY_SIDE2:
	if(isListening && settings.backlightState){
		
		ToggleRX(false);
		scanInfo.rssiMax = peak.rssi = scanInfo.rssiMin;

		SYSTEM_DelayMs(10);
	}
	else
		ToggleBacklight();
    break;
  case KEY_PTT:
	
    SetState(STILL);
    TuneToPeak();

#ifdef ENABLE_SPEC_STILL_LOOT
	s_loot_i = 0;
#endif
    break;
  case KEY_MENU:


#ifdef ENABLE_SPEC_ATT

	if(sMenuOn) ++sMenu;
	if( sMenu >= ARRAY_SIZE(sNames) ) sMenu = 0;
	kbd.counter = 20;
	sMenuOn = true;
	redrawStatus = true;
	

	redrawScreen = true;
#endif
    break;
  case KEY_EXIT:
  
	if(sMenuOn){
		sMenuOn = false;
		sMenu = 0;
		redrawStatus = true;
		break;
	}
#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      hiddenMenuState = 0;
      redrawStatus = true;
      break;
    }
#endif
    if (menuState) {
      menuState = 0;
      redrawScreen = true;
      break;
    }
    DeInitSpectrum();
    break;
  default:
    break;
  }

}


static void OnKeyDownFreqInput(uint8_t key) {
  switch (key) {
  case KEY_0:
  case KEY_1:
  case KEY_2:
  case KEY_3:
  case KEY_4:
  case KEY_5:
  case KEY_6:
  case KEY_7:
  case KEY_8:
  case KEY_9:
  case KEY_STAR:
    UpdateFreqInput(key);
    redrawScreen = true;
    break;
#ifdef ENABLE_SPEC_FREQ_RANGE
	case KEY_F:
			++freqTarget;
			if(freqTarget > 2) freqTarget = 0;
			redrawScreen = true;
		break;
#endif
  case KEY_EXIT:
    if (freqInputIndex == 0) {
      SetState(previousState);
      break;
    }
    UpdateFreqInput(key);
    redrawScreen = true;
    break;
  case KEY_MENU:
	if(gTxVfo->FREQUENCY_DEVIATION_SETTING == 3){	tempFreq += gTxVfo->FREQUENCY_OF_DEVIATION;}	//m2 upconv

    if (tempFreq < F_MIN || tempFreq > F_MAX) {
      break;
    }
#ifndef ENABLE_SPEC_FREQ_RANGE
    currentFreq = tempFreq;
#endif
#ifdef ENABLE_SPEC_FREQ_RANGE
	if(freqTarget){
		if(currentPreset){
			freqPresets[currentPreset].stepSizeIndex = settings.scanStepIndex;
			if	 (freqTarget == 1) {
				freqPresets[currentPreset].fStart = tempFreq;
				}
			else 				 freqPresets[currentPreset].fEnd = tempFreq;
			ApplyPreset();
		}
		else{
			if(freqTarget == 2){
				double_steps = (((tempFreq - currentFreq) / scanInfo.scanStep) / 128);
				
				settings.stepsCount = STEPS_128;

				if(double_steps) --double_steps;
			}
		}			
	}
	else currentFreq = tempFreq;

	
#endif
	FreqInput();
	SetState(previousState);


    if (currentState == SPECTRUM) {
	  if(freqTarget && currentPreset) {
		  ApplyPreset();
		  double_steps = ((GetStepsRange() - 1) / 128);
		  if(double_steps) --double_steps;
					settings.stepsCount = STEPS_128;
		  }
	  else
		RelaunchScan();
	  freqTarget = 0;
    } else {
      SetF(currentFreq, true);
		BK4819_SetAGC(settings.modulationType, currentFreq);
    }
	
    redrawScreen = true;
	
    break;
  default:
    break;
  }
  SYSTEM_DelayMs(100);
}

void OnKeyDownStill(KEY_Code_t key) {
  switch (key) {
#ifdef ENABLE_ALL_REGISTERS
  case KEY_2:
    menuState = 0;
    if (hiddenMenuState <= 1) {
      hiddenMenuState = ARRAY_SIZE(hiddenRegisterSpecs) - 1;
    } else {
      --hiddenMenuState;
    }
    redrawScreen = true;
    SYSTEM_DelayMs(150);
    break;
  case KEY_8:
    menuState = 0;
    if (hiddenMenuState == ARRAY_SIZE(hiddenRegisterSpecs) - 1) {
      hiddenMenuState = 1;
    } else {
      ++hiddenMenuState;
    }
    redrawScreen = true;
    SYSTEM_DelayMs(150);
    break;
#endif
  case KEY_UP:
    if (menuState) {
      UpdateRegMenuValue(registerSpecs[menuState], true);
      break;
    }
#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      UpdateRegMenuValue(hiddenRegisterSpecs[hiddenMenuState], true);
      break;
    }
#endif
    UpdateCurrentFreqStill(true);
    break;
  case KEY_DOWN:
    if (menuState) {
      UpdateRegMenuValue(registerSpecs[menuState], false);
      break;
    }
#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      UpdateRegMenuValue(hiddenRegisterSpecs[hiddenMenuState], false);
      break;
    }
#endif
    UpdateCurrentFreqStill(false);
    break;
  case KEY_STAR:
    UpdateRssiTriggerLevel(true);
    break;
  case KEY_F:
    UpdateRssiTriggerLevel(false);
    break;
  case KEY_5:
    FreqInput();
    SetState(FREQ_INPUT);
    break;
  case KEY_0:
    ToggleModulation();
    break;
  case KEY_6:
    ToggleListeningBW();
    break;
  case KEY_SIDE1:
    monitorMode = !monitorMode;
    redrawScreen = true;
    break;
  case KEY_SIDE2:
    ToggleBacklight();
    break;
  case KEY_PTT:
    UpdateBatteryInfo();
    if (gBatteryDisplayLevel == 6) {
      txAllowState = VFO_STATE_VOL_HIGH;
    } else if (IsTXAllowed(GetOffsetedF(gCurrentVfo, fMeasure)) 
		&& gTxVfo->FREQUENCY_DEVIATION_SETTING != 3  //m2		upconv
																	) {
      txAllowState = VFO_STATE_NORMAL;
      ToggleTX(true);
    } else {
      txAllowState = VFO_STATE_TX_DISABLE;
    }
    redrawScreen = true;
    break;
  case KEY_MENU:
    if (menuState == ARRAY_SIZE(registerSpecs) - 1) {
      menuState = 1;
    } else {
      ++menuState;
    }
    SYSTEM_DelayMs(100);
    redrawScreen = true;
    break;
  case KEY_EXIT:
    if (menuState) {
      menuState = 0;
      redrawScreen = true;
      break;
    }
#ifdef ENABLE_ALL_REGISTERS
    if (hiddenMenuState) {
      hiddenMenuState = 0;
      redrawScreen = true;
      break;
    }
#endif

#ifdef ENABLE_SPEC_SCR
  if(scr){
	BK4819_WriteRegister(BK4819_REG_31, regs_cache[BK4819_REG_31] & 0xFFFD);
	scr = false;
  }
#endif
    SetState(SPECTRUM);
    monitorMode = false;
	newScanStart = true;
	scanInfo.rssi = mov.mid;
	peak.rssi = 0;
    break;
#ifdef ENABLE_SPEC_STILL_LOOT
  case KEY_1:
	if(s_loot_table[s_loot_i] != 0){
		++s_loot_i;
	}
  case KEY_7:
	if(s_loot_i && key == KEY_7){  --s_loot_i;  }
	if(s_loot_i){
		fMeasure = s_loot_table[s_loot_i-1];
	}else{
		s_loot_i = 0;
		fMeasure = peak.f;
	}
	SetF(fMeasure, true);
	SYSTEM_DelayMs(100);	//10
	redrawScreen = true;
	break;
#endif

	case KEY_4:
		peak.f = fMeasure;
		Blacklist();
		break;
	
	
  default:
    break;
  }
  redrawStatus = true;
}

static void OnKeysReleased() {
  if (isTransmitting) {
    ToggleTX(false);
  }
}

static void RenderFreqInput() {
	#ifdef ENABLE_SPEC_FREQ_RANGE
	if(freqTarget){
		if(freqTarget == 1) sprintf(String, "f start");
		if(freqTarget == 2) sprintf(String, "f end");
		UI_PrintString(String, 2, 127, 4, 8, true);
	}
	#endif
  UI_PrintString(freqInputString, 2, 127, 1, 8, true);
}

static void RenderStatus() {
  memset(gStatusLine, 0, sizeof(gStatusLine));
  DrawStatus();
  

  
  
  
  ST7565_BlitStatusLine();

}

static void RenderSpectrum() {
  DrawTicks();
  DrawArrow(peak.i << settings.stepsCount);
  DrawSpectrum();
  DrawRssiTriggerLevel();
  DrawF(peak.f);
  DrawNums();
}


static void RenderStill() {
  DrawF(fMeasure);

  const uint8_t METER_PAD_LEFT = 3;
  uint8_t *ln = gFrameBuffer[2];

  for (uint8_t i = 0; i < 121; ++i) {
    ln[i + METER_PAD_LEFT] = i % 10 ? 0b01000000 : 0b11000000;
  }

  uint8_t rssiX = Rssi2PX(scanInfo.rssi, 0, 121);
  for (uint8_t i = 0; i < rssiX; ++i) {
    if (i % 5 && i / 5 < rssiX / 5) {
      ln[i + METER_PAD_LEFT] |= 0b00011100;
    }
  }

  int dbm = Rssi2DBm(scanInfo.rssi);
  uint8_t s = DBm2S(dbm);
  if (s < 10) {
    sprintf(String, "S%u", s);
  } else {
    sprintf(String, "S9+%u0", s - 9);
  }
  UI_PrintStringSmallest(String, 4, 10, false, true);
  sprintf(String, "%d dBm", dbm);
  UI_PrintStringSmallest(String, 32, 10, false, true);

  if (isTransmitting) {
	
	uint8_t afDB = (BK4819_ReadRegister(0x6F) & 0b11111111);
	uint8_t afPX = ConvertDomain(afDB, 25, 146, 0, 121);
	
    for (uint8_t i = 0; i < afPX; ++i) {
      gFrameBuffer[3][i + METER_PAD_LEFT] |= 0b00000011;
    }
  }

  if (!monitorMode) {
	uint8_t rssiTriggerX = Rssi2PX(stillrssiTriggerLevel, METER_PAD_LEFT, 121 + METER_PAD_LEFT);
    ln[rssiTriggerX - 1] |= 0b01000001;
    ln[rssiTriggerX] = 0b01111111;
    ln[rssiTriggerX + 1] |= 0b01000001;
  }

#ifdef ENABLE_ALL_REGISTERS
  if (hiddenMenuState) {
    uint8_t hiddenMenuLen = ARRAY_SIZE(hiddenRegisterSpecs);
    uint8_t offset = Clamp(hiddenMenuState - 2, 1, hiddenMenuLen - 5);
    for (int i = 0; i < 5; ++i) {
      RegisterSpec rs = hiddenRegisterSpecs[i + offset];
      bool isCurrent = hiddenMenuState == i + offset;
      sprintf(String, "%s%x %s: %u", isCurrent ? ">" : " ", rs.num, rs.name,
              BK4819_GetRegValue(rs));
      UI_PrintStringSmallest(String, 0, i * 6 + 26, false, true);
    }
  } else {
#endif
    const uint8_t PAD_LEFT = 5;//4
    const uint8_t CELL_WIDTH = 24;//30//23
    uint8_t row = 3;//3

    for (int i = 0, idx = 1; idx < ARRAY_SIZE(registerSpecs); ++i, ++idx) {
      if (idx == 6) {//5
        row += 2;
        i = 0;
      }
      const uint8_t offset = PAD_LEFT + i * CELL_WIDTH;
      if (menuState == idx) {
        for (int j = 0; j < CELL_WIDTH; ++j) {
          gFrameBuffer[row][j + offset] = 0xFF;
          gFrameBuffer[row + 1][j + offset] = 0xFF;
        }
      }
      RegisterSpec rs = registerSpecs[idx];
      sprintf(String, "%s", rs.name);
      UI_PrintStringSmallest(String, offset + 2, row * 8 + 2, false,
                             menuState != idx);
      sprintf(String, "%u", BK4819_GetRegValue(rs));
      UI_PrintStringSmallest(String, offset + 2, (row + 1) * 8 + 1, false,
                             menuState != idx);
    }
#ifdef ENABLE_ALL_REGISTERS
  }
#endif


}

void Render() {
  memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

  switch (currentState) {
  case SPECTRUM:
    RenderSpectrum();
    break;
  case FREQ_INPUT:
    RenderFreqInput();
    break;
  case STILL:
    RenderStill();
    break;
  case LOOT:
    if(gUpdateDisplay){
		  gUpdateDisplay = false;
		  UI_DisplayLoot();
	  }
    break;
  }
 

 
#ifdef ENABLE_SPEC_DENOIS_LCD
if(Turbo && currentState == SPECTRUM && !isListening)BK4819_WriteRegister(BK4819_REG_37, regs_cache[BK4819_REG_37] & ~(1 << 3));//rf dis
#endif

  ST7565_BlitFullScreen();

#ifdef ENABLE_SPEC_DENOIS_LCD  
if(Turbo && currentState == SPECTRUM && !isListening){
	BK4819_WriteRegister(BK4819_REG_37, regs_cache[BK4819_REG_37] | (1 << 3));//rf enable
	SYSTEM_DelayMs(1);
}
#endif
	

}

void ApplyLootSpectrum(uint8_t num){
		
		currentFreq = s_loot_table[num];
		RelaunchScan();
		SetState(previousState);
}

bool HandleUserInput() {
	
  kbd.prev = kbd.current;
  kbd.current = GetKey();
  
	
	if ( preventKeypress && !isListening && currentState == SPECTRUM
			&& !sMenuOn
			&& (kbd.current == KEY_UP || kbd.current == KEY_DOWN //|| kbd.current == KEY_5
				) ) {
		return false;
	}

  if (kbd.current == KEY_INVALID) {
    kbd.counter = 0;
    OnKeysReleased();
    return true;
  }

  if (kbd.current == kbd.prev && kbd.counter < 94) {
	++kbd.counter;
    SYSTEM_DelayMs(10);
  }

  if (kbd.counter == 4 || (kbd.counter >= 50
						&& kbd.current != KEY_5
						&& !(currentState == LOOT && kbd.current == KEY_4)
						)) {
		

    switch (currentState) {
    case SPECTRUM:
      OnKeyDown(kbd.current);
			preventKeypress = true;//
		if( kbd.counter >= 50 && (kbd.current == KEY_2 || kbd.current == KEY_8) ) SYSTEM_DelayMs(100);
      break;
    case FREQ_INPUT:
      OnKeyDownFreqInput(kbd.current);
      break;
    case STILL:
      OnKeyDownStill(kbd.current);
      break;
	case LOOT:
	  LOOT_ProcessKeys(kbd.current, true, (kbd.counter >= 50) ? true : false);
	  if(kbd.counter >= 50){
		  SYSTEM_DelayMs(200);
		  if(kbd.current == KEY_0) memset(fBlacklist, false, ARRAY_SIZE(fBlacklist) * 4);
	  }
	  if(kbd.current == KEY_EXIT) SetState(previousState);
	  if(kbd.current == KEY_4){peak.f = s_loot_table[gLootMenuSelect + gLootMenuSelectOffset]; Blacklist();}
	  redrawScreen = true;
      break;
    }
  }

  return true;
}



static void Scan() {
#ifndef ENABLE_SPEC_BLACKLIST2
  if (blacklist[scanInfo.i]) {
	if(double_steps){
		scanInfo.f += (scanInfo.scanStep * (double_steps));
	}
    return;
  }
#endif
				SetF(scanInfo.f, !Turbo);

  Measure();
  if(!double_steps && !remainder){	UpdateScanInfo();	}
}

 void NextScanStep() {

	 
  ++peak.t;
	++scanInfo.i;
  scanInfo.f += scanInfo.scanStep;
  

  

	if(Combo_Preset_index && currentPreset){
	  if(scanInfo.f > freqPresets[currentPreset].fEnd){
		Combo_Preset();
		redrawScreen = true;
	  }
	  currentFreq = scanInfo.f;
  }


}


void checkvfo(void){
	
	if(gEeprom.DUAL_WATCH){
		gEeprom.RX_VFO = !gEeprom.RX_VFO;
		gRxVfo = &gEeprom.VfoInfo[gEeprom.RX_VFO];
	}
	
	BK4819_SetAGC(gRxVfo->ModulationType, gRxVfo->pRX->Frequency);
	SetF(gRxVfo->pRX->Frequency, !Turbo);
	
	SYSTEM_DelayMs(7 - (Turbo << 2) );
	
	if(GetNois() < (gRxVfo->SquelchOpenNoiseThresh - 4) ){
		lastFreq = scanInfo.f;
		scanInfo.rssi = settings.rssiTriggerLevel + 6;
		
		tmpBw = settings.listenBw;
		settings.listenBw = gRxVfo->CHANNEL_BANDWIDTH;
		tmpMod = settings.modulationType;
		settings.modulationType = gRxVfo->ModulationType;
		scanInfo.f = gRxVfo->pRX->Frequency + (Turbo * scanInfo.scanStep);
	
		UpdateScanInfo();
		UpdatePeakInfoForce();
		
		
		
		listeningvfo = true;
		ToggleRX(true);
	}
	
	else{
		BK4819_SetAGC(settings.modulationType, scanInfo.f);
		if(Turbo){
			SetF(scanInfo.f, !Turbo);
			GetRssi();
			SYSTEM_DelayMs(4);
		}
	}
	
}


static void UpdateScan() {
	
  Scan();


	if(!double_steps && gNextTimeslice500ms){ gNextTimeslice500ms = false; redrawScreen = true; }
	
  if (scanInfo.i < scanInfo.measurementsCount) {
    NextScanStep();
	
	if(gWasFKeyPressed && gVoxStopCountdown == 0){
		gVoxStopCountdown = (gEeprom.DUAL_WATCH) ? 25 : 50;//5ms * //125:250
	  checkvfo();
	  if(isListening) return;
	}
	
    return;
  }
  

  MoveHistory();
  
  AutoTriggerLevel();

  preventKeypress = false;

  UpdatePeakInfo();

	
  newScanStart = true;
	
	if(ecoMode) redrawScreen = true;
	
}
uint16_t screenRedrawT = 0;

static void UpdateStill() {
	if(!screenRedrawT)
			ecoDelay();
  SYSTEM_DelayMs(7);

  Measure();
  

  if (++screenRedrawT >= 20) {//20
    screenRedrawT = 0;
    redrawScreen = true;
  }

  ToggleRX(IsPeakOverLevel() || monitorMode);
  
}


static void UpdateListening() {
  if (!isListening) {
    ToggleRX(true);
  }
	if((gFlashLightBlinkCounter & 15U) == 0 ){
	  
	  if(settings.modulationType == MOD_FM
				){
	
		  get_code();
		  print_code(93);
	
	  }
	
  }

	/// MENU_SC_REV timeout
	if(batteryUpdateTimer == 800 && currentState == SPECTRUM){//4000
		if(gEeprom.SCAN_RESUME_MODE == SCAN_RESUME_TO){
			
			scanInfo.rssiMax = scanInfo.rssiMin;

			scanInfo.i = lastIndex;
			scanInfo.f = lastFreq;
			
			goto Skip8;
		}
		else if(gEeprom.SCAN_RESUME_MODE == SCAN_RESUME_SE){
			#ifndef ENABLE_ALL_REGISTERS
			s_loot_add(peak.f);//
			Blacklist();
			#endif
		}
	}
  
	  
	  if((settings.modulationType != MOD_FM)
		&& gEeprom.AMFIX
		) { AM_fix_10ms(0);  }
		  if(dyn_vol && settings.modulationType == MOD_FM){ dyn_vol_app(); }
	  
	  if(currentState == SPECTRUM){
		  if(
			hSQ &&
			GetNois() > (NOISLVL - 0)//-2
		  ){

			  gFlashLightBlinkCounter = 0;
			  SYSTEM_DelayMs(7);//4
			  
#ifdef ENABLE_AUTO_BLACKLIST
			  isQRM = false;
#endif
		  }

	  }
	  

  if (gFlashLightBlinkCounter) {
    --gFlashLightBlinkCounter;
	  SYSTEM_DelayMs(5);
    return;
  }

if(currentState == STILL){
	Measure();
	goto Skip3;
}

  
	MoveHistory();
	if(currentState == SPECTRUM){
					if( (hSQ || listeningvfo) && GetNois() < (NOISLVL - hSQ - 0) ){//-2
						BK4819_SetFilterBandwidth(settings.listenBw);
						gFlashLightBlinkCounter = 10;
						goto Skip3;
					}
					else if(hSQ){
						goto Skip8;
					}
					
		if(listeningvfo) goto Skip8;
		
		
		if(isListening //&& gEeprom.AMFIX 
								&& settings.modulationType != MOD_FM){
			
			uint16_t tmp13 = regs_cache[BK4819_REG_13];
#ifndef ENABLE_ALL_REGISTERS
			change_DAC(2);//5
			BK4819_WriteRegister(BK4819_REG_43, GetBWRegValueForScan());
#endif
			BK4819_SetAGC(settings.modulationType, currentFreq);
				ResetRSSI();//
			Measure();
			BK4819_WriteRegister(BK4819_REG_13, tmp13);
			BK4819_SetFilterBandwidth(settings.listenBw);
			change_DAC(15);
			goto Skip3;
		}else{  goto Skip1;  }
	}else{  goto Skip2;  }
	
	Skip1:
#ifndef ENABLE_ALL_REGISTERS
	BK4819_WriteRegister(BK4819_REG_43, GetBWRegValueForScan());
#endif
	
		ResetRSSI();//
	Skip2:
	Measure();
	
#ifndef ENABLE_ALL_REGISTERS
	BK4819_SetFilterBandwidth(settings.listenBw);
#endif
	
	Skip3:

	


  peak.rssi = scanInfo.rssi;
  
  

  if (IsPeakOverLevel() || monitorMode) {
	if(!gFlashLightBlinkCounter){
		if(currentState == SPECTRUM){
			gFlashLightBlinkCounter = 60;
			if(!hSQ) redrawScreen = true;
		}else{
			gFlashLightBlinkCounter = 20;
			redrawScreen = true;
		}
		
	}

#ifdef ENABLE_AUTO_BLACKLIST	
	if(isQRM && !double_steps && hSQ == 9){
		Blacklist();
	}
	if(!QRM_comp1 && !QRM_comp2 && !QRM_comp3){
		isQRM = true;
	}
#endif
	
    return;
  }
  
  Skip8:
  
  ToggleRX(false);  
  
		rssiHistory[scanInfo.i] = 0;
	scanInfo.rssiMax = 0;
	if(currentState == SPECTRUM){
		if(Turbo) SYSTEM_DelayMs(5);
	}
}

static void UpdateTransmitting() {
	redrawScreen = true;
	SYSTEM_DelayMs(40);//20


  --gFlashLightBlinkCounter;
}

static void Tick() {
	


  if (newScanStart) {
    InitScan();
    newScanStart = false;
	if(ecoMode){   ecoDelay(); if(Turbo) SetF(currentFreq - 625, false); 
	}
  }
  if (isTransmitting) {
    UpdateTransmitting();
  } else if (isListening && currentState != FREQ_INPUT) {
    UpdateListening();
  } else {
    if (currentState == SPECTRUM) {
      UpdateScan();	  
    } else if (currentState == STILL) {
      UpdateStill();
    } 
  }


  if (++batteryUpdateTimer > 4096) {//4096
    batteryUpdateTimer = 0;
    UpdateBatteryInfo();
    redrawStatus = true;
  }

  
  
	
  if (redrawStatus) {
    RenderStatus();
    redrawStatus = false;
  }
  if (redrawScreen) {	  
    Render();
    redrawScreen = false;
  }
  if(gNextTimeslice){
	gNextTimeslice = false;
    HandleUserInput();
  }
}



void APP_RunSpectrum() {
	isInitialized = true;//
	
	Combo_Preset_index = 0;


  peak.f = currentFreq = gTxVfo->pRX->Frequency;
  
  
  settings.modulationType = gTxVfo->ModulationType;
  


  redrawStatus = true;
  redrawScreen = true;

  xtal_set(2);

  RelaunchScan();

  
  preventKeypress = true;	//m2

	
	kbd.counter = 5;
	
	UpdateFreqChangeStep(true);
	sMenuOn = false;
	if(!isSettingsStored) writePresetsSettings(2);
	
	currentChan = 0;
	
	BK4819_RX_TurnOn();
	
	
  while (isInitialized) {
    Tick();
  }
  

}

