# Build the hardware

## Components

- [ESP32-S3-RLCD-4.2](https://www.waveshare.com/esp32-s3-rlcd-4.2.htm), x1 CNY 147
- USB Type-C data cable, x1 CNY 10
- PCF8575 I/O expansion board, x1 CNY 2.5
- tactile switch button, through-hole 4-pins TS-D001, 6x6x5mm, x60 CNY 1.8
- diode, through-hole, 1N4148 DO-35, x60 CNY 3
- perforated board, 10x10cm, x1 CNY 4
- single-core silicone wire, 10cm, AWG 24, x15 CNY 0.9
- single-end brass stud
  - M3x4+6 x14, CNY 1.4
  - M3x10+6 x14, CNY 1.4
- brass hex nut
  - M3 x14, CNY 1.4

Total cost: CNY 173.4

## Soldering tools

- temperature-controlled soldering iron
- solder wire, 0.6mm diameter, 63% tin
- brass wool
- multimeter with sharp probe tips
- precision tweezers
- flush cutters

## Keypad

Key legend layout (rows top to bottom, columns left to right):

```text
1 2 3 4 5 6 7 8 9 0
Q W E R T Y U I O P
A S D F G H J K L BACK
Z X C V B N M , . ENTER
SHIFT SYSTEM CLEAR RESERVED SPACE RESERVED LEFT UP DOWN RIGHT
```

- SYSTEM: clear input and return to IDLE.
- BACK: delete one character backward.
- CLEAR: empty input.
- UP / DOWN: move the cursor in the word list.
- EN (ENTER): open the selected entry details.
- BACK in DETAIL: return to the word list.

Letter keys enter lowercase text, up to 31 characters. Digits, SHIFT, SPACE,
punctuation and the reserved keys currently have no action.
In LOOKUP mode, LEFT pages up and RIGHT pages down; UP/DOWN selects individual words.
In DETAIL, only BACK and SYSTEM have an action. Holding a key does not repeat it.

### Keypad wiring

The 5×10 keypad uses a **PCF8575 I/O expansion board** at I2C address `0x20`.

| PCF8575 board | ESP32-S3-RLCD-4.2 |
| ------------- | ----------------- |
| VCC           | 3V3               |
| GND           | GND               |
| SDA           | SDA / GPIO13      |
| SCL           | SCL / GPIO14      |

The module used here defaults to the 7-bit I2C address `0x20`, with no address
changes needed. A0, A1 and A2 must all be LOW for this address; check the address
pads or jumpers if your module differs. Leave INT disconnected.

Keep I2C pull-ups at 3.3 V. Connect the keypad to the PCF8575 pins in this order:

| Keypad       | PCF8575 bits                      | Module pin labels, in order                      |
| ------------ | --------------------------------- | ------------------------------------------------ |
| Rows 1–5     | 0, 1, 2, 3, 4                     | P00, P01, P02, P03, P04                          |
| Columns 1–10 | 5, 6, 7, 14, 13, 12, 11, 10, 9, 8 | P05, P06, P07, P16, P15, P14, P13, P12, P11, P10 |

Bits 0–7 correspond to P00–P07; bits 8–15 correspond to P10–P17.
Leave bit 15 (P17) unconnected.

Each key needs one diode, with its cathode (stripe end) toward the row:

```text
Column -- switch -- diode anode -- diode cathode -- Row
                                     stripe end
```

The firmware scans by driving one row LOW and reading the columns. Use the same
row and column orientation as the key legend above.
