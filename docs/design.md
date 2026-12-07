# The Design

The Waveshare ESP32-S3-RLCD-4.2 combines a reflective LCD and power management
on one development board. The design goals are low power consumption, responsive
lookup and low cost.

## Software

Three screens(It uses the term MODE in implementation.): IDLE, LOOKUP and entry DETAIL. No date, time, network or other features.
All screens use a white background and black text.

- **IDLE:** display `Practice makes perfect.` centered in a large font.
  Show `POWER` by default, or the manually configured `USB MODE` or
  `BATTERY MODE`, with battery capacity at the top left:
  `1%`–`100%`, or `-` when USB and "Not installed" are both configured. Refresh power information
  every minute by default, configured by a constant.
  Battery capacity is estimated automatically from the ADC voltage using the
  vendor demo's linear 3.0–4.12 V curve, clamped to 1%–100%. No manual enable
  setting is required. Invalid readings show `?`; an explicit "Not installed"
  battery setting suppresses the estimate. Charging can affect its accuracy.
  Power source selection remains manual; it does not affect capacity estimation.
  Configure both settings through [menuconfig](./build-the-firmware.md#power-display-configuration).
- **LOOKUP:** from IDLE, any `a-z` key enters lookup. Treat all letter input as lowercase.
  List words matching the input prefix, or display `no found`.
  Show each word and its meaning on the same row in a larger font. Long rows
  end with `...`; the list scrolls to keep the selected row visible.
- **DETAIL:** press EN (ENTER) on a match. Show anything about the word. Long detail fields wrap until the screen is full.
  BACK returns to the list with the query and selection preserved.
