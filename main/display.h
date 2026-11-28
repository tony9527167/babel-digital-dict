#pragma once

#include "esp_err.h"

#include "dictionary.h"
#include "power.h"

esp_err_t display_init(void);
void display_idle(const power_status_t* power);
void display_lookup(const char* query, const dictionary_entry_t* const* matches, size_t count, size_t selected);

void display_detail(const dictionary_entry_t* entry);
