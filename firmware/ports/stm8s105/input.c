#include "board.h"
#include "input.h"
#include "input_core.h"

static qdec_t enc;
static button_t btn[2];

static volatile int8_t steps;
static volatile uint8_t events;
static volatile uint8_t buttons;

/* Encoder state ab = (A << 1) | B, see input_core.h. */
static uint8_t read_ab(void)
{
    uint8_t idr = ENC_IDR;

    return (uint8_t)(((idr & ENC_A_PIN) ? 2u : 0u) | ((idr & ENC_B_PIN) ? 1u : 0u));
}

void input_init(void)
{
    /*
     * PB4/PB5 are true open-drain pins: inputs without pull-up (CR1 has no
     * effect), so the encoder lines need external pull-ups. No interrupts:
     * the lines are sampled every 1 ms.
     */
    ENC_DDR &= (uint8_t)~(ENC_A_PIN | ENC_B_PIN);
    ENC_CR2 &= (uint8_t)~(ENC_A_PIN | ENC_B_PIN);

    /* Buttons: inputs with internal pull-up, active low. */
    BTN_ENC_DDR &= (uint8_t)~BTN_ENC_PIN;
    BTN_ENC_CR2 &= (uint8_t)~BTN_ENC_PIN;
    BTN_ENC_CR1 |= BTN_ENC_PIN;
    BTN_RUN_DDR &= (uint8_t)~BTN_RUN_PIN;
    BTN_RUN_CR2 &= (uint8_t)~BTN_RUN_PIN;
    BTN_RUN_CR1 |= BTN_RUN_PIN;

    qdec_init(&enc, read_ab());
    button_init(&btn[INPUT_BTN_ENC]);
    button_init(&btn[INPUT_BTN_RUN]);
    steps = 0;
    events = 0;
    buttons = 0;
}

void input_tick(void)
{
    int8_t s = qdec_update(&enc, read_ab());
    uint8_t ev;

#if ENC_REVERSE
    s = (int8_t)-s;
#endif
    if (s > 0 && steps < 127) {
        steps++;
    } else if (s < 0 && steps > -127) {
        steps--;
    }

    ev = button_update(&btn[INPUT_BTN_ENC], !(BTN_ENC_IDR & BTN_ENC_PIN));
    ev |= (uint8_t)(button_update(&btn[INPUT_BTN_RUN], !(BTN_RUN_IDR & BTN_RUN_PIN)) << 4);
    events |= ev;

    buttons = (uint8_t)(btn[INPUT_BTN_ENC].pressed
                        | (btn[INPUT_BTN_RUN].pressed << INPUT_BTN_RUN));
}

int8_t input_take_steps(void)
{
    int8_t s;

    disable_interrupts();
    s = steps;
    steps = 0;
    enable_interrupts();
    return s;
}

uint8_t input_take_events(void)
{
    uint8_t e;

    disable_interrupts();
    e = events;
    events = 0;
    enable_interrupts();
    return e;
}

uint8_t input_buttons(void)
{
    return buttons;
}

uint8_t input_raw(void)
{
    uint8_t ab = read_ab();

    return (uint8_t)(((ab & 2u) ? INPUT_RAW_A : 0u)
                     | ((ab & 1u) ? INPUT_RAW_B : 0u)
                     | ((BTN_ENC_IDR & BTN_ENC_PIN) ? INPUT_RAW_BTN_ENC : 0u)
                     | ((BTN_RUN_IDR & BTN_RUN_PIN) ? INPUT_RAW_BTN_RUN : 0u));
}
