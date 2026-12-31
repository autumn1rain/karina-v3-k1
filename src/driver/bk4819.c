/* Copyright 2025 autumn1rain https://github.com/autumn1rain
 * Copyright 2025 muzkr https://github.com/muzkr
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

#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/systick.h"
#include "misc.h"

#include "settings.h"
#include "functions.h"
#include "radio.h"
#include "frequencies.h"
#include "driver/keyboard.h"

#include "app/scanner.h"
#include "app/spectrum_api.h"


bool gRxIdleMode;


static uint32_t ctcCoef = 0;//206322 my //std 206489 ?

static const uint8_t DTMF_COEFFS[] = {111, 107, 103, 98, 80,  71,  58,  44, 65,  55,  37,  23, 228, 203, 181, 159};

//static const uint16_t reg3c[4] = {20232, 20296, 20360, 20424};
///static const uint16_t reg3d[4] = {0x3555, 0x2E39, 0x2AAB, 0x271C};
static const uint32_t ctc[4] = {103250, 154800, 206440, 309600};//mid
//static const uint32_t ctc[4] = {103190, 154740, 206322, 309500};//my
static const uint16_t dcsCoef = 2775; // 2775 std // 2772 my // 2774 mid
//static const uint16_t dcsCoef = 2772; // my

/*
static const uint16_t GainTables[2][7] = {
		{0x0256, 0x0256, 0x023F, 0x02BD, 0x023F, 0x023F, 0x023F}, // 2226, 2226, 2137, 2535, 2137, 2137, 2137 LO
//		{0x035F, 0x033F, 0x035E, 0x03DF, 0x037E, 0x0397, 0x03BE}, // 3237, 3137, 3236, 3637, 3336, 3427, 3536 HI
///		{0x035F, 0x033F, 0x035E, 0x03DF, 0x037E, 0x039E, 0x03BE}, // 3237, 3137, 3236, 3637, 3336, 3436, 3536 HI
		{0x035F, 0x033F, 0x035E, 0x03DF, 0x037E, 0x039E, 0x00DE}, // 3237, 3137, 3236, 3637, 3336, 3436, 0636 HI
		
//		{0x025C, 0x025B, 0x023D, 0x02BC, 0x023B, 0x025B, 0x007B}, // 2234, 2233, 2135, 2534, 2133, 2233, 0333 LO
//		{0x035B, 0x033B, 0x035B, 0x03DC, 0x03BB, 0x039B, 0x00DB}, // 3233, 3133, 3233, 3634, 3433, 3433, 0633 HI
		
//		{0x025C, 0x025B, 0x023D, 0x02BC, 0x023B, 0x025B, 0x007B}, // 2234, 2233, 2135, 2534, 2133, 2233, 0333 LO
//		{0x035B, 0x033B, 0x035B, 0x03DC, 0x03BB, 0x039B, 0x00DB}, // 3233, 3133, 3233, 3634, 3433, 3433, 0633 HI

	};
	*/
	

uint16_t GainTables[2][7] = {

		{0x023E, 0x023E, 0x023E, 0x02BE, 0x029E, 0x023E, 0x023E},//LO 2136
//						 2136	 2536	 2436
//		{0x033F, 0x035F, 0x033F, 0x03DF, 0x03BF, 0x035F, 0x035F},//HI 3237
//						 3137	 3637	 3537
		{0x033F, 0x035F, 0x031F, 0x03DF, 0x03BF, 0x035F, 0x035F},//HI
//                       3037
	};
	
//BW  0 000(0.1db) 000(weak) 110(tx lpf) 11(BW) 1 0(+6db) 00
static const uint16_t listenBWRegValues[3] = {
//	0b0110000110101000, //25
	0b0100000110111000, //25
	0b0010000000001000, //12.5
	0b0000000000011000, //6.25
};

#if 1
static const uint16_t listenBWRegValuesAM[3] = {
	0b0001000100111000,
	0b0010000001001000,
	0b0000000001011000,
};
static const uint16_t listenBWRegValuesUSB[3] = {
	0b0000000001111000,
	0b0000000001001000,
	0b0000000001011000,
};
#endif



#define scnsclsda() do { \
    GPIOC->DATA |= (1U << GPIOC_PIN_BK4819_SCN) | \
                   (1U << GPIOC_PIN_BK4819_SCL) | \
                   (1U << GPIOC_PIN_BK4819_SDA); \
} while(0)




#define SCN_SCL_SCN_SEQ_OPT() do { \
    GPIOC->DATA |= (1U << GPIOC_PIN_BK4819_SCN); \
    GPIOC->DATA &= ~(1U << GPIOC_PIN_BK4819_SCL); \
	__asm volatile ( "nop \n" ); \
	__asm volatile ( "nop \n" ); \
    GPIOC->DATA &= ~(1U << GPIOC_PIN_BK4819_SCN); \
} while(0)



#define DELAY_NOPS(n) do { \
    uint8_t _d = (n); \
    while(_d--) __asm volatile ("nop"); \
} while(0)



#define PIN_CSN GPIO_MAKE_PIN(GPIOF, LL_GPIO_PIN_9)
#define PIN_SCL GPIO_MAKE_PIN(GPIOB, LL_GPIO_PIN_8)
#define PIN_SDA GPIO_MAKE_PIN(GPIOB, LL_GPIO_PIN_9)

static inline void CS_Assert()
{
    GPIO_ResetOutputPin(PIN_CSN);
}

static inline void CS_Release()
{
    GPIO_SetOutputPin(PIN_CSN);
}

static inline void SCL_Reset()
{
    GPIO_ResetOutputPin(PIN_SCL);
}

static inline void SCL_Set()
{
    GPIO_SetOutputPin(PIN_SCL);
}

static inline void SDA_Reset()
{
    GPIO_ResetOutputPin(PIN_SDA);
}

static inline void SDA_Set()
{
    GPIO_SetOutputPin(PIN_SDA);
}

static inline void SDA_SetDir(bool Output)
{
    LL_GPIO_SetPinMode(GPIO_PORT(PIN_SDA), GPIO_PIN_MASK(PIN_SDA), Output ? LL_GPIO_MODE_OUTPUT : LL_GPIO_MODE_INPUT);
}

static inline uint32_t SDA_ReadInput()
{
    return GPIO_IsInputPinSet(PIN_SDA) ? 1 : 0;
}







void BK4819_Init(void) {
	
	CS_Release();
    SCL_Set();
    SDA_Set();
  

  BK4819_WriteRegister(BK4819_REG_00, 0x8000);
  BK4819_WriteRegister(BK4819_REG_00, 0x0000);

#ifdef ENABLE_VOLTMOD
	BK4819_WriteRegister(BK4819_REG_37, 0x8E1F);//dsp 0 -dacdrv2<8>	
	BK4819_WriteRegister(BK4819_REG_1F, 0x565A);//synt 5
#else
	BK4819_WriteRegister(BK4819_REG_37, 0x9F1F);
	BK4819_WriteRegister(BK4819_REG_1F, 0xC65A);//synt 12
#endif
	BK4819_WriteRegister(BK4819_REG_36, 0x0022);
	
  BK4819_WriteRegister(BK4819_REG_19, 0x1041);


  #if defined(ENABLE_SWD)
  BK4819_WriteRegister(BK4819_REG_33, 0x9000);
  #else
	BK4819_WriteRegister(BK4819_REG_33, 0x0000);
  #endif


	//0x4C58 19544 std?, <11:8> 12 synt4, <15:12> 4 synt5, // my 0x1E58 7768, synt4 14, synt5 1 // меньше шума-всплесков в спектре.
	BK4819_WriteRegister(0x1E, 0x1E58);
	
	BK4819_ReadRegister(BK4819_REG_31);
	BK4819_ReadRegister(BK4819_REG_7D);
	BK4819_ReadRegister(0x3C);
	BK4819_ReadRegister(0x4A);
	BK4819_ReadRegister(BK4819_REG_5C);
	BK4819_ReadRegister(BK4819_REG_47);
//	BK4819_ReadRegister(BK4819_REG_4D);
	BK4819_ReadRegister(BK4819_REG_7E);
	
	
	//std mode 0 0.1hz, found 0x0A 10, lost 0x0F 15
///	BK4819_WriteRegister(BK4819_REG_52, 0x1BC4); //std 0x028F //0x17CF ctc mode 1 (0.1%), fountd thr 31, //0x1BCF 47 15 //0x1BC4 F-47 L-4
	BK4819_WriteRegister(BK4819_REG_52, (0 << 12) | (18 << 6) | (2 << 0)); // ctc 0.1hz F-25 L-2

	for (unsigned int i = 0; i < ARRAY_SIZE(DTMF_COEFFS); i++){
        BK4819_WriteRegister(BK4819_REG_09, (i << 12) | DTMF_COEFFS[i]);
	}
	
	BK4819_WriteRegister(0x28, 1536);
	BK4819_WriteRegister(0x2C, 26210);
	BK4819_WriteRegister(0x2F, 39128);// txlf 6 txlt 24
#ifdef ENABLE_VOLTMOD
	BK4819_WriteRegister(0x1A, 80); //vreg 0 ibit 0
#endif
		
	
	
	
	
	

#if 1
	
 #ifdef ENABLE_LNA2
	#if 0
	//agc tables, lnas lna mix pga
	BK4819_WriteRegister(BK4819_REG_12, (3 << 8) | (0 << 5) | (1 << 3) | (3 << 0));
	BK4819_WriteRegister(BK4819_REG_11, (2 << 8) | (0 << 5) | (1 << 3) | (2 << 0));
	BK4819_WriteRegister(BK4819_REG_10, (1 << 8) | (0 << 5) | (0 << 3) | (1 << 0));
	BK4819_WriteRegister(BK4819_REG_14, (0 << 8) | (0 << 5) | (0 << 3) | (1 << 0));
	
	//agc treshold, s H L
    BK4819_WriteRegister(BK4819_REG_49, (0 << 14) | (58 << 7) | (33 << 0)); //std 0x2AB2 0 85 50 //
    
	//rssi tables calib summ
	BK4819_WriteRegister(BK4819_REG_7B, (18 << 11) | (11 << 6) | (11 << 1));// <15:11> t2, <10:6> t1, <5:1> t0
	BK4819_WriteRegister(BK4819_REG_7C, (1 << 11) | (5 << 6) | (1 << 1));// <15:11> t7, <10:6> t6, <5:1> t5, (t4)
	
	BK4819_WriteRegister(BK4819_REG_7E, (regs_cache[BK4819_REG_7E] &~ (0b111111 << 6)) | (1 << 11) | (20 << 6) );// filt am nois, expand,
	
	#else
	
	//agc tables, lnas lna mix pga
	BK4819_WriteRegister(BK4819_REG_12, (2 << 8) | (0 << 5) | (3 << 3) | (4 << 0));
	BK4819_WriteRegister(BK4819_REG_11, (1 << 8) | (0 << 5) | (2 << 3) | (3 << 0));
	BK4819_WriteRegister(BK4819_REG_10, (0 << 8) | (0 << 5) | (1 << 3) | (1 << 0));
	BK4819_WriteRegister(BK4819_REG_14, (0 << 8) | (0 << 5) | (0 << 3) | (1 << 0));
	
	//agc treshold, s H L
    BK4819_WriteRegister(BK4819_REG_49, (0 << 14) | (59 << 7) | (32 << 0)); //std 0x2AB2 0 85 50 //
    
	//rssi tables calib summ
	BK4819_WriteRegister(BK4819_REG_7B, (15 << 11) | (11 << 6) | (15 << 1));// <15:11> t2, <10:6> t1, <5:1> t0
	BK4819_WriteRegister(BK4819_REG_7C, (2 << 11) | (5 << 6) | (1 << 1));// <15:11> t7, <10:6> t6, <5:1> t5, (t4)
	
	BK4819_WriteRegister(BK4819_REG_7E, (regs_cache[BK4819_REG_7E] &~ (0b111111 << 6)) | (1 << 11) | (24 << 6) );// filt am nois, expand,
	#endif
	
 #else
//	BK4819_WriteRegister(BK4819_REG_13, 0x03DF);//
	BK4819_WriteRegister(BK4819_REG_12, 0x03DB);//3633
	BK4819_WriteRegister(BK4819_REG_11, 0x033A);//3132
	BK4819_WriteRegister(BK4819_REG_10, 0x0318);//3020
    BK4819_WriteRegister(BK4819_REG_14, 0x0210);//2020
	
    BK4819_WriteRegister(BK4819_REG_49, 0x2AB2);
    BK4819_WriteRegister(BK4819_REG_7B, 0x73DC);
 #endif	
	
	BK4819_WriteRegister(0x40, 0x3516);


    


    BK4819_WriteRegister(0x1C, 0x07C0);
    BK4819_WriteRegister(0x1D, 0xE555);
    BK4819_WriteRegister(0x1E, 0x4C58);

	BK4819_WriteRegister(0x25, 0xc1ba);
	
    BK4819_WriteRegister(BK4819_REG_3E, 0x94C6);
//	BK4819_WriteRegister(BK4819_REG_3E, 0x8E6A);

    BK4819_WriteRegister(0x73, 0x4691);
    BK4819_WriteRegister(0x77, 0x88EF);
    
    BK4819_WriteRegister(0x53, 0x2028);
    BK4819_WriteRegister(BK4819_REG_46, 0x600A);

#endif
	





	BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CDCSS | dcsCoef);//2272 //dcs baud 134.4
	BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC2 | (461 << BK4819_REG_07_SHIFT_FREQUENCY));//461 //ctc2 55.0
//	BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC3 | (409 << BK4819_REG_07_SHIFT_FREQUENCY));//409 //ctc3 62.0
///	BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC3 | (189 << BK4819_REG_07_SHIFT_FREQUENCY));//189 //ctc3 134.4
	
}




static uint16_t BK4819_ReadU16(void){
    unsigned int i;
    uint16_t     Value;

    SDA_SetDir(false);

#ifdef ENABLE_GCC15_2
	__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
	__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
	__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
#else
	__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
#endif

    Value = 0;
    for (i = 0; i < 16; i++)
    {
#ifdef ENABLE_HW_K1
#ifdef ENABLE_GCC15_2
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
#else
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
#endif
#else
#ifdef ENABLE_GCC15_2
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
#else
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
#endif
#endif
        Value <<= 1;
        Value |= SDA_ReadInput();
        SCL_Set();
#ifdef ENABLE_GCC15_2
		__asm volatile ( "nop \n" );__asm volatile ( "nop \n" );
#endif
		__asm volatile ( "nop \n" );
		
        SCL_Reset();
    }
    SDA_SetDir(true);

    return Value;
}


uint16_t BK4819_ReadRegister(BK4819_REGISTER_t Register){
    uint16_t Value;

    CS_Release();
    SCL_Reset();

    CS_Assert();
    BK4819_WriteU8(Register | 0x80);
    Value = BK4819_ReadU16();
    CS_Release();

    SCL_Set();
    SDA_Set();
	
	regs_cache[Register] = Value;

    return Value;
}


void BK4819_WriteRegister(BK4819_REGISTER_t Register, uint16_t Data){

	if(Data == regs_cache[Register])return;
	regs_cache[Register] = Data;
	
    CS_Release();
    SCL_Reset();

    CS_Assert();
    BK4819_WriteU8(Register);

    BK4819_WriteU16(Data);

    CS_Release();

    SCL_Set();
    SDA_Set();
}


void BK4819_WriteU8(uint8_t Data){
    unsigned int i;

    SCL_Reset();
    for (i = 0; i < 8; i++)
    {
		
        if ((Data & 0x80) == 0)
            SDA_Reset();
        else
            SDA_Set();

		__asm volatile ("nop\n ");
        SCL_Set();
		__asm volatile ("nop\n ");
#ifdef ENABLE_GCC15_2
		__asm volatile ( "nop \n" );
#endif

        Data <<= 1;

        SCL_Reset();
    }
}


void BK4819_WriteU16(uint16_t Data){
    unsigned int i;

    SCL_Reset();
    for (i = 0; i < 16; i++)
    {
        if ((Data & 0x8000) == 0)
            SDA_Reset();
        else
            SDA_Set();

		__asm volatile ("nop\n ");
        SCL_Set();
		__asm volatile ("nop\n ");
#ifdef ENABLE_GCC15_2
		__asm volatile ( "nop \n" );
#endif

        Data <<= 1;

        SCL_Reset();
    }
}

///////////////






void blinkRed(void){
	BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_RED, true);
	SYSTEM_DelayMs(100);
	BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_RED, false);
}



void BK4819_SetAGC(uint8_t mod, uint32_t freq) {


	
	
	
	
	uint8_t Band = FREQUENCY_GetBand(freq);
	uint16_t Gain;
	
	
	uint8_t afcspeed = ((isListening || gCurrentFunction == FUNCTION_INCOMING) && !monitor ) ? 32 : 0;
	uint8_t afclvl = gEeprom.afc;


	bool disableafc = ( (afclvl > 6) || (mod == MOD_USB) || (isInitialized && !currentState && !isListening)
	|| (!isInitialized && gCurrentFunction == FUNCTION_FOREGROUND && gRxVfo->CHANNEL_BANDWIDTH == BK4819_FILTER_BW_NARROW && afclvl > 4) ) ? true : false;

	
	BK4819_WriteRegister(0x73, 0x4001 | (afclvl << 11) | (afcspeed << 5) | (disableafc << 4) );//K1
		//первые 111 биты: 5=апч скатывается в крайние значения и избегает частоту. 1= скатывается в центр частоты. 
		//3= центр но слабей, иногда залипает на крайних
		//увеличение скорости увеличивыает чувствительность
		
	
	
	Gain = gEeprom.REG13;
	if(!manAGC){
		Gain = GainTables[gEeprom.LNA][Band];
		if(isInitialized){
			if(Turbo) Gain = (Gain & ~(3U << 3)) | (1U << 3); //mix 1 turbo
			else 	Gain = Gain | (3U << 3); //mix 3
		}else{

		}
	}
	
#ifdef ENABLE_LNA_ADAPTIVE
	if(gEeprom.ROGER == 8){
		Gain = GainTableAdaptive[Band];
	}
#endif
	
	if(!isInitialized){
		if(gEeprom.VfoInfo[gEeprom.RX_VFO].mode_att == 2){	Gain = 0x0000;	}	//0x0018 0030	//	0x0001 0001
		else if(gEeprom.VfoInfo[gEeprom.RX_VFO].mode_att == 1
														){	Gain = 0x0129;	}	//0x021F 2037, 0x013F 1137 // 0x0139 1131 //0x0129 1111

#ifdef ENABLE_AUTO_ATT
		else if(gEeprom.peakRssi){
			Gain = 0 | (Gain & 0b11111111) | (gEeprom.atti << 8);//auto att 4lvl lnas
		}
#endif
	}

	BK4819_WriteRegister(BK4819_REG_13, Gain);
#ifdef ENABLE_LNA2
//	Gain &= (0b11111);
//	BK4819_WriteRegister(BK4819_REG_12, 0b1000000000 | Gain);//20xx
//	BK4819_WriteRegister(BK4819_REG_11, 0b0100000000 | Gain);//10xx
//	BK4819_WriteRegister(BK4819_REG_10, 0b0000000000 | Gain);//00xx
#endif
		 
	BK4819_WriteRegister(BK4819_REG_3E, 
		(freq >= 50000000) ? 0xA9FB : 0x8E6A);//band selector tuning


	///HW agc
	bool disableAgc	= ((
						  (mod && gEeprom.AMFIX)
						|| (!mod && (manAGC || gEeprom.VfoInfo[gEeprom.RX_VFO].mode_att)) 
						|| (mod && manAGC && !gEeprom.AMFIX) 
						|| (isInitialized && !isListening)
//						|| (isInitialized)
						) ? 1 : 0 );
	uint16_t reg7e = (regs_cache[BK4819_REG_7E] &~ (1 << 15)) | (disableAgc << 15);
	BK4819_WriteRegister(BK4819_REG_7E, reg7e);
	
	
	
	

	uint8_t amGain = 60;
	uint8_t amsgain = 2;//<15:13> 0-7, std 2, high gain 7
//	uint8_t afcscan = 20;//<12:8> 0-31, std 20, fastscan 0, //<12:7>? //фильтр шумов? ниже 3 помехи в пмр в спектре
			//когда есть сигнал то добавляет помехи-срывы, но помогает апч найти сигнал в шуме //?
			
	if(isInitialized && !isListening){
		amGain = 127;//112
		amsgain = 7;
	}
	else if(!isInitialized && gCurrentFunction != FUNCTION_INCOMING && gCurrentFunction != FUNCTION_RECEIVE){ 
		amGain = 80;
		}//76/80
	else if(mod != MOD_FM){
		amGain = 80;//80/80
		if(dyn_vol) amGain = 62;//62//60
	}
	
	uint16_t reg = regs_cache[0x4A]; reg &= ~(127U); reg &= ~(7U << 13); //reg &= ~(31U << 8);
	reg |= amGain; reg |= (amsgain << 13); //reg |= (afcscan << 8);
	BK4819_WriteRegister(0x4A, reg);
	


}


void BK4819_ToggleGpioOut(BK4819_GPIO_PIN_t Pin, bool bSet) {

	if( gEeprom.BACKLIGHT < 2 &&
		(Pin == BK4819_GPIO6_PIN2_RED || Pin == BK4819_GPIO5_PIN1_GREEN) 
														){	///disable led
		bSet = false;
	}
	
	
	uint16_t gBK4819_GpioOutState = regs_cache[BK4819_REG_33];
 

	if (bSet) {
		gBK4819_GpioOutState |= (0x40U >> Pin);
	} else {
		gBK4819_GpioOutState &= ~(0x40U >> Pin);
	}


	BK4819_WriteRegister(BK4819_REG_33, gBK4819_GpioOutState);

}

void BK4819_SetCDCSSCodeWord(uint32_t CodeWord) {
  // Enable CDCSS
  // Transmit positive CDCSS code
  // CDCSS Mode
  // CDCSS 23bit
  // Enable Auto CDCSS Bw Mode
  // Enable Auto CTCSS Bw Mode
  // CTCSS/CDCSS Tx Gain1 Tuning = 51
  BK4819_WriteRegister(
      BK4819_REG_51,
      0 | 
		  BK4819_REG_51_ENABLE_CxCSS | 
//		  BK4819_REG_51_DISABLE_CxCSS |
		  BK4819_REG_51_GPIO6_PIN2_NORMAL |
          BK4819_REG_51_TX_CDCSS_POSITIVE | BK4819_REG_51_MODE_CDCSS |
          BK4819_REG_51_CDCSS_23_BIT | BK4819_REG_51_1050HZ_NO_DETECTION |
//          BK4819_REG_51_AUTO_CDCSS_BW_ENABLE |
		  BK4819_REG_51_AUTO_CDCSS_BW_DISABLE |	//dis autobw
//          BK4819_REG_51_AUTO_CTCSS_BW_ENABLE |
		  BK4819_REG_51_AUTO_CTCSS_BW_DISABLE |	//dis autobw
          (61U << BK4819_REG_51_SHIFT_CxCSS_TX_GAIN1));//51U

  // CTC1 Frequency Control Word = 2775
///  BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC1 | (dcsCoef << BK4819_REG_07_SHIFT_FREQUENCY));//2775U std //2772 my //2774
//  BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC3 | (189U << BK4819_REG_07_SHIFT_FREQUENCY));//134.4 instead 62.0

  // Set the code word
  BK4819_WriteRegister(BK4819_REG_08, 0x0000 | ((CodeWord >> 0) & 0xFFF));
  BK4819_WriteRegister(BK4819_REG_08, 0x8000 | ((CodeWord >> 12) & 0xFFF));
}

void BK4819_SetCTCSSFrequency(uint16_t FreqControlWord) {
  uint16_t Config;

  if (FreqControlWord == 2625) { // Enables 1050Hz detection mode
    // Enable TxCTCSS
    // CTCSS Mode
    // 1050/4 Detect Enable
    // Enable Auto CDCSS Bw Mode
    // Enable Auto CTCSS Bw Mode
    // CTCSS/CDCSS Tx Gain1 Tuning = 74
//    Config = 0x944A;
	Config = 0x954A;//en bw ctc 0
  } else {
    // Enable TxCTCSS
    // CTCSS Mode
    // Enable Auto CDCSS Bw Mode
    // Enable Auto CTCSS Bw Mode
    // CTCSS/CDCSS Tx Gain1 Tuning = 74
	
//    Config = 0x904A;
	Config = 0x934A;	//dis autobw ctc dct
  }
  BK4819_WriteRegister(BK4819_REG_51, Config);
  // CTC1 Frequency Control Word
  BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC1 |
										  (((uint32_t)((uint32_t)FreqControlWord * ctcCoef)) /  100000)//20649
                                              << BK4819_REG_07_SHIFT_FREQUENCY);
}

void BK4819_Set55HzTailDetection(void) {
  
	BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CDCSS | dcsCoef);//2272
	BK4819_WriteRegister(BK4819_REG_07, 0 | BK4819_REG_07_MODE_CTC2 | 461);
}

void BK4819_EnableVox(uint16_t VoxEnableThreshold,
                      uint16_t VoxDisableThreshold) {
  // 0xA000 is undocumented?
  BK4819_WriteRegister(BK4819_REG_46, 0xA000 | (VoxEnableThreshold & 0x07FF));
  // 0x1800 is undocumented?
  BK4819_WriteRegister(BK4819_REG_79, 0x1800 | (VoxDisableThreshold & 0x07FF));
  // Bottom 12 bits are undocumented, 15:12 vox disable delay *128ms
//  BK4819_WriteRegister(BK4819_REG_7A, 0x289A); // vox disable delay = 128*5 = 640ms
  // Enable VOX
///  BK4819_WriteRegister(BK4819_REG_31, REG_31_Value | 4); // bit 2 - VOX Enable
  BK4819_WriteRegister(BK4819_REG_31, regs_cache[BK4819_REG_31] | 4);
}



#if 1
void BK4819_SetFilterBandwidth(BK4819_FilterBandwidth_t Bandwidth) {
	
	uint16_t reg = listenBWRegValues[Bandwidth];
	if(gRxVfo->ModulationType == MOD_AM) reg = listenBWRegValuesAM[Bandwidth];
	else if(gRxVfo->ModulationType == MOD_USB) reg = listenBWRegValuesUSB[Bandwidth];

	BK4819_WriteRegister(BK4819_REG_43, reg);
	
}
#endif



#if 1
void BK4819_SetupPowerAmplifier(uint8_t Bias, uint32_t Frequency) {
//	if(gEeprom.ROGER == 44) return; //BK4819_WriteRegister(BK4819_REG_36, regs_cache[BK4819_REG_36] | 0x80U);

#ifdef ENABLE_HW_K1
	static const uint8_t txGainTable [7] = {
//		0b001000,	//BAND1_50MHz   wfm.108 1 0 -14.9
//		0b000011,	//BAND1_50MHz   wfm.108 0 3 -20.5
///		0b001010,	//BAND1_50MHz   wfm.108 1 2 -9.50
		0b000010,	//BAND1_50MHz   wfm.108 0 2 -
		
//		0b001010,	//BAND2_108MHz	air		1 2 -9.50
///		0b001100,	//BAND2_108MHz	air		1 4 -4.16
		0b000100,	//BAND2_108MHz	air		0 4
		
		0b001101,	//BAND3_136MHz	145mhz  1 5 -2.58
		
//		0b010010,	//BAND4_174MHz	250		2 2 -4.25
		0b011011,	//BAND4_174MHz	250		3 3  0.84
		
//		0b010111,	//BAND5_350MHz	sat		2 7  4.10
///		0b100100,	//BAND5_350MHz	sat		4 4  3.30
		0b001110,	//BAND5_350MHz	sat		1 6
		
///		0b101101,	//BAND6_400MHz	446hmz	5 5  4.82
		0b100100,	//BAND6_400MHz	446hmz	4 4  3.30
		
		0b111111,	//BAND7_470MHz	950mhz	7 7  7.26
		};
#else
	static const uint8_t txGainTable [7] = {
//		0b001000,	//BAND1_50MHz   wfm.108 1 0 -14.9
//		0b000011,	//BAND1_50MHz   wfm.108 0 3 -20.5
		0b001010,	//BAND1_50MHz   wfm.108 1 2 -9.50
///		0b000010,	//BAND1_50MHz   wfm.108 0 2 -
		
//		0b001010,	//BAND2_108MHz	air		1 2 -9.50
		0b001100,	//BAND2_108MHz	air		1 4 -4.16
///		0b000100,	//BAND2_108MHz	air		0 4
		
		0b001101,	//BAND3_136MHz	145mhz  1 5 -2.58
		
///		0b010010,	//BAND4_174MHz	250		2 2 -4.25
		0b011011,	//BAND4_174MHz	250		3 3  0.84
		
//		0b010111,	//BAND5_350MHz	sat		2 7  4.10
		0b100100,	//BAND5_350MHz	sat		4 4  3.30
///		0b001110,	//BAND5_350MHz	sat		1 6
		
		0b101101,	//BAND6_400MHz	446hmz	5 5  4.82
///		0b100100,	//BAND6_400MHz	446hmz	4 4  3.30
		
		0b111111,	//BAND7_470MHz	950mhz	7 7  7.26
		};
#endif
	uint8_t Band = FREQUENCY_GetBand(Frequency);
	uint8_t txGain = txGainTable[Band];

#ifdef ENABLE_HW_K1
	if(Frequency < 7000000) txGain = 0b111111; // 7 7 hf band
#else
	if(Frequency < 7000000) txGain = 0b000000; // 0 0 hf band
#endif
	
	if(Bias > 200) Bias = 30; //limit if calib 0xff error

	
  // Enable PACTLoutput
	BK4819_WriteRegister(BK4819_REG_36, (uint16_t)((Bias << 8) | 0x80U | txGain));
}
#endif


void BK4819_SetFrequency(uint32_t Frequency) {

  BK4819_WriteRegister(BK4819_REG_38, (Frequency >> 0) & 0xFFFF);
  BK4819_WriteRegister(BK4819_REG_39, (Frequency >> 16) & 0xFFFF);

}

uint32_t BK4819_GetFrequency() {
  return (BK4819_ReadRegister(BK4819_REG_39) << 16) |
         BK4819_ReadRegister(BK4819_REG_38);
}

void BK4819_SetupSquelch(uint8_t SquelchOpenRSSIThresh,
                         uint8_t SquelchCloseRSSIThresh,
                         uint8_t SquelchOpenNoiseThresh,
                         uint8_t SquelchCloseNoiseThresh,
                         uint8_t SquelchCloseGlitchThresh,
                         uint8_t SquelchOpenGlitchThresh) {
  BK4819_WriteRegister(BK4819_REG_70, 0);
  BK4819_WriteRegister(BK4819_REG_4D, 0xA000 | SquelchCloseGlitchThresh);
//  BK4819_WriteRegister(BK4819_REG_4D, (regs_cache[BK4819_REG_4D] & ~(0xFF)) | SquelchCloseGlitchThresh);
  
#ifdef ENABLE_FASTER_CHANNEL_SCAN	
		
		
		
		uint8_t sd;			//  0110 open | 1111 close //std bk4829 // 6 15

		if(gScanState && !dwscan){					//faster scan //min 4
//			sd = 0b001011;
///		   sd = 0b001011;
		   sd = 0b00101100;//2 12
		}
//		else if(gCurrentFunction == FUNCTION_POWER_SAVE){
//			sd = 0b011011;
//		}
//		else if(gRxVfo->Band == BAND4_174MHz){	//stable sat
//			sd = 0b001111;
//		   sd = 0b1001111;
//		}
//		else if(gRxVfo->ModulationType == MOD_AM){	//stable am
//			sd = 0b110100;
//		   sd = 0b1110100;
//		}
		else if((gRxVfo->ModulationType == MOD_USB && gEeprom.LNA) //|| gRxVfo->Band == BAND4_174MHz
													){	//stable ssb/sat

///		   sd = 0b010101;
			sd = 0b00101100; //2 12
		}
		else if(gRxVfo->ModulationType){	//am //xtal 3 corr
//			sd = 0b00101000; //2 8
			sd = 0b00101100; //2 12
//			if(gEeprom.ROGER == 21) sd = 0b00111100; //3 12 //rog21 test
//			if(gEeprom.ROGER == 5 && isListening) sd = 0b00001101; //0 13  //rog5 test

		}		
		else if(gEeprom.SQUELCH_LEVEL[gEeprom.RX_VFO] < 3){ // wide/weak signal
/////		sd = 0b00000111 - gEeprom.SQUELCH_LEVEL[gEeprom.RX_VFO] + (gEeprom.SQUELCH_LEVEL[gEeprom.RX_VFO] << 4);
			sd = (gEeprom.SQUELCH_LEVEL[gEeprom.RX_VFO] << 4) | (8 - gEeprom.SQUELCH_LEVEL[gEeprom.RX_VFO]);
		   
		}
		else{									//std mode //min 5-6 for roger5
			sd = 0b00100011;//2 3
//			if(gEeprom.ROGER == 21) sd = 0b00110011;//3 3 //rog21 test
			
		}
		
		
		BK4819_WriteRegister(BK4819_REG_4E, ((sd << 8) | SquelchOpenGlitchThresh) ); //  0 ~ 255
//		BK4819_WriteRegister(BK4819_REG_4E, ((sd << 8) | 0) );
						   
		
	
		
#else
               BK4819_WriteRegister(BK4819_REG_4E,                       // original (*)	open (5), close (3)
                       0x6F00 | SquelchOpenGlitchThresh);
#endif



  BK4819_WriteRegister(BK4819_REG_4F,
                       (SquelchCloseNoiseThresh << 8) | SquelchOpenNoiseThresh);
  BK4819_WriteRegister(BK4819_REG_78,
                       (SquelchOpenRSSIThresh << 8) | SquelchCloseRSSIThresh);

}

void BK4819_SetAF(BK4819_AF_Type_t AF) {
  // AF Output Inverse Mode = Inverse
  // Undocumented bits 0x2040
//  BK4819_WriteRegister(BK4819_REG_47, 0x6040 | (AF << 8));
  

	uint8_t glitchBW = 30; //std 32 //24
	BK4819_WriteRegister(BK4819_REG_47, (0x6000 | (glitchBW << 1)) | (AF << 8));//af inverse (std)
}

uint16_t BK4819_GetRegValue(RegisterSpec s) {
  return (BK4819_ReadRegister(s.num) >> s.offset) & s.mask;
}

void BK4819_SetRegValue(RegisterSpec s, uint16_t v) {
  uint16_t reg = BK4819_ReadRegister(s.num);
  reg &= ~(s.mask << s.offset);
	reg = reg | (v << s.offset);
	BK4819_WriteRegister(s.num, reg);
	if(s.num == 0x13){ manAGC = true; gEeprom.REG13 = reg; gEeprom.LNA = true; }

}


void BK4819_SetModulation(ModulationType type) {
static const uint8_t modTypeReg47Values[] = {BK4819_AF_FM, BK4819_AF_AM, BK4819_AF_DSB};

  BK4819_SetAF(modTypeReg47Values[type]);
  

}


#if 1
void BK4819_RX_TurnOn(void) {
	

	uint16_t rxon = 0xBDF1;
	uint16_t tmpreg37 = 0x8E1F;//dsp 0
///	uint16_t tmpreg1f = 0x565A;//synt 5
	uint16_t tmpreg1f = 0x365A;//synt 3
	if(isInitialized){
//		tmpreg37 = 0x9E1F;//dsp 1
///		tmpreg37 = 0x8E1F; //dsp 0, ana-vco-rf 2.7
		tmpreg37 = 0x801F; //dsp 0, ana-vco-rf 2.4
//		tmpreg1f = 0x465A;//synt 4
		tmpreg1f = 0x365A;//synt 3
	}
	else if(monitor){
		rxon |= 1 << 9; //+afdac
		tmpreg37 |= 1 << 8; //+dacdrv2
	}

	
	
	
#ifdef ENABLE_VOLTMOD
	
	BK4819_WriteRegister(BK4819_REG_1F, tmpreg1f);	//synt 4 : 5 ?
	
	tmpreg37 &= ~(1 << 3);//RFen bit off //vco recalib nois reduct
	if(gRxIdleMode) tmpreg37 &= ~(1 << 15);//DSPen bit off //ana ldo restart nois reduct
	BK4819_WriteRegister(BK4819_REG_37, tmpreg37);//dsp 1 : 0 // -dacdrv2<8>
	
	
	BK4819_WriteRegister(BK4819_REG_30, rxon & ~BK4819_REG_30_ENABLE_VCO_CALIB);//vco c only
	BK4819_WriteRegister(BK4819_REG_30, rxon); //rx on and af dac off
	
	if(gRxIdleMode){
//		SYSTICK_DelayUs(200);//nois reduce from ANAen bit on
		SYSTEM_DelayMs(2);//stabilize power //2
//		BK4819_WriteRegister(BK4819_REG_37, tmpreg37 | (1 << 15));//DSPen bit on
		tmpreg37 |= (1 << 15); //DSPen  bit on
	}
	tmpreg37 |= (1 << 3); //RFen  bit on
	BK4819_WriteRegister(BK4819_REG_37, tmpreg37);
	
#else
	BK4819_WriteRegister(BK4819_REG_37, 0x9F1F);
#endif
}
#endif




///////////////////
void BK4819_SelectFilter(uint32_t Frequency) {
  uint8_t tmpFilt;
  
  if ( (!gEeprom.Sat && Frequency < 28000000) || (Frequency < 24000000) ) {		//stock 28000000
	tmpFilt = 1;
  } else if (Frequency == 0xFFFFFFFF) {
	tmpFilt = 0;
  } else {
	tmpFilt = 2;
  }
  
	BK4819_ToggleGpioOut(BK4819_GPIO3_PIN31_UHF_LNA, ((tmpFilt >> 1) & 0b1) );
	BK4819_ToggleGpioOut(BK4819_GPIO4_PIN32_VHF_LNA, (tmpFilt & 0b1) );
}



#ifdef ENABLE_SCRAMBLER

void BK4819_DisableScramble(void) {
  BK4819_WriteRegister(BK4819_REG_31, regs_cache[BK4819_REG_31] & ~ 2);
  
	BK4819_WriteRegister(BK4819_REG_2B, 0);
}
#endif

#ifdef ENABLE_DYN_SCR
void BK4819_EnableScramble(uint16_t Type) {	//m2
	  if(Type > 9){
		if(gCurrentFunction == FUNCTION_TRANSMIT){	
			if(!dyn_scr){
				dyn_scr=true;
				
			}
			BK4819_WriteRegister(0x74, 44831); //3k resp tx  44831 ---, 37431 \---/, 62731 /\ stok,
		
		}
		else{	BK4819_DisableScramble();	return;	}
	  }
	  else{	
		if(dyn_scr){  dyn_scr=false;  }
		  
		  BK4819_WriteRegister(BK4819_REG_71, (Type * 0x0408) + 0x68DC); 	
	  }
	BK4819_WriteRegister(BK4819_REG_31, regs_cache[BK4819_REG_31] | 2);
}
#endif

#ifdef ENABLE_SCRAMBLER

void BK4819_EnableScramble(uint16_t Type) {		//scr20
	BK4819_WriteRegister(BK4819_REG_31, regs_cache[BK4819_REG_31] | 2);
	
	uint16_t reg = (Type > 9) ? ((Type - 9) * 200) : ((Type * 0x0408) + 0x68DC);
	
	BK4819_WriteRegister(BK4819_REG_71, reg);
	
    BK4819_WriteRegister(BK4819_REG_2B, regs_cache[BK4819_REG_2B] | 1);
}

#endif



void BK4819_DisableVox(void) {
  BK4819_WriteRegister(BK4819_REG_31, regs_cache[BK4819_REG_31] & 0xFFFB);
}

void BK4819_DisableDTMF(void) { BK4819_WriteRegister(BK4819_REG_24, 0); }

void BK4819_EnableDTMF(void) {
///  BK4819_WriteRegister(BK4819_REG_21, 0x06D8);
  BK4819_WriteRegister(BK4819_REG_24,
                       0 | (1U << BK4819_REG_24_SHIFT_UNKNOWN_15) |
                           (24 << BK4819_REG_24_SHIFT_THRESHOLD) |
                           (1U << BK4819_REG_24_SHIFT_UNKNOWN_6) |
                           BK4819_REG_24_ENABLE | BK4819_REG_24_SELECT_DTMF |
                           (14U << BK4819_REG_24_SHIFT_MAX_SYMBOLS));
}

void BK4819_PlayTone(uint16_t Frequency) {
  

  BK4819_EnterTxMute();
  BK4819_SetAF(BK4819_AF_BEEP);

  
  BK4819_WriteRegister(BK4819_REG_70, (0 | BK4819_REG_70_ENABLE_TONE1 |
                 (28U << BK4819_REG_70_SHIFT_TONE1_TUNING_GAIN)) );

  BK4819_WriteRegister(BK4819_REG_30, 0);//????
  BK4819_WriteRegister(BK4819_REG_30, 0 | BK4819_REG_30_ENABLE_AF_DAC |
                                          BK4819_REG_30_ENABLE_DISC_MODE |
                                          BK4819_REG_30_ENABLE_TX_DSP);

  BK4819_SetToneFrequency(Frequency);
}

void BK4819_EnterTxMute(void) { BK4819_WriteRegister(BK4819_REG_50, 0xBB20); }

void BK4819_ExitTxMute(void) { BK4819_WriteRegister(BK4819_REG_50, 0x3B20); }


#if 1
void BK4819_Sleep(void) {
	
//	BK4819_WriteRegister(BK4819_REG_37, 0x0C00);
	BK4819_WriteRegister(BK4819_REG_37, regs_cache[BK4819_REG_37] & ~((1 << 4) | (1 << 3) 
			| (1 << 2) | (1 << 1) | (1 << 0) | (1 << 15)) );//ana, rf, vco, xtal, bandgap, dsp disable
	
	BK4819_WriteRegister(BK4819_REG_30, 0x3DF1);// afdac 0 <9>, vco 0 <15> method

	
	
	BK4819_ToggleGpioOut(BK4819_GPIO0_PIN28_RX_ENABLE, false);//
  gRxIdleMode = true;//
  
  SysTick_Config(480000); //slowmode
}
#endif


void BK4819_SetupAircopy(void) {
  BK4819_WriteRegister(BK4819_REG_70, 0x00E0); // Enable Tone2, tuning gain 48
  BK4819_WriteRegister(BK4819_REG_72, 0x3065); // Tone2 baudrate 1200
  BK4819_WriteRegister(
      BK4819_REG_58,
      0x00C1); // FSK Enable, FSK 1.2K RX Bandwidth, Preamble 0xAA or 0x55, RX
               // Gain 0, RX Mode (FSK1.2K, FSK2.4K Rx and NOAA SAME Rx), TX
               // Mode FSK 1.2K and FSK 2.4K Tx
  BK4819_WriteRegister(
      BK4819_REG_5C, 0x5665); // Enable CRC among other things we don't know yet
  BK4819_WriteRegister(
      BK4819_REG_5D, 0x4700); // FSK Data Length 72 Bytes (0xabcd + 2 byte
                              // length + 64 byte payload + 2 byte CRC + 0xdcba)
}

void BK4819_ResetFSK(void) {
  BK4819_WriteRegister(BK4819_REG_3F, 0x0000); // Disable interrupts
  BK4819_WriteRegister(BK4819_REG_59,
                       0x0068); // Sync length 4 bytes, 7 byte preamble
  SYSTEM_DelayMs(30);
//  BK4819_Idle();
}


//void BK4819_Idle(void) { BK4819_WriteRegister(BK4819_REG_30, 0x0000); }


void BK4819_ExitBypass(void) {
  BK4819_SetAF(BK4819_AF_MUTE);
}

void BK4819_PrepareTransmit(void) {
  BK4819_ExitBypass();
  BK4819_ExitTxMute();
  BK4819_TxOn_Beep();
}



#if 1
void BK4819_TxOn_Beep(void) {
 #ifdef ENABLE_VOLTMOD
	BK4819_WriteRegister(BK4819_REG_30, 0x0000);
  
	BK4819_WriteRegister(BK4819_REG_37, 0x9F1F);//dsp 1
	BK4819_WriteRegister(BK4819_REG_1F, 0x565A);//synt 5
	
	BK4819_WriteRegister(BK4819_REG_30, 0xC1FE);

 #else
///	BK4819_WriteRegister(BK4819_REG_37, 0x2F0F);
	BK4819_WriteRegister(BK4819_REG_37, 0x9D1F);//dsp 1
	
	BK4819_WriteRegister(BK4819_REG_30, 0x0000);
	BK4819_WriteRegister(BK4819_REG_30, 0xC1FE);
 #endif

}
#endif



void BK4819_ExitSubAu(void) { BK4819_WriteRegister(BK4819_REG_51, 0x0300); }//dis autobw cts dcs


void BK4819_EnableRX(void) {
  if (gRxIdleMode) {

		SysTick_Config( SYSTICKFREQ ); //slowmode to fastmode
		
	  
    BK4819_ToggleGpioOut(BK4819_GPIO0_PIN28_RX_ENABLE, true);
	
    BK4819_RX_TurnOn();
	
	gRxIdleMode = false;//
	
  }
}




void BK4819_ExitDTMF_TX(bool bKeep) {
  BK4819_EnterTxMute();
  BK4819_SetAF(BK4819_AF_MUTE);
  BK4819_WriteRegister(BK4819_REG_70, 0x0000);
  BK4819_DisableDTMF();
  BK4819_WriteRegister(BK4819_REG_30, 0xC1FE);
  if (!bKeep) {
    BK4819_ExitTxMute();
  }
}

void BK4819_EnableTXLink(void) {
  BK4819_WriteRegister(
      BK4819_REG_30,
      0 | BK4819_REG_30_ENABLE_VCO_CALIB | BK4819_REG_30_ENABLE_UNKNOWN |
          BK4819_REG_30_DISABLE_RX_LINK | BK4819_REG_30_ENABLE_AF_DAC |
          BK4819_REG_30_ENABLE_DISC_MODE | BK4819_REG_30_ENABLE_PLL_VCO |
          BK4819_REG_30_ENABLE_PA_GAIN | BK4819_REG_30_DISABLE_MIC_ADC |
          BK4819_REG_30_ENABLE_TX_DSP | BK4819_REG_30_DISABLE_RX_DSP);
}

/*
void BK4819_PlayDTMF(char Code) {

  switch (Code) {
  case '0':
    BK4819_WriteRegister(BK4819_REG_71, 0x25F3);
    BK4819_WriteRegister(BK4819_REG_72, 0x35E1);
    break;
  case '1':
    BK4819_WriteRegister(BK4819_REG_71, 0x1C1C);
    BK4819_WriteRegister(BK4819_REG_72, 0x30C2);
    break;
  case '2':
    BK4819_WriteRegister(BK4819_REG_71, 0x1C1C);
    BK4819_WriteRegister(BK4819_REG_72, 0x35E1);
    break;
  case '3':
    BK4819_WriteRegister(BK4819_REG_71, 0x1C1C);
    BK4819_WriteRegister(BK4819_REG_72, 0x3B91);
    break;
  case '4':
    BK4819_WriteRegister(BK4819_REG_71, 0x1F0E);
    BK4819_WriteRegister(BK4819_REG_72, 0x30C2);
    break;
  case '5':
    BK4819_WriteRegister(BK4819_REG_71, 0x1F0E);
    BK4819_WriteRegister(BK4819_REG_72, 0x35E1);
    break;
  case '6':
    BK4819_WriteRegister(BK4819_REG_71, 0x1F0E);
    BK4819_WriteRegister(BK4819_REG_72, 0x3B91);
    break;
  case '7':
    BK4819_WriteRegister(BK4819_REG_71, 0x225C);
    BK4819_WriteRegister(BK4819_REG_72, 0x30C2);
    break;
  case '8':
    BK4819_WriteRegister(BK4819_REG_71, 0x225c);
    BK4819_WriteRegister(BK4819_REG_72, 0x35E1);
    break;
  case '9':
    BK4819_WriteRegister(BK4819_REG_71, 0x225C);
    BK4819_WriteRegister(BK4819_REG_72, 0x3B91);
    break;
  case 'A':
    BK4819_WriteRegister(BK4819_REG_71, 0x1C1C);
    BK4819_WriteRegister(BK4819_REG_72, 0x41DC);
    break;
  case 'B':
    BK4819_WriteRegister(BK4819_REG_71, 0x1F0E);
    BK4819_WriteRegister(BK4819_REG_72, 0x41DC);
    break;
  case 'C':
    BK4819_WriteRegister(BK4819_REG_71, 0x225C);
    BK4819_WriteRegister(BK4819_REG_72, 0x41DC);
    break;
  case 'D':
    BK4819_WriteRegister(BK4819_REG_71, 0x25F3);
    BK4819_WriteRegister(BK4819_REG_72, 0x41DC);
    break;
  case '*':
    BK4819_WriteRegister(BK4819_REG_71, 0x25F3);
    BK4819_WriteRegister(BK4819_REG_72, 0x30C2);
    break;
  case '#':
    BK4819_WriteRegister(BK4819_REG_71, 0x25F3);
    BK4819_WriteRegister(BK4819_REG_72, 0x3B91);
    break;
  }

  
}
*/

void BK4819_PlayDTMF(char Code) {
	
	// static const char dtmf_chars[16] = {'0','1','2','3','4','5','6','7','8','9','A','B','C','D','*','#'};
    static const uint16_t reg71[] = {0x25F3, 0x1C1C, 0x1C1C, 0x1C1C, 0x1F0E, 0x1F0E, 0x1F0E, 0x225C, 0x225C, 0x225C, 0x1C1C, 0x1F0E, 0x225C, 0x25F3, 0x25F3, 0x25F3};
    static const uint16_t reg72[] = {0x35E1, 0x30C2, 0x35E1, 0x3B91, 0x30C2, 0x35E1, 0x3B91, 0x30C2, 0x35E1, 0x3B91, 0x41DC, 0x41DC, 0x41DC, 0x41DC, 0x30C2, 0x3B91};
    
    uint8_t index = 255;
    
    if (Code >= '0' && Code <= '9') {
        index = Code - '0';  // '0'=0, '1'=1, ... '9'=9
    } else if (Code >= 'A' && Code <= 'D') {
        index = Code - 'A' + 10;  // 'A'=10, 'B'=11, 'C'=12, 'D'=13
    } else if (Code == '*') {
        index = 14;
    } else if (Code == '#') {
        index = 15;
    }
    
    if (index != 255) {
        BK4819_WriteRegister(BK4819_REG_71, reg71[index]);
        BK4819_WriteRegister(BK4819_REG_72, reg72[index]);
    }	
	
}


void BK4819_TransmitTone(uint16_t Frequency) {
  BK4819_EnterTxMute();
  BK4819_WriteRegister(BK4819_REG_70,
                       BK4819_REG_70_MASK_ENABLE_TONE1 |
						   (21U << BK4819_REG_70_SHIFT_TONE1_TUNING_GAIN));
  BK4819_SetToneFrequency(Frequency);

  
  BK4819_SetAF(BK4819_AF_MUTE);

  BK4819_EnableTXLink();
  BK4819_ExitTxMute();
}



void BK4819_EnableCDCSS(void) {
//  BK4819_WriteRegister(BK4819_REG_51, 0x804A);
  BK4819_WriteRegister(BK4819_REG_51, 0x834A);//dis autobw
  
//  BK4819_WriteRegister(BK4819_REG_52, 0x828F);///
  BK4819_WriteRegister(BK4819_REG_52, 0x8BC4);//<15> 1 //
}

void BK4819_EnableCTCSS(void) {
//  BK4819_WriteRegister(BK4819_REG_51, 0x904A);
  BK4819_WriteRegister(BK4819_REG_51, 0x934A);////dis autobw
  BK4819_WriteRegister(BK4819_REG_07, 0x0471);/////0x046f 54.9 ? //0x0471 55.1hz
}

uint16_t BK4819_GetRSSI(void) {
//  return BK4819_ReadRegister(BK4819_REG_67) & 0x01FF;
  return BK4819_ReadRegister(BK4819_REG_67);
}


bool BK4819_GetFrequencyScanResult(uint32_t *pFrequency) {
  uint16_t High = BK4819_ReadRegister(BK4819_REG_0D);
  bool Finished = (High & 0x8000) == 0;

  if (Finished) {
    uint16_t Low = BK4819_ReadRegister(BK4819_REG_0E);
    *pFrequency = (uint32_t)((High & 0x7FF) << 16) | Low;
  }

  return Finished;
}

BK4819_CssScanResult_t BK4819_GetCxCSSScanResult(uint32_t *pCdcssFreq, uint16_t *pCtcssFreq) {
  uint32_t High, Low;

	Low = BK4819_ReadRegister(BK4819_REG_68);
  if ((Low & 0x8000) == 0) {
	*pCtcssFreq = (uint16_t)(((Low & 0x1FFF) * 100000) / ctcCoef);
    return BK4819_CSS_RESULT_CTCSS;
  }

  High = BK4819_ReadRegister(BK4819_REG_69);
  
  if ((High & 0x8000) == 0) {
    Low = BK4819_ReadRegister(BK4819_REG_6A);
    *pCdcssFreq = ((High & 0xFFF) << 12) | (Low & 0xFFF);
    return BK4819_CSS_RESULT_CDCSS;
  }


  return BK4819_CSS_RESULT_NOT_FOUND;
}

void BK4819_DisableFrequencyScan(void) {
  BK4819_WriteRegister(BK4819_REG_32, 0x0244);
}

void BK4819_EnableFrequencyScan(void) {
	uint16_t reg = 0x0245;	//0.2s, 500ms auto catch
	BK4819_WriteRegister(BK4819_REG_32, reg);
//  BK4819_WriteRegister(BK4819_REG_32, 0x0245);		//0.2s 
//  BK4819_WriteRegister(BK4819_REG_32, 0x4245);		//0.4s, 1000ms auto catch
//  BK4819_WriteRegister(BK4819_REG_32, 0x0001);		//0.2s lower limit freq (100mhz?)
}

void BK4819_SetScanFrequency(uint32_t Frequency) {
	BK4819_ExitSubAu();

  BK4819_TuneTo(Frequency, false);
  

	
}

void BK4819_Disable(void) {
	//BK4819_WriteRegister(BK4819_REG_30, 0); 
}

void BK4819_StopScan(void) {
  BK4819_DisableFrequencyScan();
  BK4819_Disable();
}

uint8_t BK4819_GetDTMF_5TONE_Code(void) {
  return (BK4819_ReadRegister(BK4819_REG_0B) >> 8) & 0x0F;
}

uint8_t BK4819_GetCDCSSCodeType(void) {
  return (BK4819_ReadRegister(BK4819_REG_0C) >> 14) & 3;
}

uint8_t BK4819_GetCTCType(void) {
  return (BK4819_ReadRegister(BK4819_REG_0C) >> 10) & 3;
}

#if defined(ENABLE_AIRCOPY)
void BK4819_SendFSKData(uint16_t *pData) {
  uint8_t i;
  uint8_t Timeout;

  Timeout = 200;

  SYSTEM_DelayMs(20);

  BK4819_WriteRegister(BK4819_REG_3F, BK4819_REG_3F_FSK_TX_FINISHED);
  BK4819_WriteRegister(BK4819_REG_59, 0x8068);
  BK4819_WriteRegister(BK4819_REG_59, 0x0068);

  for (i = 0; i < 32; ++i) {
    BK4819_WriteRegister(BK4819_REG_5F, pData[i]);
  }

  SYSTEM_DelayMs(20);

  BK4819_WriteRegister(BK4819_REG_59, 0x2868);

  while (Timeout) {
    if (BK4819_ReadRegister(BK4819_REG_0C) & 1U) {
      break;
    }
    SYSTEM_DelayMs(5);
    Timeout--;
  }

  BK4819_WriteRegister(BK4819_REG_02, 0);
  SYSTEM_DelayMs(20);
  BK4819_ResetFSK();
}

void BK4819_PrepareFSKReceive(void) {
  BK4819_ResetFSK();
  BK4819_WriteRegister(BK4819_REG_02, 0);
  BK4819_WriteRegister(BK4819_REG_3F, 0);
  BK4819_RX_TurnOn();
  BK4819_WriteRegister(BK4819_REG_3F, 0 | BK4819_REG_3F_FSK_RX_FINISHED |
                                          BK4819_REG_3F_FSK_FIFO_ALMOST_FULL);
  // Clear RX FIFO
  // FSK Preamble Length 7 bytes
  // FSK SyncLength Selection
  BK4819_WriteRegister(BK4819_REG_59, 0x4068);
  // Enable FSK Scramble
  // Enable FSK RX
  // FSK Preamble Length 7 bytes
  // FSK SyncLength Selection
  BK4819_WriteRegister(BK4819_REG_59, 0x3068);
}
#endif


void BK4819_PlayRoger(void) {
	
    BK4819_WriteRegister(0x40, gEeprom.DEV - ((gEeprom.DEV & 0xFFF) / 3));
    BK4819_TransmitTone(0);
   
	
if (gEeprom.ROGER == 1) {
	BK4819_SetToneFrequency(501);
	SYSTEM_DelayMs(80);
	BK4819_SetToneFrequency(701);
	SYSTEM_DelayMs(80);
}
else if (gEeprom.ROGER == 2) {

	for (int i = 0; i < 5; ++i) {
		BK4819_SetToneFrequency(300 + i * 500);
		SYSTEM_DelayMs(50);
		BK4819_SetToneFrequency(3000 - i * 600);
		SYSTEM_DelayMs(50);
	}
}


  
  
  BK4819_EnterTxMute();
  BK4819_WriteRegister(BK4819_REG_70, 0x0000);
  BK4819_WriteRegister(BK4819_REG_30, 0xC1FE);
  

	BK4819_WriteRegister(0x40, gEeprom.DEV);
}



void BK4819_Enable_AfDac_DiscMode_TxDsp(void) {
  BK4819_WriteRegister(BK4819_REG_30, 0x0000);
  BK4819_WriteRegister(BK4819_REG_30, 0x0302);
}

void BK4819_GetVoxAmp(uint16_t *pResult) {
  *pResult = BK4819_ReadRegister(BK4819_REG_64) & 0x7FFF;
}

void BK4819_PlayDTMFEx(bool bLocalLoopback, char Code) {
  BK4819_EnableDTMF();
  BK4819_EnterTxMute();
  BK4819_SetAF(bLocalLoopback ? BK4819_AF_BEEP : BK4819_AF_MUTE);
///  BK4819_WriteRegister(BK4819_REG_70, 0xD3D3);//gain 83:83
  BK4819_WriteRegister(BK4819_REG_70, 0xC6C6);//gain 70:70
  BK4819_EnableTXLink();
///  SYSTEM_DelayMs(50);
  BK4819_PlayDTMF(Code);
  BK4819_ExitTxMute();
}


void BK4819_EnableAFDAC(void) {
  BK4819_WriteRegister(BK4819_REG_30, regs_cache[BK4819_REG_30] | (0b1 << 9));
}


#if 1
void BK4819_TuneTo(uint32_t f, bool precise) {//RX Only!

  uint16_t reg;
  
	const uint16_t regrx = (isListening) ? 0xBFF1 : 0xBDF1;
  
  if (precise) {
	reg = 0x3FF0; // reset rx-dsp bit <0> and vco bit <15>
//	reg = 0x33D0; // reset rx-dsp bit <0> and vco bit <15> (and bits 5,10,11 ) //при сбросе повышает рсси резко (на ~800мкс?)//помехи?
  } else {
	reg = regrx & ~BK4819_REG_30_ENABLE_VCO_CALIB; //vco calib
//    reg = 0x3D71;//?? <7> bit vco-pll + <15> bit vco calib
	BK4819_WriteRegister(BK4819_REG_37, regs_cache[BK4819_REG_37] & ~(1 << 3));//rf dis
  }
	
	BK4819_SelectFilter(f);
	BK4819_SetFrequency(f);
	
  
  BK4819_WriteRegister(BK4819_REG_30, reg);//reset
  
  BK4819_WriteRegister(BK4819_REG_30, regrx);//rx
  
  if(!precise)
	  BK4819_WriteRegister(BK4819_REG_37, regs_cache[BK4819_REG_37] | (1 << 3));//rf enable
}
#endif

void BK4819_SetToneFrequency(uint16_t f) {
  BK4819_WriteRegister(0x71, (f * 103U) / 10U);
}


void xtal_set(uint16_t xtal){
	ctcCoef = ctc[xtal];
	
	uint16_t reg = (regs_cache[0x3C] & ~(0b11 << 6)) | (xtal << 6);
	BK4819_WriteRegister(0x3C, reg);
	
}


#if 1
void burst_bias(uint8_t dH, uint8_t dL, uint16_t dtime){		//modulate AM tone //high ms, low ms, sw count

	bool vfo = gEeprom.TX_VFO;
	uint16_t gBK4819_GpioOutState = regs_cache[BK4819_REG_33]
		& ~(0x40U >> BK4819_GPIO6_PIN2_RED) & ~(0x40U >> BK4819_GPIO1_PIN29_PA_ENABLE) & ~(0x40U >> BK4819_GPIO5_PIN1_GREEN);
	uint16_t PAgain = regs_cache[BK4819_REG_36];

	
	while(dtime--){
		
		if(burstvfo){
			vfo = !vfo;
			BK4819_SetFrequency(gEeprom.VfoInfo[vfo].pTX->Frequency);
			BK4819_WriteRegister(BK4819_REG_30, 0xC1FE & ~BK4819_REG_30_ENABLE_VCO_CALIB);
			BK4819_WriteRegister(BK4819_REG_30, 0xC1FE);
			SYSTICK_DelayUs(100);
		}
		else if(gNextTimeslice){
			gNextTimeslice = false;
			if(KEYBOARD_Poll() != 255 ) break;
		}
		
		
		BK4819_WriteRegister(BK4819_REG_33, gBK4819_GpioOutState 
			| (0x40U >> BK4819_GPIO6_PIN2_RED) | (0x40U >> BK4819_GPIO1_PIN29_PA_ENABLE)
			| ((burstvfo) ? (0x40U >> BK4819_GPIO5_PIN1_GREEN) : 0) );//pa on
			

		for(uint16_t i = 0; i<dH*4; i++){//1ms
			uint8_t uscalib = 0xFF >> (i & 0b11);//500 + 250 + 125 + 62
			BK4819_WriteRegister(BK4819_REG_36, PAgain & ~(0b111111) );//pa gain1 0, pa gain2 0
			SYSTICK_DelayUs(uscalib);
			BK4819_WriteRegister(BK4819_REG_36, PAgain );//pa gain1 std, pa gain2 std
			SYSTICK_DelayUs(uscalib);
		}
//		SYSTEM_DelayMs(dH);

		BK4819_WriteRegister(BK4819_REG_33, gBK4819_GpioOutState);//pa off
				
		SYSTEM_DelayMs(dL);
		
	}
}
#endif


