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







#include "py32f071_ll_system.h"
#include "py32f071_ll_dma.h"
#include "py32f071_ll_bus.h"
#include "py32f071_ll_tim.h"
#include "driver/gpio.h"
#include "driver/systick.h"
#include "settings.h"
#include "misc.h"


#define PWM_FREQ 240
#define DUTY_CYCLE_LEVELS 64

#define DUTY_CYCLE_ON_VALUE GPIO_PIN_MASK(GPIO_PIN_BACKLIGHT)
#define DUTY_CYCLE_OFF_VALUE (DUTY_CYCLE_ON_VALUE << 16)

#define TIMx TIM7
#define DMA_CHANNEL LL_DMA_CHANNEL_7

static uint32_t dutyCycle[DUTY_CYCLE_LEVELS];

// this is decremented once every 500ms
uint16_t gBacklightCountdown_500ms = 0;
bool backlightOn;



void BACKLIGHT_InitHardware()
{
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_TIM7);
    LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_DMA1);

    LL_APB1_GRP1_ForceReset(LL_APB1_GRP1_PERIPH_TIM7);
    LL_APB1_GRP1_ReleaseReset(LL_APB1_GRP1_PERIPH_TIM7);

    // 48 MHz / ((1 + PSC) * (1 + ARR)) == PWM_freq * levels
    LL_TIM_SetPrescaler(TIMx, 0);
    LL_TIM_SetAutoReload(TIMx, SystemCoreClock / PWM_FREQ / DUTY_CYCLE_LEVELS - 1);
    LL_TIM_EnableARRPreload(TIMx);
    LL_TIM_EnableDMAReq_UPDATE(TIMx);
    LL_TIM_EnableUpdateEvent(TIMx);

    LL_DMA_DisableChannel(DMA1, DMA_CHANNEL) ;
    LL_SYSCFG_SetDMARemap(DMA1, DMA_CHANNEL, LL_SYSCFG_DMA_MAP_TIM7_UP);

    LL_DMA_ConfigTransfer(DMA1, DMA_CHANNEL,                //
                          LL_DMA_DIRECTION_MEMORY_TO_PERIPH //
                              | LL_DMA_MODE_CIRCULAR        //
                              | LL_DMA_PERIPH_NOINCREMENT   //
                              | LL_DMA_MEMORY_INCREMENT     //
                              | LL_DMA_PDATAALIGN_WORD      //
                              | LL_DMA_MDATAALIGN_WORD      //
                              | LL_DMA_PRIORITY_HIGH        //
    );

    LL_DMA_SetMemoryAddress(DMA1, DMA_CHANNEL, (uint32_t)dutyCycle);
    LL_DMA_SetPeriphAddress(DMA1, DMA_CHANNEL, (uint32_t)(&GPIO_PORT(GPIO_PIN_BACKLIGHT)->BSRR));
    LL_DMA_SetDataLength(DMA1, DMA_CHANNEL, sizeof(dutyCycle) / sizeof(uint32_t));
}



uint8_t gBacklightCountdown;

#ifdef ENABLE_BACKLIGHT_PWM


void BACKLIGHT_SetBrightness(uint8_t brightness)  // brightness: 0 (выключено) .. 10 (максимум)
{

    if (brightness >= 7){//7 max
        // 100% яркость — постоянно включено, без ШИМ
		if(LL_TIM_IsEnabledCounter(TIMx)){
			LL_TIM_DisableCounter(TIMx);
			LL_DMA_DisableChannel(DMA1, DMA_CHANNEL);
			SYSTICK_DelayUs(1);
		}
        GPIO_TurnOnBacklight();
    }
    else{
		static const uint8_t brightness_levels[7] = {1, 2, 4, 10, 18, 33, 43};

        const uint32_t level = brightness_levels[brightness];

            uint32_t error = 0;
            for (uint32_t i = 0; i < DUTY_CYCLE_LEVELS; i++){
                error += level;
                if (error >= DUTY_CYCLE_LEVELS){
                    dutyCycle[i] = DUTY_CYCLE_ON_VALUE;
                    error -= DUTY_CYCLE_LEVELS;
                }
                else{
                    dutyCycle[i] = DUTY_CYCLE_OFF_VALUE;
                }
            }

            if (!LL_TIM_IsEnabledCounter(TIMx)){
                LL_DMA_EnableChannel(DMA1, DMA_CHANNEL);
                LL_TIM_EnableCounter(TIMx);
            }
        
    }
}



#endif




void BACKLIGHT_TurnOn(void) {
	gBatterySaveCountdown = 2000;

  if (gEeprom.BACKLIGHT > 1) {
#ifdef ENABLE_BACKLIGHT_PWM
#else
	GPIO_TurnOnBacklight();
#endif
	
    switch (gEeprom.BACKLIGHT) {
    default:
    case 2:
      gBacklightCountdown = 3;
      break;
    case 3:
      gBacklightCountdown = 8;
      break;
    case 4:
      gBacklightCountdown = 15;
      break;
    case 5:
      gBacklightCountdown = 31;
      break;
    case 6:
      gBacklightCountdown = 188;
      break;
    case 7: // always on
      gBacklightCountdown = 0;
      break;
    }

#ifdef ENABLE_BACKLIGHT_PWM	
	BACKLIGHT_SetBrightness(gEeprom.BRI);
#endif
  }
}

void BACKLIGHT_TurnOff(void){
#ifdef ENABLE_BACKLIGHT_PWM
	if(LL_TIM_IsEnabledCounter(TIMx)){
		LL_TIM_DisableCounter(TIMx);
		LL_DMA_DisableChannel(DMA1, DMA_CHANNEL);
		SYSTICK_DelayUs(1);
	}
	GPIO_TurnOffBacklight();
#else
	GPIO_TurnOffBacklight();
#endif
}

