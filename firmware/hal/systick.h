#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

/* 1 ms system tick on TIM4. Timing is derived from F_MASTER (board.h). */
void systick_init(void);
uint32_t millis(void);
void delay_ms(uint16_t ms);


#endif /* SYSTICK_H */
