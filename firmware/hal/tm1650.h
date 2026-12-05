#ifndef TM1650_H
#define TM1650_H

#include <stdint.h>

/*
 * Two TM1650 LED drivers on one bit-banged 2-wire bus (see docs/PINOUTMAP.md):
 *
 *   PC5  SCL, shared, always driven by the MCU (push-pull)
 *   PC6  SDA of chip A: lower display (3 digits) and the LEDs
 *   PC7  SDA of chip B: upper display (4 digits)
 *
 * Both chips receive their frame in parallel: the same command byte, then
 * one data byte each. The bus is not real I2C: the first byte is a command
 * (0x48 display control, 0x68/0x6A/0x6C/0x6E digit 1..4), MSB first, and
 * each byte is followed by an ACK clock.
 *
 * The SDA lines are open-drain and need the external pull-ups on the board.
 */
#define TM1650_CMD_CONTROL  0x48u
#define TM1650_CMD_DIGIT0   0x68u   /* digit n: TM1650_CMD_DIGIT0 + 2 * n */

/* Bits of the result of tm1650_write(): chip that acknowledged both bytes. */
#define TM1650_ACK_A  0x01u
#define TM1650_ACK_B  0x02u

void tm1650_init(void);
/* Send `cmd` to both chips, then `data_a` to chip A and `data_b` to chip B.
 * Returns the TM1650_ACK_x bits of the chips that answered and whose SDA
 * line went back high after the stop condition. */
uint8_t tm1650_write(uint8_t cmd, uint8_t data_a, uint8_t data_b);

#endif /* TM1650_H */
