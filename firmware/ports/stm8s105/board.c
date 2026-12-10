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

#define DUTY_SAMPLES  10000u

/*
 * Random intervals keep the samples from locking to the signal period.
 */
uint16_t board_sample_duty(volatile uint8_t *idr, uint8_t mask)
{
    uint16_t lfsr = 0xACE1u;
    uint16_t high = 0;
    uint16_t n;

    for (n = 0; n < DUTY_SAMPLES; n++) {
        volatile uint8_t d = (uint8_t)(lfsr & 0x1Fu);

        while (d--) {
            /* random delay */
        }
        if (*idr & mask) {
            high++;
        }
        /* 16-bit Galois LFSR, taps 16 14 13 11 */
        lfsr = (uint16_t)((lfsr >> 1) ^ ((lfsr & 1u) ? 0xB400u : 0u));
    }
    return (uint16_t)(((uint32_t)high * 1000u + DUTY_SAMPLES / 2u) / DUTY_SAMPLES);
}

void interrupts_enable(void)
{
    enable_interrupts();
}

uint8_t board_reset_cause(void)
{
    uint8_t cause = RST_SR;

    RST_SR = 0x1F;              /* clear flags (write 1 to clear) */
    return cause;
}

uint8_t board_port_read(uint8_t port)
{
    switch (port) {
    case 0: return PA_IDR;
    case 1: return PB_IDR;
    case 2: return PC_IDR;
    case 3: return PD_IDR;
    case 4: return PE_IDR;
    case 5: return PF_IDR;
    case 6: return PG_IDR;
    default: return 0;
    }
}

void watchdog_kick(void)
{
    IWDG_KR = IWDG_KEY_REFRESH;
}
