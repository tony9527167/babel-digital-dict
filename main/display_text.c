#include <stdio.h>
#include <string.h>

#include "display_text.h"

static size_t character_bytes(const uint8_t* text, size_t remaining) {
  size_t count = 1;
  if ((text[0] & 0xe0) == 0xc0)
    count = 2;
  else if ((text[0] & 0xf0) == 0xe0)
    count = 3;
  else if ((text[0] & 0xf8) == 0xf0)
    count = 4;
  return count <= remaining ? count : 1;
}

// Helvetica lacks IPA glyphs. Preserve its metrics for supported characters,
// using Unifont's extended glyphs only where the requested font has no glyph.
static int render_text(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font, bool draw) {
  int advance = 0;
  size_t remaining = strlen(text);
  while (remaining > 0) {
    const size_t bytes = character_bytes((const uint8_t*)text, remaining);
    char character[5] = {0};
    memcpy(character, text, bytes);
    u8g2_SetFont(screen, font);
    int width = u8g2_GetUTF8Width(screen, character);
    if (width == 0) {
      u8g2_SetFont(screen, u8g2_font_unifont_t_extended);
      width = u8g2_GetUTF8Width(screen, character);
    }
    if (width == 0) {
      u8g2_SetFont(screen, font);
      memcpy(character, "?", 2);
      width = u8g2_GetUTF8Width(screen, character);
    }
    if (draw) u8g2_DrawUTF8(screen, x + advance, baseline, character);
    advance += width;
    text += bytes;
    remaining -= bytes;
  }
  u8g2_SetFont(screen, font);
  return advance;
}

int display_text_width(u8g2_t* screen, const char* text, const uint8_t* font) {
  return render_text(screen, 0, 0, text, font, false);
}

void display_text_line(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font) {
  render_text(screen, x, baseline, text, font, true);
}

static void shorten_line(u8g2_t* screen, char* line, int width, const uint8_t* font) {
  size_t length = strlen(line);
  while (length > 0 && display_text_width(screen, line, font) + display_text_width(screen, "...", font) > width) {
    do {
      --length;
    } while (length > 0 && ((uint8_t)line[length] & 0xc0) == 0x80);
    line[length] = '\0';
  }
  memcpy(line + length, "...", 4);
}

int display_text_truncated(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font, int width) {
  char line[256];
  snprintf(line, sizeof(line), "%s", text);
  if (display_text_width(screen, line, font) > width) shorten_line(screen, line, width, font);
  display_text_line(screen, x, baseline, line, font);
  return display_text_width(screen, line, font);
}

static size_t wrap_line(u8g2_t* screen, char* line, size_t capacity, const char* prefix, dictionary_text_t text, int width, const uint8_t* font) {
  size_t length = (size_t)snprintf(line, capacity, "%s", prefix);
  if (length >= capacity) length = capacity - 1;
  size_t used = 0;
  size_t last_space = 0;
  size_t space_position = 0;
  while (used < text.size) {
    if (text.data[used] == '\n') {
      return used + 1;
    }
    const size_t bytes = character_bytes(text.data + used, text.size - used);
    if (length + bytes >= capacity - 4) break;
    memcpy(line + length, text.data + used, bytes);
    line[length + bytes] = '\0';
    if (display_text_width(screen, line, font) > width && used > 0) {
      line[length] = '\0';
      break;
    }
    if (text.data[used] == ' ') {
      last_space = used + 1;
      space_position = length;
    }
    length += bytes;
    used += bytes;
  }
  if (used < text.size && last_space > 0) {
    line[space_position] = '\0';
    used = last_space;
  }
  return used;
}

int display_paragraph(const text_viewport_t* viewport, int x, int y, const uint8_t* font, const char* prefix, dictionary_text_t text, size_t max_lines) {
  const int width = u8g2_GetDisplayWidth(viewport->screen) - x - DISPLAY_MARGIN;
  size_t lines = 0;
  do {
    char line[256];
    const size_t used = wrap_line(viewport->screen, line, sizeof(line), lines == 0 ? prefix : "", text, width, font);
    text.size -= used;
    if (used > 0) text.data += used;
    while (text.size > 0 && text.data[0] == ' ') {
      ++text.data;
      --text.size;
    }
    if (lines + 1 == max_lines && text.size > 0) shorten_line(viewport->screen, line, width, font);
    const int baseline = y + (int)lines * DISPLAY_LINE_HEIGHT - viewport->offset;
    if (viewport->draw && baseline >= viewport->top && baseline < viewport->bottom) {
      display_text_line(viewport->screen, x, baseline, line, font);
    }
    ++lines;
    if (used == 0 && text.size > 0) break;
  } while (text.size > 0 && lines < max_lines);
  return (int)lines * DISPLAY_LINE_HEIGHT;
}
