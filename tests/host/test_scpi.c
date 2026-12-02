/*
 * Host test of the SCPI core (src/scpi*.c without scpi_device.c).
 * Build and run with `make test`.
 */
#include <stdio.h>
#include <string.h>
#include "scpi.h"

/* ---- Test device -------------------------------------------------------- */

static char out[512];
static size_t out_len;
static int32_t last_value;
static uint8_t last_bool;
static int reset_calls;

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
    reset_calls++;
}

static void cmd_value(const scpi_params_t *p, uint8_t decimals)
{
    scpi_param_number(&p->p[0], decimals, -30000000L, 30000000L, &last_value);
}

static void cmd_value_q(const scpi_params_t *p, uint8_t decimals)
{
    (void)p;
    scpi_out_fixed(last_value, decimals);
}

static void cmd_bool(const scpi_params_t *p, uint8_t arg)
{
    (void)arg;
    scpi_param_bool(&p->p[0], &last_bool);
}

static void cmd_bool_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int(last_bool);
}

static void cmd_echo_q(const scpi_params_t *p, uint8_t arg)
{
    uint8_t i;

    (void)arg;
    for (i = 0; i < p->count; i++) {
        if (i) {
            scpi_out_char(',');
        }
        scpi_out_char('[');
        scpi_out_str(p->p[i].text);
        scpi_out_char(']');
    }
}

static const char *const modes[] = { "FIXed", "LIST", "IMMediate" };
static uint8_t last_mode;

static void cmd_mode(const scpi_params_t *p, uint8_t arg)
{
    (void)arg;
    scpi_param_choice(&p->p[0], modes, 3, &last_mode);
}

static void cmd_mode_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_str(modes[last_mode]);
}

const scpi_command_t scpi_device_commands[] = {
    { "[SOURce:]CURRent[:LEVel]",  cmd_value,   1, 1, 3 },
    { "[SOURce:]CURRent[:LEVel]?", cmd_value_q, 0, 0, 3 },
    { "[SOURce:]CURRent:MODE",     cmd_mode,    1, 1, 0 },
    { "[SOURce:]CURRent:MODE?",    cmd_mode_q,  0, 0, 0 },
    { "INPut[:STATe]",             cmd_bool,    1, 1, 0 },
    { "INPut[:STATe]?",            cmd_bool_q,  0, 0, 0 },
    { "TEST:ECHO?",                cmd_echo_q,  0, 4, 0 },
};
const uint8_t scpi_device_command_count =
    (uint8_t)(sizeof(scpi_device_commands) / sizeof(scpi_device_commands[0]));

/* ---- Harness ------------------------------------------------------------ */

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
        printf("FAIL: %-36s expected \"%s\" got \"%s\"\n", line, response, got);
    }
}

/* Send a line, then check the error queue in one go. */
static void expect_error(const char *line, const char *error)
{
    char want[160];

    send("*CLS");
    send(line);
    snprintf(want, sizeof(want), "%s\n", error);
    expect("SYST:ERR?", want);
}

int main(void)
{
    scpi_init();

    /* Power-on: PON set, no errors. */
    expect("*ESR?", "128\n");
    expect("*ESR?", "0\n");
    expect("SYST:ERR?", "0,\"No error\"\n");

    /* Identity, short/long form, case, compound messages. */
    expect("*IDN?", "Baketa,ZPB30A1,000,0.0.1\n");
    expect("*idn?", "Baketa,ZPB30A1,000,0.0.1\n");
    expect("SYSTem:VERSion?", "1999.0\n");
    expect("syst:vers?", "1999.0\n");
    expect("SYST:VERS?;*OPC?", "1999.0;1\n");
    expect("  *OPC?  ;  ;*OPC?  ", "1;1\n");
    expect("*RST", "");
    expect("*OPC;*ESR?", "1\n");
    expect("", "");

    /* Optional nodes and relative paths. */
    expect("CURR 1.5;CURR?", "1.500\n");
    expect("SOUR:CURR:LEV 2;:SOURCE:CURRENT?", "2.000\n");
    expect("SOUR:CURR:LEV 0.25;LEV?", "0.250\n");
    expect_error("SOUR:CURR 0.25;LEV?", "-113,\"Undefined header\"");
    expect("SOUR:CURR:MODE LIST;MODE?", "LIST\n");
    expect("CURR:MODE imm;:CURR:MODE?", "IMMediate\n");

    /* Numbers. */
    expect("CURR 0.0005;CURR?", "0.001\n");
    expect("CURR 0.0004;CURR?", "0.000\n");
    expect("CURR -0.0005;CURR?", "-0.001\n");
    expect("CURR 1.2E3;CURR?", "1200.000\n");
    expect("CURR 12e-3;CURR?", "0.012\n");
    expect("CURR .5;CURR?", "0.500\n");
    expect("CURR +7.;CURR?", "7.000\n");
    expect("CURR #H1F;CURR?", "31.000\n");
    expect("CURR #B101;CURR?", "5.000\n");
    expect("CURR #Q17;CURR?", "15.000\n");
    expect("CURR MAX;CURR?", "30000.000\n");
    expect("CURR minimum;CURR?", "-30000.000\n");
    expect("CURR 0.000000000000000000001;CURR?", "0.000\n");

    /* Booleans. */
    expect("INP ON;INP?", "1\n");
    expect("INP off;INP?", "0\n");
    expect("INP 2;INP?", "1\n");
    expect("INP:STAT 0;:INP?", "0\n");

    /* Parameters and strings. */
    expect("TEST:ECHO? 1,two , \"a,b;c\"", "[1],[two],[a,b;c]\n");
    expect("TEST:ECHO? 'it''s'", "[it's]\n");
    expect("TEST:ECHO?", "");

    /* Errors. */
    expect_error("FOO", "-113,\"Undefined header\"");
    expect_error("*FOO", "-113,\"Undefined header\"");
    expect_error("CURR", "-109,\"Missing parameter\"");
    expect_error("*IDN? 1", "-108,\"Parameter not allowed\"");
    expect_error("CURR abc", "-104,\"Data type error\"");
    expect_error("CURR 1.2.3", "-120,\"Numeric data error\"");
    expect_error("CURR 1E", "-120,\"Numeric data error\"");
    expect_error("CURR #H", "-120,\"Numeric data error\"");
    expect_error("CURR #HG", "-120,\"Numeric data error\"");
    expect_error("CURR 30001", "-222,\"Data out of range\"");
    expect_error("CURR 1E40", "-222,\"Data out of range\"");
    expect_error("CURR 99999999999", "-222,\"Data out of range\"");
    expect_error("CURR \"1\"", "-104,\"Data type error\"");
    expect_error("CURR:MODE XYZ", "-224,\"Illegal parameter value\"");
    expect_error("INP MAYBE", "-224,\"Illegal parameter value\"");
    expect_error("CURR 1 2", "-103,\"Invalid separator\"");
    expect_error("TEST:ECHO? 1,,2", "-102,\"Syntax error\"");
    expect_error("TEST:ECHO? \"abc", "-151,\"Invalid string data\"");
    expect_error("TEST:ECHO? \"a\"b", "-103,\"Invalid separator\"");
    expect_error("TEST:ECHO? 1,2,3,4,5", "-108,\"Parameter not allowed\"");
    expect_error("CURR,1", "-111,\"Header separator error\"");
    expect_error("CURR=1", "-101,\"Invalid character\"");
    expect_error("1CURR", "-102,\"Syntax error\"");
    expect_error("*1", "-102,\"Syntax error\"");
    expect_error("CURRENTLEVELXYZ 1", "-112,\"Program mnemonic too long\"");

    /* A command error ends the message: the second query is not run. */
    send("*CLS");
    expect("FOO;*OPC?", "");
    expect("SYST:ERR:COUN?", "1\n");

    /* Error queue: ESR class bits, ALL?, overflow. */
    send("*CLS");
    send("FOO");
    send("CURR 99999");
    expect("*ESR?", "48\n");
    expect("SYST:ERR:ALL?", "-113,\"Undefined header\",-222,\"Data out of range\"\n");
    expect("SYST:ERR:ALL?", "0,\"No error\"\n");
    for (int i = 0; i < 10; i++) {
        send("FOO");
    }
    expect("SYST:ERR:COUN?", "8\n");
    for (int i = 0; i < 7; i++) {
        send("SYST:ERR?");
    }
    expect("SYST:ERR?", "-350,\"Queue overflow\"\n");

    /* Status byte, ESE, SRE. */
    send("*CLS");
    expect("*ESE 32;*ESE?", "32\n");
    expect("*SRE 255;*SRE?", "191\n");
    expect("*STB?", "0\n");
    send("FOO");
    expect("*STB?", "100\n");                /* EAV + ESB + MSS */
    expect("*ESE 256", "");
    expect("SYST:ERR?", "-113,\"Undefined header\"\n");
    expect("SYST:ERR?", "-222,\"Data out of range\"\n");
    send("*CLS;*ESE 0;*SRE 0");

    /* STATus registers. */
    expect("STAT:QUES:ENAB 512;ENAB?", "512\n");
    expect("STAT:QUES:ENAB 65535;ENAB?", "32767\n");
    expect("STAT:QUES:PTR?;NTR?", "32767;0\n");
    expect("STAT:QUES:NTR MAX;NTR?", "32767\n");
    expect("STAT:QUES:NTR DEF;NTR?", "0\n");
    scpi_set_condition(&scpi_ques, 0x0004);
    expect("STAT:QUES:COND?;:STAT:QUES?;:STAT:QUES?", "4;4;0\n");
    expect("STAT:PRES;:STAT:QUES:ENAB?", "0\n");
    scpi_set_condition(&scpi_oper, 0x0010);
    expect("STAT:OPER:ENAB 16;*STB?", "128\n");
    expect("STAT:OPER:EVEN?;:STAT:OPER:COND?", "16;16\n");

    /* Input handling: CR ignored, overrun, unterminated line. */
    expect("*OPC?\r", "1\n");
    send("*CLS");
    {
        char longline[200];
        memset(longline, 'A', sizeof(longline) - 1);
        longline[sizeof(longline) - 1] = '\0';
        expect(longline, "");
        expect("SYST:ERR?", "-363,\"Input buffer overrun\"\n");
    }
    send("*CLS");
    scpi_poll(1000);
    scpi_feed('*');
    scpi_poll(1100);
    scpi_poll(1700);
    expect("SYST:ERR?", "-420,\"Query UNTERMINATED;Incomplete command discarded\"\n");

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
