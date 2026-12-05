/*
 * Interrupt service routines of the STM8S105 port.
 *
 * SDCC builds the vector table from the prototypes visible in the file that
 * contains main(), so src/main.c includes this file.
 */
#ifndef ISR_H
#define ISR_H

#include "stm8s105.h"

void adc1_isr(void) __interrupt(IRQ_ADC1);
void tim4_isr(void) __interrupt(IRQ_TIM4_UPD);
void uart2_tx_isr(void) __interrupt(IRQ_UART2_TX);
void uart2_rx_isr(void) __interrupt(IRQ_UART2_RX);

#endif /* ISR_H */
