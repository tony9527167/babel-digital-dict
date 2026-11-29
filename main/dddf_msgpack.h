#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
  const uint8_t* data;
  size_t size;
} dddf_value_t;

bool dddf_map_find(dddf_value_t map, const char* key, dddf_value_t* value);
bool dddf_array_first(dddf_value_t array, dddf_value_t* value);
bool dddf_array_get(dddf_value_t array, size_t index, dddf_value_t* value);
bool dddf_string_copy(dddf_value_t value, char* text, size_t capacity);

// Return the UTF-8 bytes without copying or requiring a terminating NUL.
bool dddf_string_view(dddf_value_t value, dddf_value_t* text);
