#include "systick.h"

static volatile uint32_t tick_ms;

void systick_init(void)
{
    CLK_PCKENR1 |= CLK_PCKENR1_TIM4;

    /* 16 MHz / 128 = 125 kHz, 125 counts = 1 ms */
    TIM4_PSCR = 7;
    TIM4_ARR = 125 - 1;
    TIM4_CNTR = 0;
    TIM4_SR = 0;
    TIM4_IER = TIM_IER_UIE;
    TIM4_CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

void tim4_isr(void) __interrupt(IRQ_TIM4_UPD)
{
    TIM4_SR = 0;
    tick_ms++;
}

uint32_t millis(void)
{
    uint32_t t;

    /* 32-bit read is not atomic on STM8. */
    disable_interrupts();
    t = tick_ms;
    enable_interrupts();
    return t;
}

void delay_ms(uint16_t ms)
{
    uint32_t start = millis();

    while ((uint32_t)(millis() - start) < ms) {
        /* wait */
    }
}
