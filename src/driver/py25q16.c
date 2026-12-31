/* Copyright 2025 autumn1rain https://github.com/autumn1rain
 * Copyright 2025 muzkr
 * https://github.com/muzkr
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

#include "driver/gpio.h"
#include "driver/py25q16.h"
#include "py32f071_ll_bus.h"
#include "py32f071_ll_dma.h"
#include "py32f071_ll_spi.h"
#include "py32f071_ll_system.h"
#include "driver/systick.h"


#define SPIx SPI2
#define CHANNEL_RD LL_DMA_CHANNEL_4
#define CHANNEL_WR LL_DMA_CHANNEL_5

#define CS_PIN GPIO_MAKE_PIN(GPIOA, LL_GPIO_PIN_3)

#define PAGE_SIZE 0x100
#define SECTOR_SIZE 512
uint32_t SectorCacheAddr = 0x1000000;
uint8_t SectorCache[SECTOR_SIZE];
static uint8_t BlackHole[1];
static volatile bool TC_Flag;

static inline void CS_Assert() { GPIO_ResetOutputPin(CS_PIN); }

static inline void CS_Release() { GPIO_SetOutputPin(CS_PIN); }

static void SPI_Init() {
//y78
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_SPI2);
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_DMA1);
  LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOA);

  do {
    // SCK: PA0
    // MOSI: PA1
    // MISO: PA2

    LL_GPIO_InitTypeDef InitStruct;
    LL_GPIO_StructInit(&InitStruct);
    InitStruct.Mode = LL_GPIO_MODE_ALTERNATE;
    InitStruct.Speed = LL_GPIO_SPEED_FREQ_VERY_HIGH;
//	InitStruct.Speed = LL_GPIO_SPEED_FREQ_HIGH;
    InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
    InitStruct.Pull = LL_GPIO_PULL_UP;

    InitStruct.Pin = LL_GPIO_PIN_0;
    InitStruct.Alternate = LL_GPIO_AF8_SPI2;
    LL_GPIO_Init(GPIOA, &InitStruct);

    InitStruct.Pin = LL_GPIO_PIN_1 | LL_GPIO_PIN_2;
    InitStruct.Alternate = LL_GPIO_AF9_SPI2;
    LL_GPIO_Init(GPIOA, &InitStruct);

  } while (0);

  LL_SYSCFG_SetDMARemap(DMA1, CHANNEL_RD, LL_SYSCFG_DMA_MAP_SPI2_RD);
  LL_SYSCFG_SetDMARemap(DMA1, CHANNEL_WR, LL_SYSCFG_DMA_MAP_SPI2_WR);

  NVIC_SetPriority(DMA1_Channel4_5_6_7_IRQn, 1);
  NVIC_EnableIRQ(DMA1_Channel4_5_6_7_IRQn);

  LL_SPI_InitTypeDef InitStruct;
  LL_SPI_StructInit(&InitStruct);
  InitStruct.Mode = LL_SPI_MODE_MASTER;
  InitStruct.TransferDirection = LL_SPI_FULL_DUPLEX;
  InitStruct.ClockPhase = LL_SPI_PHASE_2EDGE;
  InitStruct.ClockPolarity = LL_SPI_POLARITY_HIGH;
  InitStruct.BaudRate = LL_SPI_BAUDRATEPRESCALER_DIV2;
//  InitStruct.BaudRate = LL_SPI_BAUDRATEPRESCALER_DIV16;
  InitStruct.BitOrder = LL_SPI_MSB_FIRST;
  InitStruct.NSS = LL_SPI_NSS_SOFT;
  InitStruct.CRCCalculation = LL_SPI_CRCCALCULATION_DISABLE;
  LL_SPI_Init(SPIx, &InitStruct);

  LL_SPI_Enable(SPIx);
}

static void SPI_ReadBuf(uint8_t *Buf, uint32_t Size) {
  LL_SPI_Disable(SPIx);
  LL_DMA_DisableChannel(DMA1, CHANNEL_RD);
  LL_DMA_DisableChannel(DMA1, CHANNEL_WR);

  LL_DMA_ClearFlag_GI4(DMA1);

  LL_DMA_ConfigTransfer(DMA1, CHANNEL_RD,                 //
                        LL_DMA_DIRECTION_PERIPH_TO_MEMORY //
                            | LL_DMA_MODE_NORMAL          //
                            | LL_DMA_PERIPH_NOINCREMENT   //
                            | LL_DMA_MEMORY_INCREMENT     //
                            | LL_DMA_PDATAALIGN_BYTE      //
                            | LL_DMA_MDATAALIGN_BYTE      //
                            | LL_DMA_PRIORITY_MEDIUM      //
  );

  LL_DMA_ConfigTransfer(DMA1, CHANNEL_WR,                 //
                        LL_DMA_DIRECTION_MEMORY_TO_PERIPH //
                            | LL_DMA_MODE_NORMAL          //
                            | LL_DMA_PERIPH_NOINCREMENT   //
                            | LL_DMA_MEMORY_NOINCREMENT   //
                            | LL_DMA_PDATAALIGN_BYTE      //
                            | LL_DMA_MDATAALIGN_BYTE      //
                            | LL_DMA_PRIORITY_MEDIUM      //
  );

  LL_DMA_SetMemoryAddress(DMA1, CHANNEL_RD, (uint32_t)Buf);
  LL_DMA_SetPeriphAddress(DMA1, CHANNEL_RD, LL_SPI_DMA_GetRegAddr(SPIx));
  LL_DMA_SetDataLength(DMA1, CHANNEL_RD, Size);

  LL_DMA_SetMemoryAddress(DMA1, CHANNEL_WR, (uint32_t)BlackHole);
  LL_DMA_SetPeriphAddress(DMA1, CHANNEL_WR, LL_SPI_DMA_GetRegAddr(SPIx));
  LL_DMA_SetDataLength(DMA1, CHANNEL_WR, Size);

  TC_Flag = false;
  LL_DMA_EnableIT_TC(DMA1, CHANNEL_RD);
  LL_DMA_EnableChannel(DMA1, CHANNEL_RD);
  LL_DMA_EnableChannel(DMA1, CHANNEL_WR);

  LL_SPI_EnableDMAReq_RX(SPIx);
  LL_SPI_Enable(SPIx);
  LL_SPI_EnableDMAReq_TX(SPIx);

  while (!TC_Flag)
    ;
}

static void SPI_WriteBuf(const uint8_t *Buf, uint32_t Size) {
  LL_SPI_Disable(SPIx);
  LL_DMA_DisableChannel(DMA1, CHANNEL_RD);
  LL_DMA_DisableChannel(DMA1, CHANNEL_WR);

  LL_DMA_ClearFlag_GI4(DMA1);

  LL_DMA_ConfigTransfer(DMA1, CHANNEL_RD,                 //
                        LL_DMA_DIRECTION_PERIPH_TO_MEMORY //
                            | LL_DMA_MODE_NORMAL          //
                            | LL_DMA_PERIPH_NOINCREMENT   //
                            | LL_DMA_MEMORY_NOINCREMENT   //
                            | LL_DMA_PDATAALIGN_BYTE      //
                            | LL_DMA_MDATAALIGN_BYTE      //
                            | LL_DMA_PRIORITY_LOW         //
  );

  LL_DMA_ConfigTransfer(DMA1, CHANNEL_WR,                 //
                        LL_DMA_DIRECTION_MEMORY_TO_PERIPH //
                            | LL_DMA_MODE_NORMAL          //
                            | LL_DMA_PERIPH_NOINCREMENT   //
                            | LL_DMA_MEMORY_INCREMENT     //
                            | LL_DMA_PDATAALIGN_BYTE      //
                            | LL_DMA_MDATAALIGN_BYTE      //
                            | LL_DMA_PRIORITY_LOW         //
  );

  LL_DMA_SetMemoryAddress(DMA1, CHANNEL_RD, (uint32_t)BlackHole);
  LL_DMA_SetPeriphAddress(DMA1, CHANNEL_RD, LL_SPI_DMA_GetRegAddr(SPIx));
  LL_DMA_SetDataLength(DMA1, CHANNEL_RD, Size);

  LL_DMA_SetMemoryAddress(DMA1, CHANNEL_WR, (uint32_t)Buf);
  LL_DMA_SetPeriphAddress(DMA1, CHANNEL_WR, LL_SPI_DMA_GetRegAddr(SPIx));
  LL_DMA_SetDataLength(DMA1, CHANNEL_WR, Size);

  TC_Flag = false;
  LL_DMA_EnableIT_TC(DMA1, CHANNEL_RD);
  LL_DMA_EnableChannel(DMA1, CHANNEL_RD);
  LL_DMA_EnableChannel(DMA1, CHANNEL_WR);

  LL_SPI_EnableDMAReq_RX(SPIx);
  LL_SPI_Enable(SPIx);
  LL_SPI_EnableDMAReq_TX(SPIx);

  while (!TC_Flag)
    ;
}

static uint8_t SPI_WriteByte(uint8_t Value) {
  while (!LL_SPI_IsActiveFlag_TXE(SPIx))
    ;
  LL_SPI_TransmitData8(SPIx, Value);
  while (!LL_SPI_IsActiveFlag_RXNE(SPIx))
    ;
  return LL_SPI_ReceiveData8(SPIx);
}

static void WriteAddr(uint32_t Addr);
static uint8_t ReadStatusReg(uint32_t Which);
static void WaitWIP();
static void WriteEnable();
static void SectorErase(uint32_t Addr);
static void SectorProgram(uint32_t Addr, const uint8_t *Buf, uint32_t Size);
static void PageProgram(uint32_t Addr, const uint8_t *Buf, uint32_t Size);

void PY25Q16_Init() {
  CS_Release();
  SPI_Init();
}

void PY25Q16_ReadBuffer(uint32_t Address, void *pBuffer, uint32_t Size) {
	
	
  CS_Assert();

  SPI_WriteByte(0x03); // Fast read
  WriteAddr(Address);

  if (Size >= 16) {
    SPI_ReadBuf((uint8_t *)pBuffer, Size);
  } else {
    for (uint32_t i = 0; i < Size; i++) {
      ((uint8_t *)(pBuffer))[i] = SPI_WriteByte(0xff);
    }
  }

  CS_Release();
}




void PY25Q16_WriteBuffer(uint32_t Address, const void *pBuffer, uint32_t Size, bool Append) {

  uint32_t SecIndex = Address / SECTOR_SIZE;
  uint32_t SecAddr = SecIndex * SECTOR_SIZE;
  uint32_t SecOffset = Address % SECTOR_SIZE;
  uint32_t SecSize = SECTOR_SIZE - SecOffset;

  while (Size) {
	
    if (Size < SecSize) {
      SecSize = Size;
    }

    if (SecAddr != SectorCacheAddr) {
      PY25Q16_ReadBuffer(SecAddr, SectorCache, SECTOR_SIZE);
      SectorCacheAddr = SecAddr;
    }



    if (0 != memcmp(pBuffer, (char *)SectorCache + SecOffset, SecSize)) {//если данные не совпадают с записанными ранее
	  bool Erase = false;

		  
      for (uint32_t i = 0; i < SecSize; i++) {//проверка остатка сектора
        if (0xff != SectorCache[SecOffset + i]) {//если остаток сектора уже занят данными
          Erase = true;
          break;
        }
      }
	  
      memcpy(SectorCache + SecOffset, pBuffer, SecSize);
	  

      if (Erase) {
        SectorErase(SecAddr);
        if (Append) {
          SectorProgram(SecAddr, SectorCache, SecOffset + SecSize);
          memset(SectorCache + SecOffset + SecSize, 0xff,
                 SECTOR_SIZE - SecOffset - SecSize);
        } else {
          SectorProgram(SecAddr, SectorCache, SECTOR_SIZE);
        }
      } else {
        SectorProgram(Address, pBuffer, SecSize);
      }
    }

    Address += SecSize;
    pBuffer += SecSize;
    Size -= SecSize;

    SecAddr += SECTOR_SIZE;
    SecOffset = 0;
    SecSize = SECTOR_SIZE;
  } // while
}


static inline void WriteAddr(uint32_t Addr) {
  SPI_WriteByte(0xff & (Addr >> 16));
  SPI_WriteByte(0xff & (Addr >> 8));
  SPI_WriteByte(0xff & Addr);
}

static uint8_t ReadStatusReg(uint32_t Which) {
  uint8_t Cmd;
  switch (Which) {
  case 0:
    Cmd = 0x5;
    break;
  case 1:
    Cmd = 0x35;
    break;
  case 2:
    Cmd = 0x15;
    break;
  default:
    return 0;
  }

  CS_Assert();
  SPI_WriteByte(Cmd);
  uint8_t Value = SPI_WriteByte(0xff);
  CS_Release();

  return Value;
}

static void WaitWIP() {
  for (int i = 0; i < 1000000; i++) {
    uint8_t Status = ReadStatusReg(0);
    if (1 & Status) // WIP
    {
      SYSTICK_DelayUs(10);
      continue;
    }
    break;
  }
}

static void WriteEnable() {
  CS_Assert();
  SPI_WriteByte(0x6);
  CS_Release();
}

static void SectorErase(uint32_t Addr) {

#ifdef ENABLE_BLINK_SECTOR_RS
	GPIO_TogFl(); SYSTEM_DelayMs(50); GPIO_TogFl();
#endif

#ifdef DEBUG
  ///printf("spi flash sector erase: %06x\n", Addr);
  ///printf("\n\r **RS** %06x ", Addr);
#endif
  WriteEnable();
  WaitWIP();

  CS_Assert();
  SPI_WriteByte(0x20);
  WriteAddr(Addr);
  CS_Release();

  WaitWIP();
}

static void SectorProgram(uint32_t Addr, const uint8_t *Buf, uint32_t Size) {
  uint32_t Size1 = PAGE_SIZE - (Addr % PAGE_SIZE);

  while (Size) {
    if (Size < Size1) {
      Size1 = Size;
    }

    PageProgram(Addr, Buf, Size1);

    Addr += Size1;
    Buf += Size1;
    Size -= Size1;

    Size1 = PAGE_SIZE;
  }
}

static void PageProgram(uint32_t Addr, const uint8_t *Buf, uint32_t Size) {
#ifdef DEBUG
  ///printf("spi flash page program: %06x %ld\n", Addr, Size);
#endif

  WriteEnable();

  CS_Assert();

  SPI_WriteByte(0x2);
  WriteAddr(Addr);

  if (Size >= 16) {
    SPI_WriteBuf(Buf, Size);
  } else {
    for (uint32_t i = 0; i < Size; i++) {
      SPI_WriteByte(Buf[i]);
    }
  }

  CS_Release();

  WaitWIP();
}

void DMA1_Channel4_5_6_7_IRQHandler() {
  if (LL_DMA_IsActiveFlag_TC4(DMA1) &&
      LL_DMA_IsEnabledIT_TC(DMA1, CHANNEL_RD)) {
    LL_DMA_DisableIT_TC(DMA1, CHANNEL_RD);
    LL_DMA_ClearFlag_TC4(DMA1);

    while (LL_SPI_TX_FIFO_EMPTY != LL_SPI_GetTxFIFOLevel(SPIx))
      ;
    while (LL_SPI_IsActiveFlag_BSY(SPIx))
      ;
    while (LL_SPI_RX_FIFO_EMPTY != LL_SPI_GetRxFIFOLevel(SPIx))
      ;

    LL_SPI_DisableDMAReq_TX(SPIx);
    LL_SPI_DisableDMAReq_RX(SPIx);

    TC_Flag = true;
  }
}




#define CLUSTER_SIZE 4096
#define BLOCK_MAX_SIZE 512
#define HEADER_MAX_SIZE 64

static uint8_t header[HEADER_MAX_SIZE];
static uint32_t HeaderCacheAddr = 0x1000000;

void FindActiveBlockAddr(
    uint32_t   phy_sector_addr,       // адрес начала 4 КБ страницы
    uint32_t   BlockSize,
    uint32_t  *pActiveBlockAddr,      // [out] адрес начала активного блока (phy_sector_addr + header + slot*BlockSize)
    uint32_t  *pHeaderBytes
	)         
{
   

    uint32_t slots = CLUSTER_SIZE / BlockSize;
    uint32_t header_bytes = (slots + 7) / 8;
	slots = (CLUSTER_SIZE - header_bytes) / BlockSize;
	header_bytes = (slots + 7) / 8;

    if (header_bytes > 64) {
		//printf("heaer_b overflow \n");
    }


	if(HeaderCacheAddr != phy_sector_addr){
		PY25Q16_ReadBuffer(phy_sector_addr, header, header_bytes);
		HeaderCacheAddr = phy_sector_addr;
		//printf("R");
	}

    uint32_t used = 0;

    for (uint32_t i = 0; i < header_bytes; i++){
        uint8_t byte = header[i];

        for (uint8_t bit = 0; bit < 8; bit++){
            if (used >= slots) {
				break;
            }
            if (byte & (1u << bit)){
 				//printf("s%ld ", used);
				break;
            }
			
            used++;
        }
    }

//   //printf("\n\r err2 ");
    *pHeaderBytes = header_bytes;
    *pActiveBlockAddr = phy_sector_addr + header_bytes + (used * BlockSize);   // слот 0
}

void PY25Q16_ReadBuffer_WL(
    uint32_t   Address,
    void      *pBuffer,
    uint32_t   Size,
    uint32_t   BlockSize)
{
    if (Size == 0            
	  || BlockSize > BLOCK_MAX_SIZE
      ||   BlockSize == 0) {
        return;
    }
	
	uint32_t phy_sector_addr = Address & ~(CLUSTER_SIZE - 1);

    uint32_t active_block_addr;
    uint32_t header_bytes;

			FindActiveBlockAddr(phy_sector_addr, BlockSize,
                                     &active_block_addr,
                                     &header_bytes
									 );


	uint32_t offset_in_block = Address & (BLOCK_MAX_SIZE - 1);
	
	
#if 0
	if(SectorCacheAddr <= active_block_addr + offset_in_block && SectorCacheAddr + BlockSize >= active_block_addr + offset_in_block + Size){
		memcpy(pBuffer, SectorCache, Size);
	}else{
		
	}
	
#else
	PY25Q16_ReadBuffer(active_block_addr + offset_in_block, pBuffer, Size);
#endif
	//printf(".");
}


// Основная функция записи
void PY25Q16_WriteBuffer_WL(
    uint32_t   Address,
    const void *pData,
    uint32_t   Size,
    uint32_t   BlockSize
	,bool Append
	)
{
    if (Size == 0 || BlockSize == 0 //|| pData == NULL
		|| BlockSize > BLOCK_MAX_SIZE || Size > BlockSize
	) {
		return;
    }
	
	uint32_t phy_sector_addr = Address & ~(CLUSTER_SIZE - 1);

    uint32_t active_addr;
    uint32_t header_bytes;
	bool slot_hop = false;
	

    // 1. Находим текущий активный блок
					FindActiveBlockAddr(phy_sector_addr, BlockSize, &active_addr, &header_bytes
										);
	

    // 2. Читаем весь текущий блок в кеш
	uint32_t offset_in_block = (Address ) & (BLOCK_MAX_SIZE - 1);
	

    if(SectorCacheAddr != active_addr){
		PY25Q16_ReadBuffer(active_addr, SectorCache, BlockSize);
		SectorCacheAddr = active_addr;
		//printf("read%06x ", active_addr);
	}

    // 3. Проверяем — изменились ли данные вообще
    if (memcmp(SectorCache + offset_in_block, pData, Size) == 0) {
//        return 0;  // данные уже актуальны — ничего не пишем
		return;
    }
	
	if(Append){//стираем данные в кеше которые после данных для записи
		memset(SectorCache + offset_in_block + Size, 0xff, BlockSize - offset_in_block - Size);
	}
//	else{//если место под данные пустое (все в 0xFF) то пишем как Append без увеличения слота
		Append = true;//для записи всегда в тот же слот если возможно
		for (uint32_t i = 0; i < Size; i++) {
#if 0
			if(SectorCache[i + offset_in_block] != 0xFF) {//если место для данных занято то начинаем следующий слот
			  Append = false;
			  slot_hop = true;
			  break;
			}
#else
			uint8_t cbyte = SectorCache[i + offset_in_block];
			uint8_t dbyte = ((const uint8_t *)pData)[i];
			for(uint8_t bit = 0; bit < 8; bit++){//провкрка всех бит данных на возможность записи в нынешний слот
				uint8_t bitmask = 1u << bit;
				if((cbyte & bitmask) == 0 && (dbyte & bitmask) != 0){
					Append = false;
					slot_hop = true;
					i = Size;
					break;
				}
			}
#endif			
		}

    // 4. Накладываем новые данные поверх кеша
    memcpy(SectorCache + offset_in_block, pData, Size);
	
	
	

    // 5. Помечаем текущий слот как устаревший (бит → 0)
    uint32_t slot_idx = (active_addr - phy_sector_addr - header_bytes) / BlockSize;
	uint32_t next_slot = slot_idx;
	
	if(slot_hop){
    uint32_t byte_idx = slot_idx / 8;
    uint8_t  bit_mask = ~(1u << (slot_idx % 8));

    header[byte_idx] &= bit_mask;
		

    // 6. Записываем в следующий слот
	
	next_slot += 1;
	}
	
    if ((next_slot + 1) * BlockSize + header_bytes > CLUSTER_SIZE) {
		
        SectorErase(phy_sector_addr);
		
		next_slot = 0;
		HeaderCacheAddr = 0x1000000;
		SectorCacheAddr = 0x1000000;
		Append = false;
    }

    uint32_t next_addr = phy_sector_addr + header_bytes + (next_slot * BlockSize);

	if (Append) {
          SectorProgram(next_addr + offset_in_block, pData, Size);//пишем только входящие данные
    }else
    // Сначала пишем обновлённый блок данных
		SectorProgram(next_addr, SectorCache, BlockSize);//пишем кеш + новые данные

    // Потом обновляем заголовок (важно — после данных)
	if(next_slot != 0 && slot_hop)//
		SectorProgram(phy_sector_addr, header, header_bytes);

	//printf("\n\r WRITE%06x ", next_addr);
	
	return;
}



void PY25Q16_SectorErase(uint32_t Address) {
  Address = Address & ~(CLUSTER_SIZE - 1);
  SectorErase(Address);
}

