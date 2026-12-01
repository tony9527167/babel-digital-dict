#include <inttypes.h>

#include "driver/usb_serial_jtag.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "power.h"

static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t calibration;

static const unsigned BATTERY_SAMPLE_COUNT = 16;
static const int BATTERY_DIVIDER_RATIO = 3;
static const int BATTERY_MIN_VALID_MV = 2500;
static const int BATTERY_MAX_VALID_MV = 4300;
static const int BATTERY_EMPTY_MV = 3000;
static const int BATTERY_FULL_MV = 4120;
static const int BATTERY_MIN_PERCENT = 1;
static const int BATTERY_FULL_PERCENT = 100;
static const int64_t KEY_RELEASE_TIMEOUT_US = 5LL * 1000000;
static const int64_t KEY_RELEASE_DEBOUNCE_US = 30000;

static esp_err_t configure_power_management(bool automatic_sleep) {
  const esp_pm_config_t config = {
      .max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
      .min_freq_mhz = CONFIG_XTAL_FREQ,
      .light_sleep_enable = automatic_sleep,
  };
  return esp_pm_configure(&config);
}

esp_err_t power_init(void) {
  return configure_power_management(true);
}

bool power_usb_connected(void) {
  return usb_serial_jtag_is_connected();
}

static esp_err_t wait_for_key_release(gpio_num_t pin) {
  const int64_t deadline_us = esp_timer_get_time() + KEY_RELEASE_TIMEOUT_US;
  int64_t released_since_us = esp_timer_get_time();
  while (esp_timer_get_time() < deadline_us) {
    if (power_usb_connected()) {
      return ESP_ERR_INVALID_STATE;
    }

    const int64_t now = esp_timer_get_time();
    if (gpio_get_level(pin) == 0) {
      released_since_us = now;
    } else if (now - released_since_us >= KEY_RELEASE_DEBOUNCE_US) {
      return ESP_OK;
    }

    vTaskDelay(pdMS_TO_TICKS(10) > 0 ? pdMS_TO_TICKS(10) : 1);
  }

  return ESP_ERR_TIMEOUT;
}

esp_err_t power_sleep(gpio_num_t wake_pin) {
  if (power_usb_connected()) {
    return ESP_ERR_INVALID_STATE;
  }

  esp_err_t result = configure_power_management(false);
  if (result != ESP_OK) {
    return result;
  }

  // Remove automatic sleep's timer so standby lasts until the next KEY press.
  result = esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  if (result == ESP_OK) {
    result = wait_for_key_release(wake_pin);
  }
  if (result == ESP_OK) {
    result = gpio_wakeup_enable(wake_pin, GPIO_INTR_LOW_LEVEL);
  }
  if (result == ESP_OK) {
    result = esp_sleep_enable_gpio_wakeup();
  }
  if (result == ESP_OK && power_usb_connected()) {
    result = ESP_ERR_INVALID_STATE;
  }
  if (result == ESP_OK) {
    ESP_LOGI("power", "Entering manual Light-sleep; press KEY to wake");
    result = esp_light_sleep_start();
    ESP_LOGI("power", "Light-sleep returned: %s, wake causes 0x%08" PRIx32, esp_err_to_name(result), esp_sleep_get_wakeup_causes());

    // Consume the wake press before the input task resumes.
    const esp_err_t release_result = wait_for_key_release(wake_pin);
    if (result == ESP_OK) {
      result = release_result;
    }
  }

  gpio_wakeup_disable(wake_pin);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  const esp_err_t restore_result = configure_power_management(true);
  return result == ESP_OK ? restore_result : result;
}

static esp_err_t initialize_adc(void) {
  if (adc != NULL && calibration != NULL) {
    return ESP_OK;
  }

  const adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_1};
  esp_err_t result = adc_oneshot_new_unit(&unit, &adc);
  if (result != ESP_OK) {
    return result;
  }

  const adc_oneshot_chan_cfg_t channel = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
  result = adc_oneshot_config_channel(adc, ADC_CHANNEL_3, &channel);
  if (result == ESP_OK) {
    const adc_cali_curve_fitting_config_t config = {.unit_id = ADC_UNIT_1, .chan = ADC_CHANNEL_3, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    result = adc_cali_create_scheme_curve_fitting(&config, &calibration);
  }

  if (result != ESP_OK) {
    adc_oneshot_del_unit(adc);
    adc = NULL;
  }

  return result;
}

static esp_err_t read_battery_mv(int* battery_mv) {
  esp_err_t result = initialize_adc();
  if (result != ESP_OK) {
    return result;
  }

  int total_mv = 0;
  for (unsigned i = 0; i < BATTERY_SAMPLE_COUNT; ++i) {
    int raw;
    result = adc_oneshot_read(adc, ADC_CHANNEL_3, &raw);
    if (result != ESP_OK) {
      return result;
    }

    int millivolts;
    result = adc_cali_raw_to_voltage(calibration, raw, &millivolts);
    if (result != ESP_OK) {
      return result;
    }

    total_mv += millivolts;
  }

  // GPIO4 / ADC1_CH3: 200k upper + 100k lower divider, per schematic.
  *battery_mv = total_mv * BATTERY_DIVIDER_RATIO / (int)BATTERY_SAMPLE_COUNT;
  return ESP_OK;
}

power_status_t power_read(void) {
  power_status_t status = {.source = POWER_UNKNOWN, .capacity_percent = -1};
  // The board has no dedicated VBUS/presence GPIO. These settings describe
  // the user's test setup; ADC voltage alone cannot establish either fact.
#if CONFIG_DICT_POWER_USB
  status.source = POWER_USB;
#elif CONFIG_DICT_POWER_BATTERY
  status.source = POWER_BATTERY;
#endif
#if CONFIG_DICT_BATTERY_PRESENT
  status.battery_presence_known = true;
  status.battery_present = true;
#elif CONFIG_DICT_BATTERY_ABSENT
  status.battery_presence_known = true;
#endif

  int battery_mv;
  const esp_err_t result = read_battery_mv(&battery_mv);
  if (result != ESP_OK) {
    ESP_LOGW("power", "Battery ADC unavailable: %s", esp_err_to_name(result));

    return status;
  }

  ESP_LOGI("power", "BAT_ADC: %d mV (voltage-based capacity estimate)", battery_mv);
  if (status.battery_presence_known && !status.battery_present) {
    return status;
  }

  if (battery_mv >= BATTERY_MIN_VALID_MV && battery_mv <= BATTERY_MAX_VALID_MV) {
    int percent = (battery_mv - BATTERY_EMPTY_MV) * BATTERY_FULL_PERCENT / (BATTERY_FULL_MV - BATTERY_EMPTY_MV);
    if (percent < BATTERY_MIN_PERCENT) {
      percent = BATTERY_MIN_PERCENT;
    } else if (percent > BATTERY_FULL_PERCENT) {
      percent = BATTERY_FULL_PERCENT;
    }
    status.capacity_percent = percent;
  }

  return status;
}
