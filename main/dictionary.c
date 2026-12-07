#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

#include "dddf_msgpack.h"
#include "dictionary.h"
#include "dictionary_storage.h"

extern const uint8_t dictionary_start[] asm("_binary_builtin_dddc_start");
extern const uint8_t dictionary_end[] asm("_binary_builtin_dddc_end");

enum { HEADER_SIZE = 40, SEARCH_RECORD_SIZE = 12, ENTRY_RECORD_SIZE = 8 };

typedef struct {
  const uint8_t* data;
  FILE* file;
  char name[32];
  size_t size;
  uint32_t entry_count;
  uint32_t search_count;
  uint32_t search_directory;
  uint32_t search_keys;
  uint32_t entry_directory;
  uint32_t entry_data;
  bool ready;
} dictionary_state_t;

typedef struct {
  dictionary_entry_t entry;
  uint32_t id;
  char word[128];
  uint8_t* owned_content;

} cached_entry_t;

static dictionary_state_t dictionaries[DICTIONARY_CAPACITY];
static size_t dictionary_count;
static size_t active;
static cached_entry_t caches[DICTIONARY_CAPACITY][DICTIONARY_MATCH_CAPACITY];
#define state dictionaries[active]
#define cache caches[active]

void dictionary_close_files(void) {
  for (size_t i = 0; i < dictionary_count; ++i) {
    if (dictionaries[i].file != NULL) {
      fclose(dictionaries[i].file);
      dictionaries[i].file = NULL;
    }
  }
}

static uint32_t read_u32(size_t offset) {
  const uint8_t* bytes = state.data + offset;
  return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static bool range_within(size_t offset, size_t length, size_t begin, size_t end) {
  return offset >= begin && offset <= end && length <= end - offset;
}

static dddf_value_t search_key(uint32_t index) {
  const size_t record = state.search_directory + (size_t)index * SEARCH_RECORD_SIZE;
  return (dddf_value_t){state.data + read_u32(record), read_u32(record + 4)};
}

static int compare_bytes(dddf_value_t left, dddf_value_t right) {
  const size_t length = left.size < right.size ? left.size : right.size;
  const int result = memcmp(left.data, right.data, length);
  return result != 0 ? result : (left.size > right.size) - (left.size < right.size);
}

static bool validate_directories(void) {
  if ((uint64_t)state.search_count * SEARCH_RECORD_SIZE != state.search_keys - state.search_directory ||
      (uint64_t)state.entry_count * ENTRY_RECORD_SIZE != state.entry_data - state.entry_directory) {
    return false;
  }

  for (uint32_t i = 0; i < state.entry_count; ++i) {
    const size_t record = state.entry_directory + (size_t)i * ENTRY_RECORD_SIZE;
    if (read_u32(record + 4) == 0 || !range_within(read_u32(record), read_u32(record + 4), state.entry_data, state.size)) {
      return false;
    }
  }

  for (uint32_t i = 0; i < state.search_count; ++i) {
    const size_t record = state.search_directory + (size_t)i * SEARCH_RECORD_SIZE;
    if (read_u32(record + 4) == 0 || read_u32(record + 8) >= state.entry_count ||
        !range_within(read_u32(record), read_u32(record + 4), state.search_keys, state.entry_directory)) {
      return false;
    }

    if (i > 0 && compare_bytes(search_key(i - 1), search_key(i)) > 0) {
      return false;
    }
  }

  return true;
}

static esp_err_t validate_dictionary(void) {
  if (state.size < HEADER_SIZE || memcmp(state.data, "DDDC", 4) != 0) {
    return ESP_ERR_INVALID_SIZE;
  }
  if (read_u32(4) != 1 || read_u32(8) != 0) {
    return ESP_ERR_NOT_SUPPORTED;
  }

  state.entry_count = read_u32(12);
  state.search_count = read_u32(16);
  state.search_directory = read_u32(24);
  state.search_keys = read_u32(28);
  state.entry_directory = read_u32(32);
  state.entry_data = read_u32(36);
  if (read_u32(20) != HEADER_SIZE || state.search_directory <= HEADER_SIZE || state.search_keys < state.search_directory ||
      state.entry_directory < state.search_keys || state.entry_data < state.entry_directory || state.entry_data > state.size || !validate_directories()) {
    return ESP_ERR_INVALID_SIZE;
  }

  state.ready = true;
  return ESP_OK;
}

static bool add_file(const char* path, const char* name) {
  FILE* file = fopen(path, "rb");
  if (file == NULL) {
    return true;
  }

  uint8_t header[HEADER_SIZE];
  bool valid = fseek(file, 0, SEEK_END) == 0;
  long size = valid ? ftell(file) : -1;
  rewind(file);
  valid = size >= HEADER_SIZE && fread(header, 1, sizeof(header), file) == sizeof(header);
  state = (dictionary_state_t){.data = header, .size = valid ? (size_t)size : 0, .file = file};
  const size_t index_size = valid ? read_u32(36) : 0;
  uint8_t* data = NULL;
  if (index_size >= HEADER_SIZE && index_size <= state.size) {
    data = malloc(index_size);
  }
  rewind(file);
  valid = data != NULL && fread(data, 1, index_size, file) == index_size;
  state.data = data;
  if (!valid || validate_dictionary() != ESP_OK) {
    ESP_LOGW("dictionary", "Skipping unreadable/invalid dictionary: %s", path);
    free(data);
    fclose(file);
    state = (dictionary_state_t){0};
    return true;
  }

  snprintf(state.name, sizeof(state.name), "%s", name);
  ++dictionary_count;
  active = dictionary_count;
  return dictionary_count < DICTIONARY_CAPACITY;
}

esp_err_t dictionary_init(void) {
  if (dictionary_count > 0) {
    return ESP_OK;
  }

  dictionary_storage_scan(add_file);
  active = 0;
  if (dictionary_count == 0) {
    state = (dictionary_state_t){.data = dictionary_start, .size = (size_t)(dictionary_end - dictionary_start), .name = "Built-in"};
    const esp_err_t result = validate_dictionary();
    if (result != ESP_OK) {
      return result;
    }
    dictionary_count = 1;
  }

  ESP_LOGI("dictionary", "Loaded %u dictionaries", (unsigned)dictionary_count);
  return ESP_OK;
}

size_t dictionary_get_count(void) {
  return dictionary_count;
}

const char* dictionary_get_name(size_t index) {
  return index < dictionary_count ? dictionaries[index].name : "";
}

static void copy_field(dddf_value_t map, const char* key, char* text, size_t capacity) {
  dddf_value_t value;
  text[0] = '\0';
  if (dddf_map_find(map, key, &value)) {
    dddf_string_copy(value, text, capacity);
  }
}

static dictionary_text_t text_field(dddf_value_t map, const char* key) {
  dddf_value_t value;
  dictionary_text_t text = {0};
  if (dddf_map_find(map, key, &value)) {
    dddf_string_view(value, &text);
  }
  return text;
}

static dictionary_text_t chinese_translation(dddf_value_t map) {
  dddf_value_t translations;
  if (!dddf_map_find(map, "translations", &translations)) {
    return (dictionary_text_t){0};
  }

  return text_field(translations, "zh-CN");
}

bool dictionary_get_sense(const dictionary_entry_t* entry, size_t group_index, size_t sense_index, dictionary_sense_t* sense) {
  dddf_value_t groups, group, senses, value;
  if (!dddf_map_find(entry->content, "parts_of_speech", &groups) || !dddf_array_get(groups, group_index, &group) || !dddf_map_find(group, "senses", &senses) ||
      !dddf_array_get(senses, sense_index, &value)) {
    return false;
  }

  *sense = (dictionary_sense_t){.definition = text_field(value, "definition"), .translation = chinese_translation(value)};
  copy_field(group, "part_of_speech", sense->part_of_speech, sizeof(sense->part_of_speech));
  dddf_map_find(value, "examples", &sense->examples);

  return true;
}

bool dictionary_get_example(const dictionary_sense_t* sense, size_t index, dictionary_text_t* text) {
  dddf_value_t example;
  if (!dddf_array_get(sense->examples, index, &example)) {
    return false;
  }

  *text = text_field(example, "text");

  return true;
}

bool dictionary_get_sense_at(const dictionary_entry_t* entry, size_t ordinal, dictionary_sense_t* sense) {
  for (size_t group = 0; dictionary_get_sense(entry, group, 0, sense); ++group) {
    for (size_t index = 0; dictionary_get_sense(entry, group, index, sense); ++index) {
      if (ordinal == 0) {
        return true;
      }
      --ordinal;
    }
  }

  return false;
}

bool dictionary_get_example_translation(const dictionary_sense_t* sense, size_t index, dictionary_text_t* text) {
  dddf_value_t example;
  if (!dddf_array_get(sense->examples, index, &example)) {
    return false;
  }

  *text = chinese_translation(example);
  return true;
}

static bool load_entry(uint32_t id, cached_entry_t* cached) {
  const size_t record = state.entry_directory + (size_t)id * ENTRY_RECORD_SIZE;
  const size_t offset = read_u32(record);
  const size_t size = read_u32(record + 4);
  free(cached->owned_content);
  *cached = (cached_entry_t){.id = id};
  const uint8_t* data = state.file == NULL ? state.data + offset : NULL;
  if (state.file != NULL) {
    cached->owned_content = malloc(size);
    if (cached->owned_content == NULL || fseek(state.file, offset, SEEK_SET) != 0 || fread(cached->owned_content, 1, size, state.file) != size) {
      free(cached->owned_content);
      cached->owned_content = NULL;
      return false;
    }
    data = cached->owned_content;
  }
  const dddf_value_t entry = {data, size};
  copy_field(entry, "headword", cached->word, sizeof(cached->word));
  if (cached->word[0] == '\0') {
    return false;
  }

  cached->entry = (dictionary_entry_t){.word = cached->word, .ipa = text_field(entry, "ipa"), .content = entry};

  return true;
}

size_t dictionary_lookup(size_t index, const char* prefix, const dictionary_entry_t** matches, size_t capacity) {
  if (index >= dictionary_count) {
    return 0;
  }
  active = index;
  if (!state.ready || prefix == NULL || matches == NULL || prefix[0] == '\0') {
    return 0;
  }

  const dddf_value_t query = {(const uint8_t*)prefix, strlen(prefix)};
  if (query.size < DICTIONARY_MIN_QUERY_LENGTH) {
    return 0;
  }

  uint32_t low = 0;
  uint32_t high = state.search_count;
  while (low < high) {
    const uint32_t middle = low + (high - low) / 2;
    if (compare_bytes(search_key(middle), query) < 0) {
      low = middle + 1;
    } else {
      high = middle;
    }
  }

  const size_t limit = capacity < DICTIONARY_MATCH_CAPACITY ? capacity : DICTIONARY_MATCH_CAPACITY;
  size_t count = 0;
  for (uint32_t i = low; i < state.search_count && count < limit; ++i) {
    const dddf_value_t key = search_key(i);
    if (key.size < query.size || memcmp(key.data, query.data, query.size) != 0) {
      break;
    }

    const uint32_t id = read_u32(state.search_directory + (size_t)i * SEARCH_RECORD_SIZE + 8);
    bool duplicate = false;
    for (size_t j = 0; j < count; ++j) {
      duplicate = duplicate || cache[j].id == id;
    }

    if (!duplicate && load_entry(id, &cache[count])) {
      matches[count] = &cache[count].entry;
      ++count;
    }
  }

  return count;
}
