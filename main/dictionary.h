#pragma once

#include <stddef.h>

enum { DICTIONARY_DEMO_COUNT = 10 };

typedef struct {
  const char* word;
  const char* meaning;
  const char* example;
} dictionary_entry_t;

// Returns all prefix matches up to capacity. Entries have static lifetime.
size_t dictionary_lookup(const char* prefix, const dictionary_entry_t** matches, size_t capacity);
