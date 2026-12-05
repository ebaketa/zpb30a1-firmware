#include "battest.h"

void bt_init(bt_t *b)
{
    b->cfg.current_ma = 0;
    b->cfg.cutoff_mv = 0;
    b->cfg.limit_s = 0;
    b->cfg.limit_mah = 0;
    b->cfg.limit_mwh = 0;
    bt_reset(b);
}

void bt_reset(bt_t *b)
{
    counters_clear(&b->cnt);
    b->state = BT_IDLE;
    b->end = BT_END_NONE;
    b->low_ms = 0;
}

static bt_err_t check_voltage(const bt_t *b, uint16_t v_mv)
{
    if (b->cfg.current_ma == 0 || b->cfg.cutoff_mv == 0) {
        return BT_ERR_CONFIG;
    }
    if (v_mv <= b->cfg.cutoff_mv) {
        return BT_ERR_VOLTAGE_LOW;
    }
    return BT_OK;
}

bt_err_t bt_start(bt_t *b, uint16_t v_mv)
{
    bt_err_t err;

    if (b->state != BT_IDLE) {
        return BT_ERR_STATE;
    }
    err = check_voltage(b, v_mv);
    if (err != BT_OK) {
        return err;
    }
    bt_reset(b);
    b->state = BT_RUNNING;
    return BT_OK;
}

bt_err_t bt_pause(bt_t *b)
{
    if (b->state != BT_RUNNING) {
        return BT_ERR_STATE;
    }
    b->state = BT_PAUSED;
    b->low_ms = 0;
    return BT_OK;
}

bt_err_t bt_resume(bt_t *b, uint16_t v_mv)
{
    bt_err_t err;

    if (b->state != BT_PAUSED) {
        return BT_ERR_STATE;
    }
    err = check_voltage(b, v_mv);
    if (err != BT_OK) {
        return err;
    }
    b->state = BT_RUNNING;
    return BT_OK;
}

static void finish(bt_t *b, bt_end_t why)
{
    b->state = BT_DONE;
    b->end = why;
    b->low_ms = 0;
}

bt_err_t bt_stop(bt_t *b)
{
    if (b->state != BT_RUNNING && b->state != BT_PAUSED) {
        return BT_ERR_STATE;
    }
    finish(b, BT_END_STOPPED);
    return BT_OK;
}

void bt_fault(bt_t *b)
{
    if (b->state == BT_RUNNING || b->state == BT_PAUSED) {
        finish(b, BT_END_FAULT);
    }
}

uint8_t bt_update(bt_t *b, uint16_t v_mv, uint16_t i_ma, uint16_t dt_ms)
{
    if (b->state != BT_RUNNING) {
        return 0;
    }
    counters_add(&b->cnt, v_mv, i_ma, dt_ms);

    if (v_mv < b->cfg.cutoff_mv) {
        if ((uint32_t)b->low_ms + dt_ms >= BT_CUTOFF_DELAY_MS) {
            finish(b, BT_END_VOLTAGE);
            return 1;
        }
        b->low_ms += dt_ms;
    } else {
        b->low_ms = 0;
    }

    if (b->cfg.limit_s && b->cnt.seconds >= b->cfg.limit_s) {
        finish(b, BT_END_TIME);
    } else if (b->cfg.limit_mah && b->cnt.mah >= b->cfg.limit_mah) {
        finish(b, BT_END_CAPACITY);
    } else if (b->cfg.limit_mwh && b->cnt.mwh >= b->cfg.limit_mwh) {
        finish(b, BT_END_ENERGY);
    } else {
        return 0;
    }
    return 1;
}

uint8_t bt_load_on(const bt_t *b)
{
    return b->state == BT_RUNNING;
}
