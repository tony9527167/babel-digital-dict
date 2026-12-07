#pragma once

#include <stdbool.h>

#include "esp_err.h"

#include "dictionary.h"
#include "power.h"

esp_err_t display_init(void);
void display_idle(const power_status_t* power);
void display_sleep(void);
void display_transfer(void);
void display_lookup(const char* query, const dictionary_entry_t* const* matches, size_t count, size_t selected, size_t* first, bool cursor_visible,
                    size_t dictionary, const size_t* counts);
void display_lookup_cursor(const char* query, bool visible);

size_t display_lookup_page_selection(const dictionary_entry_t* const* matches, size_t count, size_t selected, bool down);

int display_detail_page_height(const dictionary_entry_t* entry);
int display_detail_max_scroll(const dictionary_entry_t* entry);
void display_detail(const dictionary_entry_t* entry, int scroll, size_t selected);
int display_detail_selection_scroll(const dictionary_entry_t* entry, size_t selected, int scroll);
int display_sense_popup_page_height(void);
int display_sense_popup_max_scroll(const dictionary_sense_t* sense);
void display_sense_popup(const dictionary_entry_t* entry, const dictionary_sense_t* sense, int scroll);
