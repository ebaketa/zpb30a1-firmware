#ifndef NV_H
#define NV_H

#include <stdint.h>

/*
 * Non-volatile records in the data EEPROM.
 *
 * A record is a fixed-size structure kept in two slots, A and B:
 *
 *   [payload: len bytes][seq][crc]       NV_SLOT_SIZE(len) bytes per slot
 *
 * seq counts saves (8 bit, wraps). crc is a CRC-8 over len, seq and the
 * payload, seeded with the record id, so a record written with another id
 * or size does not verify. nv_load() takes the valid slot with the newer seq.
 * nv_save() writes the other slot, so a power loss during a save leaves the
 * previous copy intact. Saving unchanged data writes nothing.
 *
 * Change the id when the layout of a record changes: old data then fails
 * the check and the firmware falls back to defaults.
 *
 * A record with `single` set has slot A only (NV_SLOT_SIZE bytes). It
 * uses half the space, but a power loss during a save leaves no valid
 * copy: the record then reads as empty. Meant for *SAV memories.
 */
#define NV_SLOT_SIZE(len)  ((uint8_t)((len) + 2u))
#define NV_PAIR_SIZE(len)  ((uint8_t)(2u * NV_SLOT_SIZE(len)))

typedef struct {
    uint16_t off;       /* EEPROM offset of slot A; slot B follows it */
    uint8_t len;        /* payload size */
    uint8_t id;         /* layout id, seeds the CRC */
    uint8_t single;     /* 1 = one slot only, no power-loss protection */
} nv_record_t;

/* Returns the slot read (1 = A, 2 = B), or 0 if neither slot is valid;
 * `data` is then left unchanged, so it can hold the defaults. */
uint8_t nv_load(const nv_record_t *r, void *data);

/* Returns 1 on success, 0 on an EEPROM write error. */
uint8_t nv_save(const nv_record_t *r, const void *data);

#endif /* NV_H */
