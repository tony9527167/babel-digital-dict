#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

#include "dddf_msgpack.h"

enum { DICTIONARY_CAPACITY = 3, DICTIONARY_MATCH_CAPACITY = 10, DICTIONARY_PREVIEW_POS_CAPACITY = 3, DICTIONARY_MIN_QUERY_LENGTH = 3 };

typedef dddf_value_t dictionary_text_t;

typedef struct {
  dictionary_text_t definition;
  dictionary_text_t translation;
  dddf_value_t examples;
  char part_of_speech[32];
} dictionary_sense_t;

typedef struct {
  const char* word;

  // The `ipa` field always UK International Phonetic Alphabet representation in DDDC version 1.0.
  dictionary_text_t ipa;

  dddf_value_t content;
} dictionary_entry_t;

esp_err_t dictionary_init(void);
// Only for replacing dictionary files immediately before reboot; lookup must stop.
void dictionary_close_files(void);

// Lowercase prefix lookup with at least DICTIONARY_MIN_QUERY_LENGTH characters.
// Capped at DICTIONARY_MATCH_CAPACITY; entries are valid until the next lookup in the same dictionary.
size_t dictionary_get_count(void);
const char* dictionary_get_name(size_t index);
size_t dictionary_lookup(size_t index, const char* prefix, const dictionary_entry_t** matches, size_t capacity);

// Access full text from the loaded dictionary, in source group/sense/example order.
bool dictionary_get_sense(const dictionary_entry_t* entry, size_t group_index, size_t sense_index, dictionary_sense_t* sense);
bool dictionary_get_example(const dictionary_sense_t* sense, size_t index, dictionary_text_t* text);

// Sense ordinal follows source group/sense order.
bool dictionary_get_sense_at(const dictionary_entry_t* entry, size_t ordinal, dictionary_sense_t* sense);
bool dictionary_get_example_translation(const dictionary_sense_t* sense, size_t index, dictionary_text_t* text);
