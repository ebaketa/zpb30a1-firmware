# Roadmap

Development plan for the replacement firmware. The functional reference for the
stock behaviour is [README.md](../README.md), the pin map is
[PINOUTMAP.md](PINOUTMAP.md).

## Principles

- **Safety first.** The load is off at reset, in every error path and after a
  power loss (PE5 high, PC1 duty 0). The independent watchdog (IWDG) is enabled
  from the first build that runs on the ZPB30A1. The load is never switched on
  before the protections work.
- **Small steps.** One driver or one feature at a time: build, test on hardware,
  commit. SDCC 4.5 has internal compiler errors on some code, so problems are
  caught early.
- **SCPI from day one.** The UART interface is a compact SCPI core from the start.
  Driver tests use vendor-specific diagnostic commands (`DIAG:...`), so the test
  tool becomes the real remote interface.
- **Hardware-independent logic.** Scaling, Ah/Wh counters, regulation, protections,
  the SCPI parser and the UI state machine are plain C without register access,
  so they can also be tested on the PC with gcc.
- **Integer arithmetic only.** Fixed-point units (mV, mA, mW, mAh, mWh); no float,
  no float parsing or printing.
- **Superloop with the 1 ms TIM4 systick.** No RTOS.
- **Bootstrapped on the STM8S-DISCOVERY.** Drivers run there first; the ZPB30A1
  is used once the basics are verified.

## Flash budget (STM8S105K6: 32 KB flash, 2 KB RAM)

| Part | Estimate |
|---|---|
| Load firmware (drivers, control, protections, display, menu, Fun1/Fun2, calibration) | ~14 KB |
| SCPI core and command set | ~7 KB (5–8 KB) |
| Reserve | ~10 KB |

These are estimates; they are checked with `make size` after each step.

Measured:

| Step | Flash (Discovery build) | Static RAM |
|---|---|---|
| Skeleton, systick, UART test (before the SCPI core) | 1031 B | 39 B |
| SCPI core, common commands, `DIAG:` commands, interrupt-driven UART TX | 7305 B | 303 B |
| ADC driver (AIN0–AIN3, scan mode, 64× averaging) | 7755 B | 322 B |
| Fan PWM (TIM3_CH2, 25 kHz), `DIAG:LED` removed | 7863 B | 324 B |
| Load set-point PWM (TIM1_CH1, 12 bit, 3.9 kHz), `DIAG:LOAD` | 8443 B | 326 B |
| Buzzer (TIM2_CH1, 100 Hz–10 kHz), `DIAG:BEEP` | 8981 B | 334 B |
| EEPROM driver, NV records (two slots, CRC-8), `DIAG:EEPROM` | 10181 B | 338 B |
| Encoder and buttons (1 ms sampling, debounce, short/long press), `DIAG:INPut` | 11073 B | 361 B |
| TM1650 display driver, font, IWDG watchdog, `DIAG:DISPlay` | 12431 B | 377 B |
| Ah/Wh/time counters and battery test state machine (not called yet) | 13798 B | 377 B |
| `BATTery` SCPI subsystem (settings, control, results) | 15388 B | 423 B |
| Protections logic (not called yet) | 16121 B | 423 B |
| NTC conversion and fan control (not called yet) | 16389 B | 423 B |
| EEPROM layout, single-slot NV records, `*SAV` / `*RCL` | 17669 B | 465 B |
| User interface logic (not called yet) | 20908 B | 465 B |

The SCPI core alone takes about 6 KB, inside the 5–8 KB estimate.

EEPROM: settings, calibration and `*SAV` slots must fit **128 B**, so the
firmware also runs on an STM8S005K6 (`BOARD=zpb30a1_s005`). The STM8S105K6
has 1 KB. Layout (`firmware/app/store.h`):

| Offset | Size | Content |
|---|---|---|
| 0 | 36 B | calibration: 4 channels, gain and offset (16 bit each), two slots |
| 36 | 40 B | power-on settings (mode, beep, brightness, Fun1, battery test), two slots |
| 76 | 20 B each | `*SAV` memories 1..N, one slot each: N = 2 (128 B), 9 (1 KB) |
| end − 12 | 12 B | reserved for the `DIAG:EEPROM:TEST` record |

Payloads are packed little endian byte by byte; the battery test limits
are stored in 24 bits. A power loss during `*SAV` can leave that memory
empty, never with wrong data; calibration and settings keep the previous
copy.

### SCPI interface

The interface behaves like the BTDL instruments
(`~/Projects/PlatformIO/BTDL-firmware`), but it is a new implementation in C.
The BTDL code cannot be reused directly: it is C++, uses float, and its
ATmega328P build (`nano_ntc`) already takes 19.1 KB of flash, of which about
13.5 KB is the SCPI core and about 3.7 KB is float and libc code. SDCC on STM8
is expected to produce larger code than avr-gcc with LTO.

Kept:

- short and long command forms, several commands per line separated by `;`
- IEEE 488.2 common commands: `*IDN?`, `*RST`, `*CLS`, `*ESR?`, `*ESE`, `*STB?`,
  `*SRE`, `*OPC`
- error queue and `SYST:ERR?` with the same error codes as BTDL
- status model and response format as in BTDL
- load commands, for example `INP ON|OFF`, `SOUR:CURR`, `MEAS:VOLT?`,
  `MEAS:CURR?`, `MEAS:POW?`, battery test with cut-offs and Ah/Wh, calibration,
  `*SAV` / `*RCL`
- `DIAG:...` commands for driver tests (e.g. `DIAG:ADC?`, `DIAG:PWM`)

Left out: float, `UNIT`, `FORMat:ELEMents`, `*PSC`, `*TST`, channel lists (the
load has one channel).

## Phases

### Phase 0 – feature set (decided)

Only the MVP is developed. Later versions are recorded below for reference, but
they are out of scope until the MVP is finished.

Hardware limits that shape the feature set:

- The analog loop is CC only. The set point comes from PWM through an RC filter,
  so set point changes take milliseconds.
- No ADC channel measures the load current (AIN0–AIN3 are temperature, voltage,
  sense and 12 V). The current is derived from the calibrated set point and the
  "in regulation" signal on PC2. To be confirmed on the schematic.
- Limits: 60 W, 30 V, 10 A. 4-wire voltage sensing exists in hardware.

**MVP (in scope):**

- CC mode.
- Battery capacity test with cut-off on voltage, time, Ah or Wh; Ah, Wh and
  elapsed time counters.
- Protections with error codes: over-voltage, over-power (60 W),
  over-temperature, temperature sensor fault, low 12 V supply.
- Temperature-controlled fan.
- Voltage and current calibration, coefficients in EEPROM.
- SCPI interface with measurements and periodic logging (the PC polls,
  `tools/battlog.py`).
- Stored settings (`*SAV` / `*RCL`) in EEPROM.
- The load never resumes after a power loss.

**Version 2 (parked):** CR, CP and CV modes (software loops on top of CC);
Von / Voff with latch; current slew rate (software ramp); battery internal
resistance (DCIR).

**Version 3 (parked):** list / sequence mode; OCP and OPP tests of a source;
low-frequency dynamic mode (continuous, pulsed, toggled).

**Not planned:** short-circuit mode (not possible at 10 A / 60 W) and LED mode.

### Phase 1 – drivers on the STM8S-DISCOVERY

1. **Done:** SCPI core: line input, parser, error queue, common commands,
   `DIAG:` commands, host tests (`make test`). Verified on the Discovery.
2. **Done:** ADC: scan AIN0–AIN3 with 64× averaging, about 190 results per
   second, `DIAG:ADC` commands. Verified on the Discovery (0 V and 5 V).
3. **Done:** TIM3 PWM for the fan on PD0 at 25 kHz, 0.1 % steps, `DIAG:FAN`.
   Verified on the Discovery with LD1 (active low there, so inverted).
4. **Done:** TIM1 PWM for the current set point on PC1, 12 bit at 3.9 kHz,
   load enable on PE5, `DIAG:LOAD` commands. On the Discovery PC1 is not
   routed to CN2 (touch key, SB3/SB4), so the duty cycle was checked with
   `DIAG:LOAD:PWM:MEASure?`. Resolution to be reviewed after R27 is measured.
5. **Done:** buzzer on PD4 with TIM2_CH1 (the pin's default alternate
   function), so no option byte change is needed. 50 % square wave at
   100 Hz–10 kHz, non-blocking timed tones, `DIAG:BEEP` commands. Verified
   on the Discovery with `DIAG:BEEP:MEASure?` (about 50 % at 100 Hz, 2 kHz
   and 10 kHz, 0 % when stopped). The buzzer's resonant frequency is not
   known yet; the default is 2 kHz.
6. **Done:** EEPROM driver (writes only changed bytes, verifies, locks
   again) and NV records: each structure is stored in two slots with a save
   counter and CRC-8, so a power loss during a save keeps the previous copy.
   Host tests (`make test`) simulate a power loss after every byte. Verified
   on the Discovery with `DIAG:EEPROM`, including a power cycle. About 3–6 ms
   per changed byte. The layout is fixed in `firmware/app/store.h` (see the flash
   budget section above).
7. **Done:** encoder and buttons. All inputs are sampled in the 1 ms TIM4
   interrupt instead of EXTI: the quadrature decoder (transition table,
   one count per detent when the encoder returns to rest) cancels contact
   bounce by itself, and a slow main loop loses no steps. Buttons:
   20 ms debounce, press, release, short and long (1 s) press events.
   Logic in `input_core.c` with host tests (`make test`), `DIAG:INPut`
   commands. Verified on the Discovery with a test encoder on PB4/PB5
   (one count per detent in both directions, no drift at rest) and its push
   button on PG0, because PC3 belongs to the touch key there. The direction
   on the ZPB30A1 (`ENC_REVERSE`) and the pull-ups on PB4/PB5 are checked
   in Phase 2.
8. **Written, not yet verified:** TM1650 display driver. Both chips are
   written in parallel on the shared SCL (PC5) with their own SDA (PC6,
   PC7); the ACK of each chip is read back (`DIAG:DISPlay:ACK?`), and a
   released SDA that does not return high is not counted as an ACK.
   The buffer is resent on change and every 100 ms. 7-segment font with
   host tests, `DIAG:DISPlay` commands (text, raw segments, all-on test,
   brightness). There is no TM1650 module for the Discovery, so it was
   only checked there without chips (no hang, no false ACK). The segment
   order, which chip is the upper display and the LED bits are taken from
   dev26th and are checked on the ZPB30A1 in Phase 2.
   The IWDG watchdog (about 1 s) is enabled in the same step, because the
   next build runs on the ZPB30A1; verified on the Discovery (no resets).

### Phase 2 – bring-up on the ZPB30A1

1. Answer the open questions in [PINOUTMAP.md](PINOUTMAP.md): crystal frequency,
   PD7, pull-ups on the encoder lines, divider ratios, NTC type.
2. Program the board (SWIM: PD1, NRST, GND; the ZPB30A1 powered from its own
   12 V). The ST-Link of the Discovery needs SB1 and SB2 removed to program
   an external board (UM0817, section 2.2.2), or a separate ST-Link is used.
   Verify the display driver (`DIAG:DISPlay`), then the inputs on the real
   encoder and Run button (direction, `ENC_REVERSE`).
   **Done 2026-12-10** with the ST-Link V1 broken off the Discovery (see
   PINOUTMAP.md, programming). Verified: UART, both TM1650 (`ACK?` = 3),
   digit order, decimal point, LEDs V (0x01) and A (0x08), encoder button
   and Run, encoder with the internal pull-ups on PB4/PB5 (the board has no
   external ones) and `ENC_REVERSE` = 0, ADC (12 V reads about 12.06 V,
   NTC about 26 degC with herm's constants). `DIAG:PORT?` added to find
   pins. Open: PD1 is pulled low, so the MCU only starts with the ST-Link
   SWIM line attached; the middle digit of the lower display is sometimes
   dark (solder joint suspected); the buzzer was damaged while soldering
   and is not verified.
3. Switch the clock to HSE. First build on the board only measures and displays;
   the load stays off.
4. Check the PWM path: measure the op-amp reference voltage with the load off.
5. First load-on test: current-limited lab supply, low current.
   **Done 2026-12-10 for low currents** (covers step 4 as well): 5 V from
   the lab supply (RND 320-KA3005P, 100 mA limit), load forced on with
   `DIAG:LOAD ON`, `DIAG:LOAD:PWM` 0..30 in steps of 1, current read from
   the supply over USB (1 mA resolution). The input circuit takes about
   1 mA with the load off. Result: about 3.08 mA per PWM count, linear
   within 1.2 mA from 2 to 30 counts; the load starts to conduct at about
   1.6 counts (op-amp offset). Extrapolated: full scale about 12.6 A,
   10 A at about 3250 counts. PC2 stayed high, the voltage did not drop.
   Not a calibration yet: higher currents need a higher supply limit, and
   PD1 must be fixed first. The input voltage reads 4.957 V for 5.00 V
   with herm's constants.

### Phase 3 – load core

1. CC regulation; current derived from the calibrated set point and PC2.
2. All protections and error codes.
3. Voltage and current calibration, coefficients stored in EEPROM.

### Phase 4 – user interface and functions

Display, LEDs, menu, Fun1 (electronic load) and Fun2 (battery test with voltage,
time, Ah and Wh cut-off), buzzer, stored settings, SCPI logging.

Done ahead, while waiting for the ZPB30A1 chip (host tests only, not yet
called by the firmware):

- `counters.c`: Ah, Wh and elapsed time in integer arithmetic. The parts
  below 1 mAh, 1 mWh and 1 s are kept as remainders, so the sums are exact
  (checked against a 64-bit reference over 200 000 random steps).
- `battest.c`: battery test state machine (idle, running, paused, done).
  Ends on the voltage cut-off (below it for 1 s), or on optional time, Ah
  and Wh limits; a stop by the user or a protection fault keeps the
  results. Start and resume are refused at or below the cut-off voltage
  (also with no battery). Nothing is stored, so a test never resumes after
  a power loss.
- `scpi_battery.c`: `BATTery` SCPI subsystem (command list in
  `scpi_battery.h`): current, cut-off voltage and limits, `STARt`,
  `PAUSe`, `RESume`, `ABORt`, `CLEar`, state and results, and `FETCh?`
  with V, A, Ah, Wh, time and state in one line. Host tests with a
  simulated battery; on the Discovery the commands work, but the voltage
  reads 0 until the measurement exists, so `BATTery:STARt` is always
  refused and the battery test never switches the load on.
  Logging is done on the PC: `tools/battlog.py` polls `BATTery:FETCh?`
  and writes CSV, so the firmware sends nothing unasked.
- `protect.c`: protections with a delay per condition and latched
  faults: over-voltage (> 30.5 V, 50 ms), over-power backstop (> 66 W,
  500 ms), over-temperature (> 85 degC, 1 s, cleared below 75 degC),
  temperature sensor fault (outside -2..150 degC, 1 s), 12 V supply
  (< 10.0 V, 200 ms, cleared at 10.5 V), set current not reached (PC2
  low for 2 s with the load on). The 60 W power limit reduces the current
  set point (`prot_current_limit()`). Fault codes as on the stock display
  (`ouP`, `oPP`, `otP`, `Ert`, `Err6`, `Err3`). Thresholds other than
  30 V and 60 W are chosen, not taken from the stock firmware.
- `ntc.c`: heatsink temperature with herm's linear formula; it covers
  -3.6..152.4 degC only, so an open NTC reads -3.5 degC and is caught by
  the sensor fault limit of -2 degC. To be checked on the board (NTC type,
  divider, and whether herm's ADC scale matches `adc_read()`).
- `fanctl.c`: fan off below 40 degC (on) / 35 degC (off), 30-100 %
  linear from 40 to 75 degC, full above; 500 ms at full speed when the
  fan starts; full speed when the sensor reading is invalid. The 30 %
  minimum is a guess until the fan is tried.
- `store.c`: EEPROM layout, settings and calibration records, `*SAV` /
  `*RCL` (memories 1..2 on the STM8S005, 1..9 on the STM8S105). Host tests
  for 128 B and 1 KB; verified on the Discovery (`*SAV`, `*RCL`, recall
  after a reset, -314 for an empty memory). The power-on settings are read
  at start-up; writing them is left to the user interface. The meaning of
  the calibration gain and offset is defined in Phase 3.
- `ui.c`: front panel user interface (controls in `firmware/app/ui.h`). Fun1:
  measured voltage and set current, digit-wise editing of the current
  (0.1 A / 0.01 A) and the low-voltage alarm (1 V / 0.1 V) with a blinking
  digit, Run toggles the load, the alarm beeps but keeps the load on (as
  stock). Fun2: V / Ah / Wh rotation with LEDs while running, pause and
  resume, long Run cancels and clears, alarm at the end until a press,
  results browsable with the encoder, `Err2` when the start is refused.
  Setup menu (Run held at power-up, or a long encoder press while idle):
  `Fun1`/`Fun2`, `bEon`/`bEoF`, brightness. Faults show the stock code and
  a press asks to clear them. Settings are saved 5 s after the last
  change, at once when leaving the menu. A test started over SCPI shows
  the battery screen in either mode. Battery test limits (time, Ah, Wh)
  are set over SCPI only.
- Device glue in `app.c` (called by the firmware since 2026-12-06):
  every 10 ms the measurements, protections, fan control, battery test
  (every 100 ms) and UI input; the display is rendered from the UI every
  50 ms after a 1 s version splash. Voltages use herm's constants
  (`drivers/meas.c`), not this unit's, until Phase 2/3. **The load is
  locked off** (`APP_LOAD_LOCKED`): Run in Fun1 and a battery test start
  (front panel or SCPI, which gets -221) are refused with `LoC`, because
  the mA to PWM calibration comes in Phase 3. DIAG commands take over the
  fan, load or display until `*RST` (see `docs/SCPIMAP.md`). On the
  Discovery nothing drives the analog inputs, so the 12 V and sensor faults
  (`Err6`, `Ert`) latch at start-up; a latched fault also keeps
  `DIAG:LOAD ON` off.

### Phase 5 – extensions (parked)

Version 2 and version 3 features from Phase 0. Not started before the MVP is
finished.

## Open questions

- PD1 (SWIM) is pulled low on the ZPB30A1, so the MCU does not start
  without the ST-Link SWIM line attached (2026-12-10). Find the cause or
  add a pull-up (PINOUTMAP.md).
