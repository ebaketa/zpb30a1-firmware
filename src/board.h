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
