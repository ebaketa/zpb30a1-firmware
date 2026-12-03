#include "board.h"

/*
 * Put the hardware in a safe state. Must be the first thing called after reset.
 * The load is switched off: PE5 high (enable is active low) and the PC1 set
 * point driven low, so the PWM filter discharges to 0 before TIM1 takes over.
 */
void board_init_safe(void)
{
    /* PE5: push-pull output, high = load off. Set ODR before DDR to avoid a glitch. */
    PE_ODR |= LOAD_EN_PIN;
    PE_CR1 |= LOAD_EN_PIN;
    PE_DDR |= LOAD_EN_PIN;

    /* PC1: push-pull output, low = set point 0. */
    PC_ODR &= (uint8_t)~LOAD_PWM_PIN;
    PC_CR1 |= LOAD_PWM_PIN;
    PC_DDR |= LOAD_PWM_PIN;

    /* PD7 is left as a floating input (reset state) until verified. */

    /* PD0: push-pull output, low = fan off, until TIM3 takes over. */
    PD_ODR &= (uint8_t)~FAN_PIN;
    PD_CR1 |= FAN_PIN;
    PD_DDR |= FAN_PIN;
}

void watchdog_init(void)
{
    IWDG_KR = IWDG_KEY_ENABLE;      /* starts LSI and the watchdog */
    IWDG_KR = IWDG_KEY_ACCESS;
    IWDG_PR = 6;                    /* /256: 2 ms per count */
    IWDG_RLR = 255;
    IWDG_KR = IWDG_KEY_REFRESH;
}

/*
 * System clock: HSI 16 MHz, no prescaler (F_MASTER in board.h).
 * TODO: switch to HSE once the ZPB30A1 crystal frequency is confirmed.
 */
void clock_init(void)
{
    CLK_CKDIVR = 0x00;          /* fHSI / 1, fCPU = fMASTER */
    CLK_PCKENR1 = 0x00;         /* gate all peripheral clocks, drivers enable their own */
    CLK_PCKENR2 = 0x00;
}
