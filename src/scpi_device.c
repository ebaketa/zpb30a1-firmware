/*
 * Device part of the SCPI interface: identity, *RST and the device commands.
 *
 * DIAGnostic commands are for driver bring-up and testing; they are not part
 * of the user-facing command set.
 */
#include "board.h"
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
#if HAVE_LED
    LED_ODR &= (uint8_t)~LED_PIN;
#endif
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

#if HAVE_LED
static void cmd_led(const scpi_params_t *p, uint8_t arg)
{
    uint8_t on;

    (void)arg;
    if (!scpi_param_bool(&p->p[0], &on)) {
        return;
    }
    if (on) {
        LED_ODR |= LED_PIN;
    } else {
        LED_ODR &= (uint8_t)~LED_PIN;
    }
}

static void cmd_led_q(const scpi_params_t *p, uint8_t arg)
{
    (void)p;
    (void)arg;
    scpi_out_int((LED_ODR & LED_PIN) ? 1 : 0);
}
#endif

const scpi_command_t scpi_device_commands[] = {
    { "DIAGnostic:UPTime?",            cmd_uptime_q,      0, 0, 0 },
    { "DIAGnostic:RESet:CAUSe?",       cmd_reset_cause_q, 0, 0, 0 },
    { "DIAGnostic:UART:DROPped?",      cmd_rx_dropped_q,  0, 0, 0 },
#if HAVE_LED
    { "DIAGnostic:LED",                cmd_led,           1, 1, 0 },
    { "DIAGnostic:LED?",               cmd_led_q,         0, 0, 0 },
#endif
};

const uint8_t scpi_device_command_count =
    (uint8_t)(sizeof(scpi_device_commands) / sizeof(scpi_device_commands[0]));
