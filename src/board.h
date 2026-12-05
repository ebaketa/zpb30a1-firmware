/*
 * Board selection and pin assignments.
 *
 * Build with -DBOARD_ZPB30A1 (target load) or -DBOARD_DISCO (STM8S-DISCOVERY).
 * The Makefile sets this from the BOARD variable.
 */
#ifndef BOARD_H
#define BOARD_H

#include "stm8s105.h"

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

#define BIT(n)  (1u << (n))

/* ---- Clock -------------------------------------------------------------- */

/*
 * F_MASTER is the master clock in Hz. All timer and baud rate settings are
 * derived from it, so a clock change is made here only.
 *
 * The STM8S has no PLL: with HSE, F_MASTER equals the crystal frequency.
 * - STM8S-DISCOVERY: 8 MHz crystal, not used; HSI 16 MHz instead.
 * - ZPB30A1: crystal not verified yet (herm's schematic says 10 MHz,
 *   dev26th assumes 16 MHz), so HSI 16 MHz for now.
 */
#if defined(BOARD_ZPB30A1)
#  define CLOCK_HSE    0          /* TODO: 1 once the crystal is verified */
#  define F_MASTER     16000000UL
#elif defined(BOARD_DISCO)
#  define CLOCK_HSE    0
#  define F_MASTER     16000000UL
#endif

#if !CLOCK_HSE && F_MASTER != 16000000UL
#  error "HSI with CKDIVR = 0 gives F_MASTER = 16 MHz"
#endif
#if CLOCK_HSE
#  error "HSE start-up is not implemented yet"
#endif

/* ---- Analog ------------------------------------------------------------- */

/* ADC reference: VDDA = 5 V on both boards (Discovery jumper set to 5 V). */
#define VDDA_MV  5000u

/* ---- Load control (see docs/PINOUTMAP.md) ------------------------------- */

/* PE5: load enable, active low. High = load off. */
#define LOAD_EN_PIN    BIT(5)
/* PC1: TIM1_CH1 PWM, load current set point. */
#define LOAD_PWM_PIN   BIT(1)

/* ---- Fan ---------------------------------------------------------------- */

/*
 * PD0: TIM3_CH2 PWM to the fan MOSFET (ZPB30A1), high = fan on. On the
 * STM8S-DISCOVERY PD0 drives LED LD1, which is active low (lit when PD0 is
 * low), so the LED brightness is the inverse of the fan duty cycle.
 */
#define FAN_PIN        BIT(0)

/* ---- Buzzer ------------------------------------------------------------- */

/* PD4: TIM2_CH1 square wave to the passive buzzer. */
#define BEEP_PIN       BIT(4)

/* ---- User input (see docs/PINOUTMAP.md) --------------------------------- */

/*
 * Encoder A on PB5, B on PB4 (STM8S-DISCOVERY: CN3 pins 5 and 6). These are
 * true open-drain pins without internal pull-ups; the lines need external
 * pull-ups (on the ZPB30A1 still to be verified).
 * ENC_REVERSE = 1 swaps the direction, so that clockwise counts up.
 */
#define ENC_IDR        PB_IDR
#define ENC_DDR        PB_DDR
#define ENC_CR2        PB_CR2
#define ENC_A_PIN      BIT(5)
#define ENC_B_PIN      BIT(4)
#if defined(BOARD_ZPB30A1)
#  define ENC_REVERSE  0          /* TODO: check the direction on the board */
#elif defined(BOARD_DISCO)
#  define ENC_REVERSE  1          /* test encoder: CLK on PB5, DT on PB4 */
#endif

/*
 * Encoder push button, active low. ZPB30A1: PC3. On the STM8S-DISCOVERY PC3
 * belongs to the touch key (SB4) and is not on CN2, so PG0 (CN2 pin 11)
 * is used instead.
 */
#if defined(BOARD_ZPB30A1)
#  define BTN_ENC_IDR  PC_IDR
#  define BTN_ENC_DDR  PC_DDR
#  define BTN_ENC_CR1  PC_CR1
#  define BTN_ENC_CR2  PC_CR2
#  define BTN_ENC_PIN  BIT(3)
#elif defined(BOARD_DISCO)
#  define BTN_ENC_IDR  PG_IDR
#  define BTN_ENC_DDR  PG_DDR
#  define BTN_ENC_CR1  PG_CR1
#  define BTN_ENC_CR2  PG_CR2
#  define BTN_ENC_PIN  BIT(0)
#endif

/* Run button, active low: PC4 on both boards (Discovery: CN2 pin 5). */
#define BTN_RUN_IDR    PC_IDR
#define BTN_RUN_DDR    PC_DDR
#define BTN_RUN_CR1    PC_CR1
#define BTN_RUN_CR2    PC_CR2
#define BTN_RUN_PIN    BIT(4)

/* ---- Display (see docs/PINOUTMAP.md, tm1650.h) -------------------------- */

/* PC5 SCL, PC6 SDA chip A (lower display, LEDs), PC7 SDA chip B (upper).
 * On the STM8S-DISCOVERY these are CN2 pins 6, 9 and 10, not connected. */
#define DISP_PORT_ODR   PC_ODR
#define DISP_PORT_IDR   PC_IDR
#define DISP_PORT_DDR   PC_DDR
#define DISP_PORT_CR1   PC_CR1
#define DISP_PORT_CR2   PC_CR2
#define DISP_SCL_PIN    BIT(5)
#define DISP_SDA_A_PIN  BIT(6)
#define DISP_SDA_B_PIN  BIT(7)

/* ---- Watchdog ----------------------------------------------------------- */

/*
 * Independent watchdog, about 1 s (LSI 128 kHz / 256, reload 255). The
 * longest blocking operations (DIAG duty measurement, EEPROM records) take
 * well under that. A watchdog reset leaves the load off like any reset.
 */
#define watchdog_kick()  (IWDG_KR = IWDG_KEY_REFRESH)

void board_init_safe(void);
void watchdog_init(void);
void clock_init(void);

/*
 * Estimate the duty cycle of an input pin by sampling its IDR register at
 * pseudo-random intervals. Blocks for about 50 ms. Returns 0..1000 (0.1 %).
 * For diagnostics; drivers wrap it for their own pins.
 */
uint16_t board_sample_duty(volatile uint8_t *idr, uint8_t mask);

#endif /* BOARD_H */
