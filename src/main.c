#include "adc.h"     /* ISR prototypes must be visible here for the vector table */
#include "beep.h"
#include "board.h"
#include "fan.h"
#include "load.h"
#include "scpi.h"
#include "systick.h"   /* ISR prototypes must be visible here for the vector table */
#include "uart.h"

extern uint8_t device_reset_cause;

void main(void)
{
    board_init_safe();
    clock_init();

    device_reset_cause = RST_SR;
    RST_SR = 0x1F;              /* clear flags (write 1 to clear) */

    load_init();                /* load stays off */
    systick_init();
    uart_init();
    adc_init();
    fan_init();
    beep_init();
    scpi_init();
    enable_interrupts();

    for (;;) {
        char c;

        while (uart_getc(&c)) {
            scpi_feed(c);
        }
        scpi_poll(millis());
        beep_poll(millis());
    }
}
