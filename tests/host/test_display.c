/*
 * Host tests for the 7-segment font (src/display_font.c).
 */
#include <stdio.h>
#include <string.h>

#include "display_font.h"

static int failures;

#define CHECK(cond) do { \
        if (!(cond)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++; \
        } \
    } while (0)

static int render_is(const char *s, uint8_t n, uint8_t fits, const uint8_t *exp)
{
    uint8_t seg[8];

    memset(seg, 0xAA, sizeof(seg));
    if (font_render(s, seg, n) != fits) {
        return 0;
    }
    return memcmp(seg, exp, n) == 0 && seg[n] == 0xAA;  /* no overrun */
}

int main(void)
{
    static const uint8_t r1[] = { 0x06, 0x5B | SEG_DP, 0x6D, 0x00 };
    static const uint8_t r2[] = { SEG_DP, 0x3F | SEG_DP, 0x06 };
    static const uint8_t r3[] = { 0x06 | SEG_DP, SEG_DP, 0x5B };
    static const uint8_t r4[] = { 0x06, 0x5B, 0x4F };
    static const uint8_t r5[] = { 0x79, 0x50, 0x50 };
    static const uint8_t r6[] = { 0x3F | SEG_DP, 0x3F | SEG_DP, 0x06, 0x00 };
    static const uint8_t r7[] = { 0x00, 0x00, 0x00, 0x00 };
    static const uint8_t r8[] = { 0x06, 0x5B, 0x4F | SEG_DP };

    /* Digits and the segment order of the other firmwares. */
    CHECK(font_char('0') == 0x3F);
    CHECK(font_char('8') == 0x7F);
    CHECK(font_char('-') == SEG_G);
    CHECK(font_char(' ') == 0);
    CHECK(font_char('?') == 0);
    CHECK(font_char('E') == 0x79 && font_char('e') == 0x79);
    CHECK(font_char('O') == 0x3F && font_char('o') == 0x5C);
    CHECK(font_char('U') == 0x3E && font_char('u') == 0x1C);
    CHECK(font_char('b') == font_char('B'));

    CHECK(render_is("12.5", 4, 1, r1));         /* dot joins the 2 */
    CHECK(render_is(".0.1", 3, 1, r2));         /* leading dot: own digit */
    CHECK(render_is("1..2", 3, 1, r3));         /* second dot: own digit */
    CHECK(render_is("1234", 3, 0, r4));         /* cut */
    CHECK(render_is("Err", 3, 1, r5));
    CHECK(render_is("0.0.1", 4, 1, r6));        /* firmware version */
    CHECK(render_is("", 4, 1, r7));
    CHECK(render_is("123.", 3, 1, r8));         /* trailing dot still fits */

    if (failures) {
        printf("test_display: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_display: all tests passed\n");
    return 0;
}
