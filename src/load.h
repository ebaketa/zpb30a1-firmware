#ifndef LOAD_H
#define LOAD_H

#include <stdint.h>

/*
 * Load control (see PINOUT.md and CLAUDE.md, safety rules):
 *
 *   PC1 / TIM1_CH1  current set point: PWM -> RC filter -> op-amp reference
 *   PE5             load enable, active low (high = load off)
 *   PC2             "in regulation" from the op-amp (Q5), high = regulating
 *
 * The PWM resolution is LOAD_PWM_BITS. 12 bits give 3.9 kHz at 16 MHz, which
 * the two-stage RC filter (20k/1uF, 10k/1uF) smooths to well below 1 mA of
 * ripple. To be reviewed once R27 and the crystal are checked on the board.
 *
 * The raw set point is 0..LOAD_PWM_TOP; LOAD_PWM_TOP is 100 % duty.
 */
#define LOAD_PWM_BITS  12u
/* A plain constant: SDCC narrows "(uint8_t)((1u << 12) - 1u)" to 8 bits
 * before the shift (warning 116), so the shift is not used in expressions. */
#define LOAD_PWM_TOP   4096u

#if LOAD_PWM_TOP != (1UL << LOAD_PWM_BITS)
#  error "LOAD_PWM_TOP must be 2^LOAD_PWM_BITS"
#endif

void load_init(void);

/* Set point as raw PWM compare value, clamped to LOAD_PWM_TOP. */
void load_set_pwm(uint16_t raw);
uint16_t load_get_pwm(void);

/* Enable after the set point is written; disable sets PE5 high first and
 * then the set point to 0. Disable is also the state after load_init(). */
void load_enable(void);
void load_disable(void);
uint8_t load_is_enabled(void);

/* PC2: 1 while the op-amp keeps the set current. */
uint8_t load_in_regulation(void);

/* Diagnostic: PWM duty cycle measured on the PC1 pin, 0..1000 (0.1 %). */
#define LOAD_SAMPLES   10000u
uint16_t load_measure_pwm_permille(void);

#endif /* LOAD_H */
