#ifndef FANCTL_H
#define FANCTL_H

#include <stdint.h>

/*
 * Temperature-controlled fan (hardware independent, tested on the PC).
 *
 *   below FANCTL_ON_DC          off (stays on down to FANCTL_OFF_DC)
 *   FANCTL_ON_DC..FANCTL_FULL_DC   FANCTL_MIN_DUTY .. 100 %, linear
 *   from FANCTL_FULL_DC         100 %
 *   invalid temperature         100 % (fail safe)
 *
 * From standstill the fan first gets 100 % for FANCTL_KICK_MS, because a
 * small fan may not start at the minimum duty cycle. Temperatures as in
 * herm's firmware (fan on at 40 degC, full at 75 degC, 5 degC hysteresis);
 * the minimum duty is a guess until the fan is tried on the board.
 */
#define FANCTL_ON_DC     400        /* 0.1 degC */
#define FANCTL_OFF_DC    350
#define FANCTL_FULL_DC   750
#define FANCTL_MIN_DUTY  300u       /* 0.1 % */
#define FANCTL_MAX_DUTY  1000u
#define FANCTL_KICK_MS   500u

typedef struct {
    uint8_t running;
    uint16_t kick_ms;       /* time left at full speed after a start */
} fanctl_t;

void fanctl_init(fanctl_t *f);
/*
 * Call regularly. `temp_valid` = 0 when the sensor reading is out of range
 * (see protect.h). Returns the duty cycle for fan_set(), 0..1000.
 */
uint16_t fanctl_update(fanctl_t *f, int16_t temp_dc, uint8_t temp_valid,
                       uint16_t dt_ms);

#endif /* FANCTL_H */
