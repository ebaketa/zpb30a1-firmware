#include "fanctl.h"

void fanctl_init(fanctl_t *f)
{
    f->running = 0;
    f->kick_ms = 0;
}

static uint16_t curve(int16_t t)
{
    if (t >= FANCTL_FULL_DC) {
        return FANCTL_MAX_DUTY;
    }
    if (t <= FANCTL_ON_DC) {
        return FANCTL_MIN_DUTY;
    }
    return (uint16_t)(FANCTL_MIN_DUTY
        + (uint32_t)(FANCTL_MAX_DUTY - FANCTL_MIN_DUTY) * (uint16_t)(t - FANCTL_ON_DC)
          / (uint16_t)(FANCTL_FULL_DC - FANCTL_ON_DC));
}

uint16_t fanctl_update(fanctl_t *f, int16_t temp_dc, uint8_t temp_valid,
                       uint16_t dt_ms)
{
    uint8_t on;

    if (!temp_valid) {
        on = 1;
        temp_dc = FANCTL_FULL_DC;
    } else if (f->running) {
        on = temp_dc >= FANCTL_OFF_DC;
    } else {
        on = temp_dc >= FANCTL_ON_DC;
    }

    if (!on) {
        f->running = 0;
        f->kick_ms = 0;
        return 0;
    }
    if (!f->running) {
        f->running = 1;
        f->kick_ms = FANCTL_KICK_MS;
    }
    if (f->kick_ms) {
        f->kick_ms = (dt_ms >= f->kick_ms) ? 0 : (uint16_t)(f->kick_ms - dt_ms);
        return FANCTL_MAX_DUTY;
    }
    return curve(temp_dc);
}
