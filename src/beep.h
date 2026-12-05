#ifndef BEEP_H
#define BEEP_H

#include <stdint.h>

/*
 * Buzzer on PD4 / TIM2_CH1 (default alternate function, no option byte).
 * On the ZPB30A1 PD4 drives the passive buzzer SG1 through R34 (150 R) and
 * C21 (1 uF), so it needs a square wave: TIM2 makes one at 50 % duty with a
 * frequency taken from the main clock.
 *
 * Non-blocking: beep_start() returns at once and beep_poll() ends the tone.
 */
#define BEEP_HZ_MIN       100u
#define BEEP_HZ_MAX       10000u
#define BEEP_DEFAULT_HZ   2000u   /* buzzer resonance not known yet */

void beep_init(void);
/* Start a tone; duration_ms = 0 keeps it on until beep_stop(). */
void beep_start(uint16_t freq_hz, uint16_t duration_ms);
void beep_stop(void);
/* Call from the main loop. */
void beep_poll(uint32_t now_ms);
uint8_t beep_active(void);
/* Measured duty cycle on PD4, 0..1000 (0.1 %). Blocks for about 50 ms. */
uint16_t beep_measure_duty(void);

#endif /* BEEP_H */
