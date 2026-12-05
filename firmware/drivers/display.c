#include "display.h"
#include "systick.h"
#include "tm1650.h"

/* buf[0..3] upper, buf[4..6] lower, buf[7] LEDs (DISPLAY_POS_x). */
static uint8_t buf[DISPLAY_POSITIONS];
static uint8_t brightness = 4u;
static uint8_t enabled = 1u;
static uint8_t dirty = 1u;
static uint8_t ack;
static uint32_t last_ms;

void display_init(void)
{
    uint8_t i;

    tm1650_init();
    for (i = 0; i < DISPLAY_POSITIONS; i++) {
        buf[i] = 0;
    }
    delay_ms(50);               /* TM1650 power-up */
    dirty = 1u;
    display_poll(millis());
}

/* Control byte: brightness in bits 6..4 (0 = level 8), 8-segment mode,
 * bit 0 = display on. */
static uint8_t control_byte(void)
{
    return (uint8_t)(((brightness & 7u) << 4) | (enabled ? 0x01u : 0x00u));
}

void display_poll(uint32_t now_ms)
{
    uint8_t d;
    uint8_t a;

    if (!dirty && (uint32_t)(now_ms - last_ms) < DISPLAY_REFRESH_MS) {
        return;
    }
    dirty = 0;
    last_ms = now_ms;

    a = tm1650_write(TM1650_CMD_CONTROL, control_byte(), control_byte());
    for (d = 0; d < 4u; d++) {
        /* Chip A: lower display digits 0..2, LEDs on its digit 4. */
        a &= tm1650_write((uint8_t)(TM1650_CMD_DIGIT0 + 2u * d),
                          buf[DISPLAY_POS_LOWER + d], buf[d]);
    }
    ack = a;
}

uint8_t display_upper(const char *s)
{
    dirty = 1u;
    return font_render(s, &buf[0], DISPLAY_UPPER_DIGITS);
}

uint8_t display_lower(const char *s)
{
    dirty = 1u;
    return font_render(s, &buf[DISPLAY_POS_LOWER], DISPLAY_LOWER_DIGITS);
}

void display_leds(uint8_t leds)
{
    display_set_raw(DISPLAY_POS_LEDS, leds);
}

void display_set_raw(uint8_t pos, uint8_t segments)
{
    if (pos < DISPLAY_POSITIONS) {
        buf[pos] = segments;
        dirty = 1u;
    }
}

void display_test(void)
{
    uint8_t i;

    for (i = 0; i < DISPLAY_POSITIONS; i++) {
        buf[i] = 0xFFu;
    }
    dirty = 1u;
}

void display_brightness(uint8_t level)
{
    if (level < DISPLAY_BRIGHTNESS_MIN) {
        level = DISPLAY_BRIGHTNESS_MIN;
    } else if (level > DISPLAY_BRIGHTNESS_MAX) {
        level = DISPLAY_BRIGHTNESS_MAX;
    }
    brightness = level;
    dirty = 1u;
}

uint8_t display_get_brightness(void)
{
    return brightness;
}

void display_enable(uint8_t on)
{
    enabled = on ? 1u : 0u;
    dirty = 1u;
}

uint8_t display_ack(void)
{
    return ack;
}
