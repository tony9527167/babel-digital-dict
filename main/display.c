#include <stdio.h>
#include <string.h>

#include "esp_log.h"

#include "display.h"
#include "u8g2_st7305.h"

static u8g2_st7305_t panel;
static u8g2_t* screen;

#define ROTATE_SCREEN_180_DEGREES 1

static const char* power_source_label(power_source_t source) {
  switch (source) {
    case POWER_USB:
      return "USB MODE";
    case POWER_BATTERY:
      return "BATTERY MODE";
    default:
      return "POWER UNKNOWN";
  }
}

esp_err_t display_init(void) {
  // Use the vendored Waveshare driver in place, retaining its Apache-2.0 license
  // and U8g2's license alongside their original sources.
  u8g2_st7305_config_t config = u8g2_st7305_default_config();

#if ROTATE_SCREEN_180_DEGREES
  config.rotation = U8G2_R3;
#endif

  const esp_err_t result = u8g2_st7305_init(&panel, &config);
  if (result != ESP_OK) {
    return result;
  }

  screen = u8g2_st7305_get_u8g2(&panel);
  u8g2_SetFontMode(screen, 1);
  u8g2_SetFontPosBaseline(screen);
  return ESP_OK;
}

static void begin_frame(void) {
  u8g2_ClearBuffer(screen);
  // This panel maps set pixels to white; draw black text on a white frame.
  u8g2_SetDrawColor(screen, 1);
  u8g2_DrawBox(screen, 0, 0, u8g2_GetDisplayWidth(screen), u8g2_GetDisplayHeight(screen));
  u8g2_SetDrawColor(screen, 0);
}

// Fit a single list row without spilling into the right margin.
static void draw_line(int x, int baseline, const char* text) {
  char line[160];
  snprintf(line, sizeof(line), "%s", text);
  const int available_width = u8g2_GetDisplayWidth(screen) - x - 8;
  if (u8g2_GetStrWidth(screen, line) > available_width) {
    size_t length = strlen(line);
    do {
      line[--length] = '\0';
    } while (length > 0 && u8g2_GetStrWidth(screen, line) + u8g2_GetStrWidth(screen, "...") > available_width);
    snprintf(line + length, sizeof(line) - length, "...");
  }
  u8g2_DrawStr(screen, x, baseline, line);
}

// Wrap a detail field so its complete text remains readable at the larger size.
static int draw_paragraph(int baseline, const char* text) {
  const int available_width = u8g2_GetDisplayWidth(screen) - 16;
  while (*text != '\0' && baseline < u8g2_GetDisplayHeight(screen) - 24) {
    char line[160] = {0};
    size_t length = 0;
    size_t last_space = 0;
    while (text[length] != '\0' && length < sizeof(line) - 1) {
      line[length] = text[length];
      line[length + 1] = '\0';
      if (u8g2_GetStrWidth(screen, line) > available_width) {
        break;
      }
      if (text[length] == ' ') {
        last_space = length;
      }
      ++length;
    }
    if (text[length] != '\0' && last_space > 0) {
      length = last_space;
    }
    if (length == 0) {
      length = 1;
    }
    line[length] = '\0';
    u8g2_DrawStr(screen, 8, baseline, line);
    text += length;
    while (*text == ' ') {
      ++text;
    }
    baseline += 24;
  }
  return baseline;
}

void display_idle(const power_status_t* power) {
  char capacity[8] = "?";
  if (power->source == POWER_USB && power->battery_presence_known && !power->battery_present) {
    snprintf(capacity, sizeof(capacity), "-");
  } else if (power->battery_presence_known && power->battery_present && power->capacity_percent >= 1 && power->capacity_percent <= 100) {
    snprintf(capacity, sizeof(capacity), "%d%%", power->capacity_percent);
  }

  begin_frame();
  u8g2_SetFont(screen, u8g2_font_helvB12_tf);
  char status[40];
  snprintf(status, sizeof(status), "%s %s", power_source_label(power->source), capacity);
  u8g2_DrawStr(screen, 8, 24, status);

  const char* phrase = "Practice makes perfect.";
  u8g2_SetFont(screen, u8g2_font_helvB18_tf);
  const int width = u8g2_GetDisplayWidth(screen);
  const int height = u8g2_GetDisplayHeight(screen);
  const int ascent = u8g2_GetAscent(screen);
  const int descent = u8g2_GetDescent(screen);
  u8g2_DrawStr(screen, (width - u8g2_GetStrWidth(screen, phrase)) / 2, (height + ascent + descent) / 2, phrase);
  u8g2_SendBuffer(screen);
  ESP_LOGI("display", "%s | %s", status, phrase);
}

void display_lookup(const char* query, const dictionary_entry_t* const* matches, size_t count, size_t selected) {
  begin_frame();
  u8g2_SetFont(screen, u8g2_font_helvB18_tf);
  u8g2_DrawStr(screen, 8, 28, "Lookup");
  u8g2_SetFont(screen, u8g2_font_helvR14_tf);
  draw_line(8, 56, query);
  u8g2_DrawHLine(screen, 8, 66, u8g2_GetDisplayWidth(screen) - 16);

  const size_t visible_rows = (u8g2_GetDisplayHeight(screen) - 104) / 28;
  const size_t first = selected >= visible_rows ? selected - visible_rows + 1 : 0;
  if (count == 0) {
    u8g2_DrawStr(screen, 8, 94, "no found");
  }
  for (size_t i = first; i < count && i - first < visible_rows; ++i) {
    const int baseline = 94 + (int)(i - first) * 28;
    if (i == selected) {
      u8g2_DrawStr(screen, 8, baseline, ">");
    }
    char line[160];
    snprintf(line, sizeof(line), "%s: %s", matches[i]->word, matches[i]->meaning);
    draw_line(28, baseline, line);
  }

  if (count > 0) {
    u8g2_DrawStr(screen, 8, 288, "UP/DOWN: select   EN: open");
  }

  u8g2_SendBuffer(screen);
}

void display_detail(const dictionary_entry_t* entry) {
  begin_frame();
  u8g2_SetFont(screen, u8g2_font_helvB18_tf);
  draw_line(8, 30, entry->word);
  u8g2_SetFont(screen, u8g2_font_helvR14_tf);
  const int meaning_end = draw_paragraph(62, entry->meaning);
  draw_paragraph(meaning_end + 8, entry->example);
  u8g2_DrawStr(screen, 8, 288, "BK: back");
  u8g2_SendBuffer(screen);
}
