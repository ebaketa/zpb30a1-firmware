/*
 * Device part of the SCPI interface: identity, *RST and the device commands.
 *
 * DIAGnostic commands are for driver bring-up and testing; they are not part
 * of the user-facing command set.
 */
#include "adc.h"
#include "beep.h"
#include "board.h"
#include "display.h"
#include "eeprom.h"
#include "fan.h"
#include "input.h"
#include "load.h"
#include "nv.h"
#include "scpi.h"
#include "scpi_battery.h"
#include "store.h"
#include "systick.h"
#include "uart.h"

#ifndef DEVICE_SERIAL
#  define DEVICE_SERIAL "000"
#endif
#define FW_VERSION "0.0.1"

const char scpi_idn[] = "Baketa,ZPB30A1," DEVICE_SERIAL "," FW_VERSION;

uint8_t device_reset_cause;         /* RST_SR at start-up, set by main() */

void scpi_port_putc(char c)
{
    uart_putc(c);
}

/* ---- Input test state (until the user interface exists) ----------------- */

/* Encoder position and event counts, shown by DIAG:INPut?. */
static int16_t diag_position;
static uint16_t diag_count[4];      /* enc short, enc long, run short, run long */

static void diag_input_clear(void)
{
    uint8_t i;

    (void)input_take_steps();
    (void)input_take_events();
    diag_position = 0;
    for (i = 0; i < 4u; i++) {
        diag_count[i] = 0;
    }
}

/*
 * Battery test measurements. There is no calibrated voltage measurement and
 * no load control yet (Phase 3), so the voltage reads 0: BATTery:STARt is
 * always refused and the load is never switched on by the battery test.
 */
uint16_t battery_port_voltage_mv(void)
{
    return 0;                   /* TODO: calibrated sense / load voltage */
}

uint16_t battery_port_current_ma(void)
{
    return 0;                   /* TODO: set point while in regulation */
}

/* ---- Settings and *SAV / *RCL -------------------------------------------- */

static void eeprom_error(void);

/* Settings that have no live owner yet (Fun1, mode, beep): kept here. */
static settings_t live;

/* Collect the current settings from their owners. */
static void settings_gather(settings_t *s)
{
    *s = live;
    s->bt = battery.cfg;
    s->brightness = display_get_brightness();
}

static void settings_apply(const settings_t *s)
{
    live = *s;
    battery.cfg = s->bt;
    display_brightness(s->brightness);
}

/*
 * *SAV <n>, *RCL <n>: memories 1..store_slots() (2 on the STM8S005,
 * 9 on the STM8S105). *RCL is refused while a battery test runs or is
 * paused, and an empty memory gives -314. The power-on settings record is
 * written by the user interface later; here it is only read at start-up.
 */
static void cmd_sav_rcl(const scpi_params_t *p, uint8_t recall)
{
    int32_t n;
    settings_t s;

    if (!scpi_param_number(&p->p[0], 0, 1, store_slots(), &n)) {
        return;
    }
    if (!recall) {
        settings_gather(&s);
        if (!store_slot_save((uint8_t)n, &s)) {
            eeprom_error();
        }
        return;
    }
    if (battery.state == BT_RUNNING || battery.state == BT_PAUSED) {
        scpi_push_error(SCPI_ERR_SETTINGS_CONFLICT,
                        "Settings conflict;Not allowed in this test state");
        return;
    }
    if (!store_slot_recall((uint8_t)n, &s)) {
        scpi_push_error(SCPI_ERR_SAVE_RECALL_LOST, "Save/recall memory lost");
        return;
    }
    settings_apply(&s);
}

/* Start-up: defaults, then the stored power-on settings if valid. The
 * load stays off whatever was stored. */
void device_init(void)
{
    settings_t s;

    scpi_battery_reset();
    store_settings_defaults(&s);
    (void)store_settings_load(&s);
    settings_apply(&s);
    display_upper(FW_VERSION);
    display_lower("---");
}

/* Called from the main loop: collect encoder steps and button events,
 * click on every detent and beep on button events. */
void device_poll(void)
{
    int8_t s = input_take_steps();
    uint8_t ev = input_take_events();
    uint8_t i;

    if (s) {
        diag_position += s;
        beep_start(4000u, 2u);
    }
    for (i = 0; i < 2u; i++) {
        uint8_t e = (uint8_t)(ev >> (i * 4u));

        if (e & BTN_EV_SHORT) {
            diag_count[i * 2u]++;
            beep_start(2000u, 30u);
        }
        if (e & BTN_EV_LONG) {
            diag_count[i * 2u + 1u]++;
            beep_start(1000u, 150u);
        }
    }
}

void scpi_device_reset(void)
{
    load_disable();
    fan_set(0);
    beep_stop();
    diag_input_clear();
    scpi_battery_reset();
    store_settings_defaults(&live);
    display_brightness(live.brightness);
}

/* ---- DIAGnostic --------------------------------------------------------- */

#define DUTY_SAMPLES  10000u

/*
 * Estimate the duty cycle of a pin by sampling its input register at
 * pseudo-random intervals, so the samples do not lock to the signal period.
 * Takes about 50 ms. Returns 0..1000 (0.1 %).
 */
static uint16_t sample_duty(volatile uint8_t *idr, uint8_t mask)
{
    uint16_t lfsr = 0xACE1u;
    uint16_t high = 0;
    uint16_t n;

    for (n = 0; n < DUTY_SAMPLES; n++) {
        volatile uint8_t d = (uint8_t)(lfsr & 0x1Fu);

        while (d--) {
            /* random delay */
        }
        if (*idr & mask) {
            high++;
        }
        /* 16-bit Galois LFSR, taps 16 14 13 11 */
        lfsr = (uint16_t)((lfsr >> 1) ^ ((lfsr & 1u) ? 0xB400u : 0u));
    }
    return (uint16_t)(((uint32_t)high * 1000u + DUTY_SAMPLES / 2u) / DUTY_SAMPLES);
}

static void cmd_uptime_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int((int32_t)millis());
}

static void cmd_reset_cause_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int(device_reset_cause);
}

static void cmd_rx_dropped_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int(uart_rx_dropped());
}

/* DIAG:ADC? raw results (0..65472); DIAG:ADC:PIN? volts at the MCU pins. */
static void cmd_adc_q(const scpi_params_t *p, uint8_t in_volts)
{
    uint8_t ch;

    (void)p;
    for (ch = 0; ch < ADC_CHANNELS; ch++) {
        uint16_t raw = adc_read(ch);
        if (ch) {
            scpi_out_char(',');
        }
        if (in_volts) {
            scpi_out_fixed((int32_t)(((uint32_t)raw * VDDA_MV) >> 16), 3);
        } else {
            scpi_out_int(raw);
        }
    }
}

static void cmd_adc_count_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int(adc_result_count());
}

/* DIAG:FAN <percent>: duty cycle 0..100 % in 0.1 % steps. */
static void cmd_fan(const scpi_params_t *p, uint8_t arg)
{
    int32_t v;

    (void)arg;
    if (scpi_param_number(&p->p[0], 1, 0, FAN_DUTY_MAX, &v)) {
        fan_set((uint16_t)v);
    }
}

static void cmd_fan_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_fixed(fan_get(), 1);
}

/*
 * DIAG:LOAD:PWM <raw>    set point as raw PWM value 0..LOAD_PWM_TOP
 * DIAG:LOAD:PWM:MEAS?    duty cycle measured on PC1, percent
 * DIAG:LOAD[:STATe] ON|OFF, DIAG:LOAD:REGulation?
 * Bring-up only: no limits and no protections yet.
 */
static void cmd_load_pwm(const scpi_params_t *p, uint8_t arg)
{
    int32_t v;

    (void)arg;
    if (scpi_param_number(&p->p[0], 0, 0, LOAD_PWM_TOP, &v)) {
        load_set_pwm((uint16_t)v);
    }
}

static void cmd_load_q(const scpi_params_t *p, uint8_t what)
{
    (void)p;
    if (what == 0) {
        scpi_out_int(load_get_pwm());
    } else if (what == 1) {
        scpi_out_fixed(sample_duty(&PC_IDR, LOAD_PWM_PIN), 1);
    } else if (what == 2) {
        scpi_out_int(load_is_enabled());
    } else {
        scpi_out_int(load_in_regulation());
    }
}

static void cmd_load_state(const scpi_params_t *p, uint8_t arg)
{
    uint8_t on;

    (void)arg;
    if (!scpi_param_bool(&p->p[0], &on)) {
        return;
    }
    if (on) {
        load_enable();
    } else {
        load_disable();
    }
}

/*
 * DIAG:BEEP [<Hz>[,<ms>]]   tone, default BEEP_DEFAULT_HZ for 200 ms;
 *                           0 ms keeps it on until DIAG:BEEP:STOP
 * DIAG:BEEP?, DIAG:BEEP:STOP, DIAG:BEEP:MEASure? (duty on PD4, percent)
 */
static void cmd_beep(const scpi_params_t *p, uint8_t arg)
{
    int32_t hz = BEEP_DEFAULT_HZ;
    int32_t ms = 200;

    (void)arg;
    if (p->count > 0 && !scpi_param_number(&p->p[0], 0, BEEP_HZ_MIN, BEEP_HZ_MAX, &hz)) {
        return;
    }
    if (p->count > 1 && !scpi_param_number(&p->p[1], 0, 0, 60000, &ms)) {
        return;
    }
    beep_start((uint16_t)hz, (uint16_t)ms);
}

static void cmd_beep_misc(const scpi_params_t *p, uint8_t what)
{
    (void)p;
    if (what == 0) {
        beep_stop();
    } else if (what == 1) {
        scpi_out_int(beep_active());
    } else {
        scpi_out_fixed(sample_duty(&PD_IDR, BIT(4)), 1);
    }
}

/*
 * DIAG:EEPROM:SIZE?
 * DIAG:EEPROM:BYTE <offset>,<value>, DIAG:EEPROM:BYTE? <offset>
 * DIAG:EEPROM:TEST <value>   save a 32-bit test record (two slots, CRC)
 * DIAG:EEPROM:TEST?          "<value>,<slot>"; slot 0 = no valid copy
 * The test record uses the last NV_PAIR_SIZE(4) bytes of the EEPROM, the
 * area left free by the layout in store.h (STORE_RESERVED).
 */
static const nv_record_t test_rec = {
    EEPROM_SIZE - NV_PAIR_SIZE(sizeof(int32_t)), sizeof(int32_t), 0xD1u, 0
};

static void eeprom_error(void)
{
    scpi_push_error(SCPI_ERR_DEVICE_SPECIFIC, "Device-specific error;EEPROM write failed");
}

static void cmd_eeprom(const scpi_params_t *p, uint8_t what)
{
    int32_t a;
    int32_t v = 0;
    uint8_t slot;

    switch (what) {
    case 0:                                         /* SIZE? */
        scpi_out_int(EEPROM_SIZE);
        break;
    case 1:                                         /* BYTE? */
        if (scpi_param_number(&p->p[0], 0, 0, EEPROM_SIZE - 1, &a)) {
            scpi_out_int(eeprom_read_byte((uint16_t)a));
        }
        break;
    case 2:                                         /* BYTE */
        if (scpi_param_number(&p->p[0], 0, 0, EEPROM_SIZE - 1, &a)
            && scpi_param_number(&p->p[1], 0, 0, 255, &v)) {
            uint8_t b = (uint8_t)v;

            if (!eeprom_write((uint16_t)a, &b, 1)) {
                eeprom_error();
            }
        }
        break;
    case 3:                                         /* TEST */
        if (scpi_param_number(&p->p[0], 0, -2000000000L, 2000000000L, &v)
            && !nv_save(&test_rec, &v)) {
            eeprom_error();
        }
        break;
    default:                                        /* TEST? */
        slot = nv_load(&test_rec, &v);
        scpi_out_int(v);
        scpi_out_char(',');
        scpi_out_int(slot);
        break;
    }
}

/*
 * DIAG:INPut?      "<position>,<buttons>,<enc short>,<enc long>,<run short>,<run long>"
 *                  position: encoder detents; buttons: debounced state,
 *                  bit 0 = encoder button, bit 1 = Run
 * DIAG:INPut:RAW?  pin levels, 1 = high: bit 0 = A, 1 = B,
 *                  2 = encoder button, 3 = Run (buttons are active low)
 * DIAG:INPut:CLEar position and counters to 0 (also done by *RST)
 */
static void cmd_input(const scpi_params_t *p, uint8_t what)
{
    uint8_t i;

    (void)p;
    if (what == 0) {
        scpi_out_int(diag_position);
        scpi_out_char(',');
        scpi_out_int(input_buttons());
        for (i = 0; i < 4u; i++) {
            scpi_out_char(',');
            scpi_out_int(diag_count[i]);
        }
    } else if (what == 1) {
        scpi_out_int(input_raw());
    } else {
        diag_input_clear();
    }
}

/*
 * DIAG:DISPlay:TEXT "<upper>"[,"<lower>"]   text as font_render()
 * DIAG:DISPlay:SEGMent <pos>,<bits>          raw segments: pos 0..3 upper,
 *                                            4..6 lower, 7 LEDs
 * DIAG:DISPlay:TEST                          all segments and LEDs on
 * DIAG:DISPlay:BRIGhtness <1..8>, DIAG:DISPlay:BRIGhtness?
 * DIAG:DISPlay[:STATe] ON|OFF
 * DIAG:DISPlay:ACK?                          bit 0 chip A, bit 1 chip B
 */
static void cmd_display(const scpi_params_t *p, uint8_t what)
{
    int32_t a;
    int32_t b;
    uint8_t on;

    switch (what) {
    case 0:                                         /* TEXT */
        display_upper(p->p[0].text);
        if (p->count > 1) {
            display_lower(p->p[1].text);
        }
        break;
    case 1:                                         /* SEGMent */
        if (scpi_param_number(&p->p[0], 0, 0, DISPLAY_POSITIONS - 1, &a)
            && scpi_param_number(&p->p[1], 0, 0, 255, &b)) {
            display_set_raw((uint8_t)a, (uint8_t)b);
        }
        break;
    case 2:                                         /* TEST */
        display_test();
        break;
    case 3:                                         /* BRIGhtness */
        if (scpi_param_number(&p->p[0], 0, DISPLAY_BRIGHTNESS_MIN,
                              DISPLAY_BRIGHTNESS_MAX, &a)) {
            display_brightness((uint8_t)a);
        }
        break;
    case 4:                                         /* BRIGhtness? */
        scpi_out_int(display_get_brightness());
        break;
    case 5:                                         /* STATe */
        if (scpi_param_bool(&p->p[0], &on)) {
            display_enable(on);
        }
        break;
    default:                                        /* ACK? */
        scpi_out_int(display_ack());
        break;
    }
}

const scpi_command_t scpi_device_commands[] = {
    { "*SAV",                          cmd_sav_rcl,       1, 1, 0 },
    { "*RCL",                          cmd_sav_rcl,       1, 1, 1 },
    SCPI_BATTERY_COMMANDS
    { "DIAGnostic:UPTime?",            cmd_uptime_q,      0, 0, 0 },
    { "DIAGnostic:RESet:CAUSe?",       cmd_reset_cause_q, 0, 0, 0 },
    { "DIAGnostic:UART:DROPped?",      cmd_rx_dropped_q,  0, 0, 0 },
    { "DIAGnostic:ADC[:RAW]?",         cmd_adc_q,         0, 0, 0 },
    { "DIAGnostic:ADC:PIN?",           cmd_adc_q,         0, 0, 1 },
    { "DIAGnostic:ADC:COUNt?",         cmd_adc_count_q,   0, 0, 0 },
    { "DIAGnostic:FAN",                cmd_fan,           1, 1, 0 },
    { "DIAGnostic:FAN?",               cmd_fan_q,         0, 0, 0 },
    { "DIAGnostic:LOAD:PWM",           cmd_load_pwm,      1, 1, 0 },
    { "DIAGnostic:LOAD:PWM?",          cmd_load_q,        0, 0, 0 },
    { "DIAGnostic:LOAD:PWM:MEASure?",  cmd_load_q,        0, 0, 1 },
    { "DIAGnostic:LOAD[:STATe]",       cmd_load_state,    1, 1, 0 },
    { "DIAGnostic:LOAD[:STATe]?",      cmd_load_q,        0, 0, 2 },
    { "DIAGnostic:LOAD:REGulation?",   cmd_load_q,        0, 0, 3 },
    { "DIAGnostic:BEEP",               cmd_beep,          0, 2, 0 },
    { "DIAGnostic:BEEP:STOP",          cmd_beep_misc,     0, 0, 0 },
    { "DIAGnostic:BEEP?",              cmd_beep_misc,     0, 0, 1 },
    { "DIAGnostic:BEEP:MEASure?",      cmd_beep_misc,     0, 0, 2 },
    { "DIAGnostic:EEPROM:SIZE?",       cmd_eeprom,        0, 0, 0 },
    { "DIAGnostic:EEPROM:BYTE?",       cmd_eeprom,        1, 1, 1 },
    { "DIAGnostic:EEPROM:BYTE",        cmd_eeprom,        2, 2, 2 },
    { "DIAGnostic:EEPROM:TEST",        cmd_eeprom,        1, 1, 3 },
    { "DIAGnostic:EEPROM:TEST?",       cmd_eeprom,        0, 0, 4 },
    { "DIAGnostic:INPut?",             cmd_input,         0, 0, 0 },
    { "DIAGnostic:INPut:RAW?",         cmd_input,         0, 0, 1 },
    { "DIAGnostic:INPut:CLEar",        cmd_input,         0, 0, 2 },
    { "DIAGnostic:DISPlay:TEXT",       cmd_display,       1, 2, 0 },
    { "DIAGnostic:DISPlay:SEGMent",    cmd_display,       2, 2, 1 },
    { "DIAGnostic:DISPlay:TEST",       cmd_display,       0, 0, 2 },
    { "DIAGnostic:DISPlay:BRIGhtness", cmd_display,       1, 1, 3 },
    { "DIAGnostic:DISPlay:BRIGhtness?",cmd_display,       0, 0, 4 },
    { "DIAGnostic:DISPlay[:STATe]",    cmd_display,       1, 1, 5 },
    { "DIAGnostic:DISPlay:ACK?",       cmd_display,       0, 0, 6 },
};

const uint8_t scpi_device_command_count =
    (uint8_t)(sizeof(scpi_device_commands) / sizeof(scpi_device_commands[0]));
