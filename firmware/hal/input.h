#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

/*
 * Rotary encoder and buttons (pins in board.h).
 *
 * All inputs are sampled in the 1 ms TIM4 interrupt (input_tick()), so a
 * slow main loop (EEPROM writes, DIAG measurements) does not lose steps.
 * The main loop collects what happened since its last call with the
 * input_take_*() functions.
 */

/* Button index, also the event nibble in input_take_events(). */
#define INPUT_BTN_ENC  0u       /* encoder push button: bits 0..3 */
#define INPUT_BTN_RUN  1u       /* Run button: bits 4..7 */

/* Event bits of one button (debounced by drivers/input_core.c). */
#define BTN_EV_PRESS    0x01u   /* debounced press */
#define BTN_EV_RELEASE  0x02u   /* debounced release */
#define BTN_EV_SHORT    0x04u   /* released before the long-press time */
#define BTN_EV_LONG     0x08u   /* held for the long-press time (once per press) */

/* Event bits of one button in the result of input_take_events(). */
#define INPUT_EV(btn, ev)  ((uint8_t)((ev) << ((btn) * 4u)))

/* input_raw() bits: pin levels, 1 = high. */
#define INPUT_RAW_A        0x01u
#define INPUT_RAW_B        0x02u
#define INPUT_RAW_BTN_ENC  0x04u
#define INPUT_RAW_BTN_RUN  0x08u

void input_init(void);
/* Called from the TIM4 interrupt every 1 ms. */
void input_tick(void);

/* Detents since the last call, + = clockwise once ENC_REVERSE is set right. */
int8_t input_take_steps(void);
/* Button events since the last call (INPUT_EV bits of both buttons). */
uint8_t input_take_events(void);
/* Debounced state: bit INPUT_BTN_x set while that button is pressed. */
uint8_t input_buttons(void);
/* Raw pin levels for wiring checks. */
uint8_t input_raw(void);

#endif /* INPUT_H */
