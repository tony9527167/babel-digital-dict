#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "sdkconfig.h"

#include "power.h"

static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t calibration;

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
  for (unsigned i = 0; i < 16; ++i) {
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
  *battery_mv = total_mv * 3 / 16;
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
  ESP_LOGI("power", "BAT_ADC: %d mV (battery presence and source are manual settings)", battery_mv);
#if CONFIG_DICT_ESTIMATE_CAPACITY
  if (battery_mv >= 2500 && battery_mv <= 4300) {
    int percent = (battery_mv - 3000) * 100 / 1120;
    if (percent < 1) {
      percent = 1;
    } else if (percent > 100) {
      percent = 100;
    }
    status.capacity_percent = percent;
  }
#endif
  return status;
}
