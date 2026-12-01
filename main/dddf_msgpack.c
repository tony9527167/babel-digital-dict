#include <string.h>

#include "dddf_msgpack.h"

// Only bounded views into flash are retained; no MessagePack tree is allocated.
typedef struct {
  uint8_t tag;
  size_t header;
  size_t payload;
  uint64_t children;
} item_t;

static bool describe(dddf_value_t value, item_t* item) {
  if (value.size == 0) {
    return false;
  }

  const uint8_t tag = value.data[0];
  *item = (item_t){.tag = tag, .header = 1};
  size_t length_bytes = 0;
  if (tag <= 0x7f || tag >= 0xe0 || tag == 0xc0 || tag == 0xc2 || tag == 0xc3) {
    return true;
  }

  if ((tag & 0xe0) == 0xa0) {
    item->payload = tag & 0x1f;
  } else if ((tag & 0xf0) == 0x90) {
    item->children = tag & 0x0f;
  } else if ((tag & 0xf0) == 0x80) {
    item->children = (tag & 0x0f) * 2;
  } else {
    switch (tag) {
      case 0xc4:
      case 0xd9:
        length_bytes = 1;
        break;
      case 0xc5:
      case 0xda:
      case 0xdc:
      case 0xde:
        length_bytes = 2;
        break;
      case 0xc6:
      case 0xdb:
      case 0xdd:
      case 0xdf:
        length_bytes = 4;
        break;
      case 0xcc:
      case 0xd0:
        item->payload = 1;
        break;
      case 0xcd:
      case 0xd1:
        item->payload = 2;
        break;
      case 0xca:
      case 0xce:
      case 0xd2:
        item->payload = 4;
        break;
      case 0xcb:
      case 0xcf:
      case 0xd3:
        item->payload = 8;
        break;
      default:
        return false;
    }
  }

  if (length_bytes > value.size - 1) {
    return false;
  }

  uint32_t length = 0;
  for (size_t i = 0; i < length_bytes; ++i) {
    length = (length << 8) | value.data[1 + i];
  }

  item->header += length_bytes;
  if (tag == 0xdc || tag == 0xdd) {
    item->children = length;
  } else if (tag == 0xde || tag == 0xdf) {
    item->children = (uint64_t)length * 2;
  } else if (length_bytes != 0) {
    item->payload = length;
  }

  return item->payload <= value.size - item->header;
}

static bool take(dddf_value_t* remaining, dddf_value_t* value, unsigned depth) {
  item_t item;
  if (depth > 32 || !describe(*remaining, &item)) {
    return false;
  }

  const uint8_t* start = remaining->data;
  const size_t prefix = item.header + item.payload;
  remaining->data += prefix;
  remaining->size -= prefix;

  if (item.children > remaining->size) {
    return false;
  }

  for (uint64_t i = 0; i < item.children; ++i) {
    dddf_value_t child;
    if (!take(remaining, &child, depth + 1)) {
      return false;
    }
  }

  *value = (dddf_value_t){start, (size_t)(remaining->data - start)};

  return true;
}

bool dddf_string_view(dddf_value_t value, dddf_value_t* text) {
  item_t item;
  if (!describe(value, &item) || !((item.tag & 0xe0) == 0xa0 || (item.tag >= 0xd9 && item.tag <= 0xdb))) {
    return false;
  }

  *text = (dddf_value_t){value.data + item.header, item.payload};

  return true;
}

bool dddf_map_find(dddf_value_t map, const char* key, dddf_value_t* value) {
  item_t item;
  if (!describe(map, &item) || !((item.tag & 0xf0) == 0x80 || item.tag == 0xde || item.tag == 0xdf)) {
    return false;
  }

  dddf_value_t remaining = {map.data + item.header, map.size - item.header};
  for (uint64_t i = 0; i < item.children / 2; ++i) {
    dddf_value_t name, text, child;
    if (!take(&remaining, &name, 0) || !dddf_string_view(name, &text) || !take(&remaining, &child, 0)) {
      return false;
    }

    if (text.size == strlen(key) && memcmp(text.data, key, text.size) == 0) {
      *value = child;
      return true;
    }
  }

  return false;
}

bool dddf_array_first(dddf_value_t array, dddf_value_t* value) {
  return dddf_array_get(array, 0, value);
}

bool dddf_array_get(dddf_value_t array, size_t index, dddf_value_t* value) {
  item_t item;
  if (!describe(array, &item) || !((item.tag & 0xf0) == 0x90 || item.tag == 0xdc || item.tag == 0xdd) || index >= item.children) {
    return false;
  }

  dddf_value_t remaining = {array.data + item.header, array.size - item.header};
  for (size_t i = 0; i <= index; ++i) {
    if (!take(&remaining, value, 0)) {
      return false;
    }
  }

  return true;
}

bool dddf_string_copy(dddf_value_t value, char* text, size_t capacity) {
  dddf_value_t string;
  if (capacity == 0 || !dddf_string_view(value, &string)) {
    return false;
  }

  size_t length = string.size < capacity - 1 ? string.size : capacity - 1;
  // Do not cut a UTF-8 code point when shortening a display preview.
  while (length < string.size && length > 0 && (string.data[length] & 0xc0) == 0x80) {
    --length;
  }

  memcpy(text, string.data, length);
  text[length] = '\0';

  return true;
}
