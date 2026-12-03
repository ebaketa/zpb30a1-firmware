#ifndef COUNTERS_H
#define COUNTERS_H

#include <stdint.h>

/*
 * Charge, energy and time counters (hardware independent, tested on the PC).
 *
 * Integer only and exact: what does not make a whole mAh, mWh or second is
 * kept as a remainder and carried into the next update, so there is no
 * rounding drift over a long test. The resolution of the inputs (1 mV,
 * 1 mA, 1 ms) is kept in full.
 *
 * Ranges: 2^32 mAh, mWh and s, far beyond any test (the stock firmware
 * shows at most 999.9 Ah and 9999 Wh).
 */
typedef struct {
    uint32_t mah;
    uint32_t mwh;
    uint32_t seconds;
    uint32_t q_rem;         /* mA * ms, < 3 600 000 */
    uint32_t e_rem;         /* mW * ms, < 3 600 000 */
    uint32_t e_frac;        /* uW * ms, < 1000 */
    uint16_t t_rem;         /* ms, < 1000 */
} counters_t;

void counters_clear(counters_t *c);
/* Add `dt_ms` at the given voltage and current. */
void counters_add(counters_t *c, uint16_t mv, uint16_t ma, uint16_t dt_ms);

/* Charge in uAh and energy in uWh are not kept as such (2^32 uAh is only
 * 4295 Ah); these give the fraction below 1 mAh / 1 mWh in 0.001 units. */
uint16_t counters_mah_frac(const counters_t *c);
uint16_t counters_mwh_frac(const counters_t *c);

#endif /* COUNTERS_H */
