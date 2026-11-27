#include "power.h"

power_status_t power_read(void) {
  // TODO: implement verified USB detection, battery presence and calibrated ADC.
  // Never infer USB presence from battery voltage or invent a percentage.
  return (power_status_t){
      .source = POWER_UNKNOWN,
      .battery_presence_known = false,
      .battery_present = false,
      .capacity_percent = -1,
  };
}
