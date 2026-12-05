#include "protect.h"

static const uint16_t delays[PROT_COUNT] = {
    PROT_OVP_DELAY_MS, PROT_OPP_DELAY_MS, PROT_OTP_DELAY_MS,
    PROT_TSENS_DELAY_MS, PROT_SUPPLY_DELAY_MS, PROT_REG_DELAY_MS
};

static const char *const codes[PROT_COUNT] = {
    "ouP", "oPP", "otP", "Ert", "Err6", "Err3"
};

void prot_init(prot_t *p)
{
    uint8_t i;

    p->faults = 0;
    p->first = 0;
    for (i = 0; i < PROT_COUNT; i++) {
        p->timer[i] = 0;
    }
}

static uint8_t temp_valid(int16_t t)
{
    return t >= PROT_TSENS_MIN_DC && t <= PROT_TSENS_MAX_DC;
}

/* Conditions that trip a fault (after its delay). */
static uint8_t trip_conditions(const prot_input_t *in)
{
    uint8_t c = 0;

    if (in->v_mv > PROT_OVP_TRIP_MV) {
        c |= PROT_OVP;
    }
    if (in->load_on
        && (uint32_t)in->v_mv * in->i_ma > PROT_POWER_TRIP_MW * 1000UL) {
        c |= PROT_OPP;
    }
    if (!temp_valid(in->temp_dc)) {
        c |= PROT_TSENS;
    } else if (in->temp_dc > PROT_OTP_TRIP_DC) {
        c |= PROT_OTP;
    }
    if (in->supply_mv < PROT_SUPPLY_TRIP_MV) {
        c |= PROT_SUPPLY;
    }
    if (in->load_on && in->i_ma > 0 && !in->in_regulation) {
        c |= PROT_REG;
    }
    return c;
}

uint8_t prot_update(prot_t *p, const prot_input_t *in, uint16_t dt_ms)
{
    uint8_t c = trip_conditions(in);
    uint8_t i;
    uint8_t bit = 1;

    for (i = 0; i < PROT_COUNT; i++, bit <<= 1) {
        if (!(c & bit)) {
            p->timer[i] = 0;
            continue;
        }
        if ((uint32_t)p->timer[i] + dt_ms >= delays[i]) {
            p->timer[i] = delays[i];
            if (!(p->faults & bit)) {
                p->faults |= bit;
                if (!p->first) {
                    p->first = bit;
                }
            }
        } else {
            p->timer[i] += dt_ms;
        }
    }
    return p->faults;
}

uint8_t prot_clear(prot_t *p, const prot_input_t *in)
{
    uint8_t keep = 0;
    uint8_t i;

    if (in->v_mv > PROT_OVP_CLEAR_MV) {
        keep |= PROT_OVP;
    }
    if (!temp_valid(in->temp_dc)) {
        keep |= PROT_TSENS | PROT_OTP;
    } else if (in->temp_dc > PROT_OTP_CLEAR_DC) {
        keep |= PROT_OTP;
    }
    if (in->supply_mv < PROT_SUPPLY_CLEAR_MV) {
        keep |= PROT_SUPPLY;
    }
    /* PROT_OPP and PROT_REG need the load on; with the load off (as it is
     * after a fault) they always clear. */

    p->faults &= keep;
    if (!(p->faults & p->first)) {
        p->first = 0;
        for (i = 0; i < PROT_COUNT; i++) {
            if (p->faults & (1u << i)) {
                p->first = (uint8_t)(1u << i);
                break;
            }
        }
    }
    for (i = 0; i < PROT_COUNT; i++) {
        if (!(p->faults & (1u << i))) {
            p->timer[i] = 0;
        }
    }
    return p->faults;
}

uint16_t prot_current_limit(uint16_t set_ma, uint16_t v_mv)
{
    uint32_t max_ma;

    if (v_mv == 0) {
        return set_ma;
    }
    /* mW * 1000 / mV = mA */
    max_ma = PROT_POWER_LIMIT_MW * 1000UL / v_mv;
    return (max_ma < set_ma) ? (uint16_t)max_ma : set_ma;
}

const char *prot_fault_code(uint8_t fault_bit)
{
    uint8_t i;

    for (i = 0; i < PROT_COUNT; i++) {
        if (fault_bit == (uint8_t)(1u << i)) {
            return codes[i];
        }
    }
    return "";
}
