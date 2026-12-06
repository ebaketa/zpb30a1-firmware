/*
 * Device part of the SCPI interface (see scpi_device.c). The SCPI core in
 * protocol/scpi/ reaches it through the hooks in scpi.h; the application
 * starts it and passes it the input events.
 */
#ifndef SCPI_DEVICE_H
#define SCPI_DEVICE_H

#include <stdint.h>
#include "store.h"

/*
 * Resources a DIAG command has taken over from the application. The
 * application leaves them alone until *RST clears the bits; a protection
 * fault still switches the load off.
 */
#define DEVICE_DIAG_FAN      0x01u
#define DEVICE_DIAG_LOAD     0x02u
#define DEVICE_DIAG_DISPLAY  0x04u

extern uint8_t device_reset_cause;  /* reset flags, reported by DIAG */
extern uint8_t device_diag_owner;   /* DEVICE_DIAG_x */

void device_init(void);
/* Encoder steps and button events, counted for DIAG:INPut?. */
void device_input(int8_t steps, uint8_t events);

/* Live settings, edited by the user interface. */
settings_t *device_settings(void);
/* Store the current settings as power-on settings; 0 on EEPROM error. */
uint8_t device_settings_save(void);

#endif /* SCPI_DEVICE_H */
