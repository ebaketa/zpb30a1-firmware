#include "board.h"
#include "systick.h"   /* ISR prototypes must be visible here for the vector table */
#include "uart.h"

void main(void)
{
    uint8_t reset_cause;
    uint32_t last = 0;
    uint16_t blink_ms = 500;

    board_init_safe();
    clock_init();

    reset_cause = RST_SR;
    RST_SR = 0x1F;              /* clear flags (write 1 to clear) */

    systick_init();
    uart_init();
    enable_interrupts();

    uart_puts("\n" BOARD_NAME " firmware\nRST_SR=0x");
    uart_put_hex8(reset_cause);
    uart_puts("\n");

    for (;;) {
        uint32_t now = millis();

        char c;

        /* Diagnostic: echo received bytes and switch to fast blink once
         * anything has been received, so RX can be checked by the LED alone. */
        while (uart_getc(&c)) {
            uart_putc(c);
            blink_ms = 100;
        }

        if ((uint32_t)(now - last) >= blink_ms) {
            last = now;
#if HAVE_LED
            LED_ODR ^= LED_PIN;
#endif
            uart_puts("t=");
            uart_put_u32(now);
            uart_puts(" ms drop=");
            uart_put_u32(uart_rx_dropped());
            uart_puts("\n");
        }
    }
}
