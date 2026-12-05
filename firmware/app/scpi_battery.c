#include "scpi_battery.h"

bt_t battery;

static const char *const state_names[] = { "IDLE", "RUN", "PAUS", "DONE" };
static const char *const end_names[] = {
    "NONE", "VOLT", "TIME", "CAP", "ENER", "ABOR", "FAUL"
};

void scpi_battery_reset(void)
{
    bt_init(&battery);
    battery.cfg.current_ma = BATT_DEFAULT_CURRENT_MA;
    battery.cfg.cutoff_mv = BATT_DEFAULT_CUTOFF_MV;
}

static void conflict(const char *text)
{
    scpi_push_error(SCPI_ERR_SETTINGS_CONFLICT, text);
}

static void report(bt_err_t err)
{
    if (err == BT_ERR_VOLTAGE_LOW) {
        conflict("Settings conflict;Battery voltage at or below cut-off");
    } else if (err == BT_ERR_STATE) {
        conflict("Settings conflict;Not allowed in this test state");
    } else if (err != BT_OK) {
        conflict("Settings conflict;Current or cut-off voltage not set");
    }
}

/* mAh + fraction in 0.001 mAh -> value in units of 0.1 mAh (4 decimals of
 * Ah), limited to the int32 range of the output. */
static int32_t tenth_milli(uint32_t whole, uint16_t frac)
{
    if (whole > 200000000UL) {
        whole = 200000000UL;
    }
    return (int32_t)(whole * 10u + frac / 100u);
}

static void out_capacity(void)
{
    scpi_out_fixed(tenth_milli(battery.cnt.mah, counters_mah_frac(&battery.cnt)), 4);
}

static void out_energy(void)
{
    scpi_out_fixed(tenth_milli(battery.cnt.mwh, counters_mwh_frac(&battery.cnt)), 4);
}

static uint8_t number(const scpi_params_t *p, uint8_t decimals,
                      int32_t min, int32_t max, int32_t *v)
{
    return scpi_param_number(&p->p[0], decimals, min, max, v);
}

void scpi_battery_cmd(const scpi_params_t *p, uint8_t what)
{
    bt_config_t *cfg = &battery.cfg;
    int32_t v;

    switch (what) {
    case 0:                                         /* CURRent */
        if (number(p, 3, BATT_CURRENT_MIN_MA, BATT_CURRENT_MAX_MA, &v)) {
            cfg->current_ma = (uint16_t)v;
        }
        break;
    case 1:
        scpi_out_fixed(cfg->current_ma, 3);
        break;
    case 2:                                         /* STOP:VOLTage */
        if (number(p, 3, BATT_CUTOFF_MIN_MV, BATT_CUTOFF_MAX_MV, &v)) {
            if (battery.state == BT_RUNNING) {
                report(BT_ERR_STATE);
            } else {
                cfg->cutoff_mv = (uint16_t)v;
            }
        }
        break;
    case 3:
        scpi_out_fixed(cfg->cutoff_mv, 3);
        break;
    case 4:                                         /* STOP:TIME */
        if (number(p, 0, 0, (int32_t)BATT_TIME_MAX_S, &v)) {
            cfg->limit_s = (uint32_t)v;
        }
        break;
    case 5:
        scpi_out_int((int32_t)cfg->limit_s);
        break;
    case 6:                                         /* STOP:CAPacity */
        if (number(p, 3, 0, (int32_t)BATT_CAPACITY_MAX_MAH, &v)) {
            cfg->limit_mah = (uint32_t)v;
        }
        break;
    case 7:
        scpi_out_fixed((int32_t)cfg->limit_mah, 3);
        break;
    case 8:                                         /* STOP:ENERgy */
        if (number(p, 3, 0, (int32_t)BATT_ENERGY_MAX_MWH, &v)) {
            cfg->limit_mwh = (uint32_t)v;
        }
        break;
    case 9:
        scpi_out_fixed((int32_t)cfg->limit_mwh, 3);
        break;
    case 10:                                        /* STARt */
        if (battery.state == BT_DONE) {
            bt_reset(&battery);
        }
        report(bt_start(&battery, battery_port_voltage_mv()));
        break;
    case 11:                                        /* PAUSe */
        report(bt_pause(&battery));
        break;
    case 12:                                        /* RESume */
        report(bt_resume(&battery, battery_port_voltage_mv()));
        break;
    case 13:                                        /* ABORt */
        report(bt_stop(&battery));
        break;
    case 14:                                        /* CLEar */
        bt_reset(&battery);
        break;
    case 15:
        scpi_out_str(state_names[battery.state]);
        break;
    case 16:
        scpi_out_str(end_names[battery.end]);
        break;
    case 17:
        out_capacity();
        break;
    case 18:
        out_energy();
        break;
    case 19:
        scpi_out_int((int32_t)battery.cnt.seconds);
        break;
    default:                                        /* FETCh? */
        scpi_out_fixed(battery_port_voltage_mv(), 3);
        scpi_out_char(',');
        scpi_out_fixed(battery_port_current_ma(), 3);
        scpi_out_char(',');
        out_capacity();
        scpi_out_char(',');
        out_energy();
        scpi_out_char(',');
        scpi_out_int((int32_t)battery.cnt.seconds);
        scpi_out_char(',');
        scpi_out_str(state_names[battery.state]);
        break;
    }
}
