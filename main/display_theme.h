#pragma once

#include "u8g2.h"

#define FONT_LG u8g2_font_helvB18_tf

#define FONT_MD u8g2_font_9x15_tf
#define FONT_MD_EXAMPLE u8g2_font_helvR10_tf

#define FONT_SM u8g2_font_8x13_tf

extern const uint8_t digital_dict_font_ipa[];
#define FONT_IPA digital_dict_font_ipa
#define FONT_CJK u8g2_font_unifont_t_gb2312

#define FONT_XS u8g2_font_8x13_tf

enum {
  COLOR_BLACK = 0,
  COLOR_WHITE = 1,
};

enum {
  PADDING_DEFAULT = 8,
  DISPLAY_PADDING_TOP = PADDING_DEFAULT,
  DISPLAY_PADDING_RIGHT = PADDING_DEFAULT,
  DISPLAY_PADDING_BOTTOM = PADDING_DEFAULT,
  DISPLAY_PADDING_LEFT = PADDING_DEFAULT,
  DISPLAY_LINE_HEIGHT = 22,
  DISPLAY_FOOTER_HEIGHT = 22,
};
