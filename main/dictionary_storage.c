#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"

#include "dictionary_storage.h"
#include <dirent.h>
#include <strings.h>

static int select_compact(const struct dirent* entry) {
  const size_t length = strlen(entry->d_name);
  return entry->d_name[0] != '.' && length > 5 && strcasecmp(entry->d_name + length - 5, ".dddc") == 0;
}

static void recover_uploads(void) {
  DIR* directory = opendir("/sdcard/dicts");
  if (directory == NULL) {
    return;
  }

  struct dirent* entry;
  while ((entry = readdir(directory)) != NULL) {
    const size_t length = strlen(entry->d_name);
    if (length <= 9 || strcmp(entry->d_name + length - 9, ".dddc.bak") != 0) {
      continue;
    }

    char backup[sizeof(entry->d_name) + 16];
    char target[sizeof(backup)];
    snprintf(backup, sizeof(backup), "/sdcard/dicts/%s", entry->d_name);
    snprintf(target, sizeof(target), "%s", backup);
    target[strlen(target) - 4] = '\0';
    FILE* file = fopen(target, "rb");
    if (file == NULL) {
      rename(backup, target);
    } else {
      fclose(file);
      remove(backup);
    }
  }
  closedir(directory);
}

void dictionary_storage_scan(bool (*add_file)(const char* path, const char* name)) {
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.width = 1;
  slot.clk = GPIO_NUM_38;
  slot.cmd = GPIO_NUM_21;
  slot.d0 = GPIO_NUM_39;
  const esp_vfs_fat_sdmmc_mount_config_t config = {.format_if_mount_failed = false, .max_files = 4};
  sdmmc_card_t* card = NULL;
  const esp_err_t result = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot, &config, &card);
  if (result != ESP_OK) {
    ESP_LOGW("dictionary", "SD card unavailable: %s; using built-in dictionary", esp_err_to_name(result));
    return;
  }

  recover_uploads();

  struct dirent** entries = NULL;
  const int count = scandir("/sdcard/dicts", &entries, select_compact, alphasort);
  bool keep_loading = true;
  for (int i = 0; i < count; ++i) {
    if (keep_loading) {
      char path[sizeof(entries[i]->d_name) + 16];
      snprintf(path, sizeof(path), "/sdcard/dicts/%s", entries[i]->d_name);
      char name[sizeof(entries[i]->d_name)];
      snprintf(name, sizeof(name), "%s", entries[i]->d_name);
      name[strlen(name) - 5] = '\0';
      keep_loading = add_file(path, name);
    }
    free(entries[i]);
  }
  free(entries);
}
