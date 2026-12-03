#ifndef INPUT_CORE_H
#define INPUT_CORE_H

#include <stdint.h>

/*
 * Hardware-independent input logic: quadrature decoder and button debounce.
 * Both are updated from a fixed 1 ms tick (see input.c) and are tested on
 * the PC (tests/host/test_input.c).
 */

/* ---- Quadrature decoder ------------------------------------------------- */

/*
 * The encoder state is two bits, ab = (A << 1) | B, as read at the pins
 * (1 = high). The encoder rests at QDEC_REST in every detent (both contacts
 * open, pulled high) and makes one full Gray cycle per detent:
 *
 *   +1:  11 -> 10 -> 00 -> 01 -> 11     (B falls first while A is high)
 *   -1:  11 -> 01 -> 00 -> 10 -> 11
 *
 * Each valid transition adds +-1 to an accumulator; a detent is reported
 * when the state returns to rest with at least two steps in one direction.
 * Contact bounce toggles between two neighbouring states and cancels out,
 * so the lines need no extra debounce. A turn that goes half way and back
 * reports nothing.
 */
#define QDEC_REST  3u

typedef struct {
    uint8_t state;
    int8_t acc;
} qdec_t;

void qdec_init(qdec_t *q, uint8_t ab);
/* Returns +1 or -1 when a detent is complete, otherwise 0. */
int8_t qdec_update(qdec_t *q, uint8_t ab);

/* ---- Button ------------------------------------------------------------- */

#define BUTTON_DEBOUNCE_MS  20u
#define BUTTON_LONG_MS      1000u

/* Event bits returned by button_update(). */
#define BTN_EV_PRESS    0x01u   /* debounced press */
#define BTN_EV_RELEASE  0x02u   /* debounced release */
#define BTN_EV_SHORT    0x04u   /* released before BUTTON_LONG_MS */
#define BTN_EV_LONG     0x08u   /* held for BUTTON_LONG_MS (once per press) */

typedef struct {
    uint8_t pressed;        /* debounced state */
    uint8_t count;          /* ms the raw input differs from `pressed` */
    uint16_t held_ms;       /* ms since the debounced press, saturates */
} button_t;

void button_init(button_t *b);
/* Call every 1 ms with the raw input (1 = pressed). Returns event bits. */
uint8_t button_update(button_t *b, uint8_t raw_pressed);

#endif /* INPUT_CORE_H */
