# Firmware for the ZHIYU ZPB30A1 60 W electronic load.
#
# One build target per board and MCU (like the BTDL environments):
#
#   BOARD=zpb30a1        ZPB30A1 with the STM8S105K6 replacement chip (default)
#   BOARD=zpb30a1_s005   ZPB30A1 with an STM8S005K6, the stock MCU type
#   BOARD=disco          STM8S-DISCOVERY dev board (STM8S105C6)
#
#   make                 build for the default board
#   make BOARD=<board>   build for another board
#   make all-boards      build every board
#   make size            show flash/RAM usage
#   make flash           build and flash the selected board
#   make flash-disco     build and flash the Discovery
#   make test            build and run the host tests (gcc)
#   make clean           remove all build output
#
#   DEVICE_SERIAL=001    serial number reported by *IDN? (default 000)
#
# The stock STM8S005K6 is read-out protected; stm8flash cannot write it until
# the protection is removed, which erases the stock firmware for good. Use a
# new chip and keep the original one.

BOARD    ?= zpb30a1
BOARDS   := zpb30a1 zpb30a1_s005 disco
TARGET   := zpb30a1-fw

ifeq ($(BOARD),zpb30a1)
  BOARD_DEF := BOARD_ZPB30A1
  MCU_DEF   := MCU_STM8S105
  FLASH_MCU := stm8s105k6
else ifeq ($(BOARD),zpb30a1_s005)
  BOARD_DEF := BOARD_ZPB30A1
  MCU_DEF   := MCU_STM8S005
  FLASH_MCU := stm8s005k6
else ifeq ($(BOARD),disco)
  BOARD_DEF := BOARD_DISCO
  MCU_DEF   := MCU_STM8S105
  FLASH_MCU := stm8s105c6
else
  $(error Unknown BOARD '$(BOARD)', use one of: $(BOARDS))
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

CFLAGS  := -mstm8 --std-c11 --opt-code-size -D$(BOARD_DEF) -D$(MCU_DEF) -I$(SRC_DIR) \
           -DDEVICE_SERIAL='"$(DEVICE_SERIAL)"'
LDFLAGS := -mstm8 --out-fmt-ihx

.PHONY: all all-boards size flash flash-disco test clean

all: $(IHX)

all-boards:
	@for b in $(BOARDS); do \
	    echo "== $$b"; \
	    $(MAKE) --no-print-directory BOARD=$$b all size || exit 1; \
	 done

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
HOST_NV   := build/host/test_nv
HOST_IN   := build/host/test_input
HOST_DISP := build/host/test_display
HOST_BT   := build/host/test_battest
HOST_BSCPI := build/host/test_scpi_battery
HOST_PROT := build/host/test_protect
HOST_FAN  := build/host/test_fanctl
HOST_STORE := build/host/test_store128 build/host/test_store1k
HOST_UI   := build/host/test_ui
HOST_FLAGS := -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined

test: $(HOST_TEST) $(HOST_NV) $(HOST_IN) $(HOST_DISP) $(HOST_BT) $(HOST_BSCPI) $(HOST_PROT) $(HOST_FAN) $(HOST_STORE) $(HOST_UI)
	$(HOST_TEST)
	$(HOST_NV)
	$(HOST_IN)
	$(HOST_DISP)
	$(HOST_BT)
	$(HOST_BSCPI)
	$(HOST_PROT)
	$(HOST_FAN)
	build/host/test_store128
	build/host/test_store1k
	$(HOST_UI)

$(HOST_TEST): tests/host/test_scpi.c $(HOST_SRCS) $(SRC_DIR)/scpi.h Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -I$(SRC_DIR) -o $@ tests/host/test_scpi.c $(HOST_SRCS)

$(HOST_NV): tests/host/test_nv.c $(SRC_DIR)/nv.c $(SRC_DIR)/nv.h $(SRC_DIR)/eeprom.h Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -I$(SRC_DIR) -o $@ tests/host/test_nv.c $(SRC_DIR)/nv.c

$(HOST_IN): tests/host/test_input.c $(SRC_DIR)/input_core.c $(SRC_DIR)/input_core.h Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -I$(SRC_DIR) -o $@ tests/host/test_input.c $(SRC_DIR)/input_core.c

$(HOST_DISP): tests/host/test_display.c $(SRC_DIR)/display_font.c $(SRC_DIR)/display_font.h Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -I$(SRC_DIR) -o $@ tests/host/test_display.c $(SRC_DIR)/display_font.c

BT_SRCS := $(SRC_DIR)/battest.c $(SRC_DIR)/counters.c
$(HOST_BT): tests/host/test_battest.c $(BT_SRCS) $(SRC_DIR)/battest.h $(SRC_DIR)/counters.h Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -I$(SRC_DIR) -o $@ tests/host/test_battest.c $(BT_SRCS)

$(HOST_BSCPI): tests/host/test_scpi_battery.c $(HOST_SRCS) $(BT_SRCS) $(SRC_DIR)/scpi_battery.c $(SRC_DIR)/scpi_battery.h $(SRC_DIR)/scpi.h $(SRC_DIR)/battest.h Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -I$(SRC_DIR) -o $@ tests/host/test_scpi_battery.c $(HOST_SRCS) $(BT_SRCS) $(SRC_DIR)/scpi_battery.c

$(HOST_PROT): tests/host/test_protect.c $(SRC_DIR)/protect.c $(SRC_DIR)/protect.h Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -I$(SRC_DIR) -o $@ tests/host/test_protect.c $(SRC_DIR)/protect.c

FAN_SRCS := $(SRC_DIR)/fanctl.c $(SRC_DIR)/ntc.c
$(HOST_FAN): tests/host/test_fanctl.c $(FAN_SRCS) $(SRC_DIR)/fanctl.h $(SRC_DIR)/ntc.h $(SRC_DIR)/protect.h Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -I$(SRC_DIR) -o $@ tests/host/test_fanctl.c $(FAN_SRCS)

STORE_SRCS := tests/host/test_store.c $(SRC_DIR)/store.c $(SRC_DIR)/nv.c
STORE_DEPS := $(STORE_SRCS) $(SRC_DIR)/store.h $(SRC_DIR)/nv.h $(SRC_DIR)/eeprom.h \
              $(SRC_DIR)/scpi_battery.h $(SRC_DIR)/battest.h Makefile
build/host/test_store128: $(STORE_DEPS)
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -DEEPROM_SIZE=128u -I$(SRC_DIR) -o $@ $(STORE_SRCS)
build/host/test_store1k: $(STORE_DEPS)
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -DEEPROM_SIZE=1024u -I$(SRC_DIR) -o $@ $(STORE_SRCS)

UI_SRCS := $(SRC_DIR)/ui.c $(SRC_DIR)/display_font.c $(SRC_DIR)/protect.c $(BT_SRCS)
$(HOST_UI): tests/host/test_ui.c $(UI_SRCS) $(HDRS) Makefile
	mkdir -p build/host
	$(HOST_CC) $(HOST_FLAGS) -DEEPROM_SIZE=128u -I$(SRC_DIR) -o $@ tests/host/test_ui.c $(UI_SRCS)

clean:
	rm -rf build
