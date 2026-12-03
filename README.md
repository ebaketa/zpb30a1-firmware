# ZHIYU ZPB30A1 – Replacement Firmware

> [!WARNING]
> **Not tested and not flashed on a ZPB30A1 yet.**

Open-source replacement firmware for the **ZHIYU ZPB30A1 60 W electronic load**
(often sold as "60W electronic load" or "Electronic Load & Battery Tester"),
written from scratch in C for the STM8S105K6 / STM8S005K6.

> **Status: work in progress.** The drivers run on the STM8S-DISCOVERY dev
> board, and the load logic (battery test, protections, fan control, user
> interface) is written and tested on the PC. The firmware has **not run on
> a ZPB30A1 yet**; that starts once the replacement MCU is soldered in.
> Do not use it to control a real load yet. See [Status](#status).

## Features

The feature set of the first version (MVP). [Status](#status) shows what
already works.

### Fun1 – electronic load (constant current)

- Current 0.10–10.00 A, in 0.1 A or 0.01 A steps
- Automatic 60 W limit: the current is reduced with the voltage
  (e.g. 20 V → 3 A)
- Low-voltage alarm: beeps and flashes, but keeps the load on
- Shows the measured voltage and the set current (or the actual current
  while the power limit is active)

### Fun2 – battery capacity test

- Constant-current discharge down to a cut-off voltage (0.5–29 V)
- Optional extra end conditions: time, Ah, Wh
- Ah, Wh and time counters, exact also over many hours
- Pause and resume, stop with the results kept, clear the results
- Alarm at the end of the test, results browsable with the encoder
- Start refused when the battery is empty or not connected (`Err2`)

### Protections

All protections switch the load off and show an error code.

| Code | Protection |
|---|---|
| `ouP` | Over-voltage above 30.5 V |
| `oPP` | Over-power, as a backstop to the 60 W limit |
| `otP` | Heatsink over-temperature above 85 °C |
| `Ert` | Temperature sensor fault |
| `Err6` | 12 V supply too low |
| `Err3` | Set current not reached |

- The load is always off at power-up and after any reset; a test never
  resumes by itself after a power loss.
- A watchdog resets the unit if the firmware hangs.

### Fan

- Controlled by the heatsink temperature: off below 40 °C, 30–100 % from
  40 to 75 °C
- Full speed on a temperature sensor fault

### Front panel

- Two displays (4 + 3 digits) and the V, Ah, Wh, A and Run LEDs
- Rotary encoder with push button, Run button
- Setup menu: Fun1 / Fun2, beep on / off, brightness 1–8

### EEPROM storage

- Power-on settings, saved automatically
- Voltage and current calibration
- `*SAV` / `*RCL` memories: 2 on the STM8S005, 9 on the STM8S105

### Remote control (SCPI over UART)

- Common commands, error queue, status registers
- Battery test fully controlled by the `BATTery` commands
- Logging to CSV on the PC (`tools/battlog.py`)
- Command list: [docs/SCPIMAP.md](docs/SCPIMAP.md)

## Status

| Part | State |
|---|---|
| Drivers: UART, ADC, PWM (load set point, fan), buzzer, EEPROM, encoder, buttons | Working, verified on the STM8S-DISCOVERY |
| SCPI core, `BATTery` commands, `*SAV` / `*RCL`, logger script | Working on the STM8S-DISCOVERY |
| TM1650 display driver | Written, waiting for the ZPB30A1 |
| Counters, battery test, protections, fan control, user interface | Written and tested on the PC, not yet connected to the hardware |
| Voltage measurement, calibration, Fun1 SCPI commands | Phase 3, needs the ZPB30A1 |

The development plan and progress are in [docs/ROADMAP.md](docs/ROADMAP.md).

**Planned for later versions:** CR, CP and CV modes, Von / Voff, current
slew rate, battery internal resistance (DCIR); then list / sequence mode,
OCP and OPP tests of a source, and a dynamic mode.

## Improvements over the stock firmware

| Stock firmware | This firmware |
|---|---|
| Resumes running after a power loss, load included | Load always off at start-up, a test never resumes |
| No calibration | Voltage and current calibration stored in EEPROM |
| No serial control; output only, in Fun1 only | SCPI commands, battery test over UART, CSV logging |
| Mode and beep only in the power-up menu | Menu also with a long encoder press; display brightness |
| Battery test ends on voltage only | Also on time, Ah or Wh |
| No saved setups | `*SAV` / `*RCL` memories |

## Hardware

| Item | Value |
|---|---|
| Model | ZHIYU ZPB30A1, 60 W version |
| PCB marking (lower board) | `87444G_P27-6` |
| MCU (stock) | STM8S005K6T6C (LQFP32), read-out protected |
| MCU (replacement) | STM8S105K6T6C (LQFP32, 32 KB flash, 2 KB RAM, 1 KB EEPROM) |
| Load transistor | W60N10 (N-MOSFET, 100 V / 60 A) |
| Current shunt | 10 mΩ |
| Op-amp | TLC272C |
| 5 V regulator | 78L05 |
| Display | 4-digit + 3-digit 7-segment LED (two TM1650) |
| LEDs | V, Ah, Wh, A (green), Run (red) |
| Input | rotary encoder with push button, "Run" button |
| Other | buzzer, temperature-controlled 12 V fan, NTC on the heatsink |
| Supply | 12 V DC (11–14 V), at least 0.5 A |
| Header (unpopulated) | `G R T L F Vc` (GND, RX, TX, ?, 50 kHz signal, +12 V) |

The 110 W version (e.g. PCB "V2.81") uses different hardware and is **not** a
target. The MCU pin map is in [docs/PINOUTMAP.md](docs/PINOUTMAP.md).

The stock firmware cannot be read out or backed up, and flashing a new
firmware erases it for good. The plan is therefore to solder in a new
STM8S105K6T6C and keep the original chip.

The firmware also builds for a new STM8S005K6, the stock chip type. It has
only 128 B of EEPROM and its flash is rated for 100 erase cycles, so the
STM8S105K6 remains the recommended chip.

## Building and flashing

Requirements: SDCC (tested with 4.5.0), GNU make, `stm8flash`, and gcc for
the host tests. No vendor libraries are used.

| Command | Action |
|---|---|
| `make` | Build for the default board (`zpb30a1`) |
| `make BOARD=<board>` | Build for another board (see below) |
| `make all-boards` | Build every board and show the sizes |
| `make size` | Show flash and RAM usage |
| `make flash` / `make flash-disco` | Build and flash the selected board / the Discovery |
| `make test` | Build and run the host tests (gcc) |
| `make clean` | Remove all build output |

| `BOARD` | Board | MCU |
|---|---|---|
| `zpb30a1` (default) | ZPB30A1 | STM8S105K6 |
| `zpb30a1_s005` | ZPB30A1 | STM8S005K6 |
| `disco` | STM8S-DISCOVERY | STM8S105C6 |

Programming uses SWIM (PD1, NRST, GND) with an ST-Link. The ST-Link V1 on
the STM8S-DISCOVERY works too: on Linux it needs
`options usb-storage quirks=483:3744:i` in `/etc/modprobe.d/`, and to
program an external board its solder bridges SB1 and SB2 must be removed
(UM0817, section 2.2.2). Power the ZPB30A1 from its own 12 V supply.

## Tools

`tools/battlog.py` logs a battery test over the serial port: it can set up
and start the test, then polls `BATTery:FETCh?` and writes CSV (time stamp,
V, A, Ah, Wh, test time, state) until the test is done. Python 3 standard
library only (Linux, macOS).

    tools/battlog.py /dev/ttyACM1 -o cell1.csv --current 1 --cutoff 3.0 --start

## Documentation

- [docs/ROADMAP.md](docs/ROADMAP.md): development plan, phases, flash budget,
  EEPROM layout, progress
- [docs/PINOUTMAP.md](docs/PINOUTMAP.md): MCU pins and their functions, open
  questions to check on the board
- [docs/SCPIMAP.md](docs/SCPIMAP.md): all SCPI commands

## Stock firmware reference

What the original firmware does, recorded as the functional reference for
this project.

### Specifications

| Parameter | Value |
|---|---|
| Mode | Constant current (CC) only |
| Discharge current | 0.20–9.99 A, step 0.01 A or 0.1 A |
| Current accuracy (claimed) | 0.7 % ± 0.01 A |
| Load voltage | 1.00–30.00 V |
| Voltage accuracy (claimed) | 1 % ± 0.02 V |
| Cut-off / alarm voltage | 1.0–25.0 V, step 0.1 V or 1 V |
| Max. power | 60 W, current is limited automatically (e.g. 20 V → 3.00 A) |
| Battery test counters | up to 999.9 Ah or 9999 Wh |
| Capacity accuracy (claimed) | 2.5 % @ 0.5 A, 1.5 % @ 2 A, 1.2 % @ ≥ 5 A |
| Voltage sensing | 2-wire or 4-wire, auto-detected |
| Supply current | ~66 mA idle, up to ~300 mA (fan running) |

### Controls

- **Run button**
  - short press: start / stop (pause)
  - long press (Fun2): cancel test and clear Ah/Wh
  - held during power-up: enter the setup menu
- **Encoder rotation**: change the selected value / digit
- **Encoder press**: cycle the edited field – voltage (V LED) or current (A LED),
  and the active digit (0.1 A, 0.01 A, 1 V, 0.1 V). The decimal point marks the
  active digit.

### Display

- Upper display (4 digits): voltage, or Ah / Wh in Fun2
- Lower display (3 digits): set current
- Green LEDs V / Ah / Wh / A show what is displayed or edited
- Red Run LED: on while running, flashing on alarm

### Setup menu (power-up)

1. Hold **Run** while applying 12 V.
2. Display shows `Fun1` or `Fun2`; rotate the encoder to choose, press **Run**.
3. Display shows `bEon` (beep on) or `bEoF` (beep off); rotate to choose, press **Run**.
4. Settings are saved, the unit restarts in the selected function.

Default: `Fun1`, beep on.

### Fun1 – electronic load (constant current)

- Before start: set current (A) and the low-voltage alarm threshold (V).
- **Run** starts the load: Run LED on, fan on, upper display shows the measured
  voltage, lower display the set current.
- While running only the current can be changed. The threshold can be changed
  only when stopped.
- If the voltage drops below the threshold: buzzer beeps and Run LED flashes,
  but **the load keeps running**. During the alarm the current can only be
  decreased. The alarm clears when the voltage recovers.
- **Run** again stops the load.
- Power above 60 W: current is reduced automatically.

### Fun2 – battery tester (capacity test)

- Set discharge current (A) and cut-off voltage (V), connect the battery to P+/P-.
- Optional sense wires on V+/V-; the unit briefly shows `JS-2` or `JS-4`
  (2-wire / 4-wire sensing).
- **Run** starts the test. Upper display alternates V, Ah and Wh (with LEDs).
  Only the current can be changed while running.
- Short **Run** pauses; the cut-off voltage can be changed, **Run** resumes.
  Counters are kept during pause.
- Long **Run** cancels the test and clears the counters.
- When the battery voltage reaches the cut-off: load switches off, buzzer
  beeps, display and Ah LED flash, Ah is shown.
- **Run** (or encoder press) silences the alarm; rotating the encoder shows Ah or Wh.
- **Run** again clears the results and returns to the initial state.

### Power-loss recovery

All settings and the working state (including running test and counters) are
stored in EEPROM. After a power loss the unit resumes where it stopped –
including switching the load back on.

### Fan

Temperature controlled by the heatsink NTC: off at low power, variable speed,
loud at full power. Thresholds are unknown.

### Error codes

| Code | Meaning (manual) | Notes |
|---|---|---|
| `Err1` | battery voltage out of range | > 30 V, Fun2 |
| `Err2` | battery below cut-off voltage, or reversed polarity | also with no battery in Fun2 |
| `Err3` | battery internal resistance too high for the set current | current cannot be reached |
| `Err4` | internal error | |
| `Err5` | – | not in the manual, unknown |
| `Err6` | DC supply error | use 12 V supply with ≥ 500 mA |
| `otP` | over-temperature protection | threshold unknown |
| `Ert` | temperature sensor error | open sensor / too low temperature |
| `ouP` | source voltage out of range (Fun1) | > 30 V |
| `oPP` | power dissipation out of range (Fun1) | > 60 W |

In Fun1 with no source connected, the Run LED flashes and the buzzer beeps
(no error code).

### Serial output

Output only, no commands are accepted. Sources disagree:

- v3.4 (measured 2026): 9600 baud 8N1, 4-byte BCD frames (V int, V frac,
  A int, A frac), ~4 Hz, **only in Fun1 while running**, nothing in Fun2.
- older sources: 115200 baud 8N1, voltage only.

### Known shortcomings

- Constant current only (no CR, CP, CV).
- Minimum current 0.2 A (10 mΩ shunt gives only 2 mV at 0.2 A).
- Poor accuracy at low current (measured ~ +31 % at 0.2 A, ~ −3 % at 5 A);
  current drifts with temperature.
- No calibration function.
- Current is not measured – the set point is displayed.
- Wh counter inconsistent with V × Ah in one review.
- Mode / beep selection only via power-up menu.
- No serial control and no logging in battery mode.
- Resumes running after power loss (possibly unsafe).
- Unit fully dependent on an external 12 V supply.

## References

- Stock manual: "EKP-E150203-ELBT Electronic Load & Battery Tester User's Manual Rev 1.0" (Elekitsorparts)
- Reinhard Weiß – Electronic Load 60 W: https://www.reinhardweiss.de/german/zpb30a1.htm
- lygte-info review: https://lygte-info.dk/review/Review%20Electronic%20load%2060W%20UK.html
- David Douard – ZPB30A1 Electronic Load: https://whatever.sdfa3.org/zpb30a1-electronic-load.html
- Stock serial protocol (v3.4): https://github.com/awto-au/zpb30a1
- Voltlog schematic of the analog part: http://www.voltlog.com/pub/dummy-load-sch.pdf
- Open firmwares: https://github.com/herm/ZPB30A1_Firmware, https://github.com/dev26th/electronic_load
- STM8S-DISCOVERY user manual (dev board): UM0817,
  https://www.st.com/resource/en/user_manual/um0817-stm8sdiscovery-stmicroelectronics.pdf

## License

MIT, see [LICENSE](LICENSE). The firmware is written from scratch; the
other ZPB30A1 firmwares listed above were used as references only, and no
code was copied from them. The software comes without any warranty: it
controls a load of up to 60 W, so test it with care (see the safety notes
in [docs/ROADMAP.md](docs/ROADMAP.md)).
