#ifndef SCPI_BATTERY_H
#define SCPI_BATTERY_H

#include <stdint.h>
#include "battest.h"
#include "scpi.h"

/*
 * SCPI commands of the battery capacity test (BATTery subsystem).
 * Hardware independent: measurements come from the battery_port_*()
 * functions, and the device switches the load from bt_load_on(&battery).
 *
 * Settings (allowed in any state unless noted):
 *   BATTery:CURRent <A>              discharge current
 *   BATTery:STOP:VOLTage <V>         cut-off voltage; not while running
 *   BATTery:STOP:TIME <s>            time limit, 0 = off
 *   BATTery:STOP:CAPacity <Ah>       capacity limit, 0 = off
 *   BATTery:STOP:ENERgy <Wh>         energy limit, 0 = off
 *   (each also as a query)
 *
 * Control:
 *   BATTery:STARt      start; clears the results of a finished test
 *   BATTery:PAUSe      load off, counting stops
 *   BATTery:RESume     continue a paused test
 *   BATTery:ABORt      end the test, results kept
 *   BATTery:CLEar      end the test and clear the results
 *
 * Results:
 *   BATTery:STATe?     IDLE | RUN | PAUS | DONE
 *   BATTery:END?       NONE | VOLT | TIME | CAP | ENER | ABOR | FAUL
 *   BATTery:CAPacity?  Ah (0.1 mAh resolution)
 *   BATTery:ENERgy?    Wh (0.1 mWh resolution)
 *   BATTery:TIME?      s
 *   BATTery:FETCh?     <V>,<A>,<Ah>,<Wh>,<s>,<state>   one line for logging
 *
 * STARt and RESume fail with -221 when the battery voltage is at or below
 * the cut-off voltage, which includes no battery connected.
 */

#define BATT_CURRENT_MIN_MA   100u
#define BATT_CURRENT_MAX_MA   10000u
#define BATT_CUTOFF_MIN_MV    500u
#define BATT_CUTOFF_MAX_MV    29000u
#define BATT_TIME_MAX_S       8640000UL     /* 100 days */
#define BATT_CAPACITY_MAX_MAH 999999UL      /* 999.999 Ah */
#define BATT_ENERGY_MAX_MWH   9999999UL     /* 9999.999 Wh */

/* Defaults after power-up and *RST. */
#define BATT_DEFAULT_CURRENT_MA  1000u
#define BATT_DEFAULT_CUTOFF_MV   3000u

extern bt_t battery;

/* Provided by the device: battery voltage and actual discharge current. */
uint16_t battery_port_voltage_mv(void);
uint16_t battery_port_current_ma(void);

/* Power-up and *RST: test cleared, default settings. */
void scpi_battery_reset(void);

void scpi_battery_cmd(const scpi_params_t *p, uint8_t what);

/* Rows for the device command table. */
#define SCPI_BATTERY_COMMANDS \
    { "BATTery:CURRent",         scpi_battery_cmd, 1, 1,  0 }, \
    { "BATTery:CURRent?",        scpi_battery_cmd, 0, 0,  1 }, \
    { "BATTery:STOP:VOLTage",    scpi_battery_cmd, 1, 1,  2 }, \
    { "BATTery:STOP:VOLTage?",   scpi_battery_cmd, 0, 0,  3 }, \
    { "BATTery:STOP:TIME",       scpi_battery_cmd, 1, 1,  4 }, \
    { "BATTery:STOP:TIME?",      scpi_battery_cmd, 0, 0,  5 }, \
    { "BATTery:STOP:CAPacity",   scpi_battery_cmd, 1, 1,  6 }, \
    { "BATTery:STOP:CAPacity?",  scpi_battery_cmd, 0, 0,  7 }, \
    { "BATTery:STOP:ENERgy",     scpi_battery_cmd, 1, 1,  8 }, \
    { "BATTery:STOP:ENERgy?",    scpi_battery_cmd, 0, 0,  9 }, \
    { "BATTery:STARt",           scpi_battery_cmd, 0, 0, 10 }, \
    { "BATTery:PAUSe",           scpi_battery_cmd, 0, 0, 11 }, \
    { "BATTery:RESume",          scpi_battery_cmd, 0, 0, 12 }, \
    { "BATTery:ABORt",           scpi_battery_cmd, 0, 0, 13 }, \
    { "BATTery:CLEar",           scpi_battery_cmd, 0, 0, 14 }, \
    { "BATTery:STATe?",          scpi_battery_cmd, 0, 0, 15 }, \
    { "BATTery:END?",            scpi_battery_cmd, 0, 0, 16 }, \
    { "BATTery:CAPacity?",       scpi_battery_cmd, 0, 0, 17 }, \
    { "BATTery:ENERgy?",         scpi_battery_cmd, 0, 0, 18 }, \
    { "BATTery:TIME?",           scpi_battery_cmd, 0, 0, 19 }, \
    { "BATTery:FETCh?",          scpi_battery_cmd, 0, 0, 20 },

#endif /* SCPI_BATTERY_H */
