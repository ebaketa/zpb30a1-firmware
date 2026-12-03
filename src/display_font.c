#include "display_font.h"

static const uint8_t font_digits[10] = {
    0x3Fu, 0x06u, 0x5Bu, 0x4Fu, 0x66u, 0x6Du, 0x7Du, 0x07u, 0x7Fu, 0x6Fu
};

/* A..Z, the closest 7-segment shapes. Some letters (K, M, V, W, X) only
 * approximate; avoid them in user-visible text. */
static const uint8_t font_letters[26] = {
    0x77u, /* A */  0x7Cu, /* b */  0x39u, /* C */  0x5Eu, /* d */
    0x79u, /* E */  0x71u, /* F */  0x3Du, /* G */  0x76u, /* H */
    0x30u, /* I */  0x1Eu, /* J */  0x75u, /* K */  0x38u, /* L */
    0x37u, /* M */  0x54u, /* n */  0x3Fu, /* O */  0x73u, /* P */
    0x67u, /* q */  0x50u, /* r */  0x6Du, /* S */  0x78u, /* t */
    0x3Eu, /* U */  0x3Eu, /* V */  0x7Eu, /* W */  0x76u, /* X */
    0x6Eu, /* y */  0x5Bu, /* Z */
};

uint8_t font_char(char c)
{
    if (c >= '0' && c <= '9') {
        return font_digits[c - '0'];
    }
    switch (c) {                    /* lower case shapes that differ */
    case 'c': return 0x58u;
    case 'h': return 0x74u;
    case 'i': return 0x10u;
    case 'o': return 0x5Cu;
    case 'u': return 0x1Cu;
    case '-': return SEG_G;
    case '_': return SEG_D;
    default: break;
    }
    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    if (c >= 'A' && c <= 'Z') {
        return font_letters[c - 'A'];
    }
    return 0;
}

uint8_t font_render(const char *s, uint8_t *seg, uint8_t n)
{
    uint8_t i = 0;

    for (; *s; s++) {
        if (*s == '.' && i > 0 && !(seg[i - 1u] & SEG_DP)) {
            seg[i - 1u] |= SEG_DP;
            continue;
        }
        if (i == n) {
            return 0;
        }
        seg[i++] = (*s == '.') ? SEG_DP : font_char(*s);
    }
    while (i < n) {
        seg[i++] = 0;
    }
    return 1;
}
