# ZPB30A1 – MCU Pinout

MCU: **STM8S105K6T6C** (LQFP32), drop-in replacement for the stock STM8S005K6T6C.
Both have the same pinout, so this table applies to either chip.
Board: ZPB30A1 60 W, lower PCB marked `87444G_P27-6`.

Pin functions were derived from two independent open-source firmwares that run on
this board ([dev26th/electronic_load](https://github.com/dev26th/electronic_load)
and [herm/ZPB30A1_Firmware](https://github.com/herm/ZPB30A1_Firmware)). Where they
agree, the function is considered confirmed. Package pin numbers follow the
STM8S105 datasheet (DS5855) and must be verified against it and the PCB before use.

## Full pin table

| Pin | Port | Peripheral used | Direction | Function on the board | Source |
|---:|---|---|---|---|---|
| 1 | NRST | – | in | Reset, programming header | datasheet |
| 2 | PA1 | OSCIN | – | Crystal (HSE) | both |
| 3 | PA2 | OSCOUT | – | Crystal (HSE) | both |
| 4 | VSS | – | – | GND | datasheet |
| 5 | VCAP | – | – | Core regulator capacitor | datasheet |
| 6 | VDD | – | – | +5 V | datasheet |
| 7 | VDDIO | – | – | +5 V | datasheet |
| 8 | PF4 | AIN12 | – | Not used | – |
| 9 | VDDA | – | – | +5 V analog supply, ADC reference | datasheet |
| 10 | VSSA | – | – | Analog GND | datasheet |
| 11 | PB5 | GPIO + EXTI | in | Encoder channel A | both |
| 12 | PB4 | GPIO + EXTI | in | Encoder channel B | both |
| 13 | PB3 | AIN3 | analog | 12 V supply voltage (divider, 20 kΩ to +12 V) | both |
| 14 | PB2 | AIN2 | analog | Sense voltage (V+/V- connector, 4-wire) | both |
| 15 | PB1 | AIN1 | analog | Load voltage (P+/P- screw terminals) | both |
| 16 | PB0 | AIN0 | analog | Heatsink temperature (NTC) | both |
| 17 | PE5 | GPIO | out | Load enable, **active low** (high = load off) | both |
| 18 | PC1 | TIM1_CH1 | out | Load current set point, PWM → RC filter → op-amp | both |
| 19 | PC2 | GPIO (+ EXTI) | in | Regulation status: high = load in regulation | both |
| 20 | PC3 | GPIO (+ EXTI) | in | Encoder push button, active low | both |
| 21 | PC4 | GPIO (+ EXTI) | in | Run button, active low | both |
| 22 | PC5 | GPIO | out | Display bus SCL (shared by both TM1650) | both |
| 23 | PC6 | GPIO | i/o | Display bus SDA, lower display (TM1650 #1) | both |
| 24 | PC7 | GPIO | i/o | Display bus SDA, upper display (TM1650 #2) | both |
| 25 | PD0 | TIM3_CH2 | out | Fan PWM | both |
| 26 | PD1 | SWIM | i/o | Programming / debug (SWIM) | both |
| 27 | PD2 | GPIO | out | Header pin **F** (stock firmware: 50 kHz square wave) | herm; dev26th uses it as debug output |
| 28 | PD3 | GPIO + EXTI | in | "Voltage OK" signal (not used by either firmware) | herm |
| 29 | PD4 | TIM2_CH1 | out | Buzzer (stock and other firmwares: BEEP, option byte AFR7) | both |
| 30 | PD5 | UART2_TX | out | Header pin **T** | both |
| 31 | PD6 | UART2_RX | in | Header pin **R** | both |
| 32 | PD7 | TLI | ? | See notes, probably header pin **L** | conflicting |

## By function

### Load control

| Signal | Pin | Notes |
|---|---|---|
| Current set point | PC1 / TIM1_CH1 | PWM, filtered to a DC voltage for the op-amp (TLC272). dev26th: 15-bit (ARR = 0x7FFF) |
| Load enable | PE5 | Low = load on, high = load off. Set high at start-up. |
| In regulation | PC2 | High = current regulated; low = source cannot supply the set current |

### Analog inputs (ADC1, VDDA = 5 V reference)

| Channel | Pin | Measurement |
|---|---|---|
| AIN0 | PB0 | Heatsink temperature (NTC) |
| AIN1 | PB1 | Load voltage at the screw terminals |
| AIN2 | PB2 | Sense voltage (4-wire connector); low value = sense not connected |
| AIN3 | PB3 | 12 V supply, divider about 1/3 |

Calibration constants from herm (raw value = ADC sum, 16-bit scaled), for reference only:
temperature = (64014 − ADC) / 42 [0.1 °C], V12 = ADC × 15080 / 2¹⁶ [mV].

### User interface

| Signal | Pin | Notes |
|---|---|---|
| Encoder A | PB5 | Interrupt-driven |
| Encoder B | PB4 | Interrupt-driven (dev26th: EXTI on falling edge of PB4, direction from PB5) |
| Encoder button | PC3 | Active low |
| Run button | PC4 | Active low |
| Display SCL | PC5 | Bit-banged, master always drives SCL |
| Display SDA 1 | PC6 | Lower display (3 digits) |
| Display SDA 2 | PC7 | Upper display (4 digits) |
| Buzzer | PD4 | TIM2_CH1 square wave (default alternate function, no option byte). The BEEP peripheral would need option byte AFR7 = 1 |

The displays are two **TM1650** LED drivers (I²C-like 2-wire protocol, but not real
I²C). The LEDs V, Ah, Wh, A and Run are driven through the TM1650 segment outputs.

### Fan

| Signal | Pin | Notes |
|---|---|---|
| Fan PWM | PD0 / TIM3_CH2 | Drives the fan transistor |

Temperature thresholds used by herm (not stock values): fan low at 40 °C, full at
75 °C, over-temperature at 85 °C, hysteresis 5 °C.

### Serial / extension header `G R T L F Vc`

| Header pin | MCU pin | Function |
|---|---|---|
| G | – | GND |
| R | PD6 | UART2_RX (5 V logic) |
| T | PD5 | UART2_TX (5 V logic) |
| L | PD7 (probably) | Unknown in stock firmware; dev26th drives it high to power a UART adapter |
| F | PD2 (probably) | 50 kHz square wave in stock firmware |
| Vc | – | +12 V supply |

### Clock

External crystal (HSE) on PA1/PA2. Both firmwares switch to HSE at start-up;
dev26th assumes 16 MHz.

### Programming (SWIM, ST-Link V1 on the STM8S-DISCOVERY or any ST-Link V2)

| ST-Link | MCU |
|---|---|
| VDD (target voltage) | VDD (+5 V) |
| SWIM | PD1 (pin 26) |
| GND | VSS |
| NRST | NRST (pin 1) |

## Open questions / to verify on the board

- **PD7:** herm configures it as the TLI interrupt input with pull-up;
  dev26th drives it as a 5 V output ("power supplier for UART"). Check with a
  meter whether PD7 is connected to header pin L before driving it as an output.
- **PD2:** confirm it goes to header pin F.
- **PD3 "Voltage OK":** find out what drives it (comparator? supply monitor?).
- **PB4/PB5:** true open-drain I²C pins on STM8S105 without internal pull-up –
  check for external pull-ups on the encoder lines.
- **Crystal frequency:** read the marking on the crystal.
- **Divider ratios and NTC type:** measure resistor values to get exact ADC scaling.
- **Package pin numbers:** cross-check this table with the STM8S105 datasheet.
