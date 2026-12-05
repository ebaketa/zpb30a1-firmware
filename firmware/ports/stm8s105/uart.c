#include "board.h"
#include "isr.h"
#include "uart.h"

#define BAUDRATE   115200UL
#define UART_DIV   ((F_MASTER + BAUDRATE / 2) / BAUDRATE)   /* 16 MHz: 139 -> 0.08 % error */

/* Baud rate error must stay below 2 % (in 1/1000). */
#if ((F_MASTER / UART_DIV > BAUDRATE) ? (F_MASTER / UART_DIV - BAUDRATE) : (BAUDRATE - F_MASTER / UART_DIV)) * 1000UL / BAUDRATE >= 20
#  error "Baud rate error too large for this F_MASTER"
#endif

#define RX_MASK    (UART_RX_BUF_SIZE - 1u)
#define TX_MASK    (UART_TX_BUF_SIZE - 1u)

#if (UART_RX_BUF_SIZE & RX_MASK) != 0 || UART_RX_BUF_SIZE > 128u
#  error "UART_RX_BUF_SIZE must be a power of two <= 128"
#endif
#if (UART_TX_BUF_SIZE & TX_MASK) != 0 || UART_TX_BUF_SIZE > 128u
#  error "UART_TX_BUF_SIZE must be a power of two <= 128"
#endif

/*
 * Single producer (ISR writes head) / single consumer (main reads tail).
 * Both indices are 8-bit, so reads and writes are atomic on STM8.
 */
static volatile char rx_buf[UART_RX_BUF_SIZE];
static volatile uint8_t rx_head;
static volatile uint8_t rx_tail;
static volatile uint8_t rx_dropped;

/* Main writes tx_head, the TX ISR writes tx_tail. */
static volatile char tx_buf[UART_TX_BUF_SIZE];
static volatile uint8_t tx_head;
static volatile uint8_t tx_tail;

void uart_init(void)
{
    CLK_PCKENR1 |= CLK_PCKENR1_UART2;

    /* BRR2 must be written before BRR1. */
    UART2_BRR2 = (uint8_t)(((UART_DIV >> 8) & 0xF0) | (UART_DIV & 0x0F));
    UART2_BRR1 = (uint8_t)(UART_DIV >> 4);
    UART2_CR1 = 0;              /* 8 data bits, no parity */
    UART2_CR3 = 0;              /* 1 stop bit */
    rx_head = 0;
    rx_tail = 0;
    rx_dropped = 0;
    tx_head = 0;
    tx_tail = 0;
    UART2_CR2 = UART_CR2_TEN | UART_CR2_REN | UART_CR2_RIEN;
}

void uart2_rx_isr(void) __interrupt(IRQ_UART2_RX)
{
    /* Reading SR then DR clears RXNE and the overrun flag. */
    uint8_t sr = UART2_SR;
    char c = (char)UART2_DR;
    uint8_t next = (uint8_t)((rx_head + 1u) & RX_MASK);

    if (sr & UART_SR_OR) {
        rx_dropped++;
    }
    if (next == rx_tail) {
        rx_dropped++;           /* buffer full, drop the byte */
        return;
    }
    rx_buf[rx_head] = c;
    rx_head = next;
}

uint8_t uart_getc(char *c)
{
    uint8_t tail = rx_tail;

    if (tail == rx_head) {
        return 0;
    }
    *c = rx_buf[tail];
    rx_tail = (uint8_t)((tail + 1u) & RX_MASK);
    return 1;
}

uint8_t uart_rx_dropped(void)
{
    return rx_dropped;
}

/*
 * Queue one byte. Waits only while the TX buffer is full, so interrupts must
 * be enabled before anything is sent.
 */
void uart_putc(char c)
{
    uint8_t next = (uint8_t)((tx_head + 1u) & TX_MASK);

    while (next == tx_tail) {
        /* wait for the ISR to make room */
    }
    tx_buf[tx_head] = c;
    tx_head = next;
    UART2_CR2 |= UART_CR2_TIEN;
}

void uart2_tx_isr(void) __interrupt(IRQ_UART2_TX)
{
    uint8_t tail = tx_tail;

    if (tail == tx_head) {
        UART2_CR2 &= (uint8_t)~UART_CR2_TIEN;   /* nothing left to send */
        return;
    }
    UART2_DR = (uint8_t)tx_buf[tail];
    tx_tail = (uint8_t)((tail + 1u) & TX_MASK);
}
