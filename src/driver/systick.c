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


#include "py32f0xx.h"
#include "driver/systick.h"



#ifdef ENABLE_FASTER_REGWRITE
uint32_t gTickMultiplier;

void SYSTICK_Init(void)
{

	SysTick_Config( SYSTICKFREQ );
	gTickMultiplier = STD_MULTIPLIER;	

	NVIC_SetPriority(SysTick_IRQn, 0);
	NVIC_EnableIRQ(SysTick_IRQn);
}

#else
// 0x20000324
static uint32_t gTickMultiplier;

void SYSTICK_Init(void)
{
	SysTick_Config(480000);	
	gTickMultiplier = 48;	//1us = 48 = 1mhz, 24 = 2mhz, 15 = 3,25mhz( 26/8 = 3.25)  1mhz = 1us

	NVIC_EnableIRQ(SysTick_IRQn);
}
#endif




void SYSTICK_DelayUs(uint32_t Delay) {

	uint32_t Start = SysTick->LOAD;
	uint32_t Previous = SysTick->VAL;
	uint32_t elapsed_ticks = 0;

#ifdef ENABLE_RANDOMIZE_DELAY
	static uint8_t rand_us = 0;
	rand_us = (rand_us + 1) & 0b11;//4 lvls
	Delay *= (STD_MULTIPLIER + rand_us);
#else
	Delay *= STD_MULTIPLIER;// 48
#endif

  
  do {
    uint32_t Current;

    do {
      Current = SysTick->VAL;
    } while (Current == Previous);

    uint32_t Delta = ((Current < Previous) ? -Current : Start - Current);

    elapsed_ticks += Delta + Previous;

    Previous = Current;
  } while (elapsed_ticks < Delay);
}

__attribute__((noinline)) void SYSTEM_DelayMs(uint32_t Delay){
	
	SYSTICK_DelayUs(Delay * 1000);
}

