#include "board.h"
#include "isr.h"
#include "adc.h"

#define CH_MASK  ((uint8_t)((1u << ADC_CHANNELS) - 1u))  /* PB0..PB3 */

static uint16_t sum[ADC_CHANNELS];      /* ISR only */
static uint8_t scans;                   /* ISR only */
static volatile uint16_t result[ADC_CHANNELS];
static volatile uint16_t result_count;

void adc_init(void)
{
    volatile uint8_t wait;

    CLK_PCKENR2 |= CLK_PCKENR2_ADC;

    /* PB0..PB3: floating inputs without interrupt; Schmitt triggers off. */
    PB_DDR &= (uint8_t)~CH_MASK;
    PB_CR1 &= (uint8_t)~CH_MASK;
    PB_CR2 &= (uint8_t)~CH_MASK;
    ADC1_TDRL = CH_MASK;

    /* fADC = 16 MHz / 18 = 0.89 MHz: one scan of 4 channels takes ~63 us,
     * which keeps the interrupt load low and gives the high-impedance
     * dividers on the board a long sampling time. */
    ADC1_CR1 = ADC1_CR1_SPSEL_DIV18;
    ADC1_CR2 = ADC1_CR2_ALIGN | ADC1_CR2_SCAN;  /* right aligned, scan */
    ADC1_CSR = ADC1_CSR_EOCIE | (uint8_t)(ADC_CHANNELS - 1u);

    /* The first ADON wakes the ADC up (tSTAB, a few us), the second one
     * starts the first scan. */
    ADC1_CR1 |= ADC1_CR1_ADON;
    for (wait = 0; wait < 100u; wait++) {
        /* ~10 us at 16 MHz */
    }
    ADC1_CR1 |= ADC1_CR1_ADON;
}

void adc1_isr(void) __interrupt(IRQ_ADC1)
{
    uint8_t i;

    /* Clear EOC, keep the interrupt enable and the last scan channel. */
    ADC1_CSR = ADC1_CSR_EOCIE | (uint8_t)(ADC_CHANNELS - 1u);

    for (i = 0; i < ADC_CHANNELS; i++) {
        /* Right alignment: read the low byte first. */
        uint8_t lo = ADC1_DBRL(i);
        uint8_t hi = ADC1_DBRH(i);
        sum[i] += (uint16_t)((uint16_t)hi << 8) | lo;
    }

    if (++scans >= ADC_SAMPLES) {
        scans = 0;
        for (i = 0; i < ADC_CHANNELS; i++) {
            result[i] = sum[i];
            sum[i] = 0;
        }
        result_count++;
    }

    ADC1_CR1 |= ADC1_CR1_ADON;          /* start the next scan */
}

uint16_t adc_read(uint8_t ch)
{
    uint16_t v;

    /* 16-bit read is not atomic on STM8. */
    disable_interrupts();
    v = result[ch];
    enable_interrupts();
    return v;
}

uint16_t adc_result_count(void)
{
    uint16_t v;

    disable_interrupts();
    v = result_count;
    enable_interrupts();
    return v;
}
