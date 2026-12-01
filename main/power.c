#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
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
