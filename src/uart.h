#ifndef UART_H
#define UART_H

#include <stdint.h>
#include "stm8s105.h"

/*
 * UART2 on PD5 (TX) / PD6 (RX), 115200 8N1, baud rate derived from F_MASTER.
 * TX and RX are interrupt driven through ring buffers.
 */
#define UART_RX_BUF_SIZE  64u   /* must be a power of two, <= 128 */
#define UART_TX_BUF_SIZE  64u   /* must be a power of two, <= 128 */

void uart_init(void);
void uart_putc(char c);

/* Returns 1 and stores the byte in *c, or 0 if the buffer is empty. */
uint8_t uart_getc(char *c);
/* Number of bytes dropped because the buffer was full or the UART overran. */
uint8_t uart_rx_dropped(void);

/* ISR prototype must be visible in main.c for the vector table. */
void uart2_tx_isr(void) __interrupt(IRQ_UART2_TX);
void uart2_rx_isr(void) __interrupt(IRQ_UART2_RX);

#endif /* UART_H */
