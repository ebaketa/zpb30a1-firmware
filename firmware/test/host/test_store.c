/*
 * Host tests for the EEPROM layout (src/store.c) on a simulated EEPROM of
 * EEPROM_SIZE bytes (built for 128 B and 1 KB by the Makefile).
 */
#include <stdio.h>
#include <string.h>

#include "eeprom.h"
#include "nv.h"
#include "store.h"

static uint8_t mem[EEPROM_SIZE];
static unsigned writes_to[EEPROM_SIZE];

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

    if (off >= EEPROM_SIZE || len > EEPROM_SIZE - off) {
        return 0;
    }
    while (len--) {
        if (mem[off] != *s) {
            mem[off] = *s;
            writes_to[off]++;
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

static int same_settings(const settings_t *a, const settings_t *b)
{
    return a->mode == b->mode && a->beep == b->beep
        && a->brightness == b->brightness && a->load_ma == b->load_ma
        && a->alarm_mv == b->alarm_mv
        && a->bt.current_ma == b->bt.current_ma
        && a->bt.cutoff_mv == b->bt.cutoff_mv
        && a->bt.limit_s == b->bt.limit_s
        && a->bt.limit_mah == b->bt.limit_mah
        && a->bt.limit_mwh == b->bt.limit_mwh;
}

static settings_t sample(uint32_t k)
{
    settings_t s;

    s.mode = (uint8_t)(k & 1u);
    s.beep = (uint8_t)((k >> 1) & 1u);
    s.brightness = (uint8_t)(1u + k % 8u);
    s.load_ma = (uint16_t)(200u + k * 37u);
    s.alarm_mv = (uint16_t)(k * 101u);
    s.bt.current_ma = (uint16_t)(100u + k * 53u);
    s.bt.cutoff_mv = (uint16_t)(500u + k * 211u);
    s.bt.limit_s = 8640000UL - k;
    s.bt.limit_mah = 999999UL - k * 3u;
    s.bt.limit_mwh = 9999999UL - k * 7u;
    return s;
}

static void test_layout(void)
{
    /* Fixed offsets; changing them loses stored data. */
    CHECK(STORE_CAL_OFF == 0);
    CHECK(STORE_SETTINGS_OFF == 36);
    CHECK(STORE_SLOTS_OFF == 76);
    CHECK(STORE_SLOT_SIZE == 20);
    CHECK(STORE_SLOTS_OFF + STORE_SLOTS * STORE_SLOT_SIZE + STORE_RESERVED
          <= EEPROM_SIZE);
#if EEPROM_SIZE == 128
    CHECK(store_slots() == 2);
#else
    CHECK(store_slots() == STORE_SLOTS_MAX);
#endif
}

static void test_pack(void)
{
    settings_t s = sample(5), t;
    uint8_t b[STORE_SETTINGS_LEN];
    cal_t c, d;
    uint8_t cb[STORE_CAL_LEN];
    uint8_t i;

    /* Exact byte format (little endian). */
    s.mode = 1;
    s.beep = 1;
    s.brightness = 8;
    s.load_ma = 0x1234;
    s.bt.limit_s = 0x00ABCDEFUL;
    store_pack_settings(&s, b);
    CHECK(b[0] == (1u | 2u | (7u << 4)));
    CHECK(b[1] == 0x34 && b[2] == 0x12);
    CHECK(b[9] == 0xEF && b[10] == 0xCD && b[11] == 0xAB);
    store_unpack_settings(b, &t);
    CHECK(same_settings(&s, &t));

    /* Round trip over the ranges. */
    for (i = 0; i < 40; i++) {
        s = sample(i);
        store_pack_settings(&s, b);
        memset(&t, 0, sizeof t);
        store_unpack_settings(b, &t);
        CHECK(same_settings(&s, &t));
    }

    for (i = 0; i < CAL_CHANNELS; i++) {
        c.ch[i].gain = (uint16_t)(60000u + i);
        c.ch[i].offset = (int16_t)(-30000 + i * 1000);
    }
    store_pack_cal(&c, cb);
    CHECK(cb[0] == (uint8_t)60000u && cb[1] == (uint8_t)(60000u >> 8));
    store_unpack_cal(cb, &d);
    CHECK(memcmp(&c, &d, sizeof c) == 0);
}

static void test_records(void)
{
    settings_t s, t, def;
    cal_t c, d;
    uint8_t n;
    uint16_t i;

    memset(mem, 0xFF, sizeof mem);
    store_settings_defaults(&def);
    CHECK(def.brightness >= 1 && def.brightness <= 8);
    t = def;
    CHECK(!store_settings_load(&t));
    CHECK(same_settings(&t, &def));                 /* unchanged */

    s = sample(3);
    CHECK(store_settings_save(&s));
    CHECK(store_settings_load(&t) && same_settings(&s, &t));

    memset(&c, 0, sizeof c);
    c.ch[CAL_I_SET].gain = 12345;
    c.ch[CAL_I_SET].offset = -17;
    CHECK(store_cal_save(&c));
    CHECK(store_cal_load(&d) && memcmp(&c, &d, sizeof c) == 0);
    CHECK(store_settings_load(&t) && same_settings(&s, &t));   /* not hit */

    /* Memories: independent, empty until saved, bad numbers refused. */
    t = def;
    CHECK(!store_slot_recall(1, &t) && same_settings(&t, &def));
    CHECK(!store_slot_save(0, &s));
    CHECK(!store_slot_save((uint8_t)(store_slots() + 1u), &s));
    CHECK(!store_slot_recall(0, &t));
    for (n = 1; n <= store_slots(); n++) {
        s = sample(10u + n);
        CHECK(store_slot_save(n, &s));
    }
    for (n = 1; n <= store_slots(); n++) {
        s = sample(10u + n);
        CHECK(store_slot_recall(n, &t) && same_settings(&s, &t));
    }
    s = sample(3);
    CHECK(store_settings_load(&t) && same_settings(&s, &t));
    CHECK(store_cal_load(&d) && memcmp(&c, &d, sizeof c) == 0);

    /* Nothing was written into the reserved area. */
    for (i = EEPROM_SIZE - STORE_RESERVED; i < EEPROM_SIZE; i++) {
        CHECK(writes_to[i] == 0);
    }

    /* A memory saved in one slot does not verify in another (id per slot). */
    memcpy(&mem[STORE_SLOTS_OFF + STORE_SLOT_SIZE],
           &mem[STORE_SLOTS_OFF], STORE_SLOT_SIZE);
    t = def;
    CHECK(!store_slot_recall(2, &t) && same_settings(&t, &def));
}

int main(void)
{
    test_layout();
    test_pack();
    test_records();
    printf("test_store (EEPROM %u B): %d checks, %d failures\n",
           (unsigned)EEPROM_SIZE, checks, failures);
    return failures ? 1 : 0;
}
