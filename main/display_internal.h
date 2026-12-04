#pragma once

#include "display_text.h"
#include "display_theme.h"

typedef struct {
  int baseline;
  int divider;
  int body_top;
  int first_baseline;
} display_header_layout_t;

display_header_layout_t display_header_layout(const uint8_t* font);
int display_content_bottom(void);
void display_begin_frame(void);
void display_draw_footer(const char* hint);
const char* display_part_of_speech_label(const char* name);
void display_draw_word(const char* word, int x, int baseline, bool selected);

extern u8g2_t* screen;

void display_draw_part_of_speech(const text_viewport_t* viewport, int y, const char* label);
