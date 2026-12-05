#include "board.h"
#include "isr.h"
#include "input.h"
#include "systick.h"

/*
 * TIM4 is 8-bit: pick the largest prescaler 2^PSC for which F_MASTER / 2^PSC
 * is a whole number of counts per ms, at most 256.
 * 16 MHz -> /128, 125 counts; 8 MHz -> /64, 125 counts.
 * 10 MHz has no exact setting (10000 / 2^PSC is too large or not whole).
 */
#define TICK_DIV(psc)  (F_MASTER / 1000UL / (1UL << (psc)))
#define TICK_OK(psc)   ((F_MASTER % (1000UL << (psc))) == 0 && TICK_DIV(psc) <= 256UL)

#if   TICK_OK(7)
#  define TICK_PSC 7
#elif TICK_OK(6)
#  define TICK_PSC 6
#elif TICK_OK(5)
#  define TICK_PSC 5
#elif TICK_OK(4)
#  define TICK_PSC 4
#elif TICK_OK(3)
#  define TICK_PSC 3
#else
#  error "No exact 1 ms TIM4 setting for this F_MASTER"
#endif

static volatile uint32_t tick_ms;

void systick_init(void)
{
    CLK_PCKENR1 |= CLK_PCKENR1_TIM4;

    TIM4_PSCR = TICK_PSC;
    TIM4_ARR = (uint8_t)(TICK_DIV(TICK_PSC) - 1);
    TIM4_CNTR = 0;
    TIM4_SR = 0;
    TIM4_IER = TIM_IER_UIE;
    TIM4_CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

void tim4_isr(void) __interrupt(IRQ_TIM4_UPD)
{
    TIM4_SR = 0;
    tick_ms++;
    input_tick();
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
