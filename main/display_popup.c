#include <stdio.h>

#include "display.h"
#include "display_internal.h"
#include "display_text.h"

static int popup_paragraph(const text_viewport_t* viewport, int x, int y, const uint8_t* font, const char* prefix, dictionary_text_t text) {
  if (text.size == 0) {
    return y;
  }

  return y + display_paragraph(viewport, x, y, font, prefix, text, SIZE_MAX);
}

static int layout_popup(const dictionary_sense_t* sense, int scroll, bool draw) {
  const text_viewport_t viewport = {
      .screen = screen, .top = display_header_layout(FONT_MD).body_top, .bottom = display_content_bottom(), .offset = scroll, .draw = draw};
  char prefix[48];
  snprintf(prefix, sizeof(prefix), "%s ", display_part_of_speech_label(sense->part_of_speech));
  const int text_x = PADDING_DEFAULT + display_text_width(screen, prefix, FONT_SM);
  display_draw_part_of_speech(&viewport, display_header_layout(FONT_MD).first_baseline, display_part_of_speech_label(sense->part_of_speech));

  int y = popup_paragraph(&viewport, text_x, display_header_layout(FONT_MD).first_baseline, FONT_SM, "", sense->definition);
  y = popup_paragraph(&viewport, text_x, y, FONT_CJK, "", sense->translation);

  dictionary_text_t example;
  for (size_t index = 0; dictionary_get_example(sense, index, &example); ++index) {
    y += PADDING_DEFAULT;
    y = popup_paragraph(&viewport, text_x, y, FONT_MD_EXAMPLE, "", example);

    dictionary_text_t translation;
    if (dictionary_get_example_translation(sense, index, &translation)) {
      y = popup_paragraph(&viewport, text_x, y, FONT_CJK, "", translation);
    }
  }

  return y;
}

int display_sense_popup_max_scroll(const dictionary_sense_t* sense) {
  const int end = layout_popup(sense, 0, false);
  const int bottom = display_content_bottom();
  return end > bottom ? end - bottom : 0;
}

int display_sense_popup_page_height(void) {
  const int height = display_content_bottom() - display_header_layout(FONT_MD).body_top;
  return height / DISPLAY_LINE_HEIGHT * DISPLAY_LINE_HEIGHT;
}

void display_sense_popup(const dictionary_entry_t* entry, const dictionary_sense_t* sense, int scroll) {
  display_begin_frame();
  const display_header_layout_t header = display_header_layout(FONT_MD);
  u8g2_SetClipWindow(screen, PADDING_DEFAULT - 2, 0, u8g2_GetDisplayWidth(screen) - PADDING_DEFAULT, header.body_top);
  display_draw_word(entry->word, PADDING_DEFAULT, header.baseline, true);
  const int label_x = PADDING_DEFAULT + display_text_width(screen, entry->word, FONT_MD);
  display_text_line(screen, label_x, header.baseline, " | definition", FONT_SM);
  u8g2_SetMaxClipWindow(screen);

  u8g2_DrawHLine(screen, PADDING_DEFAULT, header.divider, u8g2_GetDisplayWidth(screen) - 2 * PADDING_DEFAULT);

  u8g2_SetClipWindow(screen, 0, display_header_layout(FONT_MD).body_top, u8g2_GetDisplayWidth(screen), display_content_bottom());
  layout_popup(sense, scroll, true);
  u8g2_SetMaxClipWindow(screen);

  display_draw_footer("LEFT/RIGHT: page  Other keys: close");
  u8g2_SendBuffer(screen);
}
