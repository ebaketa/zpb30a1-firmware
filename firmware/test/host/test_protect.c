/*
 * Host tests for the protections (src/protect.c).
 */
#include <stdio.h>
#include <string.h>

#include "protect.h"

static int checks;
static int failures;

#define CHECK(cond) do { \
        checks++; \
        if (!(cond)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++; \
        } \
    } while (0)

/* A normal operating point: 12 V battery at 2 A, 40 degC, supply 12 V. */
static prot_input_t normal(void)
{
    prot_input_t in;

    in.v_mv = 12000;
    in.i_ma = 2000;
    in.temp_dc = 400;
    in.supply_mv = 12000;
    in.load_on = 1;
    in.in_regulation = 1;
    return in;
}

/* Run for `ms` in 10 ms steps, return the faults. */
static uint8_t run(prot_t *p, const prot_input_t *in, unsigned ms)
{
    uint8_t f = 0;

    while (ms > 0) {
        unsigned dt = ms < 10u ? ms : 10u;
        f = prot_update(p, in, (uint16_t)dt);
        ms -= dt;
    }
    return f;
}

/* The condition must last exactly `delay` ms before `bit` trips. */
static void check_delay(prot_input_t bad, uint8_t bit, unsigned delay)
{
    prot_t p;
    prot_input_t ok = normal();

    prot_init(&p);
    CHECK(run(&p, &bad, delay - 10u) == 0);
    CHECK(run(&p, &ok, 10) == 0);                   /* interrupted: restart */
    CHECK(run(&p, &bad, delay - 10u) == 0);
    CHECK(run(&p, &bad, 10) == bit);
    CHECK(p.first == bit);
    CHECK(run(&p, &ok, 10000) == bit);              /* latched */
}

static void test_faults(void)
{
    prot_t p;
    prot_input_t in;

    prot_init(&p);
    in = normal();
    CHECK(run(&p, &in, 60000) == 0);

    /* Each fault after its delay. */
    in = normal();
    in.v_mv = PROT_OVP_TRIP_MV + 1u;
    in.i_ma = 1000;                                 /* stay below 66 W */
    check_delay(in, PROT_OVP, PROT_OVP_DELAY_MS);

    in = normal();
    in.v_mv = 30000;
    in.i_ma = 2201;                                 /* 66.03 W */
    check_delay(in, PROT_OPP, PROT_OPP_DELAY_MS);

    in = normal();
    in.temp_dc = PROT_OTP_TRIP_DC + 1;
    check_delay(in, PROT_OTP, PROT_OTP_DELAY_MS);

    in = normal();
    in.temp_dc = PROT_TSENS_MIN_DC - 1;             /* open NTC */
    check_delay(in, PROT_TSENS, PROT_TSENS_DELAY_MS);
    in.temp_dc = PROT_TSENS_MAX_DC + 1;             /* shorted NTC */
    check_delay(in, PROT_TSENS, PROT_TSENS_DELAY_MS);

    in = normal();
    in.supply_mv = PROT_SUPPLY_TRIP_MV - 1u;
    check_delay(in, PROT_SUPPLY, PROT_SUPPLY_DELAY_MS);

    in = normal();
    in.in_regulation = 0;
    check_delay(in, PROT_REG, PROT_REG_DELAY_MS);

    /* At the thresholds: no fault. */
    prot_init(&p);
    in = normal();
    in.v_mv = PROT_OVP_TRIP_MV;
    in.i_ma = 2000;                                 /* 61 W < 66 W */
    in.temp_dc = PROT_OTP_TRIP_DC;
    in.supply_mv = PROT_SUPPLY_TRIP_MV;
    CHECK(run(&p, &in, 60000) == 0);
    in = normal();
    in.v_mv = 30000;
    in.i_ma = 2200;                                 /* exactly 66 W */
    CHECK(run(&p, &in, 60000) == 0);

    /* Power and regulation only count with the load on. */
    prot_init(&p);
    in = normal();
    in.load_on = 0;
    in.v_mv = 30000;
    in.i_ma = 5000;
    in.in_regulation = 0;
    CHECK(run(&p, &in, 60000) == 0);
    in.load_on = 1;
    in.i_ma = 0;                                    /* set point 0 */
    in.v_mv = 12000;
    CHECK(run(&p, &in, 60000) == 0);

    /* Over-voltage and supply count with the load off too. */
    prot_init(&p);
    in = normal();
    in.load_on = 0;
    in.v_mv = 31000;
    in.supply_mv = 9000;
    CHECK(run(&p, &in, 1000) == (PROT_OVP | PROT_SUPPLY));
    CHECK(p.first == PROT_OVP);                     /* 50 ms before 200 ms */

    /* An invalid temperature is a sensor fault, not over-temperature. */
    prot_init(&p);
    in = normal();
    in.temp_dc = 2000;
    CHECK(run(&p, &in, 5000) == PROT_TSENS);
}

static void test_clear(void)
{
    prot_t p;
    prot_input_t in;

    /* Over-temperature clears only below the clear threshold. */
    prot_init(&p);
    in = normal();
    in.temp_dc = 900;
    CHECK(run(&p, &in, 2000) == PROT_OTP);
    in.load_on = 0;
    in.temp_dc = PROT_OTP_CLEAR_DC + 1;
    CHECK(prot_clear(&p, &in) == PROT_OTP);
    CHECK(p.first == PROT_OTP);
    in.temp_dc = PROT_OTP_CLEAR_DC;
    CHECK(prot_clear(&p, &in) == 0);
    CHECK(p.first == 0);

    /* Over-voltage and supply with hysteresis. */
    prot_init(&p);
    in = normal();
    in.load_on = 0;
    in.v_mv = 31000;
    in.supply_mv = 9000;
    run(&p, &in, 1000);
    in.v_mv = 30200;                                /* below trip, above clear */
    in.supply_mv = 10200;
    CHECK(prot_clear(&p, &in) == (PROT_OVP | PROT_SUPPLY));
    in.v_mv = 29000;
    CHECK(prot_clear(&p, &in) == PROT_SUPPLY);
    CHECK(p.first == PROT_SUPPLY);                  /* next one shown */
    in.supply_mv = 10500;
    CHECK(prot_clear(&p, &in) == 0);

    /* Power and regulation faults clear with the load off. */
    prot_init(&p);
    in = normal();
    in.in_regulation = 0;
    CHECK(run(&p, &in, 3000) == PROT_REG);
    in.load_on = 0;
    CHECK(prot_clear(&p, &in) == 0);

    /* After a clear the full delay applies again. */
    in = normal();
    in.supply_mv = 9000;
    prot_init(&p);
    CHECK(run(&p, &in, 300) == PROT_SUPPLY);
    in.supply_mv = 11000;
    CHECK(prot_clear(&p, &in) == 0);
    in.supply_mv = 9000;
    CHECK(run(&p, &in, PROT_SUPPLY_DELAY_MS - 10u) == 0);
    CHECK(run(&p, &in, 10) == PROT_SUPPLY);
}

static void test_power_limit(void)
{
    CHECK(prot_current_limit(5000, 10000) == 5000);    /* 50 W */
    CHECK(prot_current_limit(5000, 12000) == 5000);    /* 60 W exactly */
    CHECK(prot_current_limit(5000, 12001) == 4999);
    CHECK(prot_current_limit(10000, 20000) == 3000);
    CHECK(prot_current_limit(10000, 30000) == 2000);
    CHECK(prot_current_limit(10000, 65535) == 915);
    CHECK(prot_current_limit(10000, 1) == 10000);      /* no overflow */
    CHECK(prot_current_limit(10000, 0) == 10000);
    CHECK(prot_current_limit(0, 30000) == 0);
    /* The limited power never exceeds the limit. */
    {
        uint32_t v;
        for (v = 1000; v <= 65535; v += 7) {
            uint16_t i = prot_current_limit(10000, (uint16_t)v);
            CHECK(v * i <= PROT_POWER_LIMIT_MW * 1000UL);
        }
    }
}

static void test_codes(void)
{
    CHECK(strcmp(prot_fault_code(PROT_OVP), "ouP") == 0);
    CHECK(strcmp(prot_fault_code(PROT_SUPPLY), "Err6") == 0);
    CHECK(strcmp(prot_fault_code(PROT_REG), "Err3") == 0);
    CHECK(strcmp(prot_fault_code(0), "") == 0);
    CHECK(strcmp(prot_fault_code(PROT_OVP | PROT_OPP), "") == 0);
}

int main(void)
{
    test_faults();
    test_clear();
    test_power_limit();
    test_codes();
    printf("test_protect: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
