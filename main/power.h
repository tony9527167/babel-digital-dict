#pragma once

#include <stdbool.h>
#include <stdint.h>

// Unknown is a bring-up status, not a third application mode.
typedef enum { POWER_UNKNOWN, POWER_USB, POWER_BATTERY } power_source_t;

typedef struct {
  power_source_t source;
  bool battery_presence_known;
  bool battery_present;
  int8_t capacity_percent;  // -1 means unavailable; valid display range is 1..100.
} power_status_t;

power_status_t power_read(void);
