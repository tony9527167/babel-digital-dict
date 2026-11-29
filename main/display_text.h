#pragma once

#include "dictionary.h"
#include "display_theme.h"

typedef struct {
  u8g2_t* screen;
  int top;
  int bottom;
  int offset;
  bool draw;
} text_viewport_t;

// Layout and optionally paint the same wrapped lines, returning their height.
int display_paragraph(const text_viewport_t* viewport, int x, int y, const uint8_t* font, const char* prefix, dictionary_text_t text, size_t max_lines);
int display_text_width(u8g2_t* screen, const char* text, const uint8_t* font);
void display_text_line(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font);

// Draw a single line within a pixel width, returning its rendered width.
int display_text_truncated(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font, int width);
