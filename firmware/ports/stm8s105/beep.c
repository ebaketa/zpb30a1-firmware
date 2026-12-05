#include "board.h"
#include "beep.h"
#include "systick.h"

/* Timer clock F_MASTER / 16 (1 MHz at 16 MHz): 100 Hz needs 10000 counts,
 * 10 kHz needs 100, both fit the 16-bit counter. */
#define BEEP_PSC   4u
#define BEEP_TICK  (F_MASTER >> BEEP_PSC)

#if BEEP_TICK / BEEP_HZ_MIN > 65536UL || BEEP_TICK / BEEP_HZ_MAX < 10UL
#  error "BEEP_PSC does not fit BEEP_HZ_MIN..BEEP_HZ_MAX at this F_MASTER"
#endif

static uint8_t active;
static uint8_t timed;
static uint16_t length_ms;
static uint32_t start_ms;

void beep_init(void)
{
    /* PD4: push-pull output, low until the timer drives it. */
    PD_ODR &= (uint8_t)~BEEP_PIN;
    PD_CR1 |= BEEP_PIN;
    PD_DDR |= BEEP_PIN;

    CLK_PCKENR1 |= CLK_PCKENR1_TIM2;
    TIM2_PSCR = BEEP_PSC;
    TIM2_CCER1 = TIM_CCER1_CC1E;
    beep_stop();
}

void beep_start(uint16_t freq_hz, uint16_t duration_ms)
{
    uint16_t period;

    if (freq_hz < BEEP_HZ_MIN) {
        freq_hz = BEEP_HZ_MIN;
    } else if (freq_hz > BEEP_HZ_MAX) {
        freq_hz = BEEP_HZ_MAX;
    }
    period = (uint16_t)((BEEP_TICK + freq_hz / 2u) / freq_hz);

    TIM2_CR1 = 0;                                   /* stop while changing */
    TIM2_ARRH = (uint8_t)((period - 1u) >> 8);      /* high byte first */
    TIM2_ARRL = (uint8_t)(period - 1u);
    TIM2_CCR1H = (uint8_t)((period / 2u) >> 8);
    TIM2_CCR1L = (uint8_t)(period / 2u);
    TIM2_CNTRH = 0;
    TIM2_CNTRL = 0;
    TIM2_EGR = TIM_EGR_UG;                          /* load ARR and CCR1 */
    TIM2_CCMR1 = TIM_CCMR_OCM_PWM1 | TIM_CCMR_OCPE;
    TIM2_CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;

    active = 1;
    timed = (duration_ms != 0);
    length_ms = duration_ms;
    start_ms = millis();
}

/* Force PD4 low whatever the counter does. */
void beep_stop(void)
{
    TIM2_CCMR1 = TIM_CCMR_OCM_LOW;
    TIM2_CR1 = 0;
    active = 0;
    timed = 0;
}

void beep_poll(uint32_t now_ms)
{
    if (timed && (uint32_t)(now_ms - start_ms) >= length_ms) {
        beep_stop();
    }
}

uint8_t beep_active(void)
{
    return active;
}

uint16_t beep_measure_duty(void)
{
    return board_sample_duty(&PD_IDR, BEEP_PIN);
}
