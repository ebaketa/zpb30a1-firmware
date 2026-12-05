#include "counters.h"

#define MS_PER_HOUR  3600000UL

/*
 * Largest step added at once. With 16-bit inputs the products stay below
 * 2^32: mA * ms <= 65535 * 100, mW * ms <= 4 294 967 * 100.
 */
#define STEP_MS  100u

void counters_clear(counters_t *c)
{
    c->mah = 0;
    c->mwh = 0;
    c->seconds = 0;
    c->q_rem = 0;
    c->e_rem = 0;
    c->e_frac = 0;
    c->t_rem = 0;
}

static void add_step(counters_t *c, uint16_t ma, uint32_t p_mw, uint16_t p_frac,
                     uint16_t dt)
{
    /* Charge: mA * ms, whole mAh carried out. */
    c->q_rem += (uint32_t)ma * dt;
    if (c->q_rem >= MS_PER_HOUR) {
        c->mah += c->q_rem / MS_PER_HOUR;
        c->q_rem %= MS_PER_HOUR;
    }

    /* Energy: the power is mV * mA = uW, split into mW and the uW below
     * 1 mW, so that the products fit 32 bits. */
    c->e_frac += (uint32_t)p_frac * dt;
    c->e_rem += p_mw * dt + c->e_frac / 1000u;
    c->e_frac %= 1000u;
    if (c->e_rem >= MS_PER_HOUR) {
        c->mwh += c->e_rem / MS_PER_HOUR;
        c->e_rem %= MS_PER_HOUR;
    }

    /* Time. */
    c->t_rem += dt;
    if (c->t_rem >= 1000u) {
        c->t_rem -= 1000u;
        c->seconds++;
    }
}

void counters_add(counters_t *c, uint16_t mv, uint16_t ma, uint16_t dt_ms)
{
    uint32_t p_uw = (uint32_t)mv * ma;      /* < 2^32 for 16-bit inputs */
    uint32_t p_mw = p_uw / 1000u;
    uint16_t p_frac = (uint16_t)(p_uw % 1000u);

    while (dt_ms > STEP_MS) {
        add_step(c, ma, p_mw, p_frac, STEP_MS);
        dt_ms -= STEP_MS;
    }
    add_step(c, ma, p_mw, p_frac, dt_ms);
}

/* MS_PER_HOUR / 1000 = 3600 remainder units per 0.001 mAh. */
uint16_t counters_mah_frac(const counters_t *c)
{
    return (uint16_t)(c->q_rem / 3600u);
}

uint16_t counters_mwh_frac(const counters_t *c)
{
    return (uint16_t)(c->e_rem / 3600u);
}
