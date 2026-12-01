#include <stdio.h>

#include "display.h"
#include "display_internal.h"
#include "display_text.h"

enum { POPUP_TOP = 40, POPUP_FIRST_BASELINE = 58 };

static int popup_paragraph(const text_viewport_t* viewport, int x, int y, const uint8_t* font, const char* prefix, dictionary_text_t text) {
  if (text.size == 0) {
    return y;
  }

  return y + display_paragraph(viewport, x, y, font, prefix, text, SIZE_MAX);
}

static int layout_popup(const dictionary_sense_t* sense, int scroll, bool draw) {
  const text_viewport_t viewport = {
      .screen = screen, .top = POPUP_TOP, .bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT, .offset = scroll, .draw = draw};
  char prefix[48];
  snprintf(prefix, sizeof(prefix), "%s ", display_part_of_speech_label(sense->part_of_speech));
  const int text_x = DISPLAY_PADDING_LEFT + display_text_width(screen, prefix, FONT_SM);
  if (draw) {
    display_text_line(screen, DISPLAY_PADDING_LEFT, POPUP_FIRST_BASELINE - scroll, prefix, FONT_SM);
  }

  int y = popup_paragraph(&viewport, text_x, POPUP_FIRST_BASELINE, FONT_SM, "", sense->definition);
  y = popup_paragraph(&viewport, text_x, y, FONT_CJK, "", sense->translation);

  dictionary_text_t example;
  for (size_t index = 0; dictionary_get_example(sense, index, &example); ++index) {
    y += 6;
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
  const int bottom = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT;
  return end > bottom ? end - bottom : 0;
}

int display_sense_popup_page_height(void) {
  const int height = u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT - POPUP_TOP;
  return height / DISPLAY_LINE_HEIGHT * DISPLAY_LINE_HEIGHT;
}

void display_sense_popup(const dictionary_sense_t* sense, int scroll) {
  display_begin_frame();
  display_text_line(screen, DISPLAY_PADDING_LEFT, 26, "Selected sense", FONT_MD);
  u8g2_DrawHLine(screen, DISPLAY_PADDING_LEFT, 36, u8g2_GetDisplayWidth(screen) - DISPLAY_PADDING_LEFT - DISPLAY_PADDING_RIGHT);

  u8g2_SetClipWindow(screen, 0, POPUP_TOP, u8g2_GetDisplayWidth(screen), u8g2_GetDisplayHeight(screen) - DISPLAY_FOOTER_HEIGHT);
  layout_popup(sense, scroll, true);
  u8g2_SetMaxClipWindow(screen);

  display_draw_footer("LEFT/RIGHT: page  Other keys: close");
  u8g2_SendBuffer(screen);
}
