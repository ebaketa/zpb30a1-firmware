#include "board.h"
#include "load.h"

#define LOAD_REG_PIN  BIT(2)    /* PC2 */

static uint16_t pwm;

static void write_ccr1(uint16_t v)
{
    TIM1_CCR1H = (uint8_t)(v >> 8);     /* high byte first */
    TIM1_CCR1L = (uint8_t)v;
}

/*
 * board_init_safe() has already set PE5 high (load off) and PC1 low. TIM1
 * takes PC1 over with a duty cycle of 0, so the pin stays low.
 */
void load_init(void)
{
    /* TIM1 registers ignore writes while its clock is gated. */
    CLK_PCKENR1 |= CLK_PCKENR1_TIM1;
    load_disable();

    /* PC2: input with pull-up (Q5 is an open collector), no interrupt. */
    PC_DDR &= (uint8_t)~LOAD_REG_PIN;
    PC_CR2 &= (uint8_t)~LOAD_REG_PIN;
    PC_CR1 |= LOAD_REG_PIN;

    TIM1_PSCRH = 0;                                 /* fCK_CNT = F_MASTER */
    TIM1_PSCRL = 0;
    TIM1_ARRH = (uint8_t)((LOAD_PWM_TOP - 1u) >> 8);
    TIM1_ARRL = (uint8_t)(LOAD_PWM_TOP - 1u);
    write_ccr1(0);
    TIM1_CCMR1 = TIM_CCMR_OCM_PWM1 | TIM_CCMR_OCPE;
    TIM1_OISR = 0;                                  /* idle state low */
    TIM1_CCER1 = TIM_CCER1_CC1E;                    /* active high */
    TIM1_EGR = TIM_EGR_UG;                          /* load ARR and CCR1 */
    TIM1_CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
    TIM1_BKR = TIM1_BKR_MOE;                        /* outputs on */
}

void load_set_pwm(uint16_t raw)
{
    if (raw > LOAD_PWM_TOP) {
        raw = LOAD_PWM_TOP;
    }
    pwm = raw;
    write_ccr1(raw);
}

uint16_t load_get_pwm(void)
{
    return pwm;
}

void load_enable(void)
{
    PE_ODR &= (uint8_t)~LOAD_EN_PIN;
}

void load_disable(void)
{
    PE_ODR |= LOAD_EN_PIN;
    pwm = 0;
    write_ccr1(0);
}

uint8_t load_is_enabled(void)
{
    return (PE_ODR & LOAD_EN_PIN) ? 0 : 1;
}

uint8_t load_in_regulation(void)
{
    return (PC_IDR & LOAD_REG_PIN) ? 1 : 0;
}

/*
 * Estimate the PWM duty cycle on PC1 by sampling the pin input register at
 * pseudo-random intervals, so the samples do not lock to the PWM period.
 * Diagnostic only: takes about 50 ms. Returns 0..1000 (0.1 %).
 */
uint16_t load_measure_pwm_permille(void)
{
    uint16_t lfsr = 0xACE1u;
    uint16_t high = 0;
    uint16_t n;

    for (n = 0; n < LOAD_SAMPLES; n++) {
        volatile uint8_t d = (uint8_t)(lfsr & 0x1Fu);

        while (d--) {
            /* random delay */
        }
        if (PC_IDR & LOAD_PWM_PIN) {
            high++;
        }
        /* 16-bit Galois LFSR, taps 16 14 13 11 */
        lfsr = (uint16_t)((lfsr >> 1) ^ ((lfsr & 1u) ? 0xB400u : 0u));
    }
    return (uint16_t)(((uint32_t)high * 1000u + LOAD_SAMPLES / 2u) / LOAD_SAMPLES);
}
