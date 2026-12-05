/*
 * Host tests for the NTC conversion (src/ntc.c) and the fan control
 * (src/fanctl.c).
 */
#include <stdio.h>

#include "fanctl.h"
#include "ntc.h"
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

static void test_ntc(void)
{
    uint32_t a;
    int16_t prev;

    CHECK(ntc_temp_dc(64014) == 0);
    CHECK(ntc_temp_dc(64014 - 42 * 250) == 250);    /* 25.0 degC */
    CHECK(ntc_temp_dc(64014 - 42 * 850) == 850);
    CHECK(ntc_temp_dc(64014 - 21) == 1);            /* rounds half up */
    CHECK(ntc_temp_dc(64014 + 21) == -1);
    CHECK(ntc_temp_dc(64014 + 42 * 30) == -30);     /* -3.0 degC */

    /* Open NTC (full scale) and short (0) are outside the valid range. */
    CHECK(ntc_temp_dc(65472) < PROT_TSENS_MIN_DC);
    CHECK(ntc_temp_dc(65535) < PROT_TSENS_MIN_DC);
    CHECK(ntc_temp_dc(0) > PROT_TSENS_MAX_DC);

    /* Monotonic over the whole input range. */
    prev = ntc_temp_dc(0);
    for (a = 1; a <= 65535; a++) {
        int16_t t = ntc_temp_dc((uint16_t)a);
        CHECK(t <= prev);
        prev = t;
    }
}

/* Run `ms` at a fixed temperature in 100 ms steps, return the last duty. */
static uint16_t run(fanctl_t *f, int16_t t, uint8_t valid, unsigned ms)
{
    uint16_t d = 0;

    while (ms > 0) {
        unsigned dt = ms < 100u ? ms : 100u;
        d = fanctl_update(f, t, valid, (uint16_t)dt);
        ms -= dt;
    }
    return d;
}

static void test_fanctl(void)
{
    fanctl_t f;
    int16_t t;

    fanctl_init(&f);
    CHECK(run(&f, 250, 1, 10000) == 0);
    CHECK(run(&f, FANCTL_ON_DC - 1, 1, 10000) == 0);

    /* Start: full speed for the kick time, then the curve. */
    CHECK(fanctl_update(&f, FANCTL_ON_DC, 1, 100) == FANCTL_MAX_DUTY);
    CHECK(run(&f, FANCTL_ON_DC, 1, FANCTL_KICK_MS - 200u) == FANCTL_MAX_DUTY);
    CHECK(run(&f, FANCTL_ON_DC, 1, 100) == FANCTL_MAX_DUTY);  /* last kick step */
    CHECK(run(&f, FANCTL_ON_DC, 1, 100) == FANCTL_MIN_DUTY);

    /* Curve: linear and monotonic. */
    CHECK(run(&f, (FANCTL_ON_DC + FANCTL_FULL_DC) / 2, 1, 100)
          == (FANCTL_MIN_DUTY + FANCTL_MAX_DUTY) / 2);
    CHECK(run(&f, FANCTL_FULL_DC, 1, 100) == FANCTL_MAX_DUTY);
    CHECK(run(&f, 1200, 1, 100) == FANCTL_MAX_DUTY);
    {
        uint16_t prev = 0;
        for (t = FANCTL_ON_DC; t <= FANCTL_FULL_DC + 50; t++) {
            uint16_t d = fanctl_update(&f, t, 1, 100);
            CHECK(d >= prev && d >= FANCTL_MIN_DUTY && d <= FANCTL_MAX_DUTY);
            prev = d;
        }
    }

    /* Hysteresis: keeps running down to the off threshold. */
    CHECK(run(&f, FANCTL_OFF_DC, 1, 1000) == FANCTL_MIN_DUTY);
    CHECK(run(&f, FANCTL_OFF_DC - 1, 1, 100) == 0);
    CHECK(run(&f, FANCTL_ON_DC - 1, 1, 1000) == 0);         /* no restart */

    /* A restart kicks again. */
    CHECK(run(&f, FANCTL_ON_DC + 10, 1, 100) == FANCTL_MAX_DUTY);

    /* Invalid temperature: full speed, also from standstill. */
    fanctl_init(&f);
    CHECK(run(&f, -400, 0, 100) == FANCTL_MAX_DUTY);
    CHECK(run(&f, -400, 0, 60000) == FANCTL_MAX_DUTY);
    /* Sensor back to a low reading: off again. */
    CHECK(run(&f, 250, 1, 100) == 0);

    /* Large time steps end the kick at once. */
    fanctl_init(&f);
    CHECK(fanctl_update(&f, 500, 1, 60000) == FANCTL_MAX_DUTY);
    CHECK(fanctl_update(&f, 500, 1, 100) < FANCTL_MAX_DUTY);
}

int main(void)
{
    test_ntc();
    test_fanctl();
    printf("test_fanctl: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
