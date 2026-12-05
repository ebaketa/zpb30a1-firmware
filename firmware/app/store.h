#ifndef STORE_H
#define STORE_H

#include <stdint.h>
#include "battest.h"

/*
 * Data EEPROM layout (hardware independent; host tests set EEPROM_SIZE).
 *
 * Everything must fit the 128 B of the STM8S005K6:
 *
 *   offset  size  content
 *        0    36  calibration, 16 B payload, two slots (power-loss safe)
 *       36    40  settings, 18 B payload, two slots (power-loss safe)
 *       76  20*N  *SAV memories 1..N, 18 B payload, one slot each
 *    (end)    12  reserved for the DIAG:EEPROM:TEST record
 *
 * N = 2 with 128 B and STORE_SLOTS_MAX with 1 KB. A power loss during *SAV
 * can leave that memory empty (CRC fails), never with wrong data.
 *
 * The payloads are packed byte by byte, little endian, so the format does
 * not depend on the compiler (SDCC on STM8 is big endian, gcc on the PC is
 * not). The record ids below must change whenever a payload format
 * changes; old data then reads as missing and the defaults apply.
 */
#ifndef EEPROM_SIZE
#  include "platform.h"
#endif

#define STORE_CAL_LEN        16u
#define STORE_SETTINGS_LEN   18u

#define STORE_CAL_OFF        0u
#define STORE_SETTINGS_OFF   (STORE_CAL_OFF + 2u * (STORE_CAL_LEN + 2u))
#define STORE_SLOTS_OFF      (STORE_SETTINGS_OFF + 2u * (STORE_SETTINGS_LEN + 2u))
#define STORE_SLOT_SIZE      (STORE_SETTINGS_LEN + 2u)
#define STORE_RESERVED       12u            /* NV_PAIR_SIZE(4): DIAG test */
#define STORE_SLOTS_MAX      9u

#define STORE_SLOTS_FIT \
    ((EEPROM_SIZE - STORE_SLOTS_OFF - STORE_RESERVED) / STORE_SLOT_SIZE)
#define STORE_SLOTS \
    (STORE_SLOTS_FIT < STORE_SLOTS_MAX ? STORE_SLOTS_FIT : STORE_SLOTS_MAX)

#if EEPROM_SIZE < STORE_SLOTS_OFF + STORE_SLOT_SIZE + STORE_RESERVED
#  error "EEPROM too small for the layout"
#endif

/* ---- Calibration -------------------------------------------------------- */

/*
 * One linear correction per channel. The meaning of gain and offset (fixed
 * point format, direction) is defined with the measurement code in Phase 3;
 * here they are only stored.
 */
enum {
    CAL_V_LOAD = 0,         /* load terminals, AIN1 */
    CAL_V_SENSE,            /* sense input, AIN2 */
    CAL_I_SET,              /* current set point -> PWM */
    CAL_V_SUPPLY,           /* 12 V supply, AIN3 */
    CAL_CHANNELS
};

typedef struct {
    uint16_t gain;
    int16_t offset;
} cal_entry_t;

typedef struct {
    cal_entry_t ch[CAL_CHANNELS];
} cal_t;

/* Returns 1 if a valid calibration was read; otherwise `c` is unchanged. */
uint8_t store_cal_load(cal_t *c);
uint8_t store_cal_save(const cal_t *c);

/* ---- Settings and *SAV memories ----------------------------------------- */

#define STORE_MODE_LOAD     0u      /* Fun1: electronic load */
#define STORE_MODE_BATTERY  1u      /* Fun2: battery test */

typedef struct {
    uint8_t mode;           /* STORE_MODE_x */
    uint8_t beep;           /* 0 = off */
    uint8_t brightness;     /* 1..8 */
    uint16_t load_ma;       /* Fun1 current */
    uint16_t alarm_mv;      /* Fun1 low-voltage alarm, 0 = off */
    bt_config_t bt;         /* Fun2; limits are stored in 24 bits */
} settings_t;

void store_settings_defaults(settings_t *s);

/* Returns 1 if valid settings were read; otherwise `s` is unchanged. */
uint8_t store_settings_load(settings_t *s);
uint8_t store_settings_save(const settings_t *s);

/* *SAV / *RCL memories 1..store_slots(). Recall returns 0 for an empty or
 * invalid memory (and for a bad number), leaving `s` unchanged. */
uint8_t store_slots(void);
uint8_t store_slot_save(uint8_t n, const settings_t *s);
uint8_t store_slot_recall(uint8_t n, settings_t *s);

/* Packing, exposed for the host tests. */
void store_pack_settings(const settings_t *s, uint8_t *b);
void store_unpack_settings(const uint8_t *b, settings_t *s);
void store_pack_cal(const cal_t *c, uint8_t *b);
void store_unpack_cal(const uint8_t *b, cal_t *c);

#endif /* STORE_H */
