/*
 * Host tests for the NV record layer (src/nv.c) on a simulated EEPROM.
 * The simulation can stop after a number of byte writes, like a power loss.
 */
#include <stdio.h>
#include <string.h>

#include "eeprom.h"
#include "nv.h"

#define SIM_SIZE 128u

static uint8_t mem[SIM_SIZE];
static long writes_left = -1;       /* -1: no power loss */
static unsigned byte_writes;

void eeprom_read(uint16_t off, void *buf, uint8_t len)
{
    memcpy(buf, &mem[off], len);
}

uint8_t eeprom_read_byte(uint16_t off)
{
    return mem[off];
}

uint8_t eeprom_write(uint16_t off, const void *buf, uint8_t len)
{
    const uint8_t *s = buf;

    if (off >= SIM_SIZE || len > SIM_SIZE - off) {
        return 0;
    }
    while (len--) {
        if (mem[off] != *s) {
            if (writes_left == 0) {
                return 0;
            }
            if (writes_left > 0) {
                writes_left--;
            }
            mem[off] = *s;
            byte_writes++;
        }
        off++;
        s++;
    }
    return 1;
}

static int checks, failures;

#define CHECK(cond) do { \
        checks++; \
        if (!(cond)) { \
            failures++; \
            printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

typedef struct {
    int32_t a;
    uint16_t b;
    uint8_t c[5];
} rec_t;

static const nv_record_t rec = { 10, sizeof(rec_t), 0x42, 0 };

static rec_t make(int32_t a)
{
    rec_t r;

    memset(&r, 0, sizeof r);
    r.a = a;
    r.b = (uint16_t)(a * 3);
    memset(r.c, (int)(a & 0xFF), sizeof r.c);
    return r;
}

static int same(const rec_t *x, const rec_t *y)
{
    return memcmp(x, y, sizeof *x) == 0;
}

static void test_blank(uint8_t fill)
{
    rec_t def = make(-7), got = def;

    memset(mem, fill, sizeof mem);
    CHECK(nv_load(&rec, &got) == 0);
    CHECK(same(&got, &def));                    /* defaults kept */
}

static void test_save_load(void)
{
    rec_t v, got;
    int32_t i;

    memset(mem, 0, sizeof mem);
    v = make(1);
    CHECK(nv_save(&rec, &v));
    CHECK(nv_load(&rec, &got) == 1);
    CHECK(same(&got, &v));

    v = make(2);
    CHECK(nv_save(&rec, &v));
    CHECK(nv_load(&rec, &got) == 2);
    CHECK(same(&got, &v));

    /* Alternating slots across a seq wrap. */
    for (i = 3; i < 600; i++) {
        v = make(i);
        CHECK(nv_save(&rec, &v));
        CHECK(nv_load(&rec, &got) == (i & 1 ? 1 : 2));
        CHECK(same(&got, &v));
    }

    /* Unchanged data writes nothing. */
    byte_writes = 0;
    CHECK(nv_save(&rec, &v));
    CHECK(byte_writes == 0);

    /* Bytes outside the record are untouched. */
    for (i = 0; i < 10; i++) {
        CHECK(mem[i] == 0);
    }
    for (i = 10 + NV_PAIR_SIZE(sizeof(rec_t)); i < (int32_t)SIM_SIZE; i++) {
        CHECK(mem[i] == 0);
    }
}

/* A power loss after any number of byte writes keeps the old or the new
 * value, never something else. */
static void test_power_loss(void)
{
    rec_t old = make(100), new_ = make(201), got;
    long n;
    int saw_old = 0, saw_new = 0;

    for (n = 0; n < 40; n++) {
        memset(mem, 0xFF, sizeof mem);
        writes_left = -1;
        CHECK(nv_save(&rec, &old));
        writes_left = n;
        (void)nv_save(&rec, &new_);
        writes_left = -1;
        got = make(0);
        CHECK(nv_load(&rec, &got) != 0);
        CHECK(same(&got, &old) || same(&got, &new_));
        saw_old |= same(&got, &old);
        saw_new |= same(&got, &new_);
    }
    CHECK(saw_old && saw_new);
}

static void test_corruption(void)
{
    rec_t a = make(5), b = make(6), got;

    memset(mem, 0, sizeof mem);
    CHECK(nv_save(&rec, &a));
    CHECK(nv_save(&rec, &b));
    mem[10 + NV_SLOT_SIZE(sizeof(rec_t)) + 3] ^= 0x10;    /* break slot B */
    CHECK(nv_load(&rec, &got) == 1);
    CHECK(same(&got, &a));

    /* The next save goes to the broken slot and repairs it. */
    CHECK(nv_save(&rec, &b));
    CHECK(nv_load(&rec, &got) == 2);
    CHECK(same(&got, &b));
}

static void test_layout_change(void)
{
    rec_t v = make(9), got = make(0), def = make(0);
    nv_record_t other = rec;

    memset(mem, 0, sizeof mem);
    CHECK(nv_save(&rec, &v));
    other.id = 0x43;                            /* new layout id */
    CHECK(nv_load(&other, &got) == 0);
    CHECK(same(&got, &def));
    other = rec;
    other.len = sizeof(rec_t) - 1;              /* new size */
    CHECK(nv_load(&other, &got) == 0);
}

static void test_single(void)
{
    nv_record_t one = { 20, sizeof(rec_t), 0x44, 1 };
    rec_t a = make(11), b = make(12), got;
    long n;
    int saw_old = 0, saw_none = 0, saw_new = 0;
    int i;

    memset(mem, 0, sizeof mem);
    got = make(0);
    CHECK(nv_load(&one, &got) == 0);
    CHECK(nv_save(&one, &a));
    CHECK(nv_load(&one, &got) == 1 && same(&got, &a));
    CHECK(nv_save(&one, &b));
    CHECK(nv_load(&one, &got) == 1 && same(&got, &b));

    /* Only NV_SLOT_SIZE bytes are used. */
    for (i = 0; i < (int)SIM_SIZE; i++) {
        if (i < 20 || i >= 20 + NV_SLOT_SIZE(sizeof(rec_t))) {
            CHECK(mem[i] == 0);
        }
    }

    /* Unchanged data writes nothing. */
    byte_writes = 0;
    CHECK(nv_save(&one, &b));
    CHECK(byte_writes == 0);

    /* Power loss: old, new or empty, never wrong data. */
    for (n = 0; n < 40; n++) {
        memset(mem, 0xFF, sizeof mem);
        writes_left = -1;
        CHECK(nv_save(&one, &a));
        writes_left = n;
        (void)nv_save(&one, &b);
        writes_left = -1;
        got = make(0);
        if (nv_load(&one, &got)) {
            CHECK(same(&got, &a) || same(&got, &b));
            saw_old |= same(&got, &a);
            saw_new |= same(&got, &b);
        } else {
            saw_none = 1;
        }
    }
    CHECK(saw_old && saw_none && saw_new);
}

int main(void)
{
    test_blank(0x00);
    test_blank(0xFF);
    test_save_load();
    test_power_loss();
    test_corruption();
    test_layout_change();
    test_single();
    printf("test_nv: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
