#ifndef UI_H
#define UI_H

#include <stdint.h>
#include "battest.h"
#include "store.h"

/*
 * Front panel user interface (hardware independent, tested on the PC).
 *
 * The UI reads encoder steps, button events and measurements, edits the
 * settings and drives the battery test, and renders the two displays and
 * the LEDs into segment bytes. It touches no hardware: the device glue
 * switches the load, beeps, clears protection faults and saves the
 * settings from the request fields below.
 *
 * Controls (as in the stock firmware where it makes sense, see README):
 *   encoder turn         change the selected value (or the menu item)
 *   encoder press        select the next field / digit:
 *                        current 0.1 A -> 0.01 A -> voltage 1 V -> 0.1 V
 *   encoder long press   setup menu (only while nothing runs)
 *   Run                  Fun1: load on / off
 *                        Fun2: start, pause / resume; on a finished test
 *                        first silence the alarm, then clear the results
 *   Run long             Fun2: cancel the test and clear the results
 *   any press on a fault clear the fault if its cause is gone
 *
 * The voltage field is the low-voltage alarm in Fun1 (0 = off) and the
 * cut-off voltage in Fun2. While the voltage field is selected the upper
 * display shows the set value, otherwise the measured voltage. While a
 * load or test runs only the current can be changed (as in the stock
 * firmware); in a paused test both can.
 */

/* Requests to the device glue (ui_t.beep). */
#define UI_BEEP_NONE    0u
#define UI_BEEP_KEY     1u      /* button accepted */
#define UI_BEEP_ERROR   2u      /* refused, or a new fault */
#define UI_BEEP_ALARM   3u      /* repeated while an alarm is active */

/* Edit fields (ui_t.field). */
#define UI_F_CUR_COARSE 0u      /* 0.1 A */
#define UI_F_CUR_FINE   1u      /* 0.01 A */
#define UI_F_VOLT_COARSE 2u     /* 1 V */
#define UI_F_VOLT_FINE  3u      /* 0.1 V */

/* Setup menu items (ui_t.menu, 0 = closed). */
#define UI_MENU_MODE    1u
#define UI_MENU_BEEP    2u
#define UI_MENU_BRIGHT  3u
#define UI_MENU_ITEMS   3u

#define UI_SAVE_DELAY_MS    5000u   /* settings saved after no change */
#define UI_MSG_MS           2000u   /* temporary message */
#define UI_VIEW_MS          2000u   /* Fun2: V / Ah / Wh rotation */
#define UI_ALARM_MS         1000u   /* alarm beep period */
#define UI_BLINK_HOLD_MS    1000u   /* no digit blink right after an edit */
#define UI_EDIT_SHOW_MS     5000u   /* after the last encoder use: no blink,
                                       field back to 0.1 A */

/* Limits of the front panel settings. */
#define UI_CURRENT_MIN_MA   100u
#define UI_CURRENT_MAX_MA   10000u
#define UI_ALARM_MAX_MV     29900u      /* Fun1 alarm, 0 = off */
#define UI_CUTOFF_MIN_MV    500u
#define UI_CUTOFF_MAX_MV    29000u

typedef struct {
    uint16_t v_mv;          /* measured input voltage */
    uint16_t i_ma;          /* actual current (0 with the load off) */
    uint8_t load_on;        /* the load is switched on (also by DIAG:LOAD) */
    uint8_t faults;         /* latched protection faults (protect.h) */
} ui_meas_t;

typedef struct {
    settings_t *set;        /* live settings (mode, beep, Fun1 values) */
    bt_t *bt;               /* battery test; its cfg holds the Fun2 values */

    /* State. */
    uint8_t load_on;        /* Fun1 load requested on */
    uint8_t field;
    uint8_t menu;
    uint8_t alarm_ack;      /* finished test: alarm silenced */
    uint8_t faults;         /* faults already announced */
    uint8_t view;           /* Fun2 upper display: 0 V, 1 Ah, 2 Wh */
    uint8_t bt_seen;        /* battery state at the last update */
    uint8_t dirty;          /* settings changed, not saved yet */
    uint32_t dirty_ms;
    uint32_t edit_ms;
    uint32_t touch_ms;      /* last encoder turn or press */
    uint32_t view_ms;
    uint32_t alarm_ms;
    uint32_t msg_until;
    const char *msg;        /* temporary message on the upper display */
    ui_meas_t meas;

    /* Requests to the glue; the glue resets them after acting. */
    uint8_t beep;           /* UI_BEEP_x */
    uint8_t clear_faults;   /* call prot_clear() */
    uint8_t save;           /* save the settings now */
} ui_t;

void ui_init(ui_t *u, settings_t *set, bt_t *bt, uint32_t now_ms);
/* Open the setup menu (power-up with Run held). */
void ui_open_menu(ui_t *u);
/* Show `text` on the upper display for UI_MSG_MS (used by the glue too). */
void ui_message(ui_t *u, const char *text, uint32_t now_ms);

/*
 * One step: `steps` encoder detents and `events` button events since the
 * last call (input.h format: encoder button bits 0..3, Run bits 4..7).
 */
void ui_update(ui_t *u, int8_t steps, uint8_t events, const ui_meas_t *m,
               uint32_t now_ms);

/* Segment bytes: [0..3] upper, [4..6] lower, [7] LEDs (display.h). */
void ui_render(const ui_t *u, uint32_t now_ms, uint8_t *seg);

/* Number formatting for the displays, exposed for the host tests.
 * `v` has `dec` decimals; as many as fit `width` digits are shown,
 * truncated. Returns the number of integer digits, or 0 when `v` does not
 * fit (the text is then dashes). */
uint8_t ui_fmt(char *out, uint32_t v, uint8_t dec, uint8_t width);

#endif /* UI_H */
