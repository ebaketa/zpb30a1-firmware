# CLAUDE.md

Context for working on this project.

## Project

Open-source replacement firmware, written from scratch, for the **ZHIYU ZPB30A1 60 W
electronic load**. Status: Phase 1 drivers (see `docs/ROADMAP.md`) working on the Discovery.

- `README.md`: features and status of this firmware, building and flashing.
  Its "Stock firmware reference" section documents the **stock firmware**
  behaviour (specs, UI, Fun1/Fun2, error codes, shortcomings); it is the
  functional reference.
- `docs/PINOUTMAP.md`: MCU pin table and functions, plus the open questions to verify on the board.

## Hardware decisions

- **Target board:** ZPB30A1 **60 W** version, lower PCB marked `87444G_P27-6`.
  The 110 W version (e.g. PCB "V2.81") is different hardware and is **not supported**.
- **MCU:** **STM8S105K6T6C** (LQFP32, 32 KB flash, 2 KB RAM, 1 KB EEPROM). It is
  soldered in place of the stock STM8S005K6T6C, which is read-out protected. Keep the
  original chip, because the stock firmware cannot be backed up.
  The build also supports a new STM8S005K6 (`BOARD=zpb30a1_s005`, `MCU_STM8S005`):
  same registers and pinout, but only 128 B EEPROM (`EEPROM_SIZE` in `firmware/hal/platform.h`)
  and 100 flash erase cycles. Stored data must fit 128 B.
- **Supply / logic level:** 5 V (VDD = VDDA = 5 V, ADC reference 5 V).
- **Clock:** external crystal (HSE) on PA1/PA2. Assumed to be 16 MHz until the
  crystal marking is checked.
- **Dev board:** **STM8S-DISCOVERY** (STM8S105C6T6, LQFP48). It has the same
  peripherals, and all pins used on the ZPB30A1 also exist on the C6. Use it to
  test drivers before running on the real load. Set its supply jumper to 5 V. Its
  on-board LED and touch key occupy some pins; check UM0817 before wiring.
  It has an **8 MHz crystal**, which is not used: the STM8S has no PLL, so HSE
  would limit the CPU to 8 MHz. The Discovery runs on HSI 16 MHz.
- **Clock configuration:** `F_MASTER` and the clock source are set per board in
  `firmware/ports/stm8s105/board.h`; UART and timer settings are derived from it.
- **Programmer:** the ST-Link (V1) of the Discovery, broken off the board,
  using SWIM (CN7: 1 VDD, 2 SWIM, 3 GND, 4 NRST). CN7 pin 1 must get the
  target's +5 V; the Discovery MCU part now needs external 5 V. A cheap
  ST-Link V2 clone does not work on the ZPB30A1. On Linux, ST-Link V1 needs
  `options usb-storage quirks=483:3744:i` in `/etc/modprobe.d/`.

## Source layout

Layered like the BTDL firmware; each layer uses only the ones below it.

- `firmware/src/main.c`: entry point, calls `app_init()` / `app_poll()`.
- `firmware/app/`: application (main loop, UI, protections, battery test,
  settings, SCPI device commands in `scpi_device.c`).
- `firmware/protocol/scpi/`: SCPI core, no hardware; reaches the device
  through the hooks at the end of `scpi.h`.
- `firmware/drivers/`: device logic on top of the HAL (display, font, NV
  records, NTC, encoder and button decoding), no registers.
- `firmware/hal/`: hardware interface, declarations only, no registers.
  `platform.h` holds the board and MCU selection.
- `firmware/ports/stm8s105/`: HAL implementation (registers in `stm8s105.h`,
  pins and clock in `board.h`, ISR prototypes in `isr.h`).
- `firmware/test/host/`: host tests. They get every include path except the
  port, so a module that needs registers cannot be host tested by accident.

## Toolchain decisions

- **SDCC + plain Makefile**, no PlatformIO, no Arduino/Sduino, no ST SPL.
  Use direct register access with a project-local register header.
- Installed: SDCC 4.5.0 (`/usr/bin/sdcc`), `stm8flash` (`/usr/local/bin`). Not yet installed:
  `bear`, `clangd`.
- Build often. SDCC 4.5 has internal compiler errors on some older STM8 code
  (dev26th's firmware does not build with it), so catch problems early.
- SDCC narrows a cast before evaluating the expression inside it:
  `(uint8_t)((1u << 12) - 1u)` gives warning 116 ("left shifting more than
  size of object"). Use plain constants instead of shifts in such expressions.
- Makefile: `BOARD=zpb30a1|zpb30a1_s005|disco` selects board and MCU; targets
  `all`, `all-boards`, `size`, `flash`, `flash-disco`, `test` (host tests with
  gcc: SCPI core, NV records, encoder and button logic, display font, ADC voltage scaling, counters and battery test, BATTery SCPI commands, protections, NTC and fan control, EEPROM layout, user interface), `clean`. Optimise for size (`--opt-code-size`).
- Editor support: generate `compile_commands.json` with `bear -- make` for clangd.

## Safety rules for firmware code

- At reset and in every error path, the load must be **off**: PE5 high (active
  low enable) and the PC1 PWM duty set to 0.
- Never drive **PD7** as an output until it is verified on the board. The two
  reference firmwares disagree on PD7: herm uses it as the TLI input, and dev26th
  drives it high to power a UART adapter.
- PB4/PB5 have internal pull-ups on the STM8S105 (true open-drain only on the
  STM8S103/003). The ZPB30A1 has no external pull-ups on the encoder lines.
- The stock firmware resumes running after a power loss. Do not copy that blindly:
  starting with the load switched on is unsafe.

## References

- dev26th firmware (local clone): `~/Projects/git/electronic_load`.
  Has a full Qt PC application and a binary, CRC-protected UART protocol.
- herm firmware (actively maintained): https://github.com/herm/ZPB30A1_Firmware.
  CC/CW/CR/CV modes, calibration, simple text UART protocol, schematic in `hardware/`.
- Stock serial output (v3.4): https://github.com/awto-au/zpb30a1
- Reinhard Weiß, stock behaviour and measurements: https://www.reinhardweiss.de/german/zpb30a1.htm
- Voltlog analog schematic: http://www.voltlog.com/pub/dummy-load-sch.pdf
  (correction: PB3 is connected to +12 V via 20 kΩ)
- STM8S105 datasheet DS5855, reference manual RM0016, TM1650 display driver datasheet.

## Next steps

The feature set (MVP), the phases and the progress are in `docs/ROADMAP.md`.
Done and verified on the Discovery: SCPI core, ADC, fan PWM, load set-point
PWM, buzzer, EEPROM / NV records, encoder and buttons. The TM1650 display
driver and the IWDG watchdog are written but the display is not verified yet
(no TM1650 on the Discovery).

1. The STM8S105K6T6C is on the ZPB30A1 and programmed (2026-12-10): UART,
   display, buttons, encoder and ADC verified. PD1 (SWIM) is pulled low on
   the board, so the MCU only starts with the ST-Link SWIM line attached.
2. Rest of Phase 2: fix PD1, remaining open questions in
   `docs/PINOUTMAP.md`, then switch the clock to HSE.
