#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>
#include "stm8s105.h"

/* 1 ms system tick on TIM4. Timing is derived from F_MASTER (board.h). */
void systick_init(void);
uint32_t millis(void);
void delay_ms(uint16_t ms);

/* ISR prototype must be visible in main.c for the vector table. */
void tim4_isr(void) __interrupt(IRQ_TIM4_UPD);

#endif /* SYSTICK_H */
