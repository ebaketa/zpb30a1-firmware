#ifndef MEAS_H
#define MEAS_H

#include <stdint.h>

/*
 * Voltages from the ADC (hardware independent, tested on the PC).
 *
 * Input: the 16-bit scaled ADC value of adc_read() (sum of 64 samples,
 * 0..65472). The constants are herm's defaults (software/config.h), measured
 * on his unit and not on this one; they are provisional until the dividers
 * are checked on the board (Phase 2) and calibration exists (Phase 3):
 *
 *     load, sense:  mV = max(adc - T, 0) * M / 2^16
 *     12 V supply:  mV = adc * M / 2^16         (divider about 1/3)
 */
#define MEAS_LOAD_T      1246u
#define MEAS_LOAD_M      41430UL
#define MEAS_SENSE_T     1326u
#define MEAS_SENSE_M     36546UL
#define MEAS_SUPPLY_M    15080UL

/* Sense input below this ADC value: 4-wire sense not connected. */
#define MEAS_SENSE_MIN   100u

uint16_t meas_load_mv(uint16_t adc);
uint16_t meas_sense_mv(uint16_t adc);
uint16_t meas_supply_mv(uint16_t adc);

/* Battery / input voltage: the sense input if connected, else the load
 * terminals. */
uint16_t meas_input_mv(uint16_t adc_load, uint16_t adc_sense);

#endif /* MEAS_H */
