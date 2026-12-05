#include "board.h"
#include "eeprom.h"
#include "systick.h"

#define EE(off)  (*(volatile uint8_t *)(EEPROM_BASE + (off)))

/* A byte write takes up to 6 ms (RM0016, tPROG); this only catches a stuck
 * write. */
#define EEPROM_TIMEOUT_MS  20u

void eeprom_read(uint16_t off, void *buf, uint8_t len)
{
    uint8_t *d = (uint8_t *)buf;

    while (len--) {
        *d++ = EE(off);
        off++;
    }
}

uint8_t eeprom_read_byte(uint16_t off)
{
    return EE(off);
}

static uint8_t unlock(void)
{
    uint32_t t0;

    FLASH_DUKR = 0xAE;                              /* MASS keys, in order */
    FLASH_DUKR = 0x56;
    t0 = millis();
    while (!(FLASH_IAPSR & FLASH_IAPSR_DUL)) {
        if ((uint32_t)(millis() - t0) > EEPROM_TIMEOUT_MS) {
            return 0;
        }
    }
    return 1;
}

static void lock(void)
{
    FLASH_IAPSR &= (uint8_t)~FLASH_IAPSR_DUL;
}

/* Wait for the end of programming. Reading IAPSR clears EOP. */
static uint8_t wait_done(void)
{
    uint32_t t0 = millis();
    uint8_t sr;

    for (;;) {
        sr = FLASH_IAPSR;
        if (sr & FLASH_IAPSR_EOP) {
            return 1;
        }
        if (sr & FLASH_IAPSR_WR_PG_DIS) {
            return 0;                               /* write-protected */
        }
        if ((uint32_t)(millis() - t0) > EEPROM_TIMEOUT_MS) {
            return 0;
        }
    }
}

uint8_t eeprom_write(uint16_t off, const void *buf, uint8_t len)
{
    const uint8_t *s = (const uint8_t *)buf;
    uint8_t ok = 1;

    if (off >= EEPROM_SIZE || len > EEPROM_SIZE - off) {
        return 0;
    }
    if (!unlock()) {
        return 0;
    }
    while (len--) {
        if (EE(off) != *s) {
            EE(off) = *s;
            if (!wait_done() || EE(off) != *s) {
                ok = 0;
                break;
            }
        }
        off++;
        s++;
    }
    lock();
    return ok;
}
