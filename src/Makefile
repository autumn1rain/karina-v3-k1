# СБОРКА (из src/): make = K1; make ENABLE_HW_K1=0 = V3; make clean.
# Нужно: arm-none-eabi-gcc 15.2.1, rm, python+crcmod. Итог: firmware/.
# После правки настроек здесь: make clean.
ENABLE_HW_K1 ?= 1

# сборка с GCC 15.2.1 (xPack 15.2.1-1.1, binutils 2.45.1)
# https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/tag/v15.2.1-1.1
#или под win "gcc-arm-none-eabi-10.3-2021.10-win32.exe" from https://developer.arm.com/downloads/-/gnu-rm
#			"gnu_make-3.81.exe" from https://gnuwin32.sourceforge.net/packages/make.htm
ENABLE_GCC15_2 ?= 1
# Папка bin этого тулчейна со слешем на конце, без пробелов; пусто = берётся из PATH
GCC15_PATH ?=

# Многие параметры не рабочие
ENABLE_USERSPEC := 1
ENABLE_FMRADIO := 1
ENABLE_LNA2 := 1

ENABLE_AM_FIX := 1
ENABLE_LOOT_V2 := 1
ENABLE_MESSENGER := 1
ENABLE_SPEC_ECO := 1
ENABLE_REG_CACHE := 1
ENABLE_RSSIBAR_HYST := 1
ENABLE_MEMPRESET := 1
ENABLE_VOLTMOD := 1
ENABLE_SPI_SPEED := 1
ENABLE_USB := 1
ENABLE_SPEC_AFC := 1
ENABLE_SPEC_DENOIS_LCD := 1
ENABLE_SPECTRUM := 1
ENABLE_UART := 1
ENABLE_NOSCANTIMEOUT := 1
ENABLE_KEEPNAMEONSAVE := 1
ENABLE_FASTER_CHANNEL_SCAN := 1
ENABLE_CALIB_SQL := 1
ENABLE_MENU_CALIB := 1
ENABLE_CLOSECALL3 := 1
ENABLE_VOX := 1
ENABLE_SCRAMBLER := 1
ENABLE_SPEC_MENU := 1
ENABLE_DYN_VOL := 1
ENABLE_DW_SCAN := 1
ENABLE_BRUT_TONE := 1
ENABLE_SPEC_BLACKLIST2 := 1
ENABLE_FASTER_REGWRITE := 1
ENABLE_RANDOMIZE_DELAY := 1
ENABLE_WFI := 1
ENABLE_BACKLIGHT_PWM := 1
ENABLE_SPEC_FREQ_RANGE := 1
ENABLE_S_GEN := 1
ENABLE_CMPTX := 1
ENABLE_RXTX := 1
ENABLE_AUTO_SUBTONE := 1
ENABLE_SPEC_ATT := 1
ENABLE_LOOT_FREQ := 1
ENABLE_LOOT_TONE := 1
ENABLE_VFO_ATT := 1
ENABLE_SPEC_STILL_LOOT := 1
SPECTRUM_AUTOMATIC_SQUELCH := 1
SPECTRUM_EXTRA_VALUES := 1

ENABLE_EMB_MENU := 0
ENABLE_BLINK_SECTOR_RS := 0
ENABLE_STATIC_SQL := 0
ENABLE_VOICE := 0
ENABLE_AUTO_ATT := 0
ENABLE_AIRCOPY := 0
ENABLE_ALLOWSAVE := 0
ENABLE_SPEC_RESET_VCO := 0
ENABLE_LNA_ADAPTIVE := 0
ENABLE_SWD := 0
ENABLE_TX1750 := 0
ENABLE_ALL_REGISTERS := 0
ENABLE_UART_CAT := 0
ENABLE_PTT_ID := 0
ENABLE_SPEC_SCR := 0
ENABLE_SCANLIST_MENU := 0
ENABLE_DYN_SCR := 0
ENABLE_MENU_CSS_SCAN := 0
ENABLE_MENU_TXB := 0
ENABLE_LAST_FREQ_DRAW := 0
ENABLE_AUTO_BLACKLIST := 0



#############

# ============================================================================
# Toolchain
# ============================================================================
B := build

CROSS   = $(if $(filter 1,$(ENABLE_GCC15_2)),$(GCC15_PATH))arm-none-eabi-
AS      = $(CROSS)gcc
CC      = $(CROSS)gcc
LD      = $(CROSS)gcc
OBJCOPY = $(CROSS)objcopy
SIZE    = $(CROSS)size

ifeq ($(ENABLE_GCC15_2),1)
ifneq ($(shell $(CC) -dumpversion),15.2.1)
$(warning ENABLE_GCC15_2=1, но $(CC) не версии 15.2.1: тайминги BK4819 на нём не проверены)
endif
endif

GIT_HASH     := $(shell git rev-parse --short HEAD)
CURRENT_DATE := $(shell powershell -Command "(Get-Date).ToString('dd\.MM')")

# ============================================================================
# Sources (порядок объектов = порядок линковки)
# ============================================================================
# $(call on,ФЛАГ,имена) -> имена, если ФЛАГ = 1
on = $(if $(filter 1,$($1)),$2)

HAL_LL := dma gpio rcc spi usart

DRIVER := backlight $(call on,ENABLE_FMRADIO,bk1080) bk4819 \
          $(if $(filter 1,$(ENABLE_AIRCOPY) $(ENABLE_UART)),crc) \
          eeprom i2c keyboard st7565 systick $(call on,ENABLE_UART,uart)

APP := app dtmf finput $(call on,ENABLE_FMRADIO,fm) generic main menu scanner \
       $(call on,ENABLE_SPECTRUM,spectrum) $(call on,ENABLE_UART,uart)

# helper/ и ui/ берутся целиком, кроме отключённых модулей.
# sort нужен: make < 3.82 не сортирует результат wildcard.
HELPER  := $(sort $(wildcard helper/*.c))
UI_SKIP := $(if $(filter 1,$(ENABLE_AIRCOPY)),,ui/aircopy.c) \
           $(if $(filter 1,$(ENABLE_FMRADIO)),,ui/fmradio.c)
UI      := $(filter-out $(UI_SKIP),$(sort $(wildcard ui/*.c)))

OBJS := start.o external/printf/printf.o
OBJS += $(HAL_LL:%=external/PY32F071_HAL_Driver/Src/py32f071_ll_%.o)
OBJS += driver/py25q16.o driver/vcp.o config/usbd_cdc_if.o
OBJS += $(addprefix Middlewares/CherryUSB/,core/usbd_core.o port/usb_dc_py32.o class/cdc/usbd_cdc.o)
OBJS += Core/Src/system_py32f071.o
OBJS += $(DRIVER:%=driver/%.o)
OBJS += app/action.o $(call on,ENABLE_AM_FIX,am_fix.o) $(call on,ENABLE_AIRCOPY,app/aircopy.o)
OBJS += $(APP:%=app/%.o)
OBJS += audio.o bitmaps.o board.o dcs.o font.o frequencies.o functions.o
OBJS += $(HELPER:.c=.o)
OBJS += misc.o radio.o scheduler.o settings.o
OBJS += $(UI:.c=.o)
OBJS += version.o main.o


# Вариант выбирается параметром ENABLE_HW_K1
VARIANT   := $(if $(filter 1,$(ENABLE_HW_K1)),k1,v3)
BASE_OBJS := $(OBJS)
OBJS      := $(BASE_OBJS:.o=.$(VARIANT).o)
DEPS      := $(OBJS:.o=.d)

# ============================================================================
# Defines
# ============================================================================
# Каждая ENABLE_* / SPECTRUM_* со значением 1 превращается в -D<имя>
FEATURES := $(foreach f,$(sort $(filter ENABLE_% SPECTRUM_%,$(.VARIABLES))),$(if $(filter 1,$($f)),$f))

# Набор 1: ENABLE_GCC15_2 = 0
TUNE_STD := NOISLVL=49 FCATTEMP=1 PWM_RX=1 PWM_TX=852 BSYSTICK=3 BDELAY=2 \
          MRSCANDELAY=7 CHSCANDELAY=7 SCANDELAYFAST=4 \
          SAVEADELAY=50 SAVEBDELAY=50 SAVEDELAYFAST=32 SAVEDELAYFASTER=8 \
          DWTONEDETECT=30 DWMEASUREMIN=4 DWMEASURESTD=7 \
          RSSIBARHYST=5 MEASURET=10 SENSIT=15 SPECDRSSI=72 SPECDNOIS=125 \
          MAX_LNA=0x03DF UHF_LNA=0x03B7 VHF_LNA=0x035E

# Набор 2: ENABLE_GCC15_2 = 1 (править значения здесь)
TUNE_GCC15 := NOISLVL=49 FCATTEMP=1 PWM_RX=1 PWM_TX=852 BSYSTICK=3 BDELAY=2 \
          MRSCANDELAY=7 CHSCANDELAY=7 SCANDELAYFAST=4 \
          SAVEADELAY=50 SAVEBDELAY=50 SAVEDELAYFAST=32 SAVEDELAYFASTER=8 \
          DWTONEDETECT=30 DWMEASUREMIN=4 DWMEASURESTD=7 \
          RSSIBARHYST=5 MEASURET=10 SENSIT=15 SPECDRSSI=81 SPECDNOIS=135 \
          MAX_LNA=0x03DF UHF_LNA=0x03B7 VHF_LNA=0x035E

TUNE   := $(if $(filter 1,$(ENABLE_GCC15_2)),$(TUNE_GCC15),$(TUNE_STD))

PARAMS := CPU_CLOCK_HZ=48000000 STD_MULTIPLIER=48 FAST_MULTIPLIER=0 SYSTICKFREQ=60000 \
          $(TUNE) \
          PRINTF_INCLUDE_CONFIG_H PY32F071xB USE_FULL_LL_DRIVER

DEFINES := $(addprefix -D,$(PARAMS) $(FEATURES)) \
           -DCURRENT_DATE=\"$(CURRENT_DATE)\" \
           -DGIT_HASH=\"$(GIT_HASH)\" \
           -DTIME_STAMP=\"$(BUILD_TIME)\"

# ============================================================================
# Flags
# ============================================================================
COMMON_FLAGS := -mcpu=cortex-m0plus -mthumb -mabi=aapcs
OPT_FLAGS    := -Os -flto -flto-partition=none -falign-functions=4 -falign-loops=4 -fipa-pta

ASFLAGS := -mcpu=cortex-m0plus -c
CFLAGS  := $(COMMON_FLAGS) $(OPT_FLAGS) -std=c11 -Wall -Werror \
           -fno-builtin -fshort-enums -fno-delete-null-pointer-checks -MMD -MP $(DEFINES)
LDFLAGS := $(COMMON_FLAGS) $(OPT_FLAGS) -nostartfiles -Wl,-T,py32f071xb.ld

ifeq ($(DEBUG),1)
ASFLAGS += -g
CFLAGS  += -g
LDFLAGS += -g
endif

INC := $(addprefix -I ,. config Core/Inc \
         external/CMSIS/Device/PY32F071/Include external/CMSIS/Include \
         external/PY32F071_HAL_Driver/Inc \
         $(addprefix Middlewares/CherryUSB/,core common class/cdc port))

# ============================================================================
# Rules
# ============================================================================
all: firmware/karina-$(VARIANT).packed.bin

build/karina-$(VARIANT): $(OBJS)
	$(LD) $(LDFLAGS) $^ -o $@
	$(SIZE) $@

firmware/%.packed.bin: build/% fw-pack.py
	$(OBJCOPY) -O binary $< firmware/$*.bin
	python fw-pack.py firmware/$*.bin "$(CURRENT_DATE)" $@

NOLTO := app/spectrum app/main driver/py25q16 driver/eeprom
$(NOLTO:=.$(VARIANT).o): CFLAGS += -fno-lto
# развёртка циклов только здесь: глобально она укоротила бы циклы-задержки
app/spectrum.$(VARIANT).o: CFLAGS += -funroll-loops

version.$(VARIANT).o: .FORCE
.FORCE:

%.$(VARIANT).o: %.c
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

%.$(VARIANT).o: %.S
	$(AS) $(ASFLAGS) $< -o $@

clean:
	rm -f $(BASE_OBJS:.o=.k1.o) $(BASE_OBJS:.o=.k1.d) $(BASE_OBJS:.o=.v3.o) $(BASE_OBJS:.o=.v3.d) build/karina-k1 build/karina-v3 firmware/karina-k1.bin firmware/karina-k1.packed.bin firmware/karina-v3.bin firmware/karina-v3.packed.bin

.PHONY: all clean

-include $(DEPS)
