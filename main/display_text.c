#include <stdio.h>
#include <string.h>

#include "display_text.h"

static size_t character_bytes(const uint8_t* text, size_t remaining) {
  size_t count = 1;
  if ((text[0] & 0xe0) == 0xc0) {
    count = 2;
  } else if ((text[0] & 0xf0) == 0xe0) {
    count = 3;
  } else if ((text[0] & 0xf8) == 0xf0) {
    count = 4;
  }

  return count <= remaining ? count : 1;
}

// Helvetica lacks IPA glyphs. Preserve its metrics for supported characters,
// using Unifont's extended glyphs only where the requested font has no glyph.
static int render_text(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font, bool draw, size_t remaining) {
  int advance = 0;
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
      u8g2_SetFont(screen, FONT_CJK);
      width = u8g2_GetUTF8Width(screen, character);
    }
    if (width == 0) {
      u8g2_SetFont(screen, font);
      memcpy(character, "?", 2);
      width = u8g2_GetUTF8Width(screen, character);
    }

    if (draw) {
      u8g2_DrawUTF8(screen, x + advance, baseline, character);
    }

    advance += width;
    text += bytes;
    remaining -= bytes;
  }

  u8g2_SetFont(screen, font);
  return advance;
}

int display_text_value_width(u8g2_t* screen, dictionary_text_t text, const uint8_t* font) {
  return render_text(screen, 0, 0, (const char*)text.data, font, false, text.size);
}

int display_text_width(u8g2_t* screen, const char* text, const uint8_t* font) {
  return render_text(screen, 0, 0, text, font, false, strlen(text));
}

void display_text_line(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font) {
  render_text(screen, x, baseline, text, font, true, strlen(text));
}

void display_text_line_aligned(u8g2_t* screen, int baseline, const char* text, text_align_t align, const uint8_t* font) {
  int x = PADDING_DEFAULT;
  switch (align) {
    case ALIGN_CENTER:
      x = (u8g2_GetDisplayWidth(screen) - display_text_width(screen, text, font)) / 2;
      break;
    case ALIGN_RIGHT:
      x = u8g2_GetDisplayWidth(screen) - PADDING_DEFAULT - display_text_width(screen, text, font);
      break;
    case ALIGN_LEFT:
      break;
  }

  display_text_line(screen, x, baseline, text, font);
}

static void shorten_line(u8g2_t* screen, char* line, int width, const uint8_t* font) {
  size_t length = strlen(line);
  while (length > 0 && display_text_width(screen, line, font) + display_text_width(screen, "...", font) > width) {
    --length;
    while (length > 0 && ((uint8_t)line[length] & 0xc0) == 0x80) {
      --length;
    }
    line[length] = '\0';
  }

  memcpy(line + length, "...", 4);
}

int display_text_truncated(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font, int width) {
  char line[256];
  snprintf(line, sizeof(line), "%s", text);
  if (display_text_width(screen, line, font) > width) {
    shorten_line(screen, line, width, font);
  }

  display_text_line(screen, x, baseline, line, font);
  return display_text_width(screen, line, font);
}

static size_t wrap_line(u8g2_t* screen, char* line, size_t capacity, const char* prefix, dictionary_text_t text, int width, const uint8_t* font,
                        bool hyphenate) {
  size_t length = (size_t)snprintf(line, capacity, "%s", prefix);
  if (length >= capacity) {
    length = capacity - 1;
  }

  size_t used = 0;
  size_t last_space = 0;
  size_t space_position = 0;
  while (used < text.size) {
    if (text.data[used] == '\n') {
      return used + 1;
    }

    const size_t bytes = character_bytes(text.data + used, text.size - used);
    if (length + bytes >= capacity - 4) {
      break;
    }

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

  if (hyphenate && used > 0 && used < text.size && text.data[used - 1] != ' ' && text.data[used] != ' ' && text.data[used] != '\n') {
    // Leave room for a continuation marker without splitting a UTF-8 character.
    while (used > 0) {
      memcpy(line + length, "-", 2);
      if (display_text_width(screen, line, font) <= width) {
        break;
      }

      --used;
      --length;
      while (used > 0 && (text.data[used] & 0xc0) == 0x80) {
        --used;
        --length;
      }
      line[length] = '\0';
    }
  } else if (!hyphenate && used < text.size && last_space > 0) {
    line[space_position] = '\0';
    used = last_space;
  }

  return used;
}

int display_paragraph(const text_viewport_t* viewport, int x, int y, const uint8_t* font, const char* prefix, dictionary_text_t text, size_t max_lines) {
  const int width = u8g2_GetDisplayWidth(viewport->screen) - x - PADDING_DEFAULT;
  size_t lines = 0;
  while (lines == 0 || (text.size > 0 && lines < max_lines)) {
    char line[256];
    const size_t used = wrap_line(viewport->screen, line, sizeof(line), lines == 0 ? prefix : "", text, width, font, viewport->hyphenate);
    text.size -= used;
    if (used > 0) {
      text.data += used;
    }
    while (text.size > 0 && text.data[0] == ' ') {
      ++text.data;
      --text.size;
    }

    if (lines + 1 == max_lines && text.size > 0) {
      const size_t length = strlen(line);
      if (viewport->hyphenate && length > 0 && line[length - 1] == '-') {
        line[length - 1] = '\0';
      }
      shorten_line(viewport->screen, line, width, font);
    }

    const int baseline = y + (int)lines * DISPLAY_LINE_HEIGHT - viewport->offset;
    u8g2_SetFont(viewport->screen, font);
    if (viewport->draw && baseline - u8g2_GetDescent(viewport->screen) + (viewport->highlight ? PADDING_DEFAULT : 0) >= viewport->top &&
        baseline - u8g2_GetAscent(viewport->screen) - (viewport->highlight ? PADDING_DEFAULT : 0) < viewport->bottom) {
      if (viewport->highlight) {
        u8g2_SetDrawColor(viewport->screen, COLOR_BLACK);
        const int line_width = display_text_width(viewport->screen, line, font);
        const int ascent = u8g2_GetAscent(viewport->screen);
        const int descent = u8g2_GetDescent(viewport->screen);
        u8g2_DrawBox(viewport->screen, x, baseline - ascent - PADDING_DEFAULT, line_width, ascent - descent + 2 * PADDING_DEFAULT);
        u8g2_SetDrawColor(viewport->screen, COLOR_WHITE);
      }
      display_text_line(viewport->screen, x, baseline, line, font);
      u8g2_SetDrawColor(viewport->screen, COLOR_BLACK);
    }

    ++lines;
    if (used == 0 && text.size > 0) {
      break;
    }
  }

  return (int)lines * DISPLAY_LINE_HEIGHT;
}
