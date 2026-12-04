#pragma once

#include <stdbool.h>

// Scan Compact dictionaries in filename order; callback false stops discovery.
void dictionary_storage_scan(bool (*add_file)(const char* path, const char* name));
