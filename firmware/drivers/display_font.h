#ifndef DISPLAY_FONT_H
#define DISPLAY_FONT_H

#include <stdint.h>

/*
 * 7-segment font (hardware independent, tested on the PC).
 *
 * Segment bits as sent to the TM1650 (the order used by the other ZPB30A1
 * firmwares):
 *
 *      --a--
 *     f     b        a 0x01  b 0x02  c 0x04  d 0x08
 *     |--g--|        e 0x10  f 0x20  g 0x40  dp 0x80
 *     e     c
 *      --d--  .dp
 */
#define SEG_A   0x01u
#define SEG_B   0x02u
#define SEG_C   0x04u
#define SEG_D   0x08u
#define SEG_E   0x10u
#define SEG_F   0x20u
#define SEG_G   0x40u
#define SEG_DP  0x80u

/* Segments of one character: digits, letters (upper and lower case where
 * 7 segments can tell them apart), ' ', '-', '_'. Unknown characters are
 * shown as blank. */
uint8_t font_char(char c);

/*
 * Render `s` into `n` digits, left aligned. A '.' sets the decimal point of
 * the digit before it (or takes a digit of its own if there is none), so
 * "12.5" needs three digits. Unused digits are blank. Returns 1 if all of
 * `s` fits, 0 if it was cut.
 */
uint8_t font_render(const char *s, uint8_t *seg, uint8_t n);

#endif /* DISPLAY_FONT_H */
