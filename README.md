# ZHIYU ZPB30A1 – Replacement Firmware

Open-source replacement firmware for the **ZHIYU ZPB30A1 60 W electronic load**
(often sold simply as "60W electronic load" or "Electronic Load & Battery Tester").

Status: **early development** – the Phase 1 drivers (SCPI over UART2, ADC,
PWM outputs, buzzer, EEPROM, encoder and buttons) are working on the
STM8S-DISCOVERY dev board; see [docs/ROADMAP.md](docs/ROADMAP.md).

This document first records what the **original (stock) firmware** does, so the
new firmware can reproduce (and then improve on) its behaviour.

## Target hardware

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
| Display | 4-digit + 3-digit 7-segment LED |
| LEDs | V, Ah, Wh, A (green), Run (red) |
| Input | rotary encoder with push button, "Run" button |
| Other | buzzer, temperature-controlled 12 V fan, NTC on heatsink |
| Supply | 12 V DC (11–14 V), at least 0.5 A |
| Header (unpopulated) | `G R T L F Vc` (GND, RX?, TX, ?, 50 kHz signal, +12 V) |

The 110 W version (e.g. PCB "V2.81") uses different hardware and is **not** a target.

The stock firmware cannot be read out or backed up. Flashing a new firmware is
irreversible, so the plan is to solder a new STM8S105K6T6C and keep the
original chip.

The firmware also builds for the STM8S005K6 (`make BOARD=zpb30a1_s005`), for a
board fitted with a new chip of the stock type. The STM8S005 has only 128 B of
EEPROM and its flash is rated for 100 erase cycles, so the STM8S105K6 remains
the recommended chip.

| Build target | Board | MCU |
|---|---|---|
| `zpb30a1` (default) | ZPB30A1 | STM8S105K6 |
| `zpb30a1_s005` | ZPB30A1 | STM8S005K6 |
| `disco` | STM8S-DISCOVERY | STM8S105C6 |

## Stock firmware – specifications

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

## Stock firmware – user interface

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

## Stock firmware – functions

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

## Known shortcomings of the stock firmware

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

## Tools

`tools/battlog.py` logs a battery test over the serial port: it can set up
and start the test, then polls `BATTery:FETCh?` and writes CSV (time stamp,
V, A, Ah, Wh, test time, state) until the test is done. Python 3 standard
library only (Linux, macOS).

    tools/battlog.py /dev/ttyACM1 -o cell1.csv --current 1 --cutoff 3.0 --start

All SCPI commands are listed in [docs/SCPIMAP.md](docs/SCPIMAP.md).

## Next steps

Done: toolchain (SDCC 4.5, stm8flash, ST-Link V1 on the STM8S-DISCOVERY),
project skeleton, first pin map (`docs/PINOUTMAP.md`), and a first Discovery test
(HSI 16 MHz, TIM4 1 ms systick, LED blink, UART2 115200 with interrupt RX).

The feature set (MVP) and the development phases are in
[docs/ROADMAP.md](docs/ROADMAP.md).

Done since then, all verified on the Discovery: SCPI core on UART2 (also the
test interface for the drivers), ADC, fan and load set-point PWM, buzzer,
EEPROM with power-loss-safe records, encoder and buttons.

The TM1650 display driver is written; it is verified on the ZPB30A1 once
the STM8S105K6 is soldered in.

1. Verify the open questions in `docs/PINOUTMAP.md` and the schematic (Voltlog and
   Reinhard Weiß versions; note PB3 → +12 V via 20 kΩ) on the real board.
2. Switch the clock to HSE once the crystal on the ZPB30A1 is checked.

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
in `docs/ROADMAP.md`).
