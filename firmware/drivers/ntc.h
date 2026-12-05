#ifndef NTC_H
#define NTC_H

#include <stdint.h>

/*
 * Heatsink temperature from the NTC on AIN0 (hardware independent).
 *
 * Linear approximation from herm's firmware, for the 16-bit scaled ADC
 * value of adc_read() (0..65472):
 *
 *     T [0.1 degC] = (NTC_ADC_AT_0C - adc) / NTC_ADC_PER_DC
 *
 * The NTC pulls the input down as it warms up, so an open NTC reads near
 * full scale (-3.5 degC) and a shorted one near 0 (152.4 degC); both are
 * outside the valid range of the protections (protect.h). The formula
 * covers -3.6..152.4 degC only, so it cannot show frost.
 * To be checked against the NTC type and the divider on the board.
 */
#define NTC_ADC_AT_0C    64014L
#define NTC_ADC_PER_DC   42L

int16_t ntc_temp_dc(uint16_t adc);

#endif /* NTC_H */
