#include "display.h"
#include "input.h"
#include "protect.h"
#include "ui.h"

#define EV_ENC(e)  ((e) & 0x0Fu)
#define EV_RUN(e)  ((uint8_t)((e) >> 4))

/* Time comparison that survives the 32-bit wrap. */
static uint8_t reached(uint32_t now, uint32_t t)
{
    return (int32_t)(now - t) >= 0;
}

/* ---- Formatting --------------------------------------------------------- */

static const uint32_t pow10[] = { 1UL, 10UL, 100UL, 1000UL, 10000UL };

uint8_t ui_fmt(char *out, uint32_t v, uint8_t dec, uint8_t width)
{
    uint32_t ip = v / pow10[dec];
    uint8_t n_int = 1;
    uint8_t shown;
    uint8_t i;
    char digits[8];
    uint8_t n = 0;

    while (ip >= 10u) {
        ip /= 10u;
        n_int++;
    }
    if (n_int > width) {
        for (i = 0; i < width; i++) {
            out[i] = '-';
        }
        out[width] = '\0';
        return 0;
    }
    shown = (uint8_t)(width - n_int);
    if (shown > dec) {
        shown = dec;
    }
    v /= pow10[dec - shown];
    for (i = 0; i < (uint8_t)(n_int + shown); i++) {
        digits[n++] = (char)('0' + (uint8_t)(v % 10u));
        v /= 10u;
    }
    i = 0;
    while (n) {
        out[i++] = digits[--n];
        if (n == shown && shown) {
            out[i++] = '.';
        }
    }
    out[i] = '\0';
    return n_int;
}

/* ---- Helpers ------------------------------------------------------------ */

static uint8_t battery_active(const ui_t *u)
{
    return u->bt->state != BT_IDLE;
}

/* The screen shown: battery when Fun2 is set or a test is active. */
static uint8_t battery_screen(const ui_t *u)
{
    return u->set->mode == STORE_MODE_BATTERY || battery_active(u);
}

static uint8_t running(const ui_t *u)
{
    return u->load_on || u->bt->state == BT_RUNNING;
}

void ui_message(ui_t *u, const char *text, uint32_t now)
{
    u->msg = text;
    u->msg_until = now + UI_MSG_MS;
}

static void changed(ui_t *u, uint32_t now)
{
    u->dirty = 1;
    u->dirty_ms = now;
}

static uint16_t *current_value(ui_t *u)
{
    return battery_screen(u) ? &u->bt->cfg.current_ma : &u->set->load_ma;
}

static uint16_t *voltage_value(ui_t *u)
{
    return battery_screen(u) ? &u->bt->cfg.cutoff_mv : &u->set->alarm_mv;
}

static uint16_t step_value(uint16_t v, int8_t steps, uint16_t step,
                           uint16_t min, uint16_t max)
{
    int32_t n = (int32_t)v + (int32_t)steps * step;

    if (n < (int32_t)min) {
        n = min;
    } else if (n > (int32_t)max) {
        n = max;
    }
    return (uint16_t)n;
}

/* May the voltage field be edited now? */
static uint8_t voltage_editable(const ui_t *u)
{
    return !running(u);
}

/* ---- Input handling ----------------------------------------------------- */

static void menu_turn(ui_t *u, int8_t steps, uint32_t now)
{
    settings_t *s = u->set;
    int16_t b;

    if (u->menu == UI_MENU_MODE) {
        s->mode = (uint8_t)((s->mode + (uint8_t)(steps & 1)) & 1u);
    } else if (u->menu == UI_MENU_BEEP) {
        s->beep = (uint8_t)((s->beep + (uint8_t)(steps & 1)) & 1u);
    } else {
        b = (int16_t)(s->brightness + steps);
        if (b < (int16_t)DISPLAY_BRIGHTNESS_MIN) {
            b = DISPLAY_BRIGHTNESS_MIN;
        } else if (b > (int16_t)DISPLAY_BRIGHTNESS_MAX) {
            b = DISPLAY_BRIGHTNESS_MAX;
        }
        s->brightness = (uint8_t)b;
    }
    changed(u, now);
}

static void menu_input(ui_t *u, int8_t steps, uint8_t ev, uint32_t now)
{
    if (steps) {
        menu_turn(u, steps, now);
    }
    if (EV_ENC(ev) & BTN_EV_SHORT) {
        u->menu = (uint8_t)(u->menu % UI_MENU_ITEMS + 1u);
        u->beep = UI_BEEP_KEY;
    }
    if ((EV_RUN(ev) & BTN_EV_SHORT) || (EV_ENC(ev) & BTN_EV_LONG)) {
        u->menu = 0;
        u->field = UI_F_CUR_COARSE;
        u->beep = UI_BEEP_KEY;
        if (u->dirty) {
            u->save = 1;            /* leave the menu: save at once */
            u->dirty = 0;
        }
    }
}

static void edit_turn(ui_t *u, int8_t steps, uint32_t now)
{
    uint8_t f = u->field;

    if (f == UI_F_CUR_COARSE || f == UI_F_CUR_FINE) {
        uint16_t *v = current_value(u);
        *v = step_value(*v, steps, f == UI_F_CUR_COARSE ? 100u : 10u,
                        UI_CURRENT_MIN_MA, UI_CURRENT_MAX_MA);
    } else if (voltage_editable(u)) {
        uint16_t *v = voltage_value(u);
        uint16_t step = (f == UI_F_VOLT_COARSE) ? 1000u : 100u;

        if (battery_screen(u)) {
            *v = step_value(*v, steps, step, UI_CUTOFF_MIN_MV, UI_CUTOFF_MAX_MV);
        } else {
            *v = step_value(*v, steps, step, 0, UI_ALARM_MAX_MV);
        }
    } else {
        return;
    }
    u->edit_ms = now;
    changed(u, now);
}

static void next_field(ui_t *u)
{
    if (!voltage_editable(u)) {
        u->field = (u->field == UI_F_CUR_COARSE) ? UI_F_CUR_FINE : UI_F_CUR_COARSE;
    } else {
        u->field = (uint8_t)((u->field + 1u) & 3u);
    }
}

static void run_battery(ui_t *u, uint8_t ev, uint32_t now)
{
    bt_t *bt = u->bt;
    bt_err_t err = BT_OK;

    if (ev & BTN_EV_LONG) {
        if (bt->state != BT_IDLE) {
            bt_reset(bt);
            u->beep = UI_BEEP_KEY;
        }
        return;
    }
    if (!(ev & BTN_EV_SHORT)) {
        return;
    }
    switch (bt->state) {
    case BT_IDLE:
        err = bt_start(bt, u->meas.v_mv);
        u->view = 0;
        u->view_ms = now;
        break;
    case BT_RUNNING:
        err = bt_pause(bt);
        break;
    case BT_PAUSED:
        err = bt_resume(bt, u->meas.v_mv);
        break;
    default:                                        /* BT_DONE */
        if (!u->alarm_ack) {
            u->alarm_ack = 1;
        } else {
            bt_reset(bt);
        }
        break;
    }
    if (err == BT_OK) {
        u->beep = UI_BEEP_KEY;
        u->field = UI_F_CUR_COARSE;
        u->msg = 0;
    } else {
        u->beep = UI_BEEP_ERROR;
        ui_message(u, "Err2", now);                 /* stock code */
    }
}

static void main_input(ui_t *u, int8_t steps, uint8_t ev, uint32_t now)
{
    uint8_t enc = EV_ENC(ev);
    uint8_t run = EV_RUN(ev);

    /* A finished test: the first press only silences the alarm. */
    if (u->bt->state == BT_DONE && !u->alarm_ack && (enc & BTN_EV_SHORT)) {
        u->alarm_ack = 1;
        enc = 0;
    }

    if (steps || (enc & BTN_EV_SHORT)) {
        u->touch_ms = now;
    }
    if (steps) {
        if (u->bt->state == BT_DONE) {
            u->view = (uint8_t)((u->view + 1u) % 3u);   /* browse results */
        } else {
            edit_turn(u, steps, now);
        }
    }
    if (enc & BTN_EV_SHORT) {
        next_field(u);
        u->beep = UI_BEEP_KEY;
    }
    if ((enc & BTN_EV_LONG) && !running(u) && !battery_active(u)) {
        ui_open_menu(u);
        u->beep = UI_BEEP_KEY;
    }

    if (battery_screen(u)) {
        run_battery(u, run, now);
    } else if (run & BTN_EV_SHORT) {
        u->load_on = !u->load_on;
        u->field = UI_F_CUR_COARSE;
        u->beep = UI_BEEP_KEY;
    }
}

/* ---- Update ------------------------------------------------------------- */

void ui_init(ui_t *u, settings_t *set, bt_t *bt, uint32_t now_ms)
{
    u->set = set;
    u->bt = bt;
    u->load_on = 0;
    u->field = UI_F_CUR_COARSE;
    u->menu = 0;
    u->alarm_ack = 0;
    u->faults = 0;
    u->view = 0;
    u->bt_seen = (uint8_t)bt->state;
    u->dirty = 0;
    u->dirty_ms = now_ms;
    u->edit_ms = now_ms - UI_BLINK_HOLD_MS;
    u->touch_ms = now_ms - UI_EDIT_SHOW_MS;
    u->view_ms = now_ms;
    u->alarm_ms = now_ms;
    u->msg_until = now_ms;
    u->msg = 0;
    u->meas.v_mv = 0;
    u->meas.i_ma = 0;
    u->meas.load_on = 0;
    u->meas.faults = 0;
    u->beep = UI_BEEP_NONE;
    u->clear_faults = 0;
    u->save = 0;
}

void ui_open_menu(ui_t *u)
{
    u->menu = UI_MENU_MODE;
    u->load_on = 0;
}

void ui_update(ui_t *u, int8_t steps, uint8_t events, const ui_meas_t *m,
               uint32_t now)
{
    uint8_t prev_mode = u->set->mode;

    u->meas = *m;

    /* Some time after the last encoder use the cursor goes back to the
     * current, and nothing blinks. */
    if (reached(now, u->touch_ms + UI_EDIT_SHOW_MS)) {
        u->field = UI_F_CUR_COARSE;
    }

    /* Faults: stop everything, announce new ones; a press asks to clear. */
    if (m->faults) {
        u->load_on = 0;
        bt_fault(u->bt);
        if (m->faults & (uint8_t)~u->faults) {
            u->beep = UI_BEEP_ERROR;
        }
        u->faults = m->faults;
        if ((EV_ENC(events) | EV_RUN(events)) & BTN_EV_SHORT) {
            u->clear_faults = 1;
        }
        steps = 0;
        events = 0;
    } else {
        u->faults = 0;
    }

    if (u->menu) {
        menu_input(u, steps, events, now);
    } else {
        main_input(u, steps, events, now);
    }

    /* Mode changed in the menu: the other function starts stopped. */
    if (u->set->mode != prev_mode) {
        u->load_on = 0;
        if (u->bt->state != BT_RUNNING) {
            bt_reset(u->bt);
        }
    }

    /* A test that just finished raises the alarm. The state is compared
     * with the last update, because the test also ends outside the UI
     * (cut-off in bt_update(), SCPI). */
    if (u->bt->state == BT_DONE && u->bt_seen != BT_DONE) {
        /* Alarm only for a natural end, not for a stop or a fault. */
        u->alarm_ack = (u->bt->end == BT_END_STOPPED || u->bt->end == BT_END_FAULT);
        u->view = 1;                                /* show Ah */
        u->alarm_ms = now;
    }

    u->bt_seen = (uint8_t)u->bt->state;

    /* Alarm beeps: finished test, or Fun1 below the alarm voltage. */
    if ((u->bt->state == BT_DONE && !u->alarm_ack)
        || (u->load_on && u->set->alarm_mv && m->v_mv < u->set->alarm_mv
            && !battery_screen(u))) {
        if (reached(now, u->alarm_ms)) {
            u->beep = UI_BEEP_ALARM;
            u->alarm_ms = now + UI_ALARM_MS;
        }
    } else {
        u->alarm_ms = now;
    }

    /* Fun2 view rotation while the test runs or is paused. */
    if ((u->bt->state == BT_RUNNING || u->bt->state == BT_PAUSED)
        && reached(now, u->view_ms + UI_VIEW_MS)) {
        u->view = (uint8_t)((u->view + 1u) % 3u);
        u->view_ms = now;
    }

    /* Save the settings some time after the last change. */
    if (u->dirty && !u->menu && reached(now, u->dirty_ms + UI_SAVE_DELAY_MS)) {
        u->dirty = 0;
        u->save = 1;
    }
}

/* ---- Rendering ---------------------------------------------------------- */

static const char *const menu_text[2][2] = {
    { "Fun1", "Fun2" },
    { "bEoF", "bEon" },
};

/* Value with `dec` decimals into `n` digits at seg; returns integer digits. */
static uint8_t put_value(uint8_t *seg, uint8_t n, uint32_t v, uint8_t dec)
{
    char text[10];
    uint8_t n_int = ui_fmt(text, v, dec, n);

    font_render(text, seg, n);
    return n_int;
}

void ui_render(const ui_t *u, uint32_t now, uint8_t *seg)
{
    uint8_t *up = &seg[0];
    uint8_t *lo = &seg[DISPLAY_POS_LOWER];
    uint8_t leds = 0;
    uint8_t blink_off = ((now / 250u) & 1u)
                        && reached(now, u->edit_ms + UI_BLINK_HOLD_MS)
                        && !reached(now, u->touch_ms + UI_EDIT_SHOW_MS);
    uint8_t slow_off = (now / 500u) & 1u;
    uint8_t n_int;
    uint8_t f = u->field;
    uint8_t bat = battery_screen(u);
    char text[6];

    font_render("", up, DISPLAY_UPPER_DIGITS);
    font_render("", lo, DISPLAY_LOWER_DIGITS);

    if (u->faults) {
        uint8_t first = u->faults & (uint8_t)-(int8_t)u->faults;   /* lowest bit */
        font_render(prot_fault_code(first), up, DISPLAY_UPPER_DIGITS);
        if (slow_off) {
            font_render("", up, DISPLAY_UPPER_DIGITS);
        }
        seg[DISPLAY_POS_LEDS] = 0;
        return;
    }

    if (u->menu) {
        if (u->menu == UI_MENU_BRIGHT) {
            text[0] = 'b';
            text[1] = 'r';
            text[2] = ' ';
            text[3] = (char)('0' + u->set->brightness);
            text[4] = '\0';
            font_render(text, up, DISPLAY_UPPER_DIGITS);
        } else {
            font_render(menu_text[u->menu - 1u][u->menu == UI_MENU_MODE
                        ? u->set->mode : u->set->beep], up, DISPLAY_UPPER_DIGITS);
        }
        font_render("SEt", lo, DISPLAY_LOWER_DIGITS);
        seg[DISPLAY_POS_LEDS] = 0;
        return;
    }

    /* Lower display: current (set value, or the actual one while limited). */
    {
        uint16_t i = bat ? u->bt->cfg.current_ma : u->set->load_ma;

        if (u->meas.load_on) {
            i = u->meas.i_ma;                       /* current in use */
            blink_off = 0;                          /* nothing to edit here */
        } else if (running(u) && u->meas.i_ma && u->meas.i_ma < i) {
            i = u->meas.i_ma;                       /* power limit active */
        }
        n_int = put_value(lo, DISPLAY_LOWER_DIGITS, i, 3);
        leds |= DISPLAY_LED_A;
        if (blink_off && f == UI_F_CUR_COARSE && n_int < DISPLAY_LOWER_DIGITS) {
            lo[n_int] = 0;
        } else if (blink_off && f == UI_F_CUR_FINE
                   && n_int + 1u < DISPLAY_LOWER_DIGITS) {
            lo[n_int + 1u] = 0;
        }
    }

    /* Upper display. */
    if (bat && u->bt->state != BT_IDLE) {
        uint8_t view = u->view;

        if ((f == UI_F_VOLT_COARSE || f == UI_F_VOLT_FINE)
            && u->bt->state == BT_PAUSED) {
            view = 3;                               /* editing the cut-off */
        }
        if (view == 1) {
            put_value(up, DISPLAY_UPPER_DIGITS,
                      u->bt->cnt.mah, 3);           /* Ah */
            leds |= DISPLAY_LED_AH;
        } else if (view == 2) {
            put_value(up, DISPLAY_UPPER_DIGITS, u->bt->cnt.mwh, 3);
            leds |= DISPLAY_LED_WH;
        } else if (view == 3) {
            n_int = put_value(up, DISPLAY_UPPER_DIGITS, u->bt->cfg.cutoff_mv, 3);
            leds |= DISPLAY_LED_V;
            if (blink_off) {
                up[f == UI_F_VOLT_COARSE ? n_int - 1u : n_int] = 0;
            }
        } else {
            put_value(up, DISPLAY_UPPER_DIGITS, u->meas.v_mv, 3);
            leds |= DISPLAY_LED_V;
        }
        if (u->bt->state == BT_DONE) {
            font_render("End", lo, DISPLAY_LOWER_DIGITS);
            leds &= (uint8_t)~DISPLAY_LED_A;
            if (!u->alarm_ack && slow_off) {
                font_render("", up, DISPLAY_UPPER_DIGITS);
            }
        }
    } else if (f == UI_F_VOLT_COARSE || f == UI_F_VOLT_FINE) {
        uint16_t v = bat ? u->bt->cfg.cutoff_mv : u->set->alarm_mv;

        if (v == 0) {
            font_render("oFF", up, DISPLAY_UPPER_DIGITS);
        } else {
            n_int = put_value(up, DISPLAY_UPPER_DIGITS, v, 3);
            if (blink_off) {
                up[f == UI_F_VOLT_COARSE ? n_int - 1u : n_int] = 0;
            }
        }
        leds |= DISPLAY_LED_V;
        leds &= (uint8_t)~DISPLAY_LED_A;
    } else {
        put_value(up, DISPLAY_UPPER_DIGITS, u->meas.v_mv, 3);
        leds |= DISPLAY_LED_V;
    }

    /* Run LED: on while running, blinking when paused or on an alarm. */
    if (u->bt->state == BT_PAUSED
        || (u->load_on && u->set->alarm_mv && u->meas.v_mv < u->set->alarm_mv)) {
        if (!slow_off) {
            leds |= DISPLAY_LED_RUN;
        }
    } else if (running(u)) {
        leds |= DISPLAY_LED_RUN;
    }

    /* A temporary message replaces the upper display. */
    if (u->msg && !reached(now, u->msg_until)) {
        font_render(u->msg, up, DISPLAY_UPPER_DIGITS);
    }

    seg[DISPLAY_POS_LEDS] = leds;
}
