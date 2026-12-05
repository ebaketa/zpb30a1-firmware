/*
 * Host test of the BATTery SCPI commands (src/scpi_battery.c) on the SCPI
 * core, with a simulated battery voltage.
 */
#include <stdio.h>
#include <string.h>

#include "scpi.h"
#include "scpi_battery.h"

static char out[512];
static size_t out_len;
static uint16_t sim_mv;
static uint16_t sim_ma;

const char scpi_idn[] = "Baketa,ZPB30A1,000,0.0.1";

void scpi_port_putc(char c)
{
    if (out_len < sizeof(out) - 1) {
        out[out_len++] = c;
        out[out_len] = '\0';
    }
}

void scpi_device_reset(void)
{
    scpi_battery_reset();
}

uint16_t battery_port_voltage_mv(void)
{
    return sim_mv;
}

uint16_t battery_port_current_ma(void)
{
    return sim_ma;
}

const scpi_command_t scpi_device_commands[] = {
    SCPI_BATTERY_COMMANDS
};
const uint8_t scpi_device_command_count =
    (uint8_t)(sizeof(scpi_device_commands) / sizeof(scpi_device_commands[0]));

static int failures;
static int checks;

static const char *send(const char *line)
{
    out_len = 0;
    out[0] = '\0';
    while (*line) {
        scpi_feed(*line++);
    }
    scpi_feed('\n');
    return out;
}

static void expect(const char *line, const char *response)
{
    const char *got = send(line);

    checks++;
    if (strcmp(got, response) != 0) {
        failures++;
        printf("FAIL: %-40s expected \"%s\" got \"%s\"\n", line, response, got);
    }
}

static void expect_error(const char *line, const char *error)
{
    char want[160];

    send("*CLS");
    send(line);
    snprintf(want, sizeof(want), "%s\n", error);
    expect("SYST:ERR?", want);
}

/* Discharge for `ms` at the simulated voltage and current. */
static void run(uint32_t ms)
{
    while (ms > 0) {
        uint16_t dt = ms < 100u ? (uint16_t)ms : 100u;
        bt_update(&battery, sim_mv, bt_load_on(&battery) ? sim_ma : 0, dt);
        ms -= dt;
    }
}

int main(void)
{
    scpi_init();
    scpi_battery_reset();

    /* Defaults and settings. */
    expect("BATT:CURR?", "1.000\n");
    expect("BATT:STOP:VOLT?", "3.000\n");
    expect("BATT:STOP:TIME?;CAP?;ENER?", "0;0.000;0.000\n");
    expect("BATT:STAT?;END?", "IDLE;NONE\n");
    expect("BATTERY:CURRENT 2.5;CURRENT?", "2.500\n");
    expect("batt:curr 0.1234;curr?", "0.123\n");
    expect("BATT:STOP:VOLT 2.75;VOLT?", "2.750\n");
    expect("BATT:STOP:TIME 3600;TIME?", "3600\n");
    expect("BATT:STOP:CAP 1.5;CAP?", "1.500\n");
    expect("BATT:STOP:ENER 12.345;ENER?", "12.345\n");
    expect("BATT:CURR MAX;CURR?", "10.000\n");
    expect("BATT:CURR MIN;CURR?", "0.100\n");
    expect_error("BATT:CURR 0.05", "-222,\"Data out of range\"");
    expect_error("BATT:CURR 10.001", "-222,\"Data out of range\"");
    expect_error("BATT:STOP:VOLT 0", "-222,\"Data out of range\"");
    expect_error("BATT:STOP:VOLT 29.5", "-222,\"Data out of range\"");
    expect_error("BATT:STOP:TIME -1", "-222,\"Data out of range\"");
    expect_error("BATT:CURR", "-109,\"Missing parameter\"");
    expect_error("BATT:STAR 1", "-108,\"Parameter not allowed\"");

    /* *RST restores the defaults. */
    expect("*RST;:BATT:CURR?;STOP:VOLT?;TIME?", "1.000;3.000;0\n");

    /* No battery: start refused, nothing changes. */
    sim_mv = 0;
    expect_error("BATT:STAR", "-221,\"Settings conflict;Battery voltage at or below cut-off\"");
    expect("BATT:STAT?", "IDLE\n");
    sim_mv = 3000;
    expect_error("BATT:STAR", "-221,\"Settings conflict;Battery voltage at or below cut-off\"");

    /* State errors. */
    expect_error("BATT:PAUS", "-221,\"Settings conflict;Not allowed in this test state\"");
    expect_error("BATT:RES", "-221,\"Settings conflict;Not allowed in this test state\"");
    expect_error("BATT:ABOR", "-221,\"Settings conflict;Not allowed in this test state\"");

    /* A test: 2 A at 3.7 V for 30 min, then the cut-off. */
    sim_mv = 4100;
    sim_ma = 2000;
    expect("BATT:CURR 2;STAR;STAT?", "RUN\n");
    expect("SYST:ERR?", "0,\"No error\"\n");
    expect_error("BATT:STAR", "-221,\"Settings conflict;Not allowed in this test state\"");
    expect_error("BATT:STOP:VOLT 2.5", "-221,\"Settings conflict;Not allowed in this test state\"");
    expect("BATT:STOP:VOLT?", "3.000\n");
    sim_mv = 3700;
    run(1800000UL);
    expect("BATT:CAP?;ENER?;TIME?", "1.0000;3.7000;1800\n");
    expect("BATT:FETC?", "3.700,2.000,1.0000,3.7000,1800,RUN\n");

    /* Pause: counting stops; the cut-off may change; resume. */
    expect("BATT:PAUS;STAT?", "PAUS\n");
    run(60000);
    expect("BATT:TIME?", "1800\n");
    expect("BATT:STOP:VOLT 2.9;VOLT?", "2.900\n");
    sim_mv = 2800;
    expect_error("BATT:RES", "-221,\"Settings conflict;Battery voltage at or below cut-off\"");
    sim_mv = 3600;
    expect("BATT:RES;STAT?", "RUN\n");
    run(1800);                                      /* 1 mAh at 2 A */
    expect("BATT:CAP?", "1.0010\n");

    /* Below the cut-off for 1 s: done, results kept. */
    sim_mv = 2800;
    run(1000);
    expect("BATT:STAT?;END?", "DONE;VOLT\n");
    expect("BATT:CAP?;TIME?", "1.0015;1802\n");

    /* Start again clears the old results. */
    sim_mv = 4000;
    expect("BATT:STAR;STAT?;CAP?;TIME?", "RUN;0.0000;0\n");
    expect("BATT:ABOR;STAT?;END?", "DONE;ABOR\n");
    expect("BATT:CLE;STAT?;END?", "IDLE;NONE\n");

    /* Limits end the test. */
    expect("BATT:STOP:CAP 0.5;:BATT:STAR", "");
    run(3600000UL);
    expect("BATT:STAT?;END?;CAP?", "DONE;CAP;0.5000\n");
    expect("BATT:CLE;STOP:CAP 0;ENER 1;:BATT:STAR", "");
    run(3600000UL);
    expect("BATT:END?;ENER?", "ENER;1.0000\n");
    expect("BATT:CLE;STOP:ENER 0;TIME 90;:BATT:STAR", "");
    run(3600000UL);
    expect("BATT:END?;TIME?", "TIME;90\n");

    /* CLEar while running stops the load. */
    expect("BATT:CLE;STOP:TIME 0;:BATT:STAR;STAT?", "RUN\n");
    expect("BATT:CLE;STAT?", "IDLE\n");
    if (bt_load_on(&battery)) {
        failures++;
        printf("FAIL: load still on after BATT:CLE\n");
    }

    printf("test_scpi_battery: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
