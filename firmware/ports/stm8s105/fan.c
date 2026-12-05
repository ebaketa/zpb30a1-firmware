#include "board.h"
#include "fan.h"

/* Counts per PWM period: 16 MHz / 25 kHz = 640, i.e. 0.16 % resolution. */
#define FAN_TOP  (F_MASTER / FAN_PWM_HZ)

#if FAN_TOP < 100u || FAN_TOP > 65536UL || (F_MASTER % FAN_PWM_HZ) != 0
#  error "FAN_PWM_HZ does not divide F_MASTER into 100..65536 counts"
#endif

static uint16_t duty;

void fan_init(void)
{
    CLK_PCKENR1 |= CLK_PCKENR1_TIM3;

    TIM3_PSCR = 0;                              /* fCK_CNT = F_MASTER */
    TIM3_ARRH = (uint8_t)((FAN_TOP - 1u) >> 8); /* high byte first */
    TIM3_ARRL = (uint8_t)(FAN_TOP - 1u);
    TIM3_CCR2H = 0;
    TIM3_CCR2L = 0;
    TIM3_CCMR2 = TIM_CCMR_OCM_PWM1 | TIM_CCMR_OCPE;
    TIM3_CCER1 = TIM_CCER1_CC2E;                /* active high on PD0 */
    TIM3_EGR = TIM_EGR_UG;                      /* load ARR and CCR2 */
    TIM3_CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
    duty = 0;
}

/* 1000 gives CCR2 = FAN_TOP > ARR, so the output stays high: 100 %. */
void fan_set(uint16_t duty_permille)
{
    uint16_t ccr;

    if (duty_permille > FAN_DUTY_MAX) {
        duty_permille = FAN_DUTY_MAX;
    }
    duty = duty_permille;
    ccr = (uint16_t)(((uint32_t)duty_permille * FAN_TOP + FAN_DUTY_MAX / 2u) / FAN_DUTY_MAX);
    TIM3_CCR2H = (uint8_t)(ccr >> 8);           /* high byte first */
    TIM3_CCR2L = (uint8_t)ccr;
}

uint16_t fan_get(void)
{
    return duty;
}
