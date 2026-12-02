/*
 * Device part of the SCPI interface: identity, *RST and the device commands.
 *
 * DIAGnostic commands are for driver bring-up and testing; they are not part
 * of the user-facing command set.
 */
#include "adc.h"
#include "board.h"
#include "fan.h"
#include "scpi.h"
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

void scpi_device_reset(void)
{
    fan_set(0);
}

/* ---- DIAGnostic --------------------------------------------------------- */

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

const scpi_command_t scpi_device_commands[] = {
    { "DIAGnostic:UPTime?",            cmd_uptime_q,      0, 0, 0 },
    { "DIAGnostic:RESet:CAUSe?",       cmd_reset_cause_q, 0, 0, 0 },
    { "DIAGnostic:UART:DROPped?",      cmd_rx_dropped_q,  0, 0, 0 },
    { "DIAGnostic:ADC[:RAW]?",         cmd_adc_q,         0, 0, 0 },
    { "DIAGnostic:ADC:PIN?",           cmd_adc_q,         0, 0, 1 },
    { "DIAGnostic:ADC:COUNt?",         cmd_adc_count_q,   0, 0, 0 },
    { "DIAGnostic:FAN",                cmd_fan,           1, 1, 0 },
    { "DIAGnostic:FAN?",               cmd_fan_q,         0, 0, 0 },
};

const uint8_t scpi_device_command_count =
    (uint8_t)(sizeof(scpi_device_commands) / sizeof(scpi_device_commands[0]));
