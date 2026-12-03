#ifndef PROTECT_H
#define PROTECT_H

#include <stdint.h>

/*
 * Protections (hardware independent, tested on the PC).
 *
 * prot_update() is called regularly with the latest measurements. A
 * condition that lasts for its delay trips a fault, and faults are
 * latched: the caller must switch the load off as long as prot_update()
 * returns a non-zero fault set, and no test or load may start while a
 * fault is latched. prot_clear() removes the faults whose condition is
 * gone (with hysteresis where it matters).
 *
 * The power limit is not a fault: prot_current_limit() reduces the current
 * set point so that V * I stays within PROT_POWER_LIMIT_MW. The over-power
 * fault is only a backstop for when the limit does not hold (fast voltage
 * rise).
 *
 * Start calling prot_update() only once the ADC has valid results: a
 * supply reading of 0 would trip PROT_SUPPLY. prot_clear() is meant to be
 * called with the load off (as it is after any fault).
 *
 * Thresholds: the stock limits are 30 V and 60 W; the others are not known
 * from the stock firmware and are chosen here (over-temperature at 85 degC
 * as in herm's firmware, but cleared only at 75 degC instead of 80 degC).
 * Fault names follow the stock display codes.
 */

/* Fault bits. */
#define PROT_OVP     0x01u  /* over-voltage at the input        "ouP"  */
#define PROT_OPP     0x02u  /* over-power                        "oPP"  */
#define PROT_OTP     0x04u  /* heatsink over-temperature         "otP"  */
#define PROT_TSENS   0x08u  /* temperature sensor fault          "Ert"  */
#define PROT_SUPPLY  0x10u  /* 12 V supply too low               "Err6" */
#define PROT_REG     0x20u  /* set current not reached           "Err3" */
#define PROT_COUNT   6u

/* Input voltage (V at the terminals). */
#define PROT_OVP_TRIP_MV        30500u
#define PROT_OVP_CLEAR_MV       30000u
#define PROT_OVP_DELAY_MS       50u

/* Power. */
#define PROT_POWER_LIMIT_MW     60000UL     /* current is reduced above */
#define PROT_POWER_TRIP_MW      66000UL     /* fault if exceeded for... */
#define PROT_OPP_DELAY_MS       500u

/* Heatsink temperature, 0.1 degC. */
#define PROT_OTP_TRIP_DC        850
#define PROT_OTP_CLEAR_DC       750
#define PROT_OTP_DELAY_MS       1000u

/*
 * Valid NTC range, 0.1 degC. With the conversion in ntc.h the reading
 * cannot go below -3.6 degC (ADC full scale): an open NTC reads -3.5 degC
 * and a shorted one 152.4 degC. Below -2.0 degC is therefore a sensor
 * fault; the stock firmware also shows "Ert" for a too low temperature.
 */
#define PROT_TSENS_MIN_DC       (-20)
#define PROT_TSENS_MAX_DC       1500
#define PROT_TSENS_DELAY_MS     1000u

/* 12 V supply (the fan start can dip it briefly). */
#define PROT_SUPPLY_TRIP_MV     10000u
#define PROT_SUPPLY_CLEAR_MV    10500u
#define PROT_SUPPLY_DELAY_MS    200u

/* The load does not reach the set current while switched on. */
#define PROT_REG_DELAY_MS       2000u

typedef struct {
    uint16_t v_mv;          /* input voltage */
    uint16_t i_ma;          /* current set point in use (after the limit) */
    int16_t temp_dc;        /* heatsink temperature, 0.1 degC */
    uint16_t supply_mv;     /* 12 V supply */
    uint8_t load_on;
    uint8_t in_regulation;  /* PC2 */
} prot_input_t;

typedef struct {
    uint8_t faults;         /* latched fault bits */
    uint8_t first;          /* the fault bit that tripped first, 0 = none */
    uint16_t timer[PROT_COUNT];
} prot_t;

void prot_init(prot_t *p);
/* Returns the latched fault bits; non-zero = load must be off. */
uint8_t prot_update(prot_t *p, const prot_input_t *in, uint16_t dt_ms);
/* Clear the faults whose condition is gone; returns the remaining ones. */
uint8_t prot_clear(prot_t *p, const prot_input_t *in);

/* Current set point reduced to the power limit at this voltage. */
uint16_t prot_current_limit(uint16_t set_ma, uint16_t v_mv);

/* Stock-style display code of one fault bit ("ouP", ...), "" for 0. */
const char *prot_fault_code(uint8_t fault_bit);

#endif /* PROTECT_H */
