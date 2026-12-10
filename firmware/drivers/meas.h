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

/*
 * Load current from the PWM set point. The MCU does not see the shunt (R6):
 * the op-amp regulates in hardware, and PC2 only tells whether it keeps the
 * set current. Provisional line from the first load test on the ZPB30A1
 * (2026-12-10, 5 V, PWM 2..30, docs/ROADMAP.md) until the calibration of
 * Phase 3:
 *
 *     mA = max(pwm * 3081 - 4850, 0) / 1000     (rounded)
 */
#define MEAS_ISET_UA_PER_COUNT  3081UL
#define MEAS_ISET_OFFSET_UA     4850UL

uint16_t meas_current_ma(uint16_t pwm);

uint16_t meas_load_mv(uint16_t adc);
uint16_t meas_sense_mv(uint16_t adc);
uint16_t meas_supply_mv(uint16_t adc);

/* Battery / input voltage: the higher of the sense input and the load
 * terminals, as herm does. An open sense input does not read 0: R17
 * (510k to 5 V) lifts it to about 1300 counts, which scales to 0 mV, so it
 * cannot be detected by its raw value. */
uint16_t meas_input_mv(uint16_t adc_load, uint16_t adc_sense);

#endif /* MEAS_H */
