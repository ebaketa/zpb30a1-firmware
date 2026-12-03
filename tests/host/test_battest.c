/*
 * Host tests for the counters (src/counters.c) and the battery test
 * state machine (src/battest.c).
 */
#include <stdio.h>
#include <stdlib.h>

#include "battest.h"
#include "counters.h"

static int checks;
static int failures;

#define CHECK(cond) do { \
        checks++; \
        if (!(cond)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++; \
        } \
    } while (0)

/* Run the counters for `ms` in steps of `step` ms. */
static void run(counters_t *c, uint16_t mv, uint16_t ma, uint32_t ms, uint16_t step)
{
    while (ms > 0) {
        uint16_t dt = ms < step ? (uint16_t)ms : step;
        counters_add(c, mv, ma, dt);
        ms -= dt;
    }
}

static void test_counters(void)
{
    counters_t c;
    uint64_t q = 0;         /* reference: mA * ms */
    uint64_t e = 0;         /* reference: uW * ms = mV * mA * ms */
    uint64_t t = 0;
    int i;

    /* 1 A at 3.7 V for one hour, in several step sizes. */
    counters_clear(&c);
    run(&c, 3700, 1000, 3600000UL, 100);
    CHECK(c.mah == 1000 && c.mwh == 3700 && c.seconds == 3600);
    CHECK(counters_mah_frac(&c) == 0 && counters_mwh_frac(&c) == 0);

    counters_clear(&c);
    run(&c, 3700, 1000, 3600000UL, 37);
    CHECK(c.mah == 1000 && c.mwh == 3700 && c.seconds == 3600);

    counters_clear(&c);
    run(&c, 3700, 1000, 3600000UL, 65535);      /* chunked inside */
    CHECK(c.mah == 1000 && c.mwh == 3700 && c.seconds == 3600);

    /* Tiny current: no loss below 1 mAh. 1 mA for one hour in 1 ms steps. */
    counters_clear(&c);
    run(&c, 1, 1, 3600000UL, 1);
    CHECK(c.mah == 1 && c.q_rem == 0);
    CHECK(c.mwh == 0 && counters_mwh_frac(&c) == 1);   /* 1 uWh */

    /* Half an hour at 1 A: 500 mAh. Fraction after a further 1.8 s. */
    counters_clear(&c);
    run(&c, 1000, 1000, 1800000UL, 100);
    CHECK(c.mah == 500 && c.mwh == 500);
    run(&c, 1000, 1000, 1800, 100);
    CHECK(c.mah == 500 && counters_mah_frac(&c) == 500);   /* 0.5 mAh */

    /* Maximum inputs: no overflow. */
    counters_clear(&c);
    run(&c, 65535, 65535, 3600000UL, 1000);
    CHECK(c.mah == 65535);
    CHECK(c.mwh == 4294836u);       /* 65535 * 65535 / 1000, floor */

    /* Random sequence against a 64-bit reference: exact. */
    srand(1);
    counters_clear(&c);
    for (i = 0; i < 200000; i++) {
        uint16_t mv = (uint16_t)(rand() % 31000);
        uint16_t ma = (uint16_t)(rand() % 10500);
        uint16_t dt = (uint16_t)(1 + rand() % 400);

        counters_add(&c, mv, ma, dt);
        q += (uint64_t)ma * dt;
        e += (uint64_t)mv * ma * dt;
        t += dt;
    }
    CHECK(c.mah == q / 3600000u);
    CHECK(c.q_rem == q % 3600000u);
    CHECK(c.mwh == e / 3600000000u);
    CHECK((uint64_t)c.e_rem * 1000u + c.e_frac == e % 3600000000u);
    CHECK(c.seconds == t / 1000u && c.t_rem == t % 1000u);
}

static void config(bt_t *b, uint16_t ma, uint16_t cutoff)
{
    bt_init(b);
    b->cfg.current_ma = ma;
    b->cfg.cutoff_mv = cutoff;
}

/* Update for `ms` in 100 ms steps; returns the number of the update that
 * ended the test (1-based), or 0. */
static int feed(bt_t *b, uint16_t mv, uint16_t ma, uint32_t ms)
{
    int n = 0;

    while (ms > 0) {
        uint16_t dt = ms < 100u ? (uint16_t)ms : 100u;
        n++;
        if (bt_update(b, mv, ma, dt)) {
            return n;
        }
        ms -= dt;
    }
    return 0;
}

static void test_battest(void)
{
    bt_t b;

    /* Configuration and start checks. */
    bt_init(&b);
    CHECK(b.state == BT_IDLE && !bt_load_on(&b));
    CHECK(bt_start(&b, 4000) == BT_ERR_CONFIG);
    config(&b, 1000, 3000);
    CHECK(bt_start(&b, 3000) == BT_ERR_VOLTAGE_LOW);    /* at the cut-off */
    CHECK(bt_start(&b, 0) == BT_ERR_VOLTAGE_LOW);       /* no battery */
    CHECK(b.state == BT_IDLE);
    CHECK(bt_pause(&b) == BT_ERR_STATE);
    CHECK(bt_resume(&b, 4000) == BT_ERR_STATE);
    CHECK(bt_stop(&b) == BT_ERR_STATE);

    /* Normal run to the voltage cut-off. */
    CHECK(bt_start(&b, 4000) == BT_OK);
    CHECK(b.state == BT_RUNNING && bt_load_on(&b));
    CHECK(bt_start(&b, 4000) == BT_ERR_STATE);
    CHECK(feed(&b, 3600, 1000, 3600000UL) == 0);
    CHECK(b.cnt.mah == 1000 && b.cnt.mwh == 3600 && b.cnt.seconds == 3600);

    /* Short dips below the cut-off do not end the test. */
    CHECK(feed(&b, 2900, 1000, BT_CUTOFF_DELAY_MS - 100u) == 0);
    CHECK(feed(&b, 3100, 1000, 100) == 0);
    CHECK(feed(&b, 2900, 1000, BT_CUTOFF_DELAY_MS - 100u) == 0);
    CHECK(b.state == BT_RUNNING);
    /* One more step: the delay is complete. */
    CHECK(feed(&b, 2900, 1000, 100) == 1);
    CHECK(b.state == BT_DONE && b.end == BT_END_VOLTAGE && !bt_load_on(&b));

    /* Results are kept; no counting and no restart while DONE. */
    {
        uint32_t mah = b.cnt.mah;
        CHECK(feed(&b, 4000, 1000, 600000UL) == 0);
        CHECK(b.cnt.mah == mah);
        CHECK(bt_start(&b, 4000) == BT_ERR_STATE);
    }
    bt_reset(&b);
    CHECK(b.state == BT_IDLE && b.end == BT_END_NONE && b.cnt.mah == 0);
    CHECK(b.cfg.cutoff_mv == 3000);                     /* settings kept */

    /* Pause stops counting and time; resume needs the voltage. */
    CHECK(bt_start(&b, 4000) == BT_OK);
    feed(&b, 3700, 2000, 1800000UL);
    CHECK(b.cnt.mah == 1000);
    feed(&b, 2900, 2000, 500);                          /* half the delay */
    CHECK(bt_pause(&b) == BT_OK);
    CHECK(!bt_load_on(&b));
    CHECK(feed(&b, 2900, 2000, 600000UL) == 0);
    CHECK(b.cnt.mah == 1000 && b.cnt.seconds == 1800);
    CHECK(bt_resume(&b, 2900) == BT_ERR_VOLTAGE_LOW);
    CHECK(b.state == BT_PAUSED);
    b.cfg.cutoff_mv = 2800;                             /* changed in pause */
    CHECK(bt_resume(&b, 2900) == BT_OK);
    CHECK(b.state == BT_RUNNING && b.low_ms == 0);      /* delay restarts */
    CHECK(feed(&b, 2900, 2000, 5000) == 0);

    /* Stop keeps the results. */
    CHECK(bt_stop(&b) == BT_OK);
    CHECK(b.state == BT_DONE && b.end == BT_END_STOPPED && b.cnt.mah > 1000);

    /* Limits. */
    config(&b, 1000, 3000);
    b.cfg.limit_s = 60;
    CHECK(bt_start(&b, 4000) == BT_OK);
    CHECK(feed(&b, 3700, 1000, 120000UL) == 600);       /* exactly at 60 s */
    CHECK(b.end == BT_END_TIME && b.cnt.seconds == 60);

    config(&b, 2000, 3000);
    b.cfg.limit_mah = 100;
    CHECK(bt_start(&b, 4000) == BT_OK);
    CHECK(feed(&b, 3700, 2000, 3600000UL) == 1800);     /* 100 mAh at 2 A */
    CHECK(b.end == BT_END_CAPACITY && b.cnt.mah == 100);

    config(&b, 1000, 3000);
    b.cfg.limit_mwh = 500;
    CHECK(bt_start(&b, 5000) == BT_OK);
    CHECK(feed(&b, 5000, 1000, 3600000UL) == 3600);     /* 500 mWh at 5 W */
    CHECK(b.end == BT_END_ENERGY && b.cnt.mwh == 500);

    /* Voltage cut-off has priority over a limit reached in the same step. */
    config(&b, 1000, 3000);
    b.cfg.limit_s = 1;
    CHECK(bt_start(&b, 4000) == BT_OK);
    CHECK(feed(&b, 2000, 1000, 1000) == 10);
    CHECK(b.end == BT_END_VOLTAGE);

    /* Fault from running and from pause; ignored when idle. */
    config(&b, 1000, 3000);
    bt_fault(&b);
    CHECK(b.state == BT_IDLE);
    CHECK(bt_start(&b, 4000) == BT_OK);
    bt_fault(&b);
    CHECK(b.state == BT_DONE && b.end == BT_END_FAULT);
    bt_reset(&b);
    CHECK(bt_start(&b, 4000) == BT_OK);
    CHECK(bt_pause(&b) == BT_OK);
    bt_fault(&b);
    CHECK(b.state == BT_DONE && b.end == BT_END_FAULT);

    /* The current may change while running; counters use the actual one. */
    config(&b, 1000, 3000);
    CHECK(bt_start(&b, 4000) == BT_OK);
    feed(&b, 3700, 1000, 1800000UL);
    b.cfg.current_ma = 3000;
    feed(&b, 3700, 3000, 1800000UL);
    CHECK(b.cnt.mah == 2000);
}

int main(void)
{
    test_counters();
    test_battest();
    printf("test_battest: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
