#include "meas.h"

static uint16_t scale(uint16_t adc, uint16_t t, uint32_t m)
{
    if (adc <= t) {
        return 0;
    }
    /* (65472 - t) * m < 2^32 for the constants in meas.h. */
    return (uint16_t)(((uint32_t)(adc - t) * m) >> 16);
}

uint16_t meas_current_ma(uint16_t pwm)
{
    uint32_t ua = (uint32_t)pwm * MEAS_ISET_UA_PER_COUNT;

    if (ua <= MEAS_ISET_OFFSET_UA) {
        return 0;
    }
    return (uint16_t)((ua - MEAS_ISET_OFFSET_UA + 500u) / 1000u);
}

uint16_t meas_load_mv(uint16_t adc)
{
    return scale(adc, MEAS_LOAD_T, MEAS_LOAD_M);
}

uint16_t meas_sense_mv(uint16_t adc)
{
    return scale(adc, MEAS_SENSE_T, MEAS_SENSE_M);
}

uint16_t meas_supply_mv(uint16_t adc)
{
    return scale(adc, 0, MEAS_SUPPLY_M);
}

uint16_t meas_input_mv(uint16_t adc_load, uint16_t adc_sense)
{
    uint16_t load = meas_load_mv(adc_load);
    uint16_t sense = meas_sense_mv(adc_sense);

    return (sense > load) ? sense : load;
}
