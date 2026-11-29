#pragma once

#include <stdbool.h>

#include "esp_err.h"

#include "dictionary.h"
#include "power.h"

esp_err_t display_init(void);
void display_idle(const power_status_t* power);
void display_lookup(const char* query, const dictionary_entry_t* const* matches, size_t count, size_t selected, size_t* first, bool cursor_visible);
void display_lookup_cursor(const char* query, bool visible);

size_t display_lookup_page_selection(const dictionary_entry_t* const* matches, size_t count, size_t selected, bool down);

int display_detail_page_height(void);
int display_detail_max_scroll(const dictionary_entry_t* entry);
void display_detail(const dictionary_entry_t* entry, int scroll);
