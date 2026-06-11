/**
 * ChronoCode Arabic watchface for the Pebble Smartwatch
 *
 * Arabic localization of Rex McConnell's ChronoCode. Arabic script is cursive
 * and right-to-left, so instead of one independent character per grid cell each
 * complete word is treated as a single atomic visual unit. Words are pre-shaped
 * (Arabic Presentation Forms-B) and reversed in memory by tools/gen_arabic.py
 * so the left-to-right Pebble renderer paints them correctly, and they are
 * positioned by pixel offset within each row rather than by character column.
 *
 * @version 1.0.0
 * @license New BSD License (please see LICENSE file)
 * @repo https://github.com/rexmac/pebble-chronocode
 * @author Rex McConnell <rex@rexmac.com>
 */
#include <pebble.h>
#include "chronocode.h"

#define WORD_COUNT 34

/**
 * Attributes of a single word.
 *
 * Unlike the original column-based layout, Arabic words are positioned by an
 * explicit pixel offset within their row and carry their own pixel width.
 */
typedef struct {
  uint8_t row;       /**< Row index (0-8); Y position = row * FONT_H */
  uint8_t x_offset;  /**< X pixel offset within the row (0-144) */
  uint8_t width;     /**< Exact width of this word in pixels */
  char text_on[32];  /**< Pre-shaped, pre-reversed Arabic word (UTF-8) */
  char text_off[32]; /**< Same string (dimming is handled by the font) */
} word_t;

static Window *window; /**< The Pebble window */
static TextLayer *text_layers[WORD_COUNT]; /**< Text layers for displaying the words */
static GFont font_on;  /**< The font used for words that are active or "on" */
static GFont font_off; /**< The font used for words that are inactive or "off" */
static Layer *minute_layer; /**< The layer onto which the minute box/dot is drawn */
static int minute_num; /**< The number of minutes (1-4) since the last five minute interval */
static ChronoCodeSettings settings; /**< Current settings */
static uint8_t flags; /**< Current flags (as bit flags) */
static const uint8_t word_count = WORD_COUNT;

/**
 * Array of word_t structs required to create all the phrases for displaying the time.
 */
static word_t mywords[WORD_COUNT];

/**
 * Interval logic array.
 *
 * Thirteen rows. Index 0 holds the "always on" (permanent) words. Each index
 * after that maps to a successive five-minute interval (index 1 is 0-4, index 2
 * is 5-9, etc.). Element 0 of each row is the hour offset to add (0 for the
 * current hour, 1 to refer to the next hour), and the remaining four elements
 * are layer indices of up to four words to enable.
 */
static uint8_t intervals[13][5];

// Forward declarations
static void prv_toggle_word(int which, int on);
static void prv_update_display(struct tm *time);
static void prv_update_display_now(void);
static void prv_load_language_from_resource_file(void);
static void prv_word_layer_init(int which);
static void prv_minute_layer_update_callback(Layer * const me, GContext * ctx);
static void prv_handle_minute_tick(struct tm *tick_time, TimeUnits units_changed);

static void prv_default_settings() {
  settings.allCaps = false;
  settings.inverted = false;
  settings.twoMinDots = false;
  settings.language = LANG_AR_SA;
}

static void prv_load_settings() {
  // Load the default settings
  prv_default_settings();

  // Read settings from persistent storage, if they exist
  if (persist_exists(SETTINGS_KEY)) {
    persist_read_data(SETTINGS_KEY, &settings, sizeof(settings));
  }

  // Only Arabic is shipped; force it regardless of any stored value.
  settings.language = LANG_AR_SA;

  // Convert settings to flags
  flags = (settings.allCaps ? SETTING_ALL_CAPS : 0) |
          (settings.inverted ? SETTING_INVERTED : 0) |
          (settings.twoMinDots ? SETTING_TWO_MIN_DOTS : 0);
}

/**
 * Store settings for seamless rehydration
 */
static void prv_save_settings() {
  persist_write_data(SETTINGS_KEY, &settings, sizeof(settings));

  // Update flags from settings
  flags = (settings.allCaps ? SETTING_ALL_CAPS : 0) |
          (settings.inverted ? SETTING_INVERTED : 0) |
          (settings.twoMinDots ? SETTING_TWO_MIN_DOTS : 0);
}

/**
 * Toggle the on/off state of a single word.
 *
 * The same string is used for both states; "off" words are merely drawn with
 * the lighter font weight (and a dimmer color on color displays).
 *
 * @param which The index of the word to toggle
 * @param on    Desired on/off state of the word
 */
static void prv_toggle_word(int which, int on) {
  if (which == 0) return;
  const word_t * const w = &mywords[which];

  text_layer_set_text(text_layers[which], on ? w->text_on : w->text_off);
  text_layer_set_font(text_layers[which], on ? font_on : font_off);

  #ifdef PBL_COLOR
  if ((flags & SETTING_INVERTED) > 0) {
    text_layer_set_text_color(text_layers[which], on ? GColorBlack : GColorLightGray);
  } else {
    text_layer_set_text_color(text_layers[which], on ? GColorWhite : GColorDarkGray);
  }
  #endif
}

/**
 * Update time display.
 *
 * @param time The time to be displayed
 */
static void prv_update_display(struct tm *time) {
  int hour = time->tm_hour;
  const int min = time->tm_min;
  const int real_hour = time->tm_hour; // 24-hour value, used for AM/PM
  uint8_t interval_idx = (min / 5) + 1;

  // Two-minute dot intervals?
  if ((flags & SETTING_TWO_MIN_DOTS) > 0) {
    interval_idx = (int)((min + 2.5) / 5) + 1;
    if (interval_idx > 12) {
      interval_idx = 1;
      hour++;
    }
  }

  // Turn off all of the words
  for (unsigned i = 0; i < word_count; i++) {
    prv_toggle_word(i, 0);
  }

  // Toggle permanent words
  prv_toggle_word(intervals[0][1], 1);
  prv_toggle_word(intervals[0][2], 1);
  prv_toggle_word(intervals[0][3], 1);
  prv_toggle_word(intervals[0][4], 1);

  // Toggle interval words
  prv_toggle_word(intervals[interval_idx][1], 1);
  prv_toggle_word(intervals[interval_idx][2], 1);
  prv_toggle_word(intervals[interval_idx][3], 1);
  prv_toggle_word(intervals[interval_idx][4], 1);

  // Update the minute box
  minute_num = min % 5;
  layer_mark_dirty(minute_layer);

  // Refer to current hour or next hour?
  if (intervals[interval_idx][0]) {
    if (++hour > 24) hour = 0;
  }

  // Convert from 24-hour to 12-hour time
  if (hour == 0) hour = 12;
  else if (hour > 12) hour -= 12;

  // Turn on the word needed for the current hour, turn off the others
  for (int h = 1; h <= 12; h++) {
    prv_toggle_word(h, h == hour ? 1 : 0);
  }

  // Toggle AM/PM indicators based on the real 24-hour time
  if (real_hour < 12) {
    prv_toggle_word(LAYER_AR_SABAHAN, 1); // صباحا
  } else {
    prv_toggle_word(LAYER_AR_MASAAN, 1);  // مساء
  }
}

/**
 * Update time display with current time.
 */
static void prv_update_display_now(void) {
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  prv_update_display(t);
}

/**
 * Called once per minute to update time display.
 *
 * @param tick_time     The time at which the tick event was triggered
 * @param units_changed Which unit change triggered this tick event
 */
static void prv_handle_minute_tick(struct tm *tick_time, TimeUnits units_changed) {
  prv_update_display(tick_time);
}

/**
 * Draws a box in a corner of the screen to indicate the number of minutes past the five.
 *
 * @param me  Pointer to layer to be rendered
 * @param ctx The destination graphics context to draw into
 */
static void prv_minute_layer_update_callback(Layer * const me, GContext * ctx) {
  if (minute_num == 0) return; // Nothing to draw

  graphics_context_set_stroke_color(ctx, (flags & SETTING_INVERTED) > 0 ? GColorBlack : GColorWhite);
  graphics_context_set_fill_color(ctx, (flags & SETTING_INVERTED) > 0 ? GColorBlack : GColorWhite);

  GRect bounds = layer_get_bounds(me);
  int screen_w = bounds.size.w;
  int screen_h = bounds.size.h;

  if ((flags & SETTING_TWO_MIN_DOTS) > 0) {
    const uint16_t r = 1; // Radius of dot to be drawn
    if (minute_num == 1) {
      graphics_fill_circle(ctx, GPoint(r, screen_h - 2*r), r);
    } else if (minute_num == 2) {
      graphics_fill_circle(ctx, GPoint(r, screen_h - 2*r), r);
      graphics_fill_circle(ctx, GPoint(screen_w - 2*r, screen_h - 2*r), r);
    } else if (minute_num == 3) {
      graphics_draw_circle(ctx, GPoint(screen_w - 2*r, r), r);
      graphics_draw_circle(ctx, GPoint(r, r), r);
    } else if (minute_num == 4) {
      graphics_draw_circle(ctx, GPoint(r, r), r);
    }
  } else {
    const int w = 4; // Width of the box to be drawn
    GRect box = GRect(0, 0, w, w);
    if (minute_num == 1) box.origin = GPoint(0, 0); // top-left corner
    else if (minute_num == 2) box.origin = GPoint(screen_w - w, 0); // top-right corner
    else if (minute_num == 3) box.origin = GPoint(screen_w - w, screen_h - w); // bottom-right corner
    else if (minute_num == 4) box.origin = GPoint(0, screen_h - w); // bottom-left corner
    graphics_fill_rect(ctx, box, 1, GCornersAll);
  }
}

/**
 * Initialize TextLayer for displaying a single word.
 *
 * @param which The index of the word to be displayed by the new layer
 */
static void prv_word_layer_init(int which) {
  const word_t * const w = &mywords[which];

  // Position the word by pixel offset within its row. The frame is padded
  // vertically so tall Arabic glyphs (and the lam-alef ligature) are not clipped.
  GRect frame = GRect(
    w->x_offset,
    w->row * FONT_H - 2,
    w->width,
    FONT_H + 8
  );

  text_layers[which] = text_layer_create(frame);
  text_layer_set_text_color(text_layers[which], (flags & SETTING_INVERTED) > 0 ? GColorBlack : GColorWhite);
  text_layer_set_background_color(text_layers[which], GColorClear);
  text_layer_set_text_alignment(text_layers[which], GTextAlignmentLeft);
  text_layer_set_font(text_layers[which], font_off);
  Layer *window_layer = window_get_root_layer(window);
  layer_add_child(window_layer, text_layer_get_layer(text_layers[which]));
  prv_toggle_word(which, 0); // all are "off" initially
}

/**
 * Clear the watchface by destroying and recreating all text layers
 */
static void prv_clear_watchface() {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  //  Destroy existing text layers
  for (unsigned i = 0; i < word_count; i++) {
    text_layer_destroy(text_layers[i]);
  }
  layer_destroy(minute_layer);

  // Set background color
  window_set_background_color(window, (flags & SETTING_INVERTED) > 0 ? GColorWhite : GColorBlack);

  // Create new text layers
  for (unsigned i = 0; i < word_count; i++) {
    prv_word_layer_init(i);
  }
  minute_layer = layer_create(GRect(0, 0, bounds.size.w, bounds.size.h));
  layer_set_update_proc(minute_layer, prv_minute_layer_update_callback);
  layer_add_child(window_layer, minute_layer);
}

/**
 * Load language pack from resource file.
 *
 * Each record is 67 bytes: row, x_offset, width, then two 32-byte UTF-8 text
 * fields. The interval logic (13 x 5 bytes) follows the word records.
 */
static void prv_load_language_from_resource_file(void) {
  uint32_t resource_id = RESOURCE_ID_CHRONOCODE_AR_SA;

  uint8_t i;
  uint16_t j;
  uint8_t buffer[67];
  ResHandle rh = resource_get_handle(resource_id);
  for (i = 1; i < word_count; i++) {
    resource_load_byte_range(rh, (i - 1) * 67, buffer, 67);
    mywords[i].row = buffer[0];
    mywords[i].x_offset = buffer[1];
    mywords[i].width = buffer[2];
    memcpy(mywords[i].text_on, &buffer[3], 32);
    memcpy(mywords[i].text_off, &buffer[35], 32);
  }
  // Load interval logic
  j = (i - 1) * 67;
  for (i = 0; i < 13; i++) {
    resource_load_byte_range(rh, j + (i * 5), buffer, 5);
    intervals[i][0] = buffer[0];
    intervals[i][1] = buffer[1];
    intervals[i][2] = buffer[2];
    intervals[i][3] = buffer[3];
    intervals[i][4] = buffer[4];
  }
}

/**
 * Handle AppMessages
 *
 * @param iter The DictionaryIterator containing the AppMessage
 * @param context The context
 */
static void prv_inbox_received_handler(DictionaryIterator *iter, void *context) {
  bool settings_changed = false;

  // Inverted setting
  Tuple *inverted_tuple = dict_find(iter, MESSAGE_KEY_inverted);
  if (inverted_tuple) {
    settings.inverted = inverted_tuple->value->int32 == 1;
    settings_changed = true;
  }

  // Two-minute dots setting
  Tuple *two_min_dots_tuple = dict_find(iter, MESSAGE_KEY_twoMinDots);
  if (two_min_dots_tuple) {
    settings.twoMinDots = two_min_dots_tuple->value->int32 == 1;
    settings_changed = true;
  }

  if (settings_changed) {
    // Save the new settings
    prv_save_settings();

    // Redraw watchface
    prv_clear_watchface();
    prv_update_display_now();
  }
}

/**
 * Called when the window is pushed to the screen when it's not loaded.
 *
 * Create layout.
 *
 * @param window Pointer to Window object
 */
static void prv_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Load fonts
  font_on = fonts_load_custom_font(resource_get_handle(FONT_ON));
  font_off = fonts_load_custom_font(resource_get_handle(FONT_OFF));

  // Load language from resource file
  prv_load_language_from_resource_file();

  // Initialize text layers for displaying words
  memset(&text_layers, 0, sizeof(text_layers));
  for (unsigned i = 0; i < word_count; i++) {
    prv_word_layer_init(i);
  }

  // Initialize a graphics layer for the minute indicator
  minute_layer = layer_create(GRect(0, 0, bounds.size.w, bounds.size.h));
  layer_set_update_proc(minute_layer, prv_minute_layer_update_callback);
  layer_add_child(window_layer, minute_layer);
}

/**
 * Called when the window is de-initialized.
 *
 * Perform clean-up.
 *
 * @param window Pointer to Window object
 */
static void prv_window_unload(Window *window) {
  for (unsigned i = 0; i < (sizeof(text_layers) / sizeof(*text_layers)); i++) {
    text_layer_destroy(text_layers[i]);
  }
  layer_destroy(minute_layer);
  fonts_unload_custom_font(font_on);
  fonts_unload_custom_font(font_off);
}

/**
 * Initialize the app
 */
static void prv_init(void) {
  prv_load_settings();

  // Listen for AppMessages
  app_message_register_inbox_received(prv_inbox_received_handler);
  app_message_open(128, 128);

  // Initialize window
  window = window_create();
  window_set_background_color(window, (flags & SETTING_INVERTED) > 0 ? GColorWhite : GColorBlack);
  window_set_window_handlers(window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload
  });
  window_stack_push(window, true);

  // Update time immediately to avoid flash of "timeless" clock
  prv_update_display_now();

  // Subscribe to tick timer service to update watchface every minute
  tick_timer_service_subscribe(MINUTE_UNIT, prv_handle_minute_tick);
}

/**
 * De-initialize the app
 */
static void prv_deinit(void) {
  prv_save_settings();
  tick_timer_service_unsubscribe();
  if (window) {
    window_destroy(window);
  }
}

/**
 * App entry point.
 */
int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
