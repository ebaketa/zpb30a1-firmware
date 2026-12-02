# Firmware for the ZHIYU ZPB30A1 60 W electronic load (STM8S105K6).
#
#   make                 build for the ZPB30A1 (default)
#   make BOARD=disco     build for the STM8S-DISCOVERY (STM8S105C6)
#   make size            show flash/RAM usage
#   make flash           build and flash the ZPB30A1
#   make flash-disco     build and flash the Discovery
#   make test            build and run the host tests (gcc)
#   make clean           remove all build output
#
#   DEVICE_SERIAL=001    serial number reported by *IDN? (default 000)

BOARD    ?= zpb30a1
TARGET   := zpb30a1-fw

ifeq ($(BOARD),zpb30a1)
  BOARD_DEF := BOARD_ZPB30A1
  FLASH_MCU := stm8s105k6
else ifeq ($(BOARD),disco)
  BOARD_DEF := BOARD_DISCO
  FLASH_MCU := stm8s105c6
else
  $(error Unknown BOARD '$(BOARD)', use zpb30a1 or disco)
endif

CC        := sdcc
STM8FLASH := stm8flash
PROGRAMMER ?= stlink
DEVICE_SERIAL ?= 000

SRC_DIR   := src
BUILD_DIR := build/$(BOARD)

SRCS := $(wildcard $(SRC_DIR)/*.c)
HDRS := $(wildcard $(SRC_DIR)/*.h)
RELS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.rel,$(SRCS))
IHX  := $(BUILD_DIR)/$(TARGET).ihx

CFLAGS  := -mstm8 --std-c11 --opt-code-size -D$(BOARD_DEF) -I$(SRC_DIR) \
           -DDEVICE_SERIAL='"$(DEVICE_SERIAL)"'
LDFLAGS := -mstm8 --out-fmt-ihx

.PHONY: all size flash flash-disco test clean

all: $(IHX)

$(BUILD_DIR):
	mkdir -p $@

# main.c must be the first object passed to the linker.
$(IHX): $(RELS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $(BUILD_DIR)/main.rel $(filter-out $(BUILD_DIR)/main.rel,$(RELS))

$(BUILD_DIR)/%.rel: $(SRC_DIR)/%.c $(HDRS) Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

# Flash usage = sum of data bytes in the Intel HEX file.
# RAM usage is read from the linker memory map (.mem).
size: $(IHX)
	@awk 'function hex(s,  i, v) { v = 0; s = toupper(s); \
	         for (i = 1; i <= length(s); i++) v = v * 16 + index("0123456789ABCDEF", substr(s,i,1)) - 1; \
	         return v } \
	     FILENAME ~ /\.ihx$$/ && substr($$0,8,2)=="00" { flash += hex(substr($$0,2,2)) } \
	     FILENAME ~ /\.map$$/ && ($$2=="l_DATA" || $$2=="l_INITIALIZED") { ram += hex($$1) } \
	     END { printf "Flash: %5d / 32768 bytes\nRAM:   %5d /  2048 bytes (static, without stack)\n", flash, ram }' \
	     $(IHX) $(BUILD_DIR)/$(TARGET).map

flash: $(IHX)
	$(STM8FLASH) -c $(PROGRAMMER) -p $(FLASH_MCU) -w $(IHX)

flash-disco:
	$(MAKE) BOARD=disco flash

# Hardware-independent modules, tested on the PC with gcc.
HOST_CC   := gcc
HOST_SRCS := $(SRC_DIR)/scpi.c $(SRC_DIR)/scpi_status.c $(SRC_DIR)/scpi_common.c
HOST_TEST := build/host/test_scpi

test: $(HOST_TEST)
	$(HOST_TEST)

$(HOST_TEST): tests/host/test_scpi.c $(HOST_SRCS) $(SRC_DIR)/scpi.h Makefile
	mkdir -p build/host
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined \
	    -I$(SRC_DIR) -o $@ tests/host/test_scpi.c $(HOST_SRCS)

clean:
	rm -rf build
