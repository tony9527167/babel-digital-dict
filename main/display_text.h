#pragma once

#include <stddef.h>

#include "dictionary.h"
#include "display_theme.h"

typedef struct {
  u8g2_t* screen;
  int top;
  int bottom;
  int offset;
  bool draw;
  bool hyphenate;
  bool highlight;
} text_viewport_t;

typedef enum {
  ALIGN_LEFT,
  ALIGN_CENTER,
  ALIGN_RIGHT,
} text_align_t;

// Layout and optionally paint the same wrapped lines, returning their height.
int display_paragraph(const text_viewport_t* viewport, int x, int y, const uint8_t* font, const char* prefix, dictionary_text_t text, size_t max_lines);
int display_text_value_width(u8g2_t* screen, dictionary_text_t text, const uint8_t* font);
int display_text_width(u8g2_t* screen, const char* text, const uint8_t* font);
void display_text_line(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font);

// Align within the full screen using the corresponding DISPLAY_PADDING_LEFT/RIGHT; baseline is unchanged.
void display_text_line_aligned(u8g2_t* screen, int baseline, const char* text, text_align_t align, const uint8_t* font);

// Draw a single line within a pixel width, returning its rendered width.
int display_text_truncated(u8g2_t* screen, int x, int baseline, const char* text, const uint8_t* font, int width);
