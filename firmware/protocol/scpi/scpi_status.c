/*
 * SCPI error queue and IEEE 488.2 / SCPI status registers. See scpi.h.
 *
 * Every queued error sets the ESR bit of its class. The status byte is
 * derived on read, so it cannot drift from the registers that feed it.
 */
#include "scpi.h"

#define QUEUE_MASK (SCPI_ERROR_QUEUE_SIZE - 1u)

#if (SCPI_ERROR_QUEUE_SIZE & QUEUE_MASK) != 0
#  error "SCPI_ERROR_QUEUE_SIZE must be a power of two"
#endif

typedef struct {
    int16_t code;
    const char *text;
} err_entry_t;

static err_entry_t queue[SCPI_ERROR_QUEUE_SIZE];
static uint8_t q_head;
static uint8_t q_count;

uint8_t scpi_esr;
uint8_t scpi_ese;
uint8_t scpi_sre;
scpi_reg_t scpi_oper;
scpi_reg_t scpi_ques;

static uint8_t esr_bit(int16_t code)
{
    if (code > 0) {
        return SCPI_ESR_DEVICE_ERR;
    }
    if (code <= -100 && code >= -199) {
        return SCPI_ESR_CMD_ERR;
    }
    if (code <= -200 && code >= -299) {
        return SCPI_ESR_EXEC_ERR;
    }
    if (code <= -300 && code >= -399) {
        return SCPI_ESR_DEVICE_ERR;
    }
    if (code <= -400 && code >= -499) {
        return SCPI_ESR_QUERY_ERR;
    }
    return 0;
}

/* When the queue is full, the newest entry becomes -350, so the oldest
 * errors survive and the host still learns that some were lost. */
void scpi_push_error(int16_t code, const char *text)
{
    err_entry_t *e;

    scpi_esr |= esr_bit(code);
    if (q_count < SCPI_ERROR_QUEUE_SIZE) {
        e = &queue[(q_head + q_count) & QUEUE_MASK];
        q_count++;
    } else {
        e = &queue[(q_head + SCPI_ERROR_QUEUE_SIZE - 1u) & QUEUE_MASK];
        code = SCPI_ERR_QUEUE_OVERFLOW;
        text = "Queue overflow";
    }
    e->code = code;
    e->text = text;
}

uint8_t scpi_error_count(void)
{
    return q_count;
}

int16_t scpi_pop_error(const char **text)
{
    const err_entry_t *e;

    if (!q_count) {
        *text = "No error";
        return SCPI_ERR_NONE;
    }
    e = &queue[q_head];
    q_head = (uint8_t)((q_head + 1u) & QUEUE_MASK);
    q_count--;
    *text = e->text;
    return e->code;
}

void scpi_raise_event(uint8_t esr_bits)
{
    scpi_esr |= esr_bits;
}

void scpi_set_condition(scpi_reg_t *reg, uint16_t condition)
{
    uint16_t rising;
    uint16_t falling;

    condition &= SCPI_STATUS_MASK;
    rising = condition & (uint16_t)~reg->condition;
    falling = reg->condition & (uint16_t)~condition;
    reg->event |= (rising & reg->ptr) | (falling & reg->ntr);
    reg->condition = condition;
}

uint8_t scpi_status_byte(void)
{
    uint8_t stb = 0;

    if (q_count) {
        stb |= SCPI_STB_EAV;
    }
    if (scpi_ques.event & scpi_ques.enable) {
        stb |= SCPI_STB_QUES;
    }
    if (scpi_esr & scpi_ese) {
        stb |= SCPI_STB_ESB;
    }
    if (scpi_oper.event & scpi_oper.enable) {
        stb |= SCPI_STB_OPER;
    }
    if (stb & scpi_sre) {
        stb |= SCPI_STB_MSS;
    }
    return stb;
}

/* *CLS: event registers and the error queue; enable registers stay. */
void scpi_clear_status(void)
{
    q_head = 0;
    q_count = 0;
    scpi_esr = 0;
    scpi_oper.event = 0;
    scpi_ques.event = 0;
}

static void preset_reg(scpi_reg_t *reg)
{
    reg->enable = 0;
    reg->ptr = SCPI_STATUS_MASK;
    reg->ntr = 0;
}

/* STATus:PRESet: enables and transition filters; conditions and events stay. */
void scpi_preset_status(void)
{
    preset_reg(&scpi_oper);
    preset_reg(&scpi_ques);
}

void scpi_status_power_on(void)
{
    scpi_clear_status();
    scpi_esr = SCPI_ESR_PON;
    scpi_ese = 0;
    scpi_sre = 0;
    scpi_oper.condition = 0;
    scpi_ques.condition = 0;
    scpi_preset_status();
}
