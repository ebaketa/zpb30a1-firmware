#ifndef BATTEST_H
#define BATTEST_H

#include <stdint.h>
#include "counters.h"

/*
 * Battery capacity test (Fun2), hardware independent and tested on the PC.
 *
 *   IDLE --start--> RUNNING --pause--> PAUSED --resume--> RUNNING
 *   RUNNING/PAUSED --cut-off, stop or fault--> DONE --reset--> IDLE
 *
 * The test discharges at a constant current and counts Ah, Wh and time
 * while RUNNING. It ends when the battery voltage stays below the cut-off
 * voltage for BT_CUTOFF_DELAY_MS, or when an optional limit (time, Ah, Wh)
 * is reached. The results stay until bt_reset().
 *
 * The module only decides; the caller switches the load on while
 * bt_load_on() is true and feeds measurements to bt_update(). Protections
 * are not part of it: on any protection trip the caller calls bt_fault().
 * Nothing here is stored, so a test never resumes after a power loss.
 */

/* The voltage must stay below the cut-off this long (noise, load steps). */
#define BT_CUTOFF_DELAY_MS  1000u

typedef enum {
    BT_IDLE = 0,
    BT_RUNNING,
    BT_PAUSED,
    BT_DONE
} bt_state_t;

typedef enum {
    BT_END_NONE = 0,
    BT_END_VOLTAGE,         /* cut-off voltage reached */
    BT_END_TIME,
    BT_END_CAPACITY,        /* Ah limit */
    BT_END_ENERGY,          /* Wh limit */
    BT_END_STOPPED,         /* stopped by the user, results kept */
    BT_END_FAULT            /* stopped by a protection */
} bt_end_t;

typedef enum {
    BT_OK = 0,
    BT_ERR_STATE,           /* not allowed in this state */
    BT_ERR_CONFIG,          /* current or cut-off voltage is 0 */
    BT_ERR_VOLTAGE_LOW      /* battery at or below the cut-off (or absent) */
} bt_err_t;

typedef struct {
    uint16_t current_ma;    /* discharge current, may change while running */
    uint16_t cutoff_mv;     /* required; may change while not running */
    uint32_t limit_s;       /* 0 = no limit */
    uint32_t limit_mah;     /* 0 = no limit */
    uint32_t limit_mwh;     /* 0 = no limit */
} bt_config_t;

typedef struct {
    bt_config_t cfg;
    counters_t cnt;
    bt_state_t state;
    bt_end_t end;
    uint16_t low_ms;        /* time below the cut-off voltage */
} bt_t;

void bt_init(bt_t *b);

/* IDLE -> RUNNING; clears the counters. Needs v_mv above the cut-off. */
bt_err_t bt_start(bt_t *b, uint16_t v_mv);
/* RUNNING -> PAUSED: load off, counters and time stop. */
bt_err_t bt_pause(bt_t *b);
/* PAUSED -> RUNNING. Needs v_mv above the cut-off. */
bt_err_t bt_resume(bt_t *b, uint16_t v_mv);
/* RUNNING or PAUSED -> DONE (BT_END_STOPPED), results kept. */
bt_err_t bt_stop(bt_t *b);
/* Any state -> IDLE, counters cleared. */
void bt_reset(bt_t *b);
/* RUNNING or PAUSED -> DONE (BT_END_FAULT); ignored otherwise. */
void bt_fault(bt_t *b);

/*
 * Call regularly (e.g. every 100 ms) with the battery voltage, the actual
 * discharge current and the time since the last call. Only counts while
 * RUNNING. Returns 1 if the test ended in this call.
 */
uint8_t bt_update(bt_t *b, uint16_t v_mv, uint16_t i_ma, uint16_t dt_ms);

/* 1 while the load must be on (RUNNING). */
uint8_t bt_load_on(const bt_t *b);

#endif /* BATTEST_H */
