#include <stdio.h>
#include <string.h>

#include "esp_log.h"

#include "display.h"
#include "display_text.h"
#include "display_theme.h"
#include "u8g2_st7305.h"
#include "version.h"

static u8g2_st7305_t panel;
static u8g2_t* screen;

#define ROTATE_SCREEN_180_DEGREES 1

enum {
  LOOKUP_QUERY_BASELINE = 26,
  LOOKUP_DIVIDER_Y = 36,
  LOOKUP_BODY_TOP = 40,
  LOOKUP_FIRST_BASELINE = 58,
  DETAIL_BODY_TOP = 40,
  DETAIL_FIRST_BASELINE = 58,
  LOOKUP_DEFINITION_MAX_LINES = 2
};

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

  screen = u8g2_st7305_get_u8g2(&panel);
  u8g2_SetFontMode(screen, 1);
  u8g2_SetFontPosBaseline(screen);
  return ESP_OK;
}

static void begin_frame(void) {
  u8g2_ClearBuffer(screen);

  // This panel maps set pixels to white; draw black text on a white frame.
  u8g2_SetDrawColor(screen, COLOR_WHITE);
  u8g2_DrawBox(screen, 0, 0, u8g2_GetDisplayWidth(screen), u8g2_GetDisplayHeight(screen));

  u8g2_SetDrawColor(screen, COLOR_BLACK);
}

void display_idle(const power_status_t* power) {
  char capacity[8] = "?";
  if (power->source == POWER_USB && power->battery_presence_known && !power->battery_present) {
    snprintf(capacity, sizeof(capacity), "-");
  } else if (power->capacity_percent >= 0) {
    snprintf(capacity, sizeof(capacity), "%d%%", power->capacity_percent);
  }

  begin_frame();

  char power_status[40];
  snprintf(power_status, sizeof(power_status), "%s %s", power_source_label(power->source), capacity);
  u8g2_SetFont(screen, FONT_XS);

  // Ascent places the font's top at the configured padding.
  const int power_baseline = DISPLAY_PADDING_TOP + u8g2_GetAscent(screen);
  display_text_line_aligned(screen, power_baseline, power_status, ALIGN_RIGHT, FONT_XS);

  const char* slogan = "Practice makes perfect.";
  u8g2_SetFont(screen, FONT_LG);
  const int height = u8g2_GetDisplayHeight(screen);
  const int ascent = u8g2_GetAscent(screen);
  const int descent = u8g2_GetDescent(screen);
  display_text_line_aligned(screen, (height + ascent + descent) / 2, slogan, ALIGN_CENTER, FONT_LG);

  const char* version = APP_VERSION " " BUILD_TS;
  u8g2_SetFont(screen, FONT_XS);
  const int footer_baseline = height - DISPLAY_PADDING_BOTTOM + u8g2_GetDescent(screen);
  display_text_line_aligned(screen, footer_baseline, version, ALIGN_RIGHT, FONT_XS);
  u8g2_SendBuffer(screen);

  ESP_LOGI("display", "%s | %s", power_status, slogan);
}

static const char* part_of_speech_label(const char* name) {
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

static text_viewport_t body_viewport(bool draw, int offset) {
  return (text_viewport_t){.screen = screen, .top = 68, .bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT, .offset = offset, .draw = draw};
}

static void draw_footer(const char* hint) {
  u8g2_SetFont(screen, FONT_XS);
  const int baseline = u8g2_GetDisplayHeight(screen) - DISPLAY_PADDING_BOTTOM + u8g2_GetDescent(screen);
  display_text_line_aligned(screen, baseline, hint, ALIGN_LEFT, FONT_XS);
}

static void draw_lookup_word(const char* word, int x, int baseline, bool selected) {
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
  text_viewport_t viewport = body_viewport(draw, 0);
  viewport.top = LOOKUP_BODY_TOP;
  viewport.hyphenate = true;

  if (draw && selected) {
    display_text_line(screen, DISPLAY_PADDING_LEFT, baseline, ">", FONT_MD);
  }

  const int word_x = 28;
  const int sense_x = word_x + display_text_width(screen, "  ", FONT_SM);
  if (draw) {
    draw_lookup_word(entry->word, word_x, baseline, selected);
  }

  int y = baseline + DISPLAY_LINE_HEIGHT;
  for (size_t i = 0; i < DICTIONARY_PREVIEW_POS_CAPACITY; ++i) {
    dictionary_sense_t sense;
    if (!dictionary_get_sense(entry, i, 0, &sense)) {
      break;
    }

    char prefix[48];
    snprintf(prefix, sizeof(prefix), "%s ", part_of_speech_label(sense.part_of_speech));

    const int definition_x = sense_x + display_text_width(screen, prefix, FONT_SM);
    if (draw) {
      const int label_width = display_text_width(screen, part_of_speech_label(sense.part_of_speech), FONT_SM);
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

  return y - baseline + 8;
}

size_t display_lookup_page_selection(const dictionary_entry_t* const* matches, size_t count, size_t selected, bool down) {
  if (selected >= count) {
    return selected;
  }

  const int page_height = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT - LOOKUP_FIRST_BASELINE;
  int height = 0;
  size_t target = selected;
  while (down ? target + 1 < count : target > 0) {
    const size_t entry = down ? target : target - 1;
    const int entry_height = layout_lookup_entry(matches[entry], LOOKUP_FIRST_BASELINE, false, false);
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
  u8g2_SetDrawColor(screen, COLOR_WHITE);
  u8g2_DrawBox(screen, DISPLAY_PADDING_LEFT, 6, u8g2_GetDisplayWidth(screen) - (DISPLAY_PADDING_LEFT + DISPLAY_PADDING_RIGHT), LOOKUP_DIVIDER_Y - 6);

  const int cursor_width = display_text_width(screen, "_", FONT_SM);
  const int available_width = u8g2_GetDisplayWidth(screen) - (DISPLAY_PADDING_LEFT + DISPLAY_PADDING_RIGHT) - cursor_width;
  // Keep the insertion point visible when the query exceeds the input width.
  while (*query && display_text_width(screen, query, FONT_SM) > available_width) {
    ++query;
  }

  const int query_width = display_text_width(screen, query, FONT_SM);
  u8g2_SetDrawColor(screen, COLOR_BLACK);
  u8g2_DrawBox(screen, DISPLAY_PADDING_LEFT, 6, query_width + cursor_width, LOOKUP_DIVIDER_Y - 6);
  u8g2_SetDrawColor(screen, COLOR_WHITE);
  display_text_line(screen, DISPLAY_PADDING_LEFT, LOOKUP_QUERY_BASELINE, query, FONT_SM);
  if (cursor_visible) {
    const int cursor_x = DISPLAY_PADDING_LEFT + query_width;
    display_text_line(screen, cursor_x, LOOKUP_QUERY_BASELINE, "_", FONT_SM);
  }

  u8g2_SetDrawColor(screen, COLOR_BLACK);
}

void display_lookup_cursor(const char* query, bool visible) {
  draw_lookup_query(query, visible);
  u8g2_SendBuffer(screen);
}

void display_lookup(const char* query, const dictionary_entry_t* const* matches, size_t count, size_t selected, size_t* first_visible, bool cursor_visible) {
  begin_frame();
  draw_lookup_query(query, cursor_visible);
  u8g2_DrawHLine(screen, DISPLAY_PADDING_LEFT, LOOKUP_DIVIDER_Y, u8g2_GetDisplayWidth(screen) - (DISPLAY_PADDING_LEFT + DISPLAY_PADDING_RIGHT));

  const int top = LOOKUP_FIRST_BASELINE;
  const int bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT;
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
  u8g2_SetClipWindow(screen, 0, LOOKUP_BODY_TOP, u8g2_GetDisplayWidth(screen), bottom);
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
    display_text_line(screen, DISPLAY_PADDING_LEFT, top, "Type at least 3 characters", FONT_XS);
  } else if (count == 0) {
    display_text_line(screen, DISPLAY_PADDING_LEFT, top, "No matches", FONT_XS);
  }

  draw_footer("UP/DOWN: select  LEFT/RIGHT: page  EN: open");
  u8g2_SendBuffer(screen);
}

static void draw_detail_part_of_speech(const text_viewport_t* viewport, int y, const char* label) {
  const int baseline = y - viewport->offset;
  if (!viewport->draw || baseline < viewport->top || baseline >= viewport->bottom) {
    return;
  }

  const int width = display_text_width(screen, label, FONT_SM);
  const int ascent = u8g2_GetAscent(screen);
  const int descent = u8g2_GetDescent(screen);
  u8g2_DrawBox(screen, DISPLAY_PADDING_LEFT - 1, baseline - ascent - 1, width + 2, ascent - descent + 2);
  u8g2_SetDrawColor(screen, COLOR_WHITE);
  display_text_line(screen, DISPLAY_PADDING_LEFT, baseline, label, FONT_SM);

  u8g2_SetDrawColor(screen, COLOR_BLACK);
}

static int layout_detail(const dictionary_entry_t* entry, bool draw, int scroll) {
  text_viewport_t viewport = body_viewport(draw, scroll);
  viewport.top = DETAIL_BODY_TOP;

  int y = DETAIL_FIRST_BASELINE;
  for (size_t group = 0;; ++group) {
    dictionary_sense_t sense;
    if (!dictionary_get_sense(entry, group, 0, &sense)) {
      break;
    }

    for (size_t index = 0; dictionary_get_sense(entry, group, index, &sense); ++index) {
      char prefix[48];
      snprintf(prefix, sizeof(prefix), "%s ", part_of_speech_label(sense.part_of_speech));

      const int definition_height = display_paragraph(&viewport, DISPLAY_PADDING_LEFT, y, FONT_SM, prefix, sense.definition, group == 0 ? SIZE_MAX : 2);
      draw_detail_part_of_speech(&viewport, y, part_of_speech_label(sense.part_of_speech));
      y += definition_height;

      dictionary_text_t example;
      for (size_t i = 0; dictionary_get_example(&sense, i, &example); ++i) {
        y += display_paragraph(&viewport, 24, y, FONT_MD_BOLD, "", example, SIZE_MAX);
      }
      y += 6;
    }
    y += 6;
  }

  return y;
}

int display_detail_max_scroll(const dictionary_entry_t* entry) {
  const int end = layout_detail(entry, false, 0);
  const int bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT;
  return end > bottom ? end - bottom : 0;
}

int display_detail_page_height(void) {
  const int height = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT - DETAIL_BODY_TOP;
  return height / DISPLAY_LINE_HEIGHT * DISPLAY_LINE_HEIGHT;
}

static void draw_detail_header(const dictionary_entry_t* entry) {
  const int width = u8g2_GetDisplayWidth(screen);
  const int word_width =
      display_text_truncated(screen, DISPLAY_PADDING_LEFT, 26, entry->word, FONT_MD, (width - (DISPLAY_PADDING_LEFT + DISPLAY_PADDING_RIGHT)) / 2);
  const int separator_x = DISPLAY_PADDING_LEFT + word_width;
  const char* separator = "  |  ";
  display_text_line(screen, separator_x, 26, separator, FONT_SM);

  const int ipa_x = separator_x + display_text_width(screen, separator, FONT_SM);
  text_viewport_t header = {.screen = screen, .top = 0, .bottom = DETAIL_BODY_TOP, .draw = true};
  display_paragraph(&header, ipa_x, 26, FONT_SM, "", entry->ipa, 1);
}

void display_detail(const dictionary_entry_t* entry, int scroll) {
  begin_frame();
  draw_detail_header(entry);
  u8g2_DrawHLine(screen, DISPLAY_PADDING_LEFT, 36, u8g2_GetDisplayWidth(screen) - (DISPLAY_PADDING_LEFT + DISPLAY_PADDING_RIGHT));

  const int bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT;
  u8g2_SetClipWindow(screen, 0, DETAIL_BODY_TOP, u8g2_GetDisplayWidth(screen), bottom);
  layout_detail(entry, true, scroll);

  u8g2_SetMaxClipWindow(screen);

  draw_footer("BK: back  UP/DOWN: scroll  LEFT/RIGHT: page");
  u8g2_SendBuffer(screen);
}
