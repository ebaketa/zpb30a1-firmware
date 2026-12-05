#include "adc.h"
#include "app.h"
#include "beep.h"
#include "display.h"
#include "fan.h"
#include "input.h"
#include "load.h"
#include "platform.h"
#include "scpi.h"
#include "scpi_device.h"
#include "systick.h"
#include "uart.h"

void app_init(void)
{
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
    device_init();
}

void app_poll(void)
{
    char c;

    while (uart_getc(&c)) {
        scpi_feed(c);
    }
    scpi_poll(millis());
    beep_poll(millis());
    device_poll();
    display_poll(millis());
    watchdog_kick();
}
