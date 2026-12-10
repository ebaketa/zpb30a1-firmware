/*
 * Platform: board and MCU selection and the start-up functions every port
 * provides. No registers here; ports/<mcu>/ implements the functions.
 *
 * Build with -DBOARD_ZPB30A1 (target load) or -DBOARD_DISCO (STM8S-DISCOVERY)
 * and -DMCU_STM8S105 or -DMCU_STM8S005. The Makefile sets both from BOARD.
 */
#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>

#if defined(BOARD_ZPB30A1)
#  define BOARD_NAME "ZPB30A1"
#elif defined(BOARD_DISCO)
#  define BOARD_NAME "STM8S-DISCOVERY"
#else
#  error "Define BOARD_ZPB30A1 or BOARD_DISCO"
#endif

/*
 * MCU selection (-DMCU_STM8S105 or -DMCU_STM8S005, set by the Makefile).
 * The STM8S005 is the value line of the STM8S105: same core, peripherals,
 * pinout and registers (stm8s105.h covers both), 32 KB flash and 2 KB RAM.
 * It differs in EEPROM size and in endurance (flash: 100 erase cycles
 * instead of 10 000), so code that stores data must use EEPROM_SIZE.
 */
#if defined(MCU_STM8S105)
#  define MCU_NAME     "STM8S105"
#  define EEPROM_SIZE  1024u
#elif defined(MCU_STM8S005)
#  define MCU_NAME     "STM8S005"
#  define EEPROM_SIZE  128u
#  if defined(BOARD_DISCO)
#    error "The STM8S-DISCOVERY has an STM8S105C6"
#  endif
#else
#  error "Define MCU_STM8S105 or MCU_STM8S005"
#endif

/* ---- Analog ------------------------------------------------------------- */

/* ADC reference: VDDA = 5 V on both boards (Discovery jumper set to 5 V). */
#define VDDA_MV  5000u

/* ---- Start-up ----------------------------------------------------------- */

/*
 * Put the hardware in a safe state: load off, fan off. Must be the first
 * thing called after reset.
 */
void board_init_safe(void);
void clock_init(void);
void interrupts_enable(void);

/* Reset cause flags (RST_SR) of the last reset; the flags are cleared. */
uint8_t board_reset_cause(void);

/* Input levels (IDR) of GPIO port A..G, port = 0..6; 0 for other values.
 * For diagnostics, to find which pin a signal is wired to. */
#define BOARD_PORTS  7u
uint8_t board_port_read(uint8_t port);

/*
 * Independent watchdog, about 1 s. The longest blocking operations (DIAG
 * duty measurement, EEPROM records) take well under that. A watchdog reset
 * leaves the load off like any reset.
 */
void watchdog_init(void);
void watchdog_kick(void);

#endif /* PLATFORM_H */
