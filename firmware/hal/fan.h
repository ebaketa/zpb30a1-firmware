#ifndef FAN_H
#define FAN_H

#include <stdint.h>

/*
 * Fan PWM on PD0 / TIM3_CH2 at FAN_PWM_HZ, above the audible range.
 * The duty cycle is given in 0.1 % steps (0..1000).
 */
#define FAN_PWM_HZ   25000UL
#define FAN_DUTY_MAX 1000u

void fan_init(void);
void fan_set(uint16_t duty_permille);
uint16_t fan_get(void);

#endif /* FAN_H */
