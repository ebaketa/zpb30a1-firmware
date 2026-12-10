# SCPI command map

All SCPI commands the firmware accepts on UART2 (115200 baud, 8N1, commands
end with a line feed).

Notation: upper case is the short form (`BATTery:CURRent` → `BATT:CURR`),
parts in `[ ]` are optional, a trailing `?` makes a query. Several commands
can be sent on one line separated by `;`; after a `;` the path continues
from the last node, a leading `:` starts again from the root
(`BATT:CLE;:BATT:STAT?`). Numeric parameters also accept `MIN` and `MAX`.

Errors go to the error queue and are read with `SYST:ERR?`. Error codes
follow SCPI-1999 (e.g. `-222,"Data out of range"`,
`-221,"Settings conflict;..."`, `-314,"Save/recall memory lost"`).

## Common commands (IEEE 488.2)

| Command | Description |
|---|---|
| `*IDN?` | Identification: `Baketa,ZPB30A1,<serial>,<version>` |
| `*RST` | Reset to defaults: load, fan and buzzer off, battery test cleared |
| `*CLS` | Clear the error queue and the status event registers |
| `*OPC` / `*OPC?` | Operation complete (sets the ESR bit / returns `1`) |
| `*WAI` | Wait for pending operations (all complete at once) |
| `*ESR?` | Read and clear the standard event status register |
| `*ESE` / `*ESE?` | Standard event status enable mask |
| `*SRE` / `*SRE?` | Service request enable mask |
| `*STB?` | Status byte |
| `*SAV <n>` | Store the settings in memory n (1–2 on the STM8S005, 1–9 on the STM8S105) |
| `*RCL <n>` | Recall memory n; refused while a battery test runs or is paused |

`*SAV` / `*RCL` cover the battery test settings and the display brightness.
An empty or damaged memory gives `-314`.

## System and status

| Command | Description |
|---|---|
| `SYST:ERR[:NEXT]?` | Next error from the queue |
| `SYST:ERR:ALL?` | All errors at once |
| `SYST:ERR:COUN?` | Number of errors in the queue |
| `SYST:VERS?` | SCPI version (`1999.0`) |
| `STAT:OPER[:EVEN]?`, `STAT:OPER:COND?` | OPERation event / condition register |
| `STAT:OPER:ENAB`, `:PTR`, `:NTR` (and `?`) | OPERation enable mask, positive and negative transition filters |
| `STAT:QUES[:EVEN]?`, `STAT:QUES:COND?` | QUEStionable event / condition register |
| `STAT:QUES:ENAB`, `:PTR`, `:NTR` (and `?`) | QUEStionable enable mask and transition filters |
| `STAT:PRES` | Status registers to their preset values |

## Battery test (`BATTery`)

Defined in `firmware/app/scpi_battery.h`.

| Command | Description |
|---|---|
| `BATT:CURR <A>` / `?` | Discharge current, 0.100–10.000 A; may change while the test runs |
| `BATT:STOP:VOLT <V>` / `?` | Cut-off voltage, 0.500–29.000 V; not while the test runs |
| `BATT:STOP:TIME <s>` / `?` | Time limit, 0 = off |
| `BATT:STOP:CAP <Ah>` / `?` | Capacity limit, 0 = off |
| `BATT:STOP:ENER <Wh>` / `?` | Energy limit, 0 = off |
| `BATT:STAR` | Start the test; clears the results of a finished one |
| `BATT:PAUS` / `BATT:RES` | Pause / resume |
| `BATT:ABOR` | End the test, results kept |
| `BATT:CLE` | End the test and clear the results |
| `BATT:STAT?` | `IDLE`, `RUN`, `PAUS` or `DONE` |
| `BATT:END?` | End reason: `NONE`, `VOLT`, `TIME`, `CAP`, `ENER`, `ABOR`, `FAUL` |
| `BATT:CAP?` | Measured capacity in Ah (0.1 mAh resolution) |
| `BATT:ENER?` | Measured energy in Wh (0.1 mWh resolution) |
| `BATT:TIME?` | Test time in s |
| `BATT:FETC?` | `<V>,<A>,<Ah>,<Wh>,<s>,<state>` in one line, for logging |

`BATT:STAR` and `BATT:RES` fail with `-221` when the battery voltage is at
or below the cut-off voltage, which includes no battery connected. Until
the voltage measurement exists (Phase 3), the firmware reads 0 V, so
`BATT:STAR` is always refused.

`tools/battlog.py` polls `BATT:FETC?` and writes CSV.

## Diagnostics (`DIAGnostic`)

For driver bring-up and testing only; not part of the user command set.
Defined in `firmware/app/scpi_device.c`.

`DIAG:FAN`, `DIAG:LOAD:PWM`, `DIAG:LOAD[:STAT]` and the `DIAG:DISP`
commands (except the queries) take the fan, the load or the display from
the application until `*RST`: the temperature control, the load lock and
the user interface then leave that resource alone. A protection fault still
switches the load off.

| Command | Description |
|---|---|
| `DIAG:UPT?` | Time since start-up in ms |
| `DIAG:RES:CAUS?` | Cause of the last reset (RST_SR register) |
| `DIAG:PORT?` | Input levels (IDR) of ports A..G as 7 numbers, to find which pin a signal is on |
| `DIAG:UART:DROP?` | Number of received bytes dropped |
| `DIAG:ADC[:RAW]?` | Raw ADC values of the 4 channels (temperature, load voltage, sense, 12 V), 0–65472 |
| `DIAG:ADC:PIN?` | The same in volts at the MCU pins |
| `DIAG:ADC:COUN?` | Number of ADC results so far |
| `DIAG:FAN <%>` / `?` | Fan duty cycle 0–100 % in 0.1 % steps |
| `DIAG:LOAD:PWM <raw>` / `?` | Raw current set-point PWM value, 0–4096 |
| `DIAG:LOAD:PWM:MEAS?` | Duty cycle measured on PC1, % |
| `DIAG:LOAD[:STAT] ON\|OFF` / `?` | Switch the load on or off by hand, **without current limits**; a protection fault switches it off |
| `DIAG:LOAD:REG?` | Load in regulation (PC2) |
| `DIAG:BEEP [<Hz>[,<ms>]]` | Tone, default 2 kHz for 200 ms; 0 ms = until `DIAG:BEEP:STOP` |
| `DIAG:BEEP:STOP`, `DIAG:BEEP?` | Stop the tone / is a tone playing |
| `DIAG:BEEP:MEAS?` | Duty cycle measured on PD4, % |
| `DIAG:EEPROM:SIZE?` | EEPROM size in bytes |
| `DIAG:EEPROM:BYTE <addr>,<value>` / `BYTE? <addr>` | Write / read one byte |
| `DIAG:EEPROM:TEST <value>` / `TEST?` | Test record with two slots and CRC: `<value>,<slot>`, slot 0 = no valid copy |
| `DIAG:INP?` | `<position>,<buttons>,<enc short>,<enc long>,<run short>,<run long>` |
| `DIAG:INP:RAW?` | Pin levels: bit 0 A, 1 B, 2 encoder button, 3 Run (1 = high) |
| `DIAG:INP:CLE` | Clear the encoder position and the button counters |
| `DIAG:DISP:TEXT "<upper>"[,"<lower>"]` | Text on the displays |
| `DIAG:DISP:SEGM <pos>,<bits>` | Raw segments: positions 0–3 upper, 4–6 lower, 7 LEDs |
| `DIAG:DISP:TEST` | All segments and LEDs on |
| `DIAG:DISP:BRIG <1–8>` / `?` | Display brightness |
| `DIAG:DISP[:STAT] ON\|OFF` | Display on or off |
| `DIAG:DISP:ACK?` | TM1650 chips that answer: bit 0 chip A, bit 1 chip B (3 = both) |

## Planned

Load commands for Fun1 (for example `INP ON|OFF`, `SOUR:CURR`,
`MEAS:VOLT?`, `MEAS:CURR?`, `MEAS:POW?`) and calibration commands come with
the measurements in Phase 3 (see `docs/ROADMAP.md`).
