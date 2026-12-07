#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "keypad.h"

#define PCF_ADDR 0x20
#define SDA_PIN 13
#define SCL_PIN 14
#define I2C_FREQUENCY_HZ 100000
#define I2C_TIMEOUT_MS 100
#define ROW_COUNT 5
#define COLUMN_COUNT 10
#define KEY_COUNT (ROW_COUNT * COLUMN_COUNT)
#define ROW_SETTLE_US 100
#define SCAN_INTERVAL_MS 5
#define IDLE_SCAN_INTERVAL_MS 40
#define INPUT_IDLE_TIMEOUT_US (5LL * 1000000)
#define DEBOUNCE_US 25000
#define ALL_PINS_RELEASED 0xFFFF

static const char* TAG = "keypad";
static const uint8_t ROW_PINS[ROW_COUNT] = {0, 1, 2, 3, 4};
// Preserve the physical wiring of ../keypad_5x10; P17 stays released.
static const uint8_t COLUMN_PINS[COLUMN_COUNT] = {5, 6, 7, 14, 13, 12, 11, 10, 9, 8};
static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t device;
static QueueHandle_t event_queue;
static SemaphoreHandle_t scan_mutex;
static TaskHandle_t monitor_task;
static bool paused;

typedef struct {
  bool candidate;
  bool stable;
  int64_t candidate_since_us;
} board_key_state_t;

static bool monitor_board_key(board_key_state_t* state, int64_t now) {
  const bool pressed = gpio_get_level(BOARD_KEY_GPIO) == 0;
  if (pressed != state->candidate) {
    state->candidate = pressed;
    state->candidate_since_us = now;
  }

  if (state->candidate != state->stable && now - state->candidate_since_us >= DEBOUNCE_US) {
    state->stable = state->candidate;
    if (state->stable) {
      const key_event_t event = {.kind = KEY_SLEEP};
      if (xQueueSend(event_queue, &event, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Event queue full; dropped board KEY press");
      }
    }
  }

  return pressed || state->candidate || state->stable;
}

static void enqueue_key(unsigned key) {
  // cspell:ignore qwertyuiop asdfghjkl zxcvbnm
  static const char letters[3][11] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
  const unsigned row = key / COLUMN_COUNT;
  const unsigned column = key % COLUMN_COUNT;
  key_event_t event = {0};
  if (row == 0) {
    event.kind = KEY_DIGIT;
    event.letter = column == 9 ? '0' : '1' + column;
  } else if (row >= 1 && row <= 3 && letters[row - 1][column] != '\0') {
    event.kind = KEY_LETTER;
    event.letter = letters[row - 1][column];
  } else {
    switch (key) {
      case 29:
        event.kind = KEY_BACK;
        break;
      case 39:
        event.kind = KEY_ENTER;
        break;
      case 41:
        event.kind = KEY_SYSTEM;
        break;
      case 42:
        event.kind = KEY_CLEAR;
        break;
      case 46:
        event.kind = KEY_LEFT;
        break;
      case 49:
        event.kind = KEY_RIGHT;
        break;
      case 47:
        event.kind = KEY_UP;
        break;
      case 48:
        event.kind = KEY_DOWN;
        break;
      default:
        event.kind = KEY_OTHER;
        break;
    }
  }

  if (xQueueSend(event_queue, &event, 0) != pdTRUE) {
    ESP_LOGW(TAG, "Event queue full; dropped key (%u,%u)", row + 1, column + 1);
  }
}

static esp_err_t write_ports(i2c_master_dev_handle_t device, uint16_t value) {
  const uint8_t bytes[] = {(uint8_t)value, (uint8_t)(value >> 8)};
  return i2c_master_transmit(device, bytes, sizeof(bytes), I2C_TIMEOUT_MS);
}

static esp_err_t scan_keys(i2c_master_dev_handle_t device, uint64_t* pressed) {
  *pressed = 0;
  esp_err_t result = ESP_OK;

  for (unsigned row = 0; row < ROW_COUNT; ++row) {
    // Writing 1 releases a PCF8575 pin for input; select only one LOW row.
    const uint16_t outputs = ALL_PINS_RELEASED & ~(UINT16_C(1) << ROW_PINS[row]);
    result = write_ports(device, outputs);
    if (result != ESP_OK) {
      break;
    }

    esp_rom_delay_us(ROW_SETTLE_US);

    uint8_t bytes[2];
    result = i2c_master_receive(device, bytes, sizeof(bytes), I2C_TIMEOUT_MS);
    if (result != ESP_OK) {
      break;
    }

    const uint16_t inputs = (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8);
    for (unsigned column = 0; column < COLUMN_COUNT; ++column) {
      if ((inputs & (UINT16_C(1) << COLUMN_PINS[column])) == 0) {
        *pressed |= UINT64_C(1) << (row * COLUMN_COUNT + column);
      }
    }
  }

  // Always attempt to release every row, including after a failed transfer.
  const esp_err_t release_result = write_ports(device, ALL_PINS_RELEASED);
  return result == ESP_OK ? release_result : result;
}

static void monitor_keys(void* argument) {
  (void)argument;
  uint64_t candidate = 0;
  uint64_t stable = 0;
  int64_t candidate_since[KEY_COUNT] = {0};
  bool communication_failed = false;
  const TickType_t scan_delay = pdMS_TO_TICKS(SCAN_INTERVAL_MS) > 0 ? pdMS_TO_TICKS(SCAN_INTERVAL_MS) : 1;
  const TickType_t idle_scan_delay = pdMS_TO_TICKS(IDLE_SCAN_INTERVAL_MS) > 0 ? pdMS_TO_TICKS(IDLE_SCAN_INTERVAL_MS) : 1;
  int64_t last_activity_us = esp_timer_get_time();
  board_key_state_t board_key = {0};

  while (true) {
    xSemaphoreTake(scan_mutex, portMAX_DELAY);
    if (paused) {
      xSemaphoreGive(scan_mutex);
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      continue;
    }

    // The board KEY remains usable even when the matrix I2C bus fails.
    const bool board_active = monitor_board_key(&board_key, esp_timer_get_time());
    uint64_t pressed;
    const esp_err_t result = scan_keys(device, &pressed);
    const int64_t now = esp_timer_get_time();
    if (result != ESP_OK) {
      if (!communication_failed) {
        ESP_LOGE(TAG, "I2C scan failed: %s", esp_err_to_name(result));
      }
      communication_failed = true;
      xSemaphoreGive(scan_mutex);
      vTaskDelay(idle_scan_delay);
      continue;
    }

    if (communication_failed) {
      ESP_LOGI(TAG, "I2C restored");
      candidate = pressed;
      for (unsigned key = 0; key < KEY_COUNT; ++key) {
        candidate_since[key] = now;
      }
      communication_failed = false;
    }

    // Resume fast scanning on raw activity, before waiting for debounce.
    // Keep scanning quickly through held keys and pending releases as well.
    if (board_active || pressed != 0 || candidate != 0 || stable != 0) {
      last_activity_us = now;
    }

    for (unsigned key = 0; key < KEY_COUNT; ++key) {
      const uint64_t mask = UINT64_C(1) << key;
      if ((pressed ^ candidate) & mask) {
        candidate ^= mask;
        candidate_since[key] = now;
      }

      if (((candidate ^ stable) & mask) && now - candidate_since[key] >= DEBOUNCE_US) {
        stable ^= mask;
        if (stable & mask) {
          enqueue_key(key);
        }
      }
    }

    xSemaphoreGive(scan_mutex);
    vTaskDelay(now - last_activity_us >= INPUT_IDLE_TIMEOUT_US ? idle_scan_delay : scan_delay);
  }
}

static esp_err_t initialize_board_key(void) {
  const gpio_config_t config = {
      .pin_bit_mask = UINT64_C(1) << BOARD_KEY_GPIO,
      .mode = GPIO_MODE_INPUT,
      .pull_up_en = GPIO_PULLUP_ENABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_DISABLE,
  };
  return gpio_config(&config);
}

esp_err_t keypad_pause(void) {
  xSemaphoreTake(scan_mutex, portMAX_DELAY);
  const esp_err_t result = write_ports(device, ALL_PINS_RELEASED);
  paused = result == ESP_OK;
  xSemaphoreGive(scan_mutex);
  return result;
}

void keypad_resume(void) {
  xSemaphoreTake(scan_mutex, portMAX_DELAY);
  key_event_t event;
  bool transfer_pending = false;
  while (xQueueReceive(event_queue, &event, 0) == pdTRUE) {
    transfer_pending = transfer_pending || event.kind == KEY_USB_TRANSFER;
  }
  if (transfer_pending) {
    const key_event_t transfer = {.kind = KEY_USB_TRANSFER};
    xQueueSendToFront(event_queue, &transfer, 0);
  }

  paused = false;
  xSemaphoreGive(scan_mutex);
  xTaskNotifyGive(monitor_task);
}

esp_err_t keypad_start(QueueHandle_t events) {
  if (events == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  if (bus != NULL) {
    return ESP_ERR_INVALID_STATE;
  }

  // Keep I2C lines released with pull-ups while the CPU sleeps.
  esp_err_t result = gpio_sleep_sel_dis(SDA_PIN);
  if (result != ESP_OK) {
    return result;
  }
  result = gpio_sleep_sel_dis(SCL_PIN);
  if (result != ESP_OK) {
    return result;
  }

  event_queue = events;
  const i2c_master_bus_config_t bus_config = {
      .i2c_port = I2C_NUM_0,
      .sda_io_num = SDA_PIN,
      .scl_io_num = SCL_PIN,
      .clk_source = I2C_CLK_SRC_DEFAULT,
      .glitch_ignore_cnt = 7,
      .flags.enable_internal_pullup = true,
  };
  result = i2c_new_master_bus(&bus_config, &bus);
  if (result != ESP_OK) {
    return result;
  }

  const i2c_device_config_t device_config = {
      .dev_addr_length = I2C_ADDR_BIT_LEN_7,
      .device_address = PCF_ADDR,
      .scl_speed_hz = I2C_FREQUENCY_HZ,
  };
  result = i2c_master_bus_add_device(bus, &device_config, &device);
  if (result == ESP_OK) {
    result = write_ports(device, ALL_PINS_RELEASED);
  }

  if (result == ESP_OK) {
    result = initialize_board_key();
  }
  if (result == ESP_OK) {
    scan_mutex = xSemaphoreCreateMutex();
    if (scan_mutex == NULL) {
      result = ESP_ERR_NO_MEM;
    }
  }

  if (result == ESP_OK && xTaskCreate(monitor_keys, "keypad", 4096, NULL, 5, &monitor_task) != pdPASS) {
    result = ESP_ERR_NO_MEM;
  }

  if (result != ESP_OK) {
    if (scan_mutex != NULL) {
      vSemaphoreDelete(scan_mutex);
      scan_mutex = NULL;
    }
    if (device != NULL) {
      i2c_master_bus_rm_device(device);
      device = NULL;
    }
    i2c_del_master_bus(bus);
    bus = NULL;
    return result;
  }

  ESP_LOGI(TAG, "Scanning 5x10 keypad at 0x%02X", PCF_ADDR);
  return ESP_OK;
}
