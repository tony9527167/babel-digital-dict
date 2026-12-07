#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"

#include "display.h"
#include "display_internal.h"
#include "display_text.h"
#include "display_theme.h"
#include "u8g2_st7305.h"
#include "version.h"

static u8g2_st7305_t panel;
u8g2_t* screen;

#define ROTATE_SCREEN_180_DEGREES 1

enum { LOOKUP_DEFINITION_MAX_LINES = 2 };

display_header_layout_t display_header_layout(const uint8_t* font) {
  u8g2_SetFont(screen, font);
  display_header_layout_t layout = {.baseline = PADDING_DEFAULT + u8g2_GetAscent(screen)};
  layout.divider = layout.baseline - u8g2_GetDescent(screen) + PADDING_DEFAULT;
  layout.body_top = layout.divider + 1 + PADDING_DEFAULT;

  u8g2_SetFont(screen, FONT_MD);
  layout.first_baseline = layout.body_top + u8g2_GetAscent(screen);
  return layout;
}

int display_content_bottom(void) {
  u8g2_SetFont(screen, FONT_XS);
  return u8g2_GetDisplayHeight(screen) - 2 * PADDING_DEFAULT - (u8g2_GetAscent(screen) - u8g2_GetDescent(screen));
}

static const char* power_source_label(power_source_t source) {
  switch (source) {
    case POWER_USB:
      return "USB MODE";
    case POWER_BATTERY:
      return "BATTERY MODE";
    default:
      return "POWER";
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

  // Retain panel outputs when automatic sleep isolates other GPIOs.
  const gpio_num_t pins[] = {config.mosi_io, config.sclk_io, config.dc_io, config.cs_io, config.reset_io};
  for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); ++i) {
    const esp_err_t result = gpio_sleep_sel_dis(pins[i]);
    if (result != ESP_OK) {
      return result;
    }
  }

  screen = u8g2_st7305_get_u8g2(&panel);
  u8g2_SetFontMode(screen, 1);
  u8g2_SetFontPosBaseline(screen);
  return ESP_OK;
}

void display_begin_frame(void) {
  u8g2_ClearBuffer(screen);

  // This panel maps set pixels to white; draw black text on a white frame.
  u8g2_SetDrawColor(screen, COLOR_WHITE);
  u8g2_DrawBox(screen, 0, 0, u8g2_GetDisplayWidth(screen), u8g2_GetDisplayHeight(screen));

  u8g2_SetDrawColor(screen, COLOR_BLACK);
}

void display_sleep(void) {
  display_begin_frame();
  const int center_y = u8g2_GetDisplayHeight(screen) / 2;
  display_text_line_aligned(screen, center_y, "SLEEPING ...", ALIGN_CENTER, FONT_LG);
  display_text_line_aligned(screen, center_y + 2 * DISPLAY_LINE_HEIGHT, "Press KEY to wake", ALIGN_CENTER, FONT_SM);
  u8g2_SendBuffer(screen);
}

void display_transfer(void) {
  display_begin_frame();
  const int center_y = u8g2_GetDisplayHeight(screen) / 2;
  display_text_line_aligned(screen, center_y, "USB upload", ALIGN_CENTER, FONT_LG);
  display_text_line_aligned(screen, center_y + 2 * DISPLAY_LINE_HEIGHT, "Keep USB and SD card connected", ALIGN_CENTER, FONT_SM);
  u8g2_SendBuffer(screen);
}

void display_idle(const power_status_t* power) {
  char capacity[8] = "?";
  if (power->source == POWER_USB && power->battery_presence_known && !power->battery_present) {
    snprintf(capacity, sizeof(capacity), "-");
  } else if (power->capacity_percent >= 0) {
    snprintf(capacity, sizeof(capacity), "%d%%", power->capacity_percent);
  }

  display_begin_frame();

  char power_status[40];
  snprintf(power_status, sizeof(power_status), "%s %s", power_source_label(power->source), capacity);
  u8g2_SetFont(screen, FONT_XS);

  // Ascent places the font's top at the configured padding.
  const int power_baseline = PADDING_DEFAULT + u8g2_GetAscent(screen);
  display_text_line_aligned(screen, power_baseline, power_status, ALIGN_RIGHT, FONT_XS);

  const char* slogan = "Practice makes perfect.";
  u8g2_SetFont(screen, FONT_LG);
  const int height = u8g2_GetDisplayHeight(screen);
  const int ascent = u8g2_GetAscent(screen);
  const int descent = u8g2_GetDescent(screen);
  display_text_line_aligned(screen, (height + ascent + descent) / 2, slogan, ALIGN_CENTER, FONT_LG);

  const char* version = APP_VERSION " " BUILD_TS;
  u8g2_SetFont(screen, FONT_XS);
  const int footer_baseline = height - PADDING_DEFAULT + u8g2_GetDescent(screen);
  display_text_line_aligned(screen, footer_baseline, version, ALIGN_RIGHT, FONT_XS);
  u8g2_SendBuffer(screen);

  ESP_LOGI("display", "%s | %s", power_status, slogan);
}

const char* display_part_of_speech_label(const char* name) {
  static const struct {
    const char* name;
    const char* label;
  } labels[] = {
      {"noun", "n."},
      {"verb", "v."},
      {"adjective", "adj."},
      {"adverb", "adv."},
      {"pronoun", "pron."},
      {"preposition", "prep."},
      {"conjunction", "conj."},
      {"determiner", "det."},
      {"interjection", "interj."},
      {"auxiliary verb", "aux."},
      {"modal verb", "modal v."},
      {"phrasal verb", "phr. v."},
      {"numeral", "num."},
      {"number", "num."},
      {"article", "art."},
      {"exclamation", "excl."},
  };

  for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i) {
    if (strcmp(name, labels[i].name) == 0) {
      return labels[i].label;
    }
  }

  return name;
}

void display_draw_footer(const char* hint) {
  u8g2_SetFont(screen, FONT_XS);
  const int baseline = u8g2_GetDisplayHeight(screen) - PADDING_DEFAULT + u8g2_GetDescent(screen);
  display_text_line_aligned(screen, baseline, hint, ALIGN_LEFT, FONT_XS);
}

void display_draw_word(const char* word, int x, int baseline, bool selected) {
  u8g2_SetFont(screen, FONT_MD);
  if (selected) {
    const int ascent = u8g2_GetAscent(screen);
    const int descent = u8g2_GetDescent(screen);
    const int width = display_text_width(screen, word, FONT_MD);
    u8g2_DrawBox(screen, x - 2, baseline - ascent - 2, width + 4, ascent - descent + 4);
    u8g2_SetDrawColor(screen, COLOR_WHITE);
  }

  display_text_line(screen, x, baseline, word, FONT_MD);

  u8g2_SetDrawColor(screen, COLOR_BLACK);
}

static int layout_lookup_entry(const dictionary_entry_t* entry, int baseline, bool selected, bool draw) {
  text_viewport_t viewport = {
      .screen = screen, .top = display_header_layout(FONT_SM).body_top + DISPLAY_LINE_HEIGHT, .bottom = display_content_bottom(), .draw = draw};
  viewport.hyphenate = true;

  if (draw && selected) {
    display_text_line(screen, PADDING_DEFAULT, baseline, ">", FONT_MD);
  }

  const int word_x = PADDING_DEFAULT + display_text_width(screen, ">", FONT_MD) + PADDING_DEFAULT;
  const int sense_x = word_x + display_text_width(screen, "  ", FONT_SM);
  if (draw) {
    display_draw_word(entry->word, word_x, baseline, selected);
  }

  int y = baseline + DISPLAY_LINE_HEIGHT;
  for (size_t i = 0; i < DICTIONARY_PREVIEW_POS_CAPACITY; ++i) {
    dictionary_sense_t sense;
    if (!dictionary_get_sense(entry, i, 0, &sense)) {
      break;
    }

    char prefix[48];
    snprintf(prefix, sizeof(prefix), "%s ", display_part_of_speech_label(sense.part_of_speech));

    const int definition_x = sense_x + display_text_width(screen, prefix, FONT_SM);
    if (draw) {
      const int label_width = display_text_width(screen, display_part_of_speech_label(sense.part_of_speech), FONT_SM);
      const int ascent = u8g2_GetAscent(screen);
      const int descent = u8g2_GetDescent(screen);
      u8g2_DrawBox(screen, sense_x - 1, y - ascent - 1, label_width + 2, ascent - descent + 2);
      u8g2_SetDrawColor(screen, COLOR_WHITE);
      display_text_line(screen, sense_x, y, prefix, FONT_SM);
      u8g2_SetDrawColor(screen, COLOR_BLACK);
    }
    y += display_paragraph(&viewport, definition_x, y, FONT_SM, "", sense.definition, LOOKUP_DEFINITION_MAX_LINES);
  }

  dictionary_sense_t extra;
  if (dictionary_get_sense(entry, DICTIONARY_PREVIEW_POS_CAPACITY, 0, &extra)) {
    if (draw) {
      display_text_line(screen, sense_x, y, "...", FONT_XS);
    }
    y += DISPLAY_LINE_HEIGHT;
  }

  return y - baseline + PADDING_DEFAULT;
}

size_t display_lookup_page_selection(const dictionary_entry_t* const* matches, size_t count, size_t selected, bool down) {
  if (selected >= count) {
    return selected;
  }

  const int page_height = display_content_bottom() - display_header_layout(FONT_SM).first_baseline - DISPLAY_LINE_HEIGHT;
  int height = 0;
  size_t target = selected;
  while (down ? target + 1 < count : target > 0) {
    const size_t entry = down ? target : target - 1;
    const int entry_height = layout_lookup_entry(matches[entry], display_header_layout(FONT_SM).first_baseline, false, false);
    if (height > 0 && height + entry_height > page_height) {
      break;
    }

    height += entry_height;
    if (down) {
      ++target;
    } else {
      --target;
    }
  }

  return target;
}

static void draw_lookup_query(const char* query, bool cursor_visible) {
  const display_header_layout_t header = display_header_layout(FONT_SM);
  u8g2_SetDrawColor(screen, COLOR_WHITE);
  u8g2_DrawBox(screen, PADDING_DEFAULT, PADDING_DEFAULT, u8g2_GetDisplayWidth(screen) - (PADDING_DEFAULT + PADDING_DEFAULT), header.divider - PADDING_DEFAULT);

  const int cursor_width = display_text_width(screen, "_", FONT_SM);
  const int available_width = u8g2_GetDisplayWidth(screen) - (PADDING_DEFAULT + PADDING_DEFAULT) - cursor_width;
  // Keep the insertion point visible when the query exceeds the input width.
  while (*query && display_text_width(screen, query, FONT_SM) > available_width) {
    ++query;
  }

  const int query_width = display_text_width(screen, query, FONT_SM);
  u8g2_SetDrawColor(screen, COLOR_BLACK);
  const int ascent = u8g2_GetAscent(screen);
  const int descent = u8g2_GetDescent(screen);
  u8g2_DrawBox(screen, PADDING_DEFAULT, header.baseline - ascent, query_width + cursor_width, ascent - descent);
  u8g2_SetDrawColor(screen, COLOR_WHITE);
  display_text_line(screen, PADDING_DEFAULT, header.baseline, query, FONT_SM);
  if (cursor_visible) {
    const int cursor_x = PADDING_DEFAULT + query_width;
    display_text_line(screen, cursor_x, header.baseline, "_", FONT_SM);
  }

  u8g2_SetDrawColor(screen, COLOR_BLACK);
}

void display_lookup_cursor(const char* query, bool visible) {
  draw_lookup_query(query, visible);
  u8g2_SendBuffer(screen);
}

static void dictionary_tab_label(char* label, size_t capacity, size_t index, size_t hits, int width) {
  char name[32];
  snprintf(name, sizeof(name), "%s", dictionary_get_name(index));
  size_t length = strlen(name);
  for (;;) {
    snprintf(label, capacity, "%u-%s %u", (unsigned)index + 1, name, (unsigned)hits);
    if (display_text_width(screen, label, FONT_XS) <= width || length == 0) {
      return;
    }
    // Remove a complete UTF-8 character so the result count remains visible.
    do {
      --length;
    } while (length > 0 && ((unsigned char)name[length] & 0xc0) == 0x80);
    name[length] = '\0';
  }
}

static void draw_dictionary_tabs(size_t selected, const size_t* counts) {
  const int baseline = display_header_layout(FONT_SM).first_baseline;
  const size_t count = dictionary_get_count();
  const int width = (u8g2_GetDisplayWidth(screen) - 2 * PADDING_DEFAULT) / count;
  for (size_t i = 0; i < count; ++i) {
    char label[64];
    dictionary_tab_label(label, sizeof(label), i, counts[i], width - 8);
    const int x = PADDING_DEFAULT + i * width;
    u8g2_SetClipWindow(screen, x, baseline - DISPLAY_LINE_HEIGHT + 1, x + width - 4, baseline + 4);
    u8g2_SetFont(screen, FONT_XS);
    if (i == selected) {
      u8g2_DrawBox(screen, x, baseline - u8g2_GetAscent(screen), width - 4, u8g2_GetAscent(screen) - u8g2_GetDescent(screen) + 2);
      u8g2_SetDrawColor(screen, COLOR_WHITE);
    }
    display_text_line(screen, x, baseline, label, FONT_XS);
    u8g2_SetDrawColor(screen, COLOR_BLACK);
    u8g2_SetMaxClipWindow(screen);
    if (i + 1 < count) {
      display_text_line(screen, x + width - 4, baseline, "|", FONT_XS);
    }
  }
}

void display_lookup(const char* query, const dictionary_entry_t* const* matches, size_t count, size_t selected, size_t* first_visible, bool cursor_visible,
                    size_t dictionary, const size_t* counts) {
  display_begin_frame();
  draw_lookup_query(query, cursor_visible);
  u8g2_DrawHLine(screen, PADDING_DEFAULT, display_header_layout(FONT_SM).divider, u8g2_GetDisplayWidth(screen) - (PADDING_DEFAULT + PADDING_DEFAULT));

  draw_dictionary_tabs(dictionary, counts);
  const int top = display_header_layout(FONT_SM).first_baseline + DISPLAY_LINE_HEIGHT;
  const int bottom = display_content_bottom();
  size_t first = selected < *first_visible ? selected : *first_visible;
  int selected_height = 0;
  for (size_t i = first; i < count && i < selected; ++i) {
    selected_height += layout_lookup_entry(matches[i], top, false, false);
  }
  while (first < selected && first < count && selected_height + DISPLAY_LINE_HEIGHT > bottom - top) {
    selected_height -= layout_lookup_entry(matches[first++], top, false, false);
  }

  *first_visible = first;
  int baseline = top;
  u8g2_SetClipWindow(screen, 0, display_header_layout(FONT_SM).body_top + DISPLAY_LINE_HEIGHT, u8g2_GetDisplayWidth(screen), bottom);
  for (size_t i = first; i < count; ++i) {
    const int height = layout_lookup_entry(matches[i], baseline, false, false);
    if (baseline >= bottom) {
      break;
    }

    layout_lookup_entry(matches[i], baseline, i == selected, true);
    baseline += height;
  }

  u8g2_SetMaxClipWindow(screen);

  if (strlen(query) < DICTIONARY_MIN_QUERY_LENGTH) {
    display_text_line(screen, PADDING_DEFAULT, top, "Type at least 3 characters", FONT_XS);
  } else if (count == 0) {
    display_text_line(screen, PADDING_DEFAULT, top, "No matches", FONT_XS);
  }

  display_draw_footer("UP/DOWN: select  LEFT/RIGHT: page  EN: open");
  u8g2_SendBuffer(screen);
}
