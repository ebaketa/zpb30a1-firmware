#include "ntc.h"

int16_t ntc_temp_dc(uint16_t adc)
{
    int32_t d = NTC_ADC_AT_0C - (int32_t)adc;

    /* Round half away from zero. */
    if (d >= 0) {
        d = (d + NTC_ADC_PER_DC / 2) / NTC_ADC_PER_DC;
    } else {
        d = -((-d + NTC_ADC_PER_DC / 2) / NTC_ADC_PER_DC);
    }
    return (int16_t)d;
}
