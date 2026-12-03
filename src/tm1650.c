#include "board.h"
#include "tm1650.h"

/*
 * The TM1650 needs at least 100 ns per clock phase. A few NOPs per phase
 * keep the bus around 200 kHz at 16 MHz, slow enough for the long traces
 * and the pull-ups on the board; one refresh still takes well under 1 ms.
 */
static void bus_delay(void)
{
    nop(); nop(); nop(); nop(); nop(); nop(); nop(); nop();
    nop(); nop(); nop(); nop(); nop(); nop(); nop(); nop();
}

#define SCL_LOW()   (DISP_PORT_ODR &= (uint8_t)~DISP_SCL_PIN)
#define SCL_HIGH()  (DISP_PORT_ODR |= DISP_SCL_PIN)

/* Open-drain SDA: writing 1 releases the line to the pull-up. */
static void sda_set(uint8_t a, uint8_t b)
{
    uint8_t odr = DISP_PORT_ODR & (uint8_t)~(DISP_SDA_A_PIN | DISP_SDA_B_PIN);

    if (a) {
        odr |= DISP_SDA_A_PIN;
    }
    if (b) {
        odr |= DISP_SDA_B_PIN;
    }
    DISP_PORT_ODR = odr;
}

void tm1650_init(void)
{
    /* Idle bus: SCL and both SDA high. ODR before DDR to avoid a glitch. */
    DISP_PORT_ODR |= DISP_SCL_PIN | DISP_SDA_A_PIN | DISP_SDA_B_PIN;
    DISP_PORT_CR1 |= DISP_SCL_PIN;                              /* push-pull */
    DISP_PORT_CR1 &= (uint8_t)~(DISP_SDA_A_PIN | DISP_SDA_B_PIN); /* open-drain */
    DISP_PORT_CR2 &= (uint8_t)~(DISP_SCL_PIN | DISP_SDA_A_PIN | DISP_SDA_B_PIN);
    DISP_PORT_DDR |= DISP_SCL_PIN | DISP_SDA_A_PIN | DISP_SDA_B_PIN;
}

/* Clock out two bytes in parallel, then read the ACK bit of each chip.
 * Called with SCL low. Returns TM1650_ACK_x bits. */
static uint8_t write_bytes(uint8_t a, uint8_t b)
{
    uint8_t i;
    uint8_t idr;
    uint8_t ack = 0;

    for (i = 0; i < 8u; i++) {
        sda_set(a & 0x80u, b & 0x80u);
        bus_delay();
        SCL_HIGH();
        bus_delay();
        SCL_LOW();
        a <<= 1;
        b <<= 1;
    }

    sda_set(1, 1);                  /* release SDA for the ACK */
    bus_delay();
    SCL_HIGH();
    bus_delay();
    idr = DISP_PORT_IDR;
    if (!(idr & DISP_SDA_A_PIN)) {
        ack |= TM1650_ACK_A;
    }
    if (!(idr & DISP_SDA_B_PIN)) {
        ack |= TM1650_ACK_B;
    }
    SCL_LOW();
    return ack;
}

uint8_t tm1650_write(uint8_t cmd, uint8_t data_a, uint8_t data_b)
{
    uint8_t ack;

    /* Start: SDA falls while SCL is high. */
    sda_set(1, 1);
    SCL_HIGH();
    bus_delay();
    sda_set(0, 0);
    bus_delay();
    SCL_LOW();

    ack = write_bytes(cmd, cmd);
    ack &= write_bytes(data_a, data_b);

    /* Stop: SDA rises while SCL is high. */
    sda_set(0, 0);
    bus_delay();
    SCL_HIGH();
    bus_delay();
    sda_set(1, 1);
    bus_delay();

    /* A released SDA must read high. Without a pull-up (no chip, broken
     * line) it floats and a low level would look like an ACK. */
    if (!(DISP_PORT_IDR & DISP_SDA_A_PIN)) {
        ack &= (uint8_t)~TM1650_ACK_A;
    }
    if (!(DISP_PORT_IDR & DISP_SDA_B_PIN)) {
        ack &= (uint8_t)~TM1650_ACK_B;
    }
    return ack;
}
