#include "input_core.h"

/* Step for each transition, indexed by (old << 2) | new. Invalid
 * transitions (both bits changed, a sample was missed) count 0. */
static const int8_t qdec_step[16] = {
    /* old 00 */  0, +1, -1,  0,
    /* old 01 */ -1,  0,  0, +1,
    /* old 10 */ +1,  0,  0, -1,
    /* old 11 */  0, -1, +1,  0,
};

void qdec_init(qdec_t *q, uint8_t ab)
{
    q->state = ab & 3u;
    q->acc = 0;
}

int8_t qdec_update(qdec_t *q, uint8_t ab)
{
    int8_t out = 0;

    ab &= 3u;
    if (ab == q->state) {
        return 0;
    }
    q->acc += qdec_step[(uint8_t)((q->state << 2) | ab)];
    q->state = ab;

    if (ab == QDEC_REST) {
        if (q->acc >= 2) {
            out = 1;
        } else if (q->acc <= -2) {
            out = -1;
        }
        q->acc = 0;
    } else if (q->acc > 4) {
        q->acc = 4;         /* bounded even if the rest state is never seen */
    } else if (q->acc < -4) {
        q->acc = -4;
    }
    return out;
}

void button_init(button_t *b)
{
    b->pressed = 0;
    b->count = 0;
    b->held_ms = 0;
}

uint8_t button_update(button_t *b, uint8_t raw_pressed)
{
    uint8_t ev = 0;

    raw_pressed = raw_pressed ? 1u : 0u;
    if (raw_pressed == b->pressed) {
        b->count = 0;
    } else if (++b->count >= BUTTON_DEBOUNCE_MS) {
        b->count = 0;
        b->pressed = raw_pressed;
        if (raw_pressed) {
            b->held_ms = 0;
            ev = BTN_EV_PRESS;
        } else {
            ev = BTN_EV_RELEASE;
            if (b->held_ms < BUTTON_LONG_MS) {
                ev |= BTN_EV_SHORT;
            }
        }
        return ev;
    }

    if (b->pressed && b->held_ms < BUTTON_LONG_MS) {
        if (++b->held_ms == BUTTON_LONG_MS) {
            ev = BTN_EV_LONG;
        }
    }
    return ev;
}
