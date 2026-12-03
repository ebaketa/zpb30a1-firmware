#include "nv.h"
#include "scpi_battery.h"
#include "store.h"

/* Record ids: change when a payload format changes. */
#define ID_CAL       0xC1u
#define ID_SETTINGS  0x51u
#define ID_SLOT      0x5Au      /* + slot number */

#if BATT_TIME_MAX_S > 0xFFFFFFUL || BATT_CAPACITY_MAX_MAH > 0xFFFFFFUL \
    || BATT_ENERGY_MAX_MWH > 0xFFFFFFUL
#  error "Battery test limits do not fit 24 bits"
#endif

/* ---- Byte packing (little endian) --------------------------------------- */

static uint8_t *put16(uint8_t *b, uint16_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
    return b + 2;
}

static uint8_t *put24(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
    b[2] = (uint8_t)(v >> 16);
    return b + 3;
}

static uint16_t get16(const uint8_t *b)
{
    return (uint16_t)(b[0] | ((uint16_t)b[1] << 8));
}

static uint32_t get24(const uint8_t *b)
{
    return b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16);
}

/*
 * Settings payload:
 *   0      flags: bit 0 mode, bit 1 beep, bits 4..6 brightness - 1
 *   1, 3   load_ma, alarm_mv
 *   5, 7   bt.current_ma, bt.cutoff_mv
 *   9..17  bt.limit_s, bt.limit_mah, bt.limit_mwh (24 bit each)
 */
void store_pack_settings(const settings_t *s, uint8_t *b)
{
    uint8_t bright = (uint8_t)((s->brightness - 1u) & 7u);

    b[0] = (uint8_t)((s->mode & 1u) | (s->beep ? 2u : 0u) | (bright << 4));
    b = put16(b + 1, s->load_ma);
    b = put16(b, s->alarm_mv);
    b = put16(b, s->bt.current_ma);
    b = put16(b, s->bt.cutoff_mv);
    b = put24(b, s->bt.limit_s);
    b = put24(b, s->bt.limit_mah);
    (void)put24(b, s->bt.limit_mwh);
}

void store_unpack_settings(const uint8_t *b, settings_t *s)
{
    s->mode = b[0] & 1u;
    s->beep = (b[0] >> 1) & 1u;
    s->brightness = (uint8_t)(((b[0] >> 4) & 7u) + 1u);
    s->load_ma = get16(b + 1);
    s->alarm_mv = get16(b + 3);
    s->bt.current_ma = get16(b + 5);
    s->bt.cutoff_mv = get16(b + 7);
    s->bt.limit_s = get24(b + 9);
    s->bt.limit_mah = get24(b + 12);
    s->bt.limit_mwh = get24(b + 15);
}

/* Calibration payload: per channel gain, offset (16 bit each). */
void store_pack_cal(const cal_t *c, uint8_t *b)
{
    uint8_t i;

    for (i = 0; i < CAL_CHANNELS; i++) {
        b = put16(b, c->ch[i].gain);
        b = put16(b, (uint16_t)c->ch[i].offset);
    }
}

void store_unpack_cal(const uint8_t *b, cal_t *c)
{
    uint8_t i;

    for (i = 0; i < CAL_CHANNELS; i++, b += 4) {
        c->ch[i].gain = get16(b);
        c->ch[i].offset = (int16_t)get16(b + 2);
    }
}

/* ---- Records ------------------------------------------------------------ */

static uint8_t buf[STORE_SETTINGS_LEN];     /* the larger payload */

static const nv_record_t rec_cal = {
    STORE_CAL_OFF, STORE_CAL_LEN, ID_CAL, 0
};
static const nv_record_t rec_settings = {
    STORE_SETTINGS_OFF, STORE_SETTINGS_LEN, ID_SETTINGS, 0
};

uint8_t store_cal_load(cal_t *c)
{
    if (!nv_load(&rec_cal, buf)) {
        return 0;
    }
    store_unpack_cal(buf, c);
    return 1;
}

uint8_t store_cal_save(const cal_t *c)
{
    store_pack_cal(c, buf);
    return nv_save(&rec_cal, buf);
}

void store_settings_defaults(settings_t *s)
{
    s->mode = STORE_MODE_LOAD;
    s->beep = 1;
    s->brightness = 4;
    s->load_ma = 1000;
    s->alarm_mv = 0;
    s->bt.current_ma = BATT_DEFAULT_CURRENT_MA;
    s->bt.cutoff_mv = BATT_DEFAULT_CUTOFF_MV;
    s->bt.limit_s = 0;
    s->bt.limit_mah = 0;
    s->bt.limit_mwh = 0;
}

static uint8_t load_settings(const nv_record_t *r, settings_t *s)
{
    if (!nv_load(r, buf)) {
        return 0;
    }
    store_unpack_settings(buf, s);
    return 1;
}

uint8_t store_settings_load(settings_t *s)
{
    return load_settings(&rec_settings, s);
}

uint8_t store_settings_save(const settings_t *s)
{
    store_pack_settings(s, buf);
    return nv_save(&rec_settings, buf);
}

uint8_t store_slots(void)
{
    return STORE_SLOTS;
}

static void slot_record(uint8_t n, nv_record_t *r)
{
    r->off = (uint16_t)(STORE_SLOTS_OFF + (uint16_t)(n - 1u) * STORE_SLOT_SIZE);
    r->len = STORE_SETTINGS_LEN;
    r->id = (uint8_t)(ID_SLOT + n);
    r->single = 1;
}

uint8_t store_slot_save(uint8_t n, const settings_t *s)
{
    nv_record_t r;

    if (n < 1u || n > STORE_SLOTS) {
        return 0;
    }
    slot_record(n, &r);
    store_pack_settings(s, buf);
    return nv_save(&r, buf);
}

uint8_t store_slot_recall(uint8_t n, settings_t *s)
{
    nv_record_t r;

    if (n < 1u || n > STORE_SLOTS) {
        return 0;
    }
    slot_record(n, &r);
    return load_settings(&r, s);
}
