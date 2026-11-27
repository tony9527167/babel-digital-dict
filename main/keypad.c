#include "esp_log.h"

#include "keypad.h"

esp_err_t keypad_start(QueueHandle_t events) {
  if (events == NULL) {
    return ESP_ERR_INVALID_ARG;
  }

  // TODO: port ../keypad_5x10 scanning and mapping to board I2C GPIO13/14.
  // Keep per-key debounce and communication-error recovery; log queue overflow.
  ESP_LOGW("keypad", "Hardware adapter pending; no key events produced");
  return ESP_OK;
}
