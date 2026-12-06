/*
 * Host tests for the ADC voltage scaling (drivers/meas.c).
 */
#include <stdio.h>

#include "meas.h"

static int checks;
static int failures;

#define CHECK(cond) do { \
        checks++; \
        if (!(cond)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++; \
        } \
    } while (0)

/* Reference in 64-bit arithmetic. */
static uint16_t ref(uint32_t adc, uint32_t t, uint64_t m)
{
    return adc <= t ? 0 : (uint16_t)(((uint64_t)(adc - t) * m) >> 16);
}

int main(void)
{
    uint32_t a;

    /* Below the offset: 0, no wrap-around. */
    CHECK(meas_load_mv(0) == 0);
    CHECK(meas_load_mv(MEAS_LOAD_T) == 0);
    CHECK(meas_sense_mv(MEAS_SENSE_T - 1u) == 0);
    CHECK(meas_supply_mv(0) == 0);

    /* Whole ADC range against the 64-bit reference. */
    for (a = 0; a <= 65472u; a++) {
        CHECK(meas_load_mv((uint16_t)a) == ref(a, MEAS_LOAD_T, MEAS_LOAD_M));
        CHECK(meas_sense_mv((uint16_t)a) == ref(a, MEAS_SENSE_T, MEAS_SENSE_M));
        CHECK(meas_supply_mv((uint16_t)a) == ref(a, 0, MEAS_SUPPLY_M));
    }

    /* Full scale stays within 16 bits and above the 30 V limit. */
    CHECK(meas_load_mv(65472u) > 30500u);
    /* 12 V reads about 12 V: 12000 mV / 15080 * 65536 = 52151. */
    CHECK(meas_supply_mv(52151u) >= 11990u && meas_supply_mv(52151u) <= 12000u);

    /* Input voltage: sense when connected, else the load terminals. */
    CHECK(meas_input_mv(20000u, 0) == meas_load_mv(20000u));
    CHECK(meas_input_mv(20000u, MEAS_SENSE_MIN - 1u) == meas_load_mv(20000u));
    CHECK(meas_input_mv(20000u, 30000u) == meas_sense_mv(30000u));

    printf("test_meas: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
