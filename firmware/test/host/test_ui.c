/*
 * Host tests for the user interface (src/ui.c): formatting, editing,
 * Fun1, Fun2, setup menu and faults, checked on the rendered segments.
 */
#include <stdio.h>
#include <string.h>

#include "display.h"
#include "input.h"
#include "protect.h"
#include "ui.h"

static int checks;
static int failures;

#define CHECK(cond) do { \
        checks++; \
        if (!(cond)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++; \
        } \
    } while (0)

static ui_t ui;
static settings_t set;
static bt_t bt;
static ui_meas_t meas;
static uint32_t now;

#define ENC(ev)  ((uint8_t)(ev))
#define RUN(ev)  ((uint8_t)((ev) << 4))

static void setup(void)
{
    /* The defaults of store_settings_defaults(). */
    set.mode = STORE_MODE_LOAD;
    set.beep = 1;
    set.brightness = 4;
    set.load_ma = 1000;
    set.alarm_mv = 0;
    bt_init(&bt);
    bt.cfg.current_ma = 1000;
    bt.cfg.cutoff_mv = 3000;
    meas.v_mv = 12340;
    meas.i_ma = 0;
    meas.load_on = 0;
    meas.faults = 0;
    now = 100000;
    ui_init(&ui, &set, &bt, now);
}

/* One update 10 ms later; the requests are consumed like the glue does. */
static uint8_t last_beep;
static void step(int8_t steps, uint8_t events)
{
    now += 10;
    ui_update(&ui, steps, events, &meas, now);
    last_beep = ui.beep;
    ui.beep = UI_BEEP_NONE;
}

static void wait(uint32_t ms)
{
    while (ms >= 10) {
        step(0, 0);
        ms -= 10;
    }
}

/* Compare the screen at a moment with every blink phase "on". */
static int screen_is(const char *upper, const char *lower, uint8_t leds)
{
    uint8_t got[DISPLAY_POSITIONS];
    uint8_t want[DISPLAY_POSITIONS];
    uint32_t t = (now / 1000u + 1u) * 1000u;        /* blink phases on */

    ui_render(&ui, t, got);
    font_render(upper, &want[0], DISPLAY_UPPER_DIGITS);
    font_render(lower, &want[DISPLAY_POS_LOWER], DISPLAY_LOWER_DIGITS);
    want[DISPLAY_POS_LEDS] = leds;
    if (memcmp(got, want, sizeof got) != 0) {
        int i;
        printf("  screen: got");
        for (i = 0; i < (int)DISPLAY_POSITIONS; i++) {
            printf(" %02X", got[i]);
        }
        printf(", want \"%s\" \"%s\" %02X\n", upper, lower, leds);
        return 0;
    }
    return 1;
}

/* Is digit `pos` blanked in the blink-off phase? */
static int blinks(uint8_t pos)
{
    uint8_t on[DISPLAY_POSITIONS], off[DISPLAY_POSITIONS];
    uint32_t t = (now / 1000u + 2u) * 1000u;

    ui_render(&ui, t, on);
    ui_render(&ui, t + 250u, off);
    return on[pos] != 0 && off[pos] == 0;
}

static void test_fmt(void)
{
    char s[10];

    CHECK(ui_fmt(s, 12345, 3, 4) == 2 && strcmp(s, "12.34") == 0);
    CHECK(ui_fmt(s, 1234, 3, 4) == 1 && strcmp(s, "1.234") == 0);
    CHECK(ui_fmt(s, 500, 3, 4) == 1 && strcmp(s, "0.500") == 0);
    CHECK(ui_fmt(s, 0, 3, 4) == 1 && strcmp(s, "0.000") == 0);
    CHECK(ui_fmt(s, 1000, 3, 3) == 1 && strcmp(s, "1.00") == 0);
    CHECK(ui_fmt(s, 10000, 3, 3) == 2 && strcmp(s, "10.0") == 0);
    CHECK(ui_fmt(s, 999999, 3, 4) == 3 && strcmp(s, "999.9") == 0);
    CHECK(ui_fmt(s, 9999999, 3, 4) == 4 && strcmp(s, "9999") == 0);
    CHECK(ui_fmt(s, 10000000, 3, 4) == 0 && strcmp(s, "----") == 0);
    CHECK(ui_fmt(s, 1999, 3, 4) == 1 && strcmp(s, "1.999") == 0);  /* truncated */
    CHECK(ui_fmt(s, 29999, 3, 3) == 2 && strcmp(s, "29.9") == 0);
    CHECK(ui_fmt(s, 42, 0, 4) == 2 && strcmp(s, "42") == 0);
}

static void test_fun1(void)
{
    setup();
    step(0, 0);
    CHECK(screen_is("12.34", "1.00", DISPLAY_LED_V | DISPLAY_LED_A));

    /* Load switched on outside the UI (DIAG:LOAD): the current in use is
     * shown instead of the set value, and again the set value when off. */
    meas.load_on = 1;
    meas.i_ma = 253;
    step(0, 0);
    CHECK(screen_is("12.34", "0.25", DISPLAY_LED_V | DISPLAY_LED_A));
    meas.load_on = 0;
    meas.i_ma = 0;
    step(0, 0);
    CHECK(screen_is("12.34", "1.00", DISPLAY_LED_V | DISPLAY_LED_A));

    /* Nothing blinks at rest; a press shows the cursor for a while, never
     * on the current while the load is on, and the field returns to 0.1 A. */
    CHECK(!blinks(DISPLAY_POS_LOWER + 1u));
    step(0, ENC(BTN_EV_SHORT));                     /* -> 0.01 A */
    wait(UI_BLINK_HOLD_MS);
    CHECK(blinks(DISPLAY_POS_LOWER + 2u));
    meas.load_on = 1;
    meas.i_ma = 253;
    step(0, 0);
    CHECK(!blinks(DISPLAY_POS_LOWER + 2u));
    meas.load_on = 0;
    meas.i_ma = 0;
    wait(UI_EDIT_SHOW_MS);
    CHECK(ui.field == UI_F_CUR_COARSE);
    CHECK(!blinks(DISPLAY_POS_LOWER + 1u) && !blinks(DISPLAY_POS_LOWER + 2u));

    /* Current: 0.1 A steps, then 0.01 A, clamped. */
    step(3, 0);
    CHECK(set.load_ma == 1300);
    CHECK(screen_is("12.34", "1.30", DISPLAY_LED_V | DISPLAY_LED_A));
    step(0, ENC(BTN_EV_SHORT));
    CHECK(ui.field == UI_F_CUR_FINE && last_beep == UI_BEEP_KEY);
    step(-5, 0);
    CHECK(set.load_ma == 1250);
    step(-127, 0);
    CHECK(set.load_ma == UI_CURRENT_MIN_MA);
    step(0, ENC(BTN_EV_SHORT));                     /* -> 1 V */
    step(127, 0);
    CHECK(set.alarm_mv == UI_ALARM_MAX_MV);
    step(-127, 0);
    CHECK(set.alarm_mv == 0);
    wait(UI_BLINK_HOLD_MS);
    CHECK(screen_is("oFF", "0.10", DISPLAY_LED_V));  /* alarm off */
    step(12, 0);
    wait(UI_BLINK_HOLD_MS);
    CHECK(screen_is("12.00", "0.10", DISPLAY_LED_V));
    CHECK(blinks(1));                               /* the 1 V digit */
    step(0, ENC(BTN_EV_SHORT));                     /* -> 0.1 V */
    step(-1, 0);
    CHECK(set.alarm_mv == 11900);
    wait(UI_BLINK_HOLD_MS);
    CHECK(blinks(2));                               /* the 0.1 V digit */
    step(0, ENC(BTN_EV_SHORT));                     /* back to 0.1 A */
    CHECK(ui.field == UI_F_CUR_COARSE);
    step(9, 0);
    wait(UI_BLINK_HOLD_MS);
    CHECK(blinks(DISPLAY_POS_LOWER + 1u));          /* 0.1 A digit of 1.00 */

    /* Settings saved 5 s after the last change, once. */
    CHECK(!ui.save);
    wait(UI_SAVE_DELAY_MS);
    CHECK(ui.save);
    ui.save = 0;
    wait(UI_SAVE_DELAY_MS * 2u);
    CHECK(!ui.save);

    /* Run: load on; only the current can be changed. */
    step(0, RUN(BTN_EV_SHORT));
    CHECK(ui.load_on && last_beep == UI_BEEP_KEY);
    CHECK(screen_is("12.34", "1.00",
                    DISPLAY_LED_V | DISPLAY_LED_A | DISPLAY_LED_RUN));
    step(0, ENC(BTN_EV_SHORT));
    step(0, ENC(BTN_EV_SHORT));
    CHECK(ui.field == UI_F_CUR_COARSE);
    step(0, ENC(BTN_EV_SHORT));
    step(1, 0);
    CHECK(set.load_ma == 1010);
    CHECK(set.alarm_mv == 11900);

    /* The power limit shows the actual current. */
    meas.i_ma = 800;
    step(0, 0);
    CHECK(screen_is("12.34", "0.80",
                    DISPLAY_LED_V | DISPLAY_LED_A | DISPLAY_LED_RUN));
    meas.i_ma = 1010;

    /* Below the alarm voltage: periodic alarm beep, the load stays on. */
    meas.v_mv = 11000;
    step(0, 0);
    CHECK(last_beep == UI_BEEP_ALARM && ui.load_on);
    {
        int alarms = 0;
        int i;
        for (i = 0; i < 300; i++) {                 /* 3 s */
            step(0, 0);
            alarms += (last_beep == UI_BEEP_ALARM);
        }
        CHECK(alarms == 3);
    }
    meas.v_mv = 12340;
    wait(3000);
    CHECK(last_beep == UI_BEEP_NONE);

    /* Run again: off. Encoder long press opens no menu while running. */
    step(0, ENC(BTN_EV_LONG));
    CHECK(ui.menu == 0);
    step(0, RUN(BTN_EV_SHORT));
    CHECK(!ui.load_on);
}

static void test_menu(void)
{
    setup();
    step(0, ENC(BTN_EV_LONG));
    CHECK(ui.menu == UI_MENU_MODE);
    CHECK(screen_is("Fun1", "SEt", 0));
    step(1, 0);
    CHECK(set.mode == STORE_MODE_BATTERY);
    CHECK(screen_is("Fun2", "SEt", 0));
    step(0, ENC(BTN_EV_SHORT));
    CHECK(screen_is("bEon", "SEt", 0));
    step(-1, 0);
    CHECK(set.beep == 0 && screen_is("bEoF", "SEt", 0));
    step(0, ENC(BTN_EV_SHORT));
    CHECK(screen_is("br 4", "SEt", 0));
    step(2, 0);
    CHECK(screen_is("br 6", "SEt", 0));
    step(9, 0);
    CHECK(set.brightness == 8);
    step(0, ENC(BTN_EV_SHORT));
    CHECK(ui.menu == UI_MENU_MODE);                 /* wraps */

    /* No delayed save inside the menu; leaving saves at once. */
    wait(UI_SAVE_DELAY_MS * 2u);
    CHECK(!ui.save);
    step(0, RUN(BTN_EV_SHORT));
    CHECK(ui.menu == 0 && ui.save);
    ui.save = 0;

    /* Opened at power-up. */
    setup();
    ui_open_menu(&ui);
    step(0, 0);
    CHECK(screen_is("Fun1", "SEt", 0));
    step(0, ENC(BTN_EV_LONG));
    CHECK(ui.menu == 0);
}

static void discharge(uint32_t ms)
{
    while (ms >= 10) {
        bt_update(&bt, meas.v_mv, bt_load_on(&bt) ? bt.cfg.current_ma : 0, 10);
        step(0, 0);
        ms -= 10;
    }
}

static void test_fun2(void)
{
    setup();
    set.mode = STORE_MODE_BATTERY;
    meas.v_mv = 2900;
    step(0, 0);
    CHECK(screen_is("2.900", "1.00", DISPLAY_LED_V | DISPLAY_LED_A));

    /* Start below the cut-off: Err2. */
    step(0, RUN(BTN_EV_SHORT));
    CHECK(bt.state == BT_IDLE && last_beep == UI_BEEP_ERROR);
    CHECK(screen_is("Err2", "1.00", DISPLAY_LED_V | DISPLAY_LED_A));
    wait(UI_MSG_MS);
    CHECK(screen_is("2.900", "1.00", DISPLAY_LED_V | DISPLAY_LED_A));

    /* Cut-off field shows the set value. */
    step(0, ENC(BTN_EV_SHORT));
    step(0, ENC(BTN_EV_SHORT));
    step(-1, 0);
    CHECK(bt.cfg.cutoff_mv == 2000);
    CHECK(screen_is("2.000", "1.00", DISPLAY_LED_V));
    step(0, ENC(BTN_EV_SHORT));
    step(5, 0);
    CHECK(bt.cfg.cutoff_mv == 2500);
    step(0, ENC(BTN_EV_SHORT));                     /* back to current */

    /* Start. */
    meas.v_mv = 4000;
    step(0, RUN(BTN_EV_SHORT));
    CHECK(bt.state == BT_RUNNING && last_beep == UI_BEEP_KEY);
    CHECK(screen_is("4.000", "1.00",
                    DISPLAY_LED_V | DISPLAY_LED_A | DISPLAY_LED_RUN));

    /* Only the current is editable while running. */
    step(0, ENC(BTN_EV_SHORT));
    step(0, ENC(BTN_EV_SHORT));
    CHECK(ui.field == UI_F_CUR_COARSE);
    step(10, 0);
    CHECK(bt.cfg.current_ma == 2000);

    /* Views rotate V -> Ah -> Wh every 2 s. */
    meas.v_mv = 3700;
    discharge(UI_VIEW_MS);
    CHECK(ui.view == 1);
    discharge(UI_VIEW_MS);
    CHECK(ui.view == 2);
    CHECK(screen_is("0.008", "2.00",
                    DISPLAY_LED_WH | DISPLAY_LED_A | DISPLAY_LED_RUN));

    /* Pause: Run LED blinks, the cut-off may change. */
    step(0, RUN(BTN_EV_SHORT));
    CHECK(bt.state == BT_PAUSED);
    {
        uint8_t a[8], b[8];
        uint32_t t = (now / 1000u + 1u) * 1000u;
        ui_render(&ui, t, a);
        ui_render(&ui, t + 500u, b);
        CHECK((a[7] & DISPLAY_LED_RUN) && !(b[7] & DISPLAY_LED_RUN));
    }
    step(0, ENC(BTN_EV_SHORT));
    step(0, ENC(BTN_EV_SHORT));
    step(2, 0);
    CHECK(bt.cfg.cutoff_mv == 4500);
    meas.v_mv = 4400;
    step(0, RUN(BTN_EV_SHORT));                     /* below new cut-off */
    CHECK(bt.state == BT_PAUSED && last_beep == UI_BEEP_ERROR);
    step(-1, 0);
    CHECK(bt.cfg.cutoff_mv == 3500);
    step(0, RUN(BTN_EV_SHORT));
    CHECK(bt.state == BT_RUNNING && ui.field == UI_F_CUR_COARSE);

    /* Cut-off reached: alarm, Ah shown blinking, "End". */
    meas.v_mv = 3000;
    discharge(1100);
    CHECK(bt.state == BT_DONE && bt.end == BT_END_VOLTAGE);
    CHECK(ui.view == 1 && !ui.alarm_ack);
    CHECK(screen_is("0.002", "End", DISPLAY_LED_AH));
    wait(1000);
    {
        int alarms = 0;
        int i;
        for (i = 0; i < 200; i++) {
            step(0, 0);
            alarms += (last_beep == UI_BEEP_ALARM);
        }
        CHECK(alarms == 2);
    }
    /* Turning browses the results; a press silences the alarm. */
    step(1, 0);
    CHECK(ui.view == 2);
    step(0, ENC(BTN_EV_SHORT));
    CHECK(ui.alarm_ack);
    wait(3000);
    CHECK(last_beep == UI_BEEP_NONE);
    step(0, RUN(BTN_EV_SHORT));
    CHECK(bt.state == BT_IDLE);

    /* Long Run cancels and clears. */
    meas.v_mv = 4000;
    step(0, RUN(BTN_EV_SHORT));
    CHECK(bt.state == BT_RUNNING);
    discharge(5000);
    step(0, RUN(BTN_EV_LONG));
    CHECK(bt.state == BT_IDLE && bt.cnt.mah == 0);
}

static void test_scpi_started_test(void)
{
    /* A test started remotely in Fun1 shows the battery screen. */
    setup();
    meas.v_mv = 4000;
    CHECK(bt_start(&bt, 4000) == BT_OK);
    step(0, 0);
    CHECK(screen_is("4.000", "1.00",
                    DISPLAY_LED_V | DISPLAY_LED_A | DISPLAY_LED_RUN));
    step(0, RUN(BTN_EV_SHORT));
    CHECK(bt.state == BT_PAUSED && !ui.load_on);
    /* Stopped remotely: no alarm. */
    CHECK(bt_stop(&bt) == BT_OK);
    step(0, 0);
    CHECK(ui.alarm_ack);
}

static void test_faults(void)
{
    setup();
    step(0, RUN(BTN_EV_SHORT));
    CHECK(ui.load_on);
    meas.faults = PROT_OTP;
    step(0, 0);
    CHECK(!ui.load_on && last_beep == UI_BEEP_ERROR);
    CHECK(screen_is("otP", "", 0));
    step(0, 0);
    CHECK(last_beep == UI_BEEP_NONE);               /* announced once */
    meas.faults = PROT_OTP | PROT_SUPPLY;
    step(0, 0);
    CHECK(last_beep == UI_BEEP_ERROR);              /* a new one */
    step(5, RUN(BTN_EV_SHORT));                     /* turn ignored */
    CHECK(ui.clear_faults && set.load_ma == 1000);
    ui.clear_faults = 0;
    meas.faults = 0;
    step(0, 0);
    CHECK(screen_is("12.34", "1.00", DISPLAY_LED_V | DISPLAY_LED_A));
    CHECK(!ui.load_on);

    /* A fault ends a running battery test without an alarm. */
    setup();
    set.mode = STORE_MODE_BATTERY;
    meas.v_mv = 4000;
    step(0, RUN(BTN_EV_SHORT));
    CHECK(bt.state == BT_RUNNING);
    meas.faults = PROT_OVP;
    step(0, 0);
    CHECK(bt.state == BT_DONE && bt.end == BT_END_FAULT && ui.alarm_ack);
    CHECK(screen_is("ouP", "", 0));
}

int main(void)
{
    test_fmt();
    test_fun1();
    test_menu();
    test_fun2();
    test_scpi_started_test();
    test_faults();
    printf("test_ui: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
