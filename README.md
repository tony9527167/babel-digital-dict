# About

babel-digital-dict: A CASIO-style offline digital dictionary.

Design goals:

- easy to use
- easy to extend
- low power consumption and responsive lookup
- low cost

## Try it

After [assembling the hardware](./docs/build-the-hardware.md) and
[flashing the firmware](./docs/build-the-firmware.md):

1. Type a word prefix to search the embedded IELTS dictionary.
2. Press ENTER to see its meaning and example sentence.
3. In DETAIL mode, press UP/DOWN to select a sense and LEFT/RIGHT to page.
4. Press `0` to view the selected definition and examples with available Simplified
   Chinese translations. Press LEFT/RIGHT to page through the popup; press any other key to close.
5. Press BACK to return to the list, or SYSTEM to return to IDLE.
6. After 2 minutes without a key press, any mode automatically returns to the launch
   screen (IDLE), clearing the current search.

## Hardware

- Waveshare [ESP32-S3-RLCD-4.2](https://docs.waveshare.net/ESP32-S3-RLCD-4.2/) development board
- NXP PCF8575-based 5×10 keypad
- USB Type-C cable

## Documentation

- [Design](./docs/design.md)
- [Build the firmware](./docs/build-the-firmware.md)
- [Build the hardware](./docs/build-the-hardware.md)
- [Dictionary data format](./docs/digital-dict-data-format.md)
- [Hardware data sheets](./docs/datasheets/)

## LICENSE

This project is distributed under MIT License; see [LICENSE](./LICENSE).
Third-party components retain their own licenses in their submodules.
