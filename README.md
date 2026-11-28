# About

digital_dict: A CASIO-style offline digital dictionary.

Hardware

- [ESP32-S3-RLCD-4.2](https://docs.waveshare.net/ESP32-S3-RLCD-4.2/) development board
- PCF8575-based 5×10 keypad
- USB Type-C cable

## Build requirements

Recommended host OS versions (not minimum compatibility guarantees):

- macOS 15 or newer, Windows 10 or newer
- Ubuntu 24.04 LTS (64-bit); used by CI, hosted build verification pending.

Required software:

- ESP-IDF v6.1.1 (the version pinned in CI), including its ESP32-S3 Xtensa toolchain and Python packages.
- Git, Python 3.10 or newer with pip and virtual environment support, CMake 3.22 or newer, and Ninja.
- C23 with GNU extensions (`-std=gnu23`), provided by the ESP-IDF toolchain.

Use the [official ESP-IDF installation guide](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32s3/get-started/index.html)
to install the framework, toolchain and platform prerequisites. Activate the
ESP-IDF shell environment before running `idf.py build`.

For development checks only: Node.js 24 with npm (cspell), and clang-format 19.1.7.
These are not required to build the firmware.

Build and flash it on macOS:

```shell
source "$HOME/.espressif/tools/activate_idf_v6.1.sh"

idf.py set-target esp32s3
idf.py build

# Find out the port name, it is `/dev/cu.usbmodem1101` on my environemnt.
ls -l /dev/|grep cu


idf.py -p /dev/cu.usbmodem1101 flash
idf.py -p /dev/cu.usbmodem1101 monitor
```

### Language standard

Use C23 with the GNU dialect (`-std=gnu23`), matching ESP-IDF v6.1's default.
Prefer standard C; use GNU extensions only when needed. Keep platform-specific
code in hardware adapters, and pin the ESP-IDF version in CI for reproducible builds.

## Design

Three screens: IDLE, LOOKUP and entry DETAIL. No date, time, network or other features.
All screens use a white background and black text.

- **IDLE:** display `Practice makes perfect.` centered in a large font.
  Show `USB MODE` or `BATTERY MODE` and battery capacity at the top left:
  `1%`–`100%`, or `-` for USB power without a battery. Refresh power information
  every minute by default, configured by a constant.
  Battery capacity is estimated automatically from the ADC voltage using the
  vendor demo's linear 3.0–4.12 V curve, clamped to 1%–100%. No manual enable
  setting is required. Invalid readings show `?`; an explicit "Not installed"
  battery setting suppresses the estimate. Charging can affect its accuracy.
  Power source selection remains manual; it does not affect capacity estimation.
- **LOOKUP:** any `a-z` key enters lookup. Treat all letter input as lowercase.
  List words matching the input prefix, or display `no found`. Start with 10 hardcoded demo words; load
  dictionary data from an external SD card later.
  Show each word and its meaning on the same row in a larger font. Long rows
  end with `...`; the list scrolls to keep the selected row visible.
- **DETAIL:** press EN (ENTER) on a match. Show the word first, its meaning
  second, and an example sentence third. Long detail fields wrap to fit.
  BACK returns to the list with the query and selection preserved.

### Keypad

```text
1 2 3 4 5 6 7 8 9 0
Q W E R T Y U I O P
A S D F G H J K L BACK
Z X C V B N M , . ENTER
SHIFT SYSTEM CLEAR REVERSED SPACE REVERSED LEFT UP DOWN RIGHT
```

- SYSTEM: clear input and return to IDLE.
- BACK: delete one character backward.
- CLEAR: empty input.
- UP / DOWN: move the cursor in the word list.
- EN (ENTER): open the selected entry details.
- BACK in DETAIL: return to the word list.

### Keypad 5×10 wiring

The 5×10 keypad uses a **PCF8575 I/O expansion board** at I2C address `0x20`.

| PCF8575 board | ESP32-S3 |
| ------------- | -------- |
| VCC           | 3V3      |
| GND           | GND      |
| SDA           | SDA      |
| SCL           | SCL      |

Keep I2C pull-ups at 3.3 V. Connect the keypad to the PCF8575 pins in this order:

| Keypad       | PCF8575 bits                      |
| ------------ | --------------------------------- |
| Rows 1–5     | 0, 1, 2, 3, 4                     |
| Columns 1–10 | 5, 6, 7, 14, 13, 12, 11, 10, 9, 8 |

Leave bit 15 unconnected.

## LICENSE

MIT License. See [LICENSE](LICENSE).
