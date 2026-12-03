/*
 * Host tests for the input logic (src/input_core.c): quadrature decoder
 * and button debounce.
 */
#include <stdio.h>

#include "input_core.h"

static int failures;

#define CHECK(cond) do { \
        if (!(cond)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++; \
        } \
    } while (0)

/* Feed a state sequence, return the sum of reported detents. */
static int feed(qdec_t *q, const uint8_t *seq, int n)
{
    int sum = 0;
    int i;

    for (i = 0; i < n; i++) {
        sum += qdec_update(q, seq[i]);
    }
    return sum;
}

static void test_qdec(void)
{
    qdec_t q;
    static const uint8_t fwd[] = { 2, 0, 1, 3 };
    static const uint8_t rev[] = { 1, 0, 2, 3 };
    static const uint8_t bounce_fwd[] = { 2, 3, 2, 3, 2, 0, 2, 0, 1, 0, 1, 3, 1, 3 };
    static const uint8_t half_back[] = { 2, 0, 2, 3 };
    static const uint8_t missed[] = { 2, 1, 3 };        /* 2 -> 1 skips 00 */
    static const uint8_t wiggle[] = { 2, 3, 1, 3, 2, 3 };
    int i;

    qdec_init(&q, QDEC_REST);
    CHECK(feed(&q, fwd, 4) == 1);
    CHECK(feed(&q, rev, 4) == -1);

    /* No output before the rest state is reached. */
    CHECK(qdec_update(&q, 2) == 0);
    CHECK(qdec_update(&q, 0) == 0);
    CHECK(qdec_update(&q, 1) == 0);
    CHECK(qdec_update(&q, 3) == 1);

    /* Repeated samples of the same state change nothing. */
    CHECK(qdec_update(&q, 3) == 0);

    CHECK(feed(&q, bounce_fwd, (int)sizeof(bounce_fwd)) == 1);
    CHECK(feed(&q, half_back, 4) == 0);
    CHECK(feed(&q, missed, 3) == 1);        /* 2 valid steps are enough */
    CHECK(feed(&q, wiggle, 6) == 0);

    /* Many detents in a row. */
    {
        int sum = 0;
        for (i = 0; i < 100; i++) {
            sum += feed(&q, fwd, 4);
        }
        CHECK(sum == 100);
        sum = 0;
        for (i = 0; i < 50; i++) {
            sum += feed(&q, rev, 4);
        }
        CHECK(sum == -50);
    }

    /* Started between detents: two steps to the rest state count. */
    qdec_init(&q, 0);
    {
        static const uint8_t from_mid[] = { 1, 3, 2, 0, 1, 3 };
        CHECK(feed(&q, from_mid, 6) == 2);
    }

    /* The accumulator stays bounded if the rest state is never seen
     * (2 -> 0 -> 1 are +1 each, 1 -> 2 is an invalid jump). */
    qdec_init(&q, 2);
    for (i = 0; i < 999; i++) {
        static const uint8_t ring[] = { 0, 1, 2 };
        CHECK(qdec_update(&q, ring[i % 3]) == 0);
    }
    CHECK(q.acc == 4);
    CHECK(qdec_update(&q, 3) == 1);         /* 2 -> 3 is -1, 3 left */
    CHECK(q.acc == 0);
}

/* Run the button for `ms` ticks with a fixed raw input, OR the events. */
static uint8_t hold(button_t *b, uint8_t raw, unsigned ms)
{
    uint8_t ev = 0;

    while (ms--) {
        ev |= button_update(b, raw);
    }
    return ev;
}

static void test_button(void)
{
    button_t b;
    uint8_t ev;
    int i;

    button_init(&b);
    CHECK(hold(&b, 0, 100) == 0);

    /* Bounce shorter than the debounce time is ignored. */
    for (i = 0; i < 20; i++) {
        ev = hold(&b, 1, BUTTON_DEBOUNCE_MS - 1u);
        ev |= hold(&b, 0, 1);
        CHECK(ev == 0);
    }
    CHECK(!b.pressed);

    /* Press reported after exactly BUTTON_DEBOUNCE_MS stable samples. */
    CHECK(hold(&b, 1, BUTTON_DEBOUNCE_MS - 1u) == 0);
    CHECK(button_update(&b, 1) == BTN_EV_PRESS);
    CHECK(b.pressed);

    /* Short press. */
    ev = hold(&b, 1, 200);
    CHECK(ev == 0);
    ev = hold(&b, 0, BUTTON_DEBOUNCE_MS);
    CHECK(ev == (BTN_EV_RELEASE | BTN_EV_SHORT));
    CHECK(!b.pressed);

    /* Long press: LONG once while held, release without SHORT. */
    ev = hold(&b, 1, BUTTON_DEBOUNCE_MS);
    CHECK(ev == BTN_EV_PRESS);
    ev = hold(&b, 1, BUTTON_LONG_MS - 1u);
    CHECK(ev == 0);
    CHECK(button_update(&b, 1) == BTN_EV_LONG);
    CHECK(hold(&b, 1, 5000) == 0);
    ev = hold(&b, 0, BUTTON_DEBOUNCE_MS);
    CHECK(ev == BTN_EV_RELEASE);

    /* Bounce on release does not create a second press. */
    ev = hold(&b, 1, BUTTON_DEBOUNCE_MS);
    CHECK(ev == BTN_EV_PRESS);
    for (i = 0; i < 10; i++) {
        ev = hold(&b, 0, 5);
        ev |= hold(&b, 1, 3);
        CHECK(ev == 0);
    }
    ev = hold(&b, 0, BUTTON_DEBOUNCE_MS);
    CHECK(ev == (BTN_EV_RELEASE | BTN_EV_SHORT));
    CHECK(hold(&b, 0, 1000) == 0);
}

int main(void)
{
    test_qdec();
    test_button();
    if (failures) {
        printf("test_input: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_input: all tests passed\n");
    return 0;
}
