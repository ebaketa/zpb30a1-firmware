#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include "display_font.h"

/*
 * Front panel display: upper display (4 digits, TM1650 chip B), lower
 * display (3 digits, chip A digits 1..3) and the LEDs (chip A digit 4).
 * Digit 0 is the leftmost one. Which display is upper and lower, the digit
 * order and the LED bits come from the other firmwares and are checked on
 * the board with DIAG:DISPlay:SEGMent.
 *
 * The functions only change a buffer; display_poll() sends it when it has
 * changed and also every DISPLAY_REFRESH_MS, so a TM1650 that lost its
 * contents (supply dip) is set up again.
 */
#define DISPLAY_UPPER_DIGITS  4u
#define DISPLAY_LOWER_DIGITS  3u
#define DISPLAY_REFRESH_MS    100u

/* LED bits (from dev26th; to be checked on the board). */
#define DISPLAY_LED_V    0x01u
#define DISPLAY_LED_AH   0x02u
#define DISPLAY_LED_WH   0x04u
#define DISPLAY_LED_A    0x08u
#define DISPLAY_LED_RUN  0x10u

#define DISPLAY_BRIGHTNESS_MIN  1u
#define DISPLAY_BRIGHTNESS_MAX  8u

/* Buffer positions for display_set_raw(): upper 0..3, lower 4..6, LEDs 7. */
#define DISPLAY_POS_LOWER  4u
#define DISPLAY_POS_LEDS   7u
#define DISPLAY_POSITIONS  8u

/* Waits 50 ms for the TM1650s to start; call with interrupts enabled. */
void display_init(void);
void display_poll(uint32_t now_ms);

/* Text as in font_render(); returns 0 if it was cut. */
uint8_t display_upper(const char *s);
uint8_t display_lower(const char *s);
void display_leds(uint8_t leds);
void display_set_raw(uint8_t pos, uint8_t segments);
/* All segments and LEDs on (bring-up test). */
void display_test(void);

void display_brightness(uint8_t level);     /* 1..8 */
uint8_t display_get_brightness(void);
void display_enable(uint8_t on);

/* TM1650_ACK_x bits of the last refresh: both chips answered = 3. */
uint8_t display_ack(void);

#endif /* DISPLAY_H */
