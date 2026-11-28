#include <string.h>

#include "dictionary.h"

static const dictionary_entry_t entries[] = {
    {"apple", "A round fruit with red or green skin.", "I eat an apple every day."},
    {"book", "A set of pages with text or pictures.", "She is reading a book."},
    {"cat", "A small animal often kept as a pet.", "The cat sleeps on the sofa."},
    {"dog", "An animal often kept as a pet.", "We walk our dog every morning."},
    {"hello", "A greeting used when meeting someone.", "He said hello to his friend."},
    {"learn", "To gain knowledge or a new skill.", "I want to learn a new language."},
    {"perfect", "As good as possible; without faults.", "It is a perfect day for a walk."},
    {"practice", "Repeated activity to improve a skill.", "Daily practice helps you improve."},
    {"water", "A clear liquid that people drink.", "Please drink some water."},
    {"world", "The earth and all its people and places.", "We travel around the world."},
};

_Static_assert(sizeof(entries) / sizeof(entries[0]) == DICTIONARY_DEMO_COUNT, "The demo dictionary must contain 10 words");

size_t dictionary_lookup(const char* prefix, const dictionary_entry_t** matches, size_t capacity) {
  const size_t length = strlen(prefix);
  if (length == 0) {
    return 0;
  }

  size_t count = 0;
  for (size_t i = 0; i < DICTIONARY_DEMO_COUNT && count < capacity; ++i) {
    if (strncmp(entries[i].word, prefix, length) == 0) {
      matches[count++] = &entries[i];
    }
  }

  return count;
}
