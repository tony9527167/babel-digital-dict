# Build the firmware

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

## Get the source

The Waveshare submodule supplies the display dependencies:

```shell
git clone https://github.com/tony9527167/babel-digital-dict.git
cd babel-digital-dict
git submodule update --init --recursive third_party/ESP32-S3-RLCD-4.2
```

## Dictionaries

The firmware embeds `dictionaries/builtin.dddc`, containing only `hello` and
`world`. The `third_party/babel-digital-dict-ielts` submodule is optional for
firmware builds; no dictionary generation is required.

For additional dictionaries, generate uncompressed Compact v1 `.dddc` files
with the optional dictionary project's `tools/dddf_convert.py`, then copy them
to the FAT-formatted SD card's `dicts` folder. Insert the card before boot.
The firmware loads up to three valid files in filename order, using filenames
without extensions as tab names (up to 31 bytes). Invalid files or files whose
indexes cannot fit in memory are skipped. The built-in dictionary is used
when no SD dictionaries load. Card hot swapping is not supported.

Search indexes use RAM/PSRAM; up to ten matched entries per dictionary are
read from the card into RAM on demand. The board's octal PSRAM is enabled in
`sdkconfig.defaults`; existing configurations should enable it in menuconfig.
LOOKUP shows keyword input on the first line and dictionary tabs on the second.
Press `1`–`3` to select a dictionary. Counts show unique returned headwords,
capped at ten per dictionary; list navigation and details apply to the selected tab.

The board has 16 MB flash. The project uses a custom partition table with a
single factory application of almost 8 MB; OTA updates are not configured.
For an existing checkout, select **16 MB** under **Serial flasher config → Flash
size**, and **Custom partition table CSV** with `partitions.csv` under
**Partition Table** in `idf.py menuconfig`. Fresh configurations use these defaults.

Lookup starts after three characters and returns up to ten unique prefix
results. Each word previews the first definition in up to three part-of-speech
groups, using at most two lines per group; `...` marks additional groups.
Each bold headword occupies its own line; the selected word has white text on black.
Regular Helvetica 14 part-of-speech labels are indented two spaces beneath it;
wrapped definitions align with the first definition character.
Details show the bold headword and IPA on one line, separated by `|`.
The header and footer stay fixed while UP/DOWN scrolls definitions and examples;
LEFT/RIGHT scrolls by a page. Definitions in the first part-of-speech group wrap fully; later
groups use at most two lines per definition. Examples wrap fully in bold.
Translated text still needs UI support.

## Build and flash

Activate your installed ESP-IDF v6.1.1 environment. The following macOS script
path is specific to the author's installation; use your installation's activation
command or ESP-IDF terminal if it differs.

```shell
source $HOME/.espressif/tools/activate_idf_v6.1.sh
source $HOME/.espressif/v6.1/esp-idf/export.sh

idf.py set-target esp32s3
idf.py build

# List serial ports on macOS.
ls /dev/cu.*

# Replace this example with your board's serial port.
idf.py -p /dev/cu.usbmodem1101 flash monitor
```

Exit the serial monitor with `Ctrl+]`. On Windows or Linux, use the serial port
reported by your system, such as `COM<?>` or `/dev/tty<?>`.

### Upload dictionaries over USB

With this firmware flashed, leave the SD card in the board and connect its native
USB port to your computer. Exit `idf.py monitor` with `Ctrl+]` and close any
VS Code serial monitor before uploading; the uploader needs exclusive port access.

```shell
python -m pip install pyserial
python tools/upload_dictionary.py dictionary.dddc

# Specify a port if multiple boards are connected.
python tools/upload_dictionary.py dictionary.dddc --port /dev/cu.usbmodem1101
```

Use `python3` if that is your Python command. Windows ports have names such as
`COM5`; Linux ports commonly use `/dev/ttyACM0`. No key combination is needed.
The script detects a single ESP32 USB Serial/JTAG device automatically.
On macOS/Linux with `lsof` available, it reports the PID of a process already using
the port before opening it. A competing serial monitor can consume upload replies
or change serial settings, causing disconnect errors or transfer timeouts.

Uploads accept uncompressed Compact v1 files up to 512 MiB. Filenames must contain
1–31 ASCII letters, digits, underscores or hyphens, followed by `.dddc`.
Use `--name my_dictionary.dddc` to choose the destination filename.

The screen shows `USB upload` while input is paused. The receiver writes a
temporary file, checks its size, format signature/version and CRC32, then replaces
`dicts/<filename>` and reboots to load dictionaries. Keep USB and the card connected
until the script reports success. Interrupted or failed transfers discard the
temporary data on the next upload; the previous dictionary is retained. After an
interrupted transfer, wait 10 seconds before retrying. If power is lost during
replacement, the previous file can be recovered from its `.dddc.bak` backup on boot.
Full dictionary validation happens when dictionaries load; only the first three
valid files in filename order are loaded. No Wi-Fi is enabled.

### Low-power operation

The firmware uses 40–160 MHz dynamic CPU scaling, automatic Light-sleep, and
100 kHz keypad I2C. After 5 seconds without key activity, the scan delay increases
to 40 ms; a key press restores fast scanning.

On battery power, press and release **KEY**, or wait 2 minutes without input in
any mode, to display `SLEEPING ...` and enter standby. Press and release KEY again
to restore the previous page. The external keypad cannot wake standby.
Holding KEY for over 5 seconds cancels sleep entry.
USB Serial/JTAG connections block sleep to preserve the serial port; if USB is
attached during standby, press KEY to wake first.

Existing `sdkconfig` files need `CONFIG_PM_ENABLE=y`,
`CONFIG_FREERTOS_USE_TICKLESS_IDLE=y`, and `CONFIG_USJ_NO_AUTO_LS_ON_CONNECTION=y`;
fresh configurations use `sdkconfig.defaults`.

After flashing, test short key presses, standby/wake, and display operation on
battery power. Measure battery-side current to verify savings.

### Power display configuration

After setting the target, run `idf.py menuconfig` and open
**Digital dictionary board bring-up**:

- **Known test power source:** Unknown (default), USB, or Battery only.
  This selects the label; it does not detect or switch the power source.
- **Installed battery:** Unknown (default), Installed, or Not installed.
  Not installed suppresses the voltage-based capacity estimate.

Save the settings, then rebuild and flash. The default power label is `POWER`.
USB with Not installed displays `USB MODE -`; otherwise an unavailable estimate
shows `?`. See [Design](./design.md) for the estimation limits.

## Development checks

From the repository root, with Node.js 24 and clang-format 19.1.7 installed:

```shell
npm ci --ignore-scripts
npm run prepare
npm run spell:check
npm run format:check
```

`npm run prepare` installs the Husky pre-commit hook after the script-free install
above. A normal `npm install` or `npm ci` installs it automatically.
The hook checks spelling across the configured project files, C formatting in
`main/`, and whitespace in staged changes. It checks without modifying files;
unstaged spelling or formatting errors can also block a commit.
Keep clang-format 19.1.7 available on your Git client's PATH.

These match the spelling and formatting checks in CI. Passing them or building
successfully does not verify the assembled hardware.

### Language standard

Use C23 with the GNU dialect (`-std=gnu23`), matching ESP-IDF v6.1's default.
Prefer standard C; use GNU extensions only when needed. Keep platform-specific
code in hardware adapters, and pin the ESP-IDF version in CI for reproducible builds.
