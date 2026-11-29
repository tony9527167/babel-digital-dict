#include "app.h"
#include "dictionary.h"

void app_main(void) {
  ESP_ERROR_CHECK(dictionary_init());
  app_run();
}
