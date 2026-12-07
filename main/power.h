#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"

// Unknown is a bring-up status, not a third application mode.
typedef enum { POWER_UNKNOWN, POWER_USB, POWER_BATTERY } power_source_t;

typedef struct {
  power_source_t source;
  bool battery_presence_known;
  bool battery_present;
  int8_t capacity_percent;  // -1 means unavailable; valid display range is 1..100.
} power_status_t;

esp_err_t power_init(void);
bool power_usb_connected(void);
// Caller must pause peripheral tasks before sleeping. Wake pin is active LOW.
esp_err_t power_sleep(gpio_num_t wake_pin);
power_status_t power_read(void);
