#include "adc.h"
#include "app.h"
#include "battest.h"
#include "beep.h"
#include "display.h"
#include "fan.h"
#include "fanctl.h"
#include "input.h"
#include "load.h"
#include "meas.h"
#include "ntc.h"
#include "platform.h"
#include "protect.h"
#include "scpi.h"
#include "scpi_battery.h"
#include "scpi_device.h"
#include "systick.h"
#include "uart.h"
#include "ui.h"

/*
 * Load lock. The current set point needs the calibration of Phase 3 (mA to
 * PWM), and the measurements use herm's constants, not this unit's. Until
 * then every request to switch the load on (Run in Fun1, a battery test
 * from the front panel or over SCPI) is refused with "LoC", and the load
 * is switched only by DIAG:LOAD.
 */
#define APP_LOAD_LOCKED  1

#if !APP_LOAD_LOCKED
#  error "Load control needs the current calibration of Phase 3"
#endif

#define APP_TICK_MS      10u    /* protections, fan, load, UI input */
#define APP_RENDER_MS    50u    /* display refresh from the UI */
#define APP_BT_MS        100u   /* battery test update */
#define APP_SPLASH_MS    1000u  /* firmware version at start-up */

/* Beeps for the UI requests: frequency and duration. */
#define APP_BEEP_KEY_HZ     2000u
#define APP_BEEP_KEY_MS     30u
#define APP_BEEP_ERROR_HZ   1000u
#define APP_BEEP_ERROR_MS   150u
#define APP_BEEP_ALARM_HZ   BEEP_DEFAULT_HZ
#define APP_BEEP_ALARM_MS   300u

static ui_t ui;
static prot_t prot;
static fanctl_t fanctl;
static prot_input_t pin;
static uint16_t input_mv;       /* battery / input voltage */
static uint8_t faults;
static uint32_t tick_ms;
static uint32_t render_ms;
static uint32_t bt_ms;
static uint32_t start_ms;

/* ---- Measurements for the battery test (scpi_battery.h) ----------------- */

uint16_t battery_port_voltage_mv(void)
{
    return input_mv;
}

uint16_t battery_port_current_ma(void)
{
    return pin.i_ma;            /* 0 with the load off */
}

/* ---- Control ------------------------------------------------------------ */

static uint8_t temp_valid(int16_t t)
{
    return t >= PROT_TSENS_MIN_DC && t <= PROT_TSENS_MAX_DC;
}

static void measure(void)
{
    input_mv = meas_input_mv(adc_read(ADC_CH_VLOAD), adc_read(ADC_CH_VSENSE));
    pin.v_mv = input_mv;        /* the higher of both inputs */
    pin.temp_dc = ntc_temp_dc(adc_read(ADC_CH_TEMP));
    pin.supply_mv = meas_supply_mv(adc_read(ADC_CH_V12));
    pin.load_on = load_is_enabled();
    /* Set current from the PWM (provisional line in meas.h); this also
     * arms the over-power and the "current not reached" protections. */
    pin.i_ma = pin.load_on ? meas_current_ma(load_get_pwm()) : 0;
    pin.in_regulation = load_in_regulation();
}

static void protect(uint16_t dt)
{
    /* Before the first ADC results every input reads 0, which would trip
     * the supply and sensor faults. The load is off at that point. */
    if (adc_result_count() == 0) {
        return;
    }
    faults = prot_update(&prot, &pin, dt);
    if (faults) {
        load_disable();         /* also when DIAG:LOAD owns the load */
        bt_fault(&battery);
    }
}

static void fan_control(uint16_t dt)
{
    uint16_t duty = fanctl_update(&fanctl, pin.temp_dc, temp_valid(pin.temp_dc), dt);

    if (!(device_diag_owner & DEVICE_DIAG_FAN)) {
        fan_set(duty);
    }
}

/* The load is locked off: refuse every request and keep it off. */
static void load_control(uint32_t now)
{
    if (device_diag_owner & DEVICE_DIAG_LOAD) {
        return;
    }
    if (ui.load_on || bt_load_on(&battery)) {
        ui.load_on = 0;
        if (battery.state == BT_RUNNING) {
            bt_reset(&battery);     /* nothing was discharged */
            scpi_push_error(SCPI_ERR_SETTINGS_CONFLICT,
                            "Settings conflict;Load locked until calibrated");
        }
        ui_message(&ui, "LoC", now);
        ui.beep = UI_BEEP_ERROR;
    }
    if (load_is_enabled()) {
        load_disable();
    }
}

static void ui_requests(void)
{
    settings_t *set = device_settings();

    switch (ui.beep) {
    case UI_BEEP_KEY:
        if (set->beep) {
            beep_start(APP_BEEP_KEY_HZ, APP_BEEP_KEY_MS);
        }
        break;
    case UI_BEEP_ERROR:             /* errors and alarms beep always */
        beep_start(APP_BEEP_ERROR_HZ, APP_BEEP_ERROR_MS);
        break;
    case UI_BEEP_ALARM:
        beep_start(APP_BEEP_ALARM_HZ, APP_BEEP_ALARM_MS);
        break;
    default:
        break;
    }
    ui.beep = UI_BEEP_NONE;

    if (ui.clear_faults) {
        ui.clear_faults = 0;
        faults = prot_clear(&prot, &pin);
    }
    if (ui.save) {
        ui.save = 0;
        (void)device_settings_save();   /* an EEPROM error keeps the old record */
    }
    if (!(device_diag_owner & DEVICE_DIAG_DISPLAY)
        && set->brightness != display_get_brightness()) {
        display_brightness(set->brightness);
    }
}

static void control(uint32_t now)
{
    uint16_t dt = (uint16_t)(now - tick_ms);
    int8_t steps = input_take_steps();
    uint8_t events = input_take_events();
    ui_meas_t m;

    tick_ms = now;
    device_input(steps, events);

    measure();
    protect(dt);
    fan_control(dt);

    if ((uint32_t)(now - bt_ms) >= APP_BT_MS) {
        (void)bt_update(&battery, input_mv, battery_port_current_ma(),
                        (uint16_t)(now - bt_ms));
        bt_ms = now;
    }

    m.v_mv = input_mv;
    m.i_ma = pin.i_ma;
    m.load_on = pin.load_on;
    m.faults = faults;
    ui_update(&ui, steps, events, &m, now);
    load_control(now);
    ui_requests();
}

static void render(uint32_t now)
{
    uint8_t seg[DISPLAY_POSITIONS];
    uint8_t i;

    if ((device_diag_owner & DEVICE_DIAG_DISPLAY)
        || (uint32_t)(now - start_ms) < APP_SPLASH_MS) {
        return;
    }
    ui_render(&ui, now, seg);
    for (i = 0; i < DISPLAY_POSITIONS; i++) {
        display_set_raw(i, seg[i]);
    }
}

/* ---- Start-up and main loop --------------------------------------------- */

void app_init(void)
{
    uint32_t now;

    board_init_safe();
    clock_init();
    device_reset_cause = board_reset_cause();

    load_init();                /* load stays off */
    systick_init();
    uart_init();
    adc_init();
    fan_init();
    beep_init();
    input_init();
    scpi_init();
    interrupts_enable();
    watchdog_init();
    display_init();             /* waits 50 ms for the TM1650s */
    device_init();              /* settings, firmware version on the display */

    now = millis();
    prot_init(&prot);
    fanctl_init(&fanctl);
    ui_init(&ui, device_settings(), &battery, now);
    /* Run held at power-up (debounced during display_init()): setup menu. */
    if (input_buttons() & (1u << INPUT_BTN_RUN)) {
        ui_open_menu(&ui);
    }
    start_ms = now;
    tick_ms = now;
    render_ms = now;
    bt_ms = now;
}

void app_poll(void)
{
    uint32_t now;
    char c;

    while (uart_getc(&c)) {
        scpi_feed(c);
    }
    now = millis();
    scpi_poll(now);
    beep_poll(now);
    if ((uint32_t)(now - tick_ms) >= APP_TICK_MS) {
        control(now);
    }
    if ((uint32_t)(now - render_ms) >= APP_RENDER_MS) {
        render_ms = now;
        render(now);
    }
    display_poll(now);
    watchdog_kick();
}
