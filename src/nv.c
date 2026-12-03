#include "eeprom.h"
#include "nv.h"

/* The record being worked on. SDCC makes much smaller code from static
 * variables than from accesses through a structure pointer. */
static uint16_t rec_off;
static uint8_t rec_len;
static uint8_t rec_id;
static uint8_t rec_single;

static void select(const nv_record_t *r)
{
    rec_off = r->off;
    rec_len = r->len;
    rec_id = r->id;
    rec_single = r->single;
}

static uint16_t slot_off(uint8_t which)
{
    return (which == 2u) ? rec_off + NV_SLOT_SIZE(rec_len) : rec_off;
}

/* CRC-8, polynomial 0x07, MSB first. */
static uint8_t crc8(uint8_t crc, uint8_t b)
{
    uint8_t i;

    crc ^= b;
    for (i = 0; i < 8u; i++) {
        crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u) : (uint8_t)(crc << 1);
    }
    return crc;
}

/* CRC over len, seq and the payload as stored in the slot. */
static uint8_t slot_crc(uint16_t slot, uint8_t seq)
{
    uint8_t crc = crc8(crc8(rec_id, rec_len), seq);
    uint8_t i;

    for (i = 0; i < rec_len; i++) {
        crc = crc8(crc, eeprom_read_byte(slot + i));
    }
    return crc;
}

static uint8_t slot_valid(uint16_t slot, uint8_t *seq)
{
    *seq = eeprom_read_byte(slot + rec_len);
    return slot_crc(slot, *seq) == eeprom_read_byte(slot + rec_len + 1u);
}

/* Newest valid slot: 0 none, 1 A, 2 B. */
static uint8_t newest(uint8_t *seq)
{
    uint8_t seq_a, seq_b;
    uint8_t ok_a = slot_valid(slot_off(1), &seq_a);
    uint8_t ok_b;

    if (rec_single) {
        *seq = seq_a;
        return ok_a;
    }
    ok_b = slot_valid(slot_off(2), &seq_b);

    /* With both valid, B is newer if it is ahead of A by 1..127. */
    if (ok_b && (!ok_a || (uint8_t)(seq_b - seq_a - 1u) < 127u)) {
        *seq = seq_b;
        return 2;
    }
    *seq = seq_a;
    return ok_a;
}

uint8_t nv_load(const nv_record_t *r, void *data)
{
    uint8_t seq;
    uint8_t which;

    select(r);
    which = newest(&seq);
    if (which) {
        eeprom_read(slot_off(which), data, rec_len);
    }
    return which;
}

uint8_t nv_save(const nv_record_t *r, const void *data)
{
    const uint8_t *d = (const uint8_t *)data;
    uint8_t seq;
    uint8_t which;
    uint16_t slot;
    uint8_t tail[2];
    uint8_t i;

    select(r);
    which = newest(&seq);
    if (which) {
        slot = slot_off(which);
        for (i = 0; i < rec_len; i++) {
            if (eeprom_read_byte(slot + i) != d[i]) {
                break;
            }
        }
        if (i == rec_len) {
            return 1;                               /* nothing changed */
        }
        seq++;
    } else {
        seq = 0;
    }
    slot = slot_off((which == 1u && !rec_single) ? 2u : 1u);

    /* Payload first, then seq and crc, so a torn write never verifies. */
    if (!eeprom_write(slot, data, rec_len)) {
        return 0;
    }
    tail[0] = seq;
    tail[1] = slot_crc(slot, seq);
    return eeprom_write(slot + rec_len, tail, 2);
}
