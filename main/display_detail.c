#include <stdio.h>

#include "display.h"
#include "display_internal.h"
#include "display_text.h"

void display_draw_part_of_speech(const text_viewport_t* viewport, int y, const char* label) {
  const int baseline = y - viewport->offset;
  if (!viewport->draw || baseline < viewport->top || baseline >= viewport->bottom) {
    return;
  }

  const int width = display_text_width(screen, label, FONT_SM);
  const int ascent = u8g2_GetAscent(screen);
  const int descent = u8g2_GetDescent(screen);
  u8g2_DrawBox(screen, PADDING_DEFAULT, baseline - ascent, width, ascent - descent);
  u8g2_SetDrawColor(screen, COLOR_WHITE);
  display_text_line(screen, PADDING_DEFAULT, baseline, label, FONT_SM);

  u8g2_SetDrawColor(screen, COLOR_BLACK);
}

static int layout_detail_header(const dictionary_entry_t* entry, bool draw);

typedef struct {
  int end;
  int selected_top;
  int selected_bottom;
} detail_layout_t;

static detail_layout_t layout_detail(const dictionary_entry_t* entry, size_t selected, bool draw, int scroll) {
  text_viewport_t viewport = {.screen = screen, .bottom = display_content_bottom(), .draw = draw, .offset = scroll};
  const int header_height = layout_detail_header(entry, false);
  viewport.top = display_header_layout(FONT_MD).body_top + header_height;

  detail_layout_t layout = {0};
  size_t ordinal = 0;
  int y = display_header_layout(FONT_MD).first_baseline + header_height + PADDING_DEFAULT;
  for (size_t group = 0;; ++group) {
    dictionary_sense_t sense;
    if (!dictionary_get_sense(entry, group, 0, &sense)) {
      break;
    }

    for (size_t index = 0; dictionary_get_sense(entry, group, index, &sense); ++index, ++ordinal) {
      char prefix[48];
      snprintf(prefix, sizeof(prefix), "%s ", display_part_of_speech_label(sense.part_of_speech));
      const int definition_x = PADDING_DEFAULT + display_text_width(screen, prefix, FONT_SM);
      viewport.highlight = ordinal == selected;
      const int definition_height = display_paragraph(&viewport, definition_x, y, FONT_SM, "", sense.definition, group == 0 ? SIZE_MAX : 2);
      if (ordinal == selected) {
        u8g2_SetFont(screen, FONT_SM);
        layout.selected_top = y - u8g2_GetAscent(screen) - PADDING_DEFAULT;
        layout.selected_bottom = y + definition_height - DISPLAY_LINE_HEIGHT - u8g2_GetDescent(screen) + PADDING_DEFAULT;
      }
      display_draw_part_of_speech(&viewport, y, display_part_of_speech_label(sense.part_of_speech));
      y += definition_height;

      viewport.highlight = false;
      dictionary_text_t example;
      for (size_t i = 0; dictionary_get_example(&sense, i, &example); ++i) {
        y += PADDING_DEFAULT;
        y += display_paragraph(&viewport, 2 * PADDING_DEFAULT, y, FONT_MD_EXAMPLE, "", example, SIZE_MAX);
      }
      y += PADDING_DEFAULT;
    }
  }

  layout.end = y;
  return layout;
}

int display_detail_selection_scroll(const dictionary_entry_t* entry, size_t selected, int scroll) {
  const detail_layout_t layout = layout_detail(entry, selected, false, 0);
  const int top = display_header_layout(FONT_MD).body_top + layout_detail_header(entry, false);
  const int bottom = display_content_bottom();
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
  const int bottom = display_content_bottom();
  return end > bottom ? end - bottom : 0;
}

int display_detail_page_height(const dictionary_entry_t* entry) {
  const int height = display_content_bottom() - display_header_layout(FONT_MD).body_top - layout_detail_header(entry, false);
  return height / DISPLAY_LINE_HEIGHT * DISPLAY_LINE_HEIGHT;
}

static int layout_detail_header(const dictionary_entry_t* entry, bool draw) {
  const display_header_layout_t header_layout = display_header_layout(FONT_MD);
  const int available_width = u8g2_GetDisplayWidth(screen) - PADDING_DEFAULT - PADDING_DEFAULT;
  const int word_width = display_text_width(screen, entry->word, FONT_MD);
  const int separator_width = display_text_width(screen, " | ", FONT_SM);
  const int ipa_width = display_text_value_width(screen, entry->ipa, FONT_IPA);
  const bool same_line = word_width + separator_width + ipa_width <= available_width;
  const int ipa_x = same_line ? PADDING_DEFAULT + word_width + separator_width : PADDING_DEFAULT;
  const int ipa_baseline = same_line ? header_layout.baseline : header_layout.baseline + DISPLAY_LINE_HEIGHT;
  const text_viewport_t header = {.screen = screen, .top = 0, .bottom = u8g2_GetDisplayHeight(screen), .draw = draw};
  const int ipa_height = entry->ipa.size > 0 ? display_paragraph(&header, ipa_x, ipa_baseline, FONT_IPA, "", entry->ipa, SIZE_MAX) : 0;
  int extra_height = 0;
  if (ipa_height > 0) {
    extra_height = ipa_baseline - header_layout.baseline + ipa_height - DISPLAY_LINE_HEIGHT;
  }

  if (draw) {
    u8g2_SetClipWindow(screen, PADDING_DEFAULT - 2, 0, u8g2_GetDisplayWidth(screen) - PADDING_DEFAULT, display_header_layout(FONT_MD).body_top + extra_height);
    display_draw_word(entry->word, PADDING_DEFAULT, header_layout.baseline, true);

    if (same_line && entry->ipa.size > 0) {
      display_text_line(screen, PADDING_DEFAULT + word_width, header_layout.baseline, " | ", FONT_SM);
    }
    u8g2_SetMaxClipWindow(screen);
  }

  return extra_height;
}

void display_detail(const dictionary_entry_t* entry, int scroll, size_t selected) {
  display_begin_frame();
  const int header_height = layout_detail_header(entry, true);
  u8g2_DrawHLine(screen, PADDING_DEFAULT, display_header_layout(FONT_MD).divider + header_height,
                 u8g2_GetDisplayWidth(screen) - (PADDING_DEFAULT + PADDING_DEFAULT));

  const int bottom = display_content_bottom();
  u8g2_SetClipWindow(screen, 0, display_header_layout(FONT_MD).body_top + header_height, u8g2_GetDisplayWidth(screen), bottom);
  layout_detail(entry, selected, true, scroll);

  u8g2_SetMaxClipWindow(screen);

  display_draw_footer("UP/DOWN: sense  LEFT/RIGHT: page  0: view");
  u8g2_SendBuffer(screen);
}
