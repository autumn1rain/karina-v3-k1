/* Copyright 2025 autumn1rain https://github.com/autumn1rain
 * Copyright 2025 muzkr https://github.com/muzkr
 * Copyright 2023 Manuel Jinger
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

#include "driver/keyboard.h"
#include "driver/gpio.h"



KEY_Code_t gKeyReading0     = KEY_INVALID;
KEY_Code_t gKeyReading1     = KEY_INVALID;
uint16_t   gDebounceCounter = 0;
bool       gWasFKeyPressed  = false;

#define GPIOx               GPIOB
#define PIN_MASK_COLS       (LL_GPIO_PIN_6 | LL_GPIO_PIN_5 | LL_GPIO_PIN_4 | LL_GPIO_PIN_3)
#define PIN_COLS            GPIO_MAKE_PIN(GPIOx, PIN_MASK_COLS)
#define PIN_COL(n)          GPIO_MAKE_PIN(GPIOx, 1u << (6 - (n)))

#define PIN_MASK_ROWS       (LL_GPIO_PIN_15 | LL_GPIO_PIN_14 | LL_GPIO_PIN_13 | LL_GPIO_PIN_12)
#define PIN_MASK_ROW(n)     (1u << (15 - (n)))

static inline uint32_t read_rows()
{
    return PIN_MASK_ROWS & LL_GPIO_ReadInputPort(GPIOx);
}

static 
	const KEY_Code_t keyboard[5][4] = {
    {   // Zero col
        // Set to zero to handle special case of nothing pulled down
        KEY_SIDE1, 
        KEY_SIDE2, 

        // Duplicate to fill the array with valid values
        KEY_INVALID, 
        KEY_INVALID, 
    },
    {   // First col
        KEY_MENU, 
        KEY_1, 
        KEY_4, 
        KEY_7, 
    },
#ifdef ENABLE_HW_K1
    {   // Second col
		 KEY_DOWN,
        KEY_2 , 
        KEY_5 , 
        KEY_8 , 
    },
    {   // Third col
		 KEY_UP,
        KEY_3   , 
        KEY_6   , 
        KEY_9   , 
    },
#else
    {   // Second col
		KEY_UP,
        KEY_2 , 
        KEY_5 , 
        KEY_8 , 
    },
    {   // Third col
		KEY_DOWN,
        KEY_3   , 
        KEY_6   , 
        KEY_9   , 
    },

#endif
    {   // Fourth col
        KEY_EXIT, 
        KEY_STAR, 
        KEY_0   , 
        KEY_F   , 
    }
};

// Пауза на установление уровней и чтение строк
static uint32_t settle_and_read(void) {
	uint8_t count = 24; while (count--) { __asm volatile ("nop \n"); }
	return read_rows();
}

// Один проход по матрице
static KEY_Code_t scan(void) {
	for (unsigned int j = 0; j < 5; j++) {
		GPIO_SetOutputPin(PIN_COLS);
		if (j > 0)
			GPIO_ResetOutputPin(PIN_COL(j - 1));	// j == 0: боковые кнопки

		uint32_t reg = settle_and_read();

		for (unsigned int i = 0; i < 4; i++) {
			if (!(reg & PIN_MASK_ROW(i))) {
				uint8_t n = 5;	// отсев коротких помех, около 1 мкс
				while (n && reg == read_rows()) n--;
				if (n == 0)
					return keyboard[j][i];
				break;
			}
		}
	}
	return KEY_INVALID;
}

// ---------------- Первичная проверка "нажато ли хоть что-то" ----------------
// Строки подтянуты вверх внутри МК (board.c), нажатая кнопка даёт 0.
//  1 - выставить столбцы в 0, пауза, чтение (самый осторожный)
//  2 - столбцы уже в 0 после прошлого вызова: только чтение (самый быстрый) // но +2мА ?
//  3 - как 2, но 0 на строке должен повториться (отсев коротких помех)
#ifndef KEY_IDLE_CHECK
#define KEY_IDLE_CHECK 4
#endif

static bool any_key_down(void) {
#if KEY_IDLE_CHECK == 1
	GPIO_ResetOutputPin(PIN_COLS);
	return settle_and_read() != PIN_MASK_ROWS;
#elif KEY_IDLE_CHECK == 2
	return read_rows() != PIN_MASK_ROWS;
#elif KEY_IDLE_CHECK == 3
	uint32_t reg = read_rows();
	if (reg == PIN_MASK_ROWS)
		return false;
	for (uint8_t n = 0; n < 5; n++)
		if (read_rows() != reg)
			return false;
	return true;
#elif KEY_IDLE_CHECK == 4
	GPIO_ResetOutputPin(PIN_COLS);
	settle_and_read();
	uint32_t reg = read_rows();
	if (reg == PIN_MASK_ROWS)
		return false;
	for (uint8_t n = 0; n < 5; n++)
		if (read_rows() != reg)
			return false;
	return true;
#else
#error "KEY_IDLE_CHECK: 1, 2 или 3"
#endif
}

KEY_Code_t KEYBOARD_Poll(void) {
	static KEY_Code_t last = KEY_INVALID;
	static bool stable = false;
	KEY_Code_t key = KEY_INVALID;

	if (any_key_down()) {
		key = scan();
#if KEY_IDLE_CHECK != 1 && KEY_IDLE_CHECK != 4
		GPIO_ResetOutputPin(PIN_COLS);	// готовим следующую проверку
#endif
	}

	if (key != KEY_INVALID) {
		stable = (key == last);		// виден два опроса подряд
		last = key;
		return key;
	}

	// пропуск одного пустого опроса только для устойчивой кнопки,
	// чтобы одиночный всплеск не растягивался на два опроса
	if (stable) {
		stable = false;
		return last;
	}
	return last = KEY_INVALID;
}

