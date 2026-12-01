#include <stdio.h>

#include "display.h"
#include "display_internal.h"
#include "display_text.h"

enum { DETAIL_BODY_TOP = 40, DETAIL_FIRST_BASELINE = 58 };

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

static int layout_detail_header(const dictionary_entry_t* entry, bool draw);

typedef struct {
  int end;
  int selected_top;
  int selected_bottom;
} detail_layout_t;

static detail_layout_t layout_detail(const dictionary_entry_t* entry, size_t selected, bool draw, int scroll) {
  text_viewport_t viewport = {.screen = screen, .bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT, .draw = draw, .offset = scroll};
  const int header_height = layout_detail_header(entry, false);
  viewport.top = DETAIL_BODY_TOP + header_height;

  detail_layout_t layout = {0};
  size_t ordinal = 0;
  int y = DETAIL_FIRST_BASELINE + header_height;
  for (size_t group = 0;; ++group) {
    dictionary_sense_t sense;
    if (!dictionary_get_sense(entry, group, 0, &sense)) {
      break;
    }

    for (size_t index = 0; dictionary_get_sense(entry, group, index, &sense); ++index, ++ordinal) {
      char prefix[48];
      snprintf(prefix, sizeof(prefix), "%s ", display_part_of_speech_label(sense.part_of_speech));
      viewport.highlight = ordinal == selected;
      const int definition_height = display_paragraph(&viewport, DISPLAY_PADDING_LEFT, y, FONT_SM, prefix, sense.definition, group == 0 ? SIZE_MAX : 2);
      if (ordinal == selected) {
        layout.selected_top = y - 16;
        layout.selected_bottom = y + definition_height;
      }
      draw_detail_part_of_speech(&viewport, y, display_part_of_speech_label(sense.part_of_speech));
      y += definition_height;

      viewport.highlight = false;
      dictionary_text_t example;
      for (size_t i = 0; dictionary_get_example(&sense, i, &example); ++i) {
        y += display_paragraph(&viewport, 24, y, FONT_MD_EXAMPLE, "", example, SIZE_MAX);
      }
      y += 6;
    }
    y += 6;
  }

  layout.end = y;
  return layout;
}

int display_detail_selection_scroll(const dictionary_entry_t* entry, size_t selected, int scroll) {
  const detail_layout_t layout = layout_detail(entry, selected, false, 0);
  const int top = DETAIL_BODY_TOP + layout_detail_header(entry, false);
  const int bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT;
  if (layout.selected_top < scroll + top || layout.selected_bottom - layout.selected_top > bottom - top) {
    scroll = layout.selected_top - top;
  } else if (layout.selected_bottom > scroll + bottom) {
    scroll = layout.selected_bottom - bottom;
  }

  const int maximum = display_detail_max_scroll(entry);
  if (scroll < 0) {
    return 0;
  }
  return scroll > maximum ? maximum : scroll;
}

int display_detail_max_scroll(const dictionary_entry_t* entry) {
  const int end = layout_detail(entry, SIZE_MAX, false, 0).end;
  const int bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT;
  return end > bottom ? end - bottom : 0;
}

int display_detail_page_height(const dictionary_entry_t* entry) {
  const int height = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT - DETAIL_BODY_TOP - layout_detail_header(entry, false);
  return height / DISPLAY_LINE_HEIGHT * DISPLAY_LINE_HEIGHT;
}

static int layout_detail_header(const dictionary_entry_t* entry, bool draw) {
  const int available_width = u8g2_GetDisplayWidth(screen) - DISPLAY_PADDING_LEFT - DISPLAY_PADDING_RIGHT;
  const int word_width = display_text_width(screen, entry->word, FONT_MD);
  const int separator_width = display_text_width(screen, " | ", FONT_SM);
  const int ipa_width = display_text_value_width(screen, entry->ipa, FONT_IPA);
  const bool same_line = word_width + separator_width + ipa_width <= available_width;
  const int ipa_x = same_line ? DISPLAY_PADDING_LEFT + word_width + separator_width : DISPLAY_PADDING_LEFT;
  const int ipa_baseline = same_line ? 26 : 26 + DISPLAY_LINE_HEIGHT;
  const text_viewport_t header = {.screen = screen, .top = 0, .bottom = u8g2_GetDisplayHeight(screen), .draw = draw};
  const int ipa_height = entry->ipa.size > 0 ? display_paragraph(&header, ipa_x, ipa_baseline, FONT_IPA, "", entry->ipa, SIZE_MAX) : 0;
  int extra_height = 0;
  if (ipa_height > 0) {
    extra_height = ipa_baseline - 26 + ipa_height - DISPLAY_LINE_HEIGHT;
  }

  if (draw) {
    u8g2_SetClipWindow(screen, DISPLAY_PADDING_LEFT - 2, 0, u8g2_GetDisplayWidth(screen) - DISPLAY_PADDING_RIGHT, DETAIL_BODY_TOP + extra_height);
    display_draw_word(entry->word, DISPLAY_PADDING_LEFT, 26, true);

    if (same_line && entry->ipa.size > 0) {
      display_text_line(screen, DISPLAY_PADDING_LEFT + word_width, 26, " | ", FONT_SM);
    }
    u8g2_SetMaxClipWindow(screen);
  }

  return extra_height;
}

void display_detail(const dictionary_entry_t* entry, int scroll, size_t selected) {
  display_begin_frame();
  const int header_height = layout_detail_header(entry, true);
  u8g2_DrawHLine(screen, DISPLAY_PADDING_LEFT, 36 + header_height, u8g2_GetDisplayWidth(screen) - (DISPLAY_PADDING_LEFT + DISPLAY_PADDING_RIGHT));

  const int bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT;
  u8g2_SetClipWindow(screen, 0, DETAIL_BODY_TOP + header_height, u8g2_GetDisplayWidth(screen), bottom);
  layout_detail(entry, selected, true, scroll);

  u8g2_SetMaxClipWindow(screen);

  display_draw_footer("UP/DOWN: sense  LEFT/RIGHT: page  0: view");
  u8g2_SendBuffer(screen);
}
