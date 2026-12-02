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

/* ---- Load control (see PINOUT.md) --------------------------------------- */

/* PE5: load enable, active low. High = load off. */
#define LOAD_EN_PIN    BIT(5)
/* PC1: TIM1_CH1 PWM, load current set point. */
#define LOAD_PWM_PIN   BIT(1)

/* ---- Debug LED ---------------------------------------------------------- */

#if defined(BOARD_DISCO)
/* STM8S-DISCOVERY LD1 on PD0 (check UM0817). */
#  define LED_ODR      PD_ODR
#  define LED_DDR      PD_DDR
#  define LED_CR1      PD_CR1
#  define LED_PIN      BIT(0)
#  define HAVE_LED     1
#else
/* The ZPB30A1 has no free LED; PD0 is the fan PWM. */
#  define HAVE_LED     0
#endif

void board_init_safe(void);
void clock_init(void);

#endif /* BOARD_H */
