#include <stdio.h>

#include "esp_log.h"

#include "display.h"

static const char* power_source_label(power_source_t source) {
  switch (source) {
    case POWER_USB:
      return "USB MODE";
    case POWER_BATTERY:
      return "BATTERY MODE";
    default:
      return "UNKNOWN";
  }
}

esp_err_t display_init(void) {
  // TODO: integrate official ST7305/U8g2 driver, preserving its license.
  ESP_LOGW("display", "Log-only adapter; physical screen is not initialized");
  return ESP_OK;
}

void display_idle(const power_status_t* power) {
  // TODO: large centered phrase; power info at top left, outside phrase bounds.
  char capacity[8] = "?";
  if (power->source == POWER_USB && power->battery_presence_known && !power->battery_present) {
    capacity[0] = '-';
    capacity[1] = '\0';
  } else if (power->battery_presence_known && power->battery_present && power->capacity_percent >= 1 && power->capacity_percent <= 100) {
    snprintf(capacity, sizeof(capacity), "%d%%", power->capacity_percent);
  }

  ESP_LOGI("display", "%s %s | Practice makes perfect.", power_source_label(power->source), capacity);
}

void display_lookup(const char* query, const dictionary_entry_t* const* matches, size_t count, size_t selected) {
  // TODO: render query and all matching words on the physical screen.
  ESP_LOGI("display", "Query: %s", query);
  if (count == 0) {
    ESP_LOGI("display", "no found");
    return;
  }

  for (size_t i = 0; i < count; ++i) {
    ESP_LOGI("display", "%c %s", i == selected ? '>' : ' ', matches[i]->word);
  }
}
