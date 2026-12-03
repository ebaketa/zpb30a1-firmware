#ifndef ADC_H
#define ADC_H

#include <stdint.h>
#include "stm8s105.h"

/*
 * ADC1 on AIN0..AIN3 (PB0..PB3), see docs/PINOUTMAP.md.
 *
 * The four channels are converted in scan mode, again and again, from the
 * end-of-conversion interrupt. Every ADC_SAMPLES scans the sums are published:
 * a result is the sum of 64 10-bit samples, 0..65472, i.e. 16-bit scale with
 * the ADC reference (VDDA) at 65536.
 */
#define ADC_CHANNELS  4u
#define ADC_SAMPLES   64u

#define ADC_CH_TEMP    0u   /* heatsink NTC */
#define ADC_CH_VLOAD   1u   /* load terminals */
#define ADC_CH_VSENSE  2u   /* 4-wire sense input */
#define ADC_CH_V12     3u   /* 12 V supply */

void adc_init(void);
/* Latest result of a channel (0..65472). 0 until the first result. */
uint16_t adc_read(uint8_t ch);
/* Number of results published so far (wraps). */
uint16_t adc_result_count(void);

/* ISR prototype must be visible in main.c for the vector table. */
void adc1_isr(void) __interrupt(IRQ_ADC1);

#endif /* ADC_H */
