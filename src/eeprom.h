#ifndef EEPROM_H
#define EEPROM_H

#include <stdint.h>

/*
 * Data EEPROM, EEPROM_SIZE bytes from EEPROM_BASE (see board.h). Offsets are
 * relative to EEPROM_BASE.
 *
 * Writes program one byte at a time and skip bytes that already hold the
 * value, which saves time and wear. Each changed byte blocks for up to about
 * 6 ms; interrupts keep running. The EEPROM is locked again after each write.
 */
#define EEPROM_BASE  0x4000u

void eeprom_read(uint16_t off, void *buf, uint8_t len);
uint8_t eeprom_read_byte(uint16_t off);

/* Returns 1 on success, 0 if the range is outside the EEPROM or a byte did
 * not verify. */
uint8_t eeprom_write(uint16_t off, const void *buf, uint8_t len);

#endif /* EEPROM_H */
