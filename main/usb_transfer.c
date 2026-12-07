#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_rom_crc.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "dictionary.h"
#include "display.h"
#include "keypad.h"
#include "power.h"
#include "usb_transfer.h"
#include <sys/stat.h>

enum { CHUNK_SIZE = 4096, MAX_FILE_SIZE = 512 * 1024 * 1024 };

static TaskHandle_t command_task;
static char command[128];
static const char* TEMP_PATH = "/sdcard/dicts/.usb-upload.tmp";
static const int64_t RECEIVE_TIMEOUT_US = 10LL * 1000000;

static void reply(const char* message) {
  char line[128];
  const int length = snprintf(line, sizeof(line), "\nDDUSB %s\n", message);
  usb_serial_jtag_write_bytes(line, length, pdMS_TO_TICKS(1000));
}

static bool valid_name(const char* name) {
  const size_t length = strlen(name);
  if (length < 6 || length > 36 || strcmp(name + length - 5, ".dddc") != 0 || name[0] == '.') {
    return false;
  }

  for (size_t i = 0; i < length - 5; ++i) {
    const char c = name[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) {
      return false;
    }
  }
  return true;
}

static bool read_chunk(uint8_t* buffer, size_t size) {
  const int64_t deadline_us = esp_timer_get_time() + RECEIVE_TIMEOUT_US;
  size_t received = 0;
  while (received < size && power_usb_connected() && esp_timer_get_time() < deadline_us) {
    const int count = usb_serial_jtag_read_bytes(buffer + received, size - received, pdMS_TO_TICKS(100));
    if (count > 0) {
      received += count;
    }
  }
  return received == size;
}

static bool receive_file(FILE* file, uint32_t size, uint32_t expected_crc) {
  static uint8_t buffer[CHUNK_SIZE];
  uint32_t crc = 0;
  uint32_t received = 0;
  reply("READY 4096");
  while (received < size) {
    const size_t count = size - received < sizeof(buffer) ? size - received : sizeof(buffer);
    if (!read_chunk(buffer, count)) {
      reply("ERROR receive-timeout");
      return false;
    }
    if (received == 0 && (memcmp(buffer, "DDDC\x01\x00\x00\x00\x00\x00\x00\x00", 12) != 0)) {
      reply("ERROR unsupported-dictionary");
      return false;
    }
    if (fwrite(buffer, 1, count, file) != count) {
      reply("ERROR write-failed");
      return false;
    }

    crc = esp_rom_crc32_le(crc, buffer, count);
    received += count;
    char progress[48];
    snprintf(progress, sizeof(progress), "ACK %" PRIu32, received);
    reply(progress);
  }
  if (crc != expected_crc) {
    reply("ERROR checksum-mismatch");
    return false;
  }
  return true;
}

static void commit_and_restart(const char* name) {
  char target[64];
  char backup[72];
  snprintf(target, sizeof(target), "/sdcard/dicts/%s", name);
  snprintf(backup, sizeof(backup), "%s.bak", target);
  dictionary_close_files();

  struct stat info;
  const bool exists = stat(target, &info) == 0;
  bool success = !exists || rename(target, backup) == 0;
  if (success) {
    success = rename(TEMP_PATH, target) == 0;
    if (!success && exists) {
      rename(backup, target);
    }
  }
  if (success && exists) {
    remove(backup);
  }
  if (!success) {
    remove(TEMP_PATH);
  }

  reply(success ? "DONE rebooting" : "ERROR install-failed-rebooting");
  usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(1000));
  vTaskDelay(pdMS_TO_TICKS(200));
  esp_restart();
}

static void upload(const char* command) {
  uint32_t size;
  uint32_t crc;
  char name[37];
  char extra;
  if (sscanf(command, "DDUPLOAD %" SCNu32 " %" SCNx32 " %36s %c", &size, &crc, name, &extra) != 3 || size < 40 || size > MAX_FILE_SIZE || !valid_name(name)) {
    reply("ERROR invalid-command");
    return;
  }
  if (keypad_pause() != ESP_OK) {
    reply("ERROR keypad-busy");
    return;
  }

  if (mkdir("/sdcard/dicts", 0775) != 0 && errno != EEXIST) {
    reply("ERROR sd-unavailable");
    keypad_resume();
    return;
  }

  FILE* file = fopen(TEMP_PATH, "wb");
  if (file == NULL) {
    reply("ERROR cannot-create-file");
    keypad_resume();
    return;
  }

  display_transfer();
  const bool received = receive_file(file, size, crc);
  const bool closed = fclose(file) == 0;
  if (received && closed) {
    commit_and_restart(name);
  }
  if (received && !closed) {
    reply("ERROR flush-failed");
  }
  remove(TEMP_PATH);
  keypad_resume();
}

static void receive_commands(void* argument) {
  QueueHandle_t events = argument;
  size_t length = 0;
  int64_t last_byte_us = 0;
  bool overflow = false;
  for (;;) {
    char c;
    if (usb_serial_jtag_read_bytes(&c, 1, portMAX_DELAY) != 1) {
      continue;
    }

    const int64_t now = esp_timer_get_time();
    if (now - last_byte_us > RECEIVE_TIMEOUT_US) {
      length = 0;
      overflow = false;
    }
    last_byte_us = now;
    if (c == '\n') {
      command[length] = '\0';
      length = 0;
      if (!overflow && strncmp(command, "DDUPLOAD ", 9) == 0) {
        const key_event_t event = {.kind = KEY_USB_TRANSFER};
        if (xQueueSend(events, &event, pdMS_TO_TICKS(1000)) == pdTRUE) {
          // The app owns USB reads until the transfer ends.
          ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        } else {
          reply("ERROR app-busy");
        }
      }
      overflow = false;
    } else if (c != '\r') {
      if (length < sizeof(command) - 1) {
        command[length++] = c;
      } else {
        overflow = true;
      }
    }
  }
}

esp_err_t usb_transfer_start(QueueHandle_t events) {
  if (!usb_serial_jtag_is_driver_installed()) {
    usb_serial_jtag_driver_config_t config = {.tx_buffer_size = 1024, .rx_buffer_size = CHUNK_SIZE * 2};
    const esp_err_t result = usb_serial_jtag_driver_install(&config);
    if (result != ESP_OK) {
      return result;
    }
  }

  usb_serial_jtag_vfs_use_driver();
  return xTaskCreate(receive_commands, "usb_command", 3072, events, 4, &command_task) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

void usb_transfer_run(void) {
  upload(command);
  xTaskNotifyGive(command_task);
}
