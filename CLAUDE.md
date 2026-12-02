# CLAUDE.md

Context for working on this project.

## Project

Open-source replacement firmware, written from scratch, for the **ZHIYU ZPB30A1 60 W
electronic load**. Status: skeleton, systick and UART2 driver working on the Discovery.

- `README.md`: documents the **stock firmware** behaviour (specs, UI, Fun1/Fun2,
  error codes, shortcomings). It is the functional reference.
- `PINOUT.md`: MCU pin table and functions, plus the open questions to verify on the board.

## Hardware decisions

- **Target board:** ZPB30A1 **60 W** version, lower PCB marked `87444G_P27-6`.
  The 110 W version (e.g. PCB "V2.81") is different hardware and is **not supported**.
- **MCU:** **STM8S105K6T6C** (LQFP32, 32 KB flash, 2 KB RAM, 1 KB EEPROM). It is
  soldered in place of the stock STM8S005K6T6C, which is read-out protected. Keep the
  original chip, because the stock firmware cannot be backed up.
  The build also supports a new STM8S005K6 (`BOARD=zpb30a1_s005`, `MCU_STM8S005`):
  same registers and pinout, but only 128 B EEPROM (`EEPROM_SIZE` in `board.h`)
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
  `src/board.h`; UART and timer settings are derived from it.
- **Programmer:** the ST-Link (V1) built into the Discovery, using SWIM (PD1,
  NRST, GND, VDD). On Linux, ST-Link V1 needs `options usb-storage quirks=483:3744:i`
  in `/etc/modprobe.d/`.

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
  gcc: SCPI core and NV records), `clean`. Optimise for size (`--opt-code-size`).
- Editor support: generate `compile_commands.json` with `bear -- make` for clangd.

## Safety rules for firmware code

- At reset and in every error path, the load must be **off**: PE5 high (active
  low enable) and the PC1 PWM duty set to 0.
- Never drive **PD7** as an output until it is verified on the board. The two
  reference firmwares disagree on PD7: herm uses it as the TLI input, and dev26th
  drives it high to power a UART adapter.
- PB4/PB5 are true open-drain pins without internal pull-ups.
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

Done: `stm8flash` installed, project skeleton, and the first Discovery test
(HSI 16 MHz, TIM4 1 ms systick, LED on PD0, UART2 115200 with interrupt RX),
all verified on hardware.

1. Decide the feature set of the new firmware (which stock functions to keep,
   which improvements to add).
2. Further drivers on Discovery: ADC, TIM1 PWM (PC1 is the touch key on the
   Discovery), TM1650 display, encoder.
3. Switch the clock to HSE once the crystal on the ZPB30A1 is checked.
