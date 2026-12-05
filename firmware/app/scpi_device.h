/*
 * Device part of the SCPI interface (see scpi_device.c). The SCPI core in
 * protocol/scpi/ reaches it through the hooks in scpi.h; the application
 * starts and polls it.
 */
#ifndef SCPI_DEVICE_H
#define SCPI_DEVICE_H

#include <stdint.h>

extern uint8_t device_reset_cause;  /* reset flags, reported by DIAG */

void device_init(void);
void device_poll(void);

#endif /* SCPI_DEVICE_H */
