# About

babel-digital-dict: A CASIO-style offline digital dictionary.

Design goals:

- easy to use
- easy to extend
- low power consumption and responsive lookup
- low cost

## Photos

<img src="assets/1-light-sleep.jpeg" alt="light sleep" width="200">
<img src="assets/2-lookup-mode.jpeg" alt="lookup mode" width="200">
<img src="assets/3-detail-mode.jpeg" alt="detail mode" width="200">
<img src="assets/4-popup-mode.jpeg" alt="popup mode" width="200">

<img src="assets/10-overview-back.jpg" alt="overview back" width="200">
<img src="assets/20-overview-side.jpg" alt="overview side" width="200">

## Try it

After [assembling the hardware](./docs/build-the-hardware.md) and
[flashing the firmware](./docs/build-the-firmware.md):

1. Type at least three letters to search the loaded dictionaries.
   The first line is the keyword input; the second shows up to three dictionary
   tabs with result counts. Press `1`–`3` to switch dictionaries.
2. Press ENTER to see its meaning and example sentence.
3. In DETAIL mode, press UP/DOWN to select a sense and LEFT/RIGHT to page.
4. Press `0` to view the selected definition and examples with available Simplified
   Chinese translations. Press LEFT/RIGHT to page through the popup; press any other key to close.
5. Press BACK to return to the list, or SYSTEM to return to IDLE.
6. Press KEY, or wait 2 minutes without input, to enter Light-sleep from any mode.
   Press KEY again to wake and restore the previous page. USB Serial/JTAG connections block sleep.

Put Compact v1 `.dddc` dictionaries in the SD card’s `dicts` folder and reboot.
You can also [upload dictionaries over USB](./docs/build-the-firmware.md#upload-dictionaries-over-usb)
without removing the SD card.
The first three valid files in filename order are loaded; filenames become tab names.
Without a usable SD dictionary, the built-in dictionary provides `hello` and `world`.

## Hardware

- Waveshare [ESP32-S3-RLCD-4.2](https://docs.waveshare.net/ESP32-S3-RLCD-4.2/) development board
- NXP PCF8575-based 5×10 keypad
- USB Type-C cable

When facing the screen with the USB port on the left, the three buttons along
the bottom edge are, from left to right: **BOOT · PWR · KEY**.

On battery power, press **KEY** or leave the device without input for 2 minutes
to display `SLEEPING ...` and enter Light-sleep. Release it, then press **KEY** again
to wake and restore the previous page. The external keypad cannot wake standby.
Standby is blocked while USB Serial/JTAG is connected to a computer so the serial
port remains available.

## Documentation

- [Design](./docs/design.md)
- [Build the firmware](./docs/build-the-firmware.md)
- [Build the hardware](./docs/build-the-hardware.md)
- [Dictionary data format](./third_party/babel-digital-dict-ielts/docs/digital-dict-data-format.md)
- [Hardware data sheets](./docs/datasheets/)

## LICENSE

This project is distributed under MIT License; see [LICENSE](./LICENSE).
Third-party components retain their own licenses in their submodules.
