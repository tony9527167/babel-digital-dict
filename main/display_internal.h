#pragma once

#include "display_theme.h"

void display_begin_frame(void);
void display_draw_footer(const char* hint);
const char* display_part_of_speech_label(const char* name);
void display_draw_word(const char* word, int x, int baseline, bool selected);

extern u8g2_t* screen;
