#pragma once
#include <pebble.h>

#define SETTINGS_KEY 42

// Row height in pixels. Nine rows (0-8) fit a 144x168 screen: 8*18 + glyph
// height stays within 168px. The Arabic layout positions words by pixel offset
// within each row rather than by character column.
#define FONT_H 18

// Arabic is rendered with a proportional Naskh font (Amiri). The "on" weight is
// bold and the "off" weight is regular so inactive words dim even on 1-bit
// (black & white) displays where there is no gray.
#define FONT_ON  RESOURCE_ID_FONT_AMIRI_BOLD_22
#define FONT_OFF RESOURCE_ID_FONT_AMIRI_REGULAR_22

// A structure containing our settings
typedef struct ChronoCodeSettings {
  bool allCaps;
  bool inverted;
  bool twoMinDots;
  uint8_t language;
} __attribute__((__packed__)) ChronoCodeSettings;

// Settings (bit) flags
enum {
  SETTING_ALL_CAPS     = 1 << 0,
  SETTING_INVERTED     = 1 << 1,
  SETTING_TWO_MIN_DOTS = 1 << 2
};

// Language IDs
enum language_id {
  LANG_AR_SA = 11
};

// Word/layer indices referenced directly by the C code. The full set is
// defined in cclp/chronocode.ar_SA.c and packed into the language resource.
enum {
  LAYER_AR_SABAHAN = 15, /**< صباحا (AM) */
  LAYER_AR_MASAAN  = 16  /**< مساء (PM) */
};
