# Pebble ChronoCode - Arabic Localization Developer Specification (V2: Connected Glyphs)

## Overview
This document provides the revised developer specification for creating an Arabic version of the Pebble ChronoCode watch face. 

Unlike Latin languages where each letter is rendered as an independent block in a character-cell grid, **Arabic script is cursive and context-dependent**. The Pebble text renderer does not natively support Arabic shaping (connecting letters based on context) or Right-To-Left (RTL) rendering.

To solve this and maintain the ChronoCode methodology, we must treat **each complete Arabic word as a single atomic visual unit**, rather than a sequence of independent characters.

## 1. Architectural Changes from Original C Code

| Aspect | Original (Latin) | Arabic Version (Connected) |
|--------|-----------------|----------------|
| **Grid Unit** | Single character (12px wide) | Complete Arabic word (variable width) |
| **Positioning** | Character column index (`col * FONT_W`) | Pixel X offset within row (`x_offset`) |
| **`text_on/off`** | ASCII string | Pre-shaped, pre-reversed UTF-8 Arabic |
| **Font** | Monospace (SourceCodePro) | Proportional custom Arabic bitmap font |
| **`text_off`** | Lowercase version | Same string (Font handles dimming) |
| **Width Calc** | `strlen() * FONT_W` | Explicit pixel width in struct |

### Struct Modification
The developer must modify the `word_t` struct in `src/chronocode.c` to use pixel-based positioning instead of column indexing:

```c
typedef struct {
  uint8_t row;       // Row index (0-8), Y position = row * ROW_HEIGHT
  uint8_t x_offset;  // X pixel offset within the row (0-144)
  uint8_t width;     // Exact width of this word in pixels
  char text_on[32];  // Pre-shaped, pre-reversed Arabic word (UTF-8)
  char text_off[32]; // Same string (Dimming handled by font)
} word_t;
```

Modify `prv_word_layer_init` to use these new fields:
```c
GRect frame = GRect(
  w->x_offset,
  w->row * FONT_H - 2,
  w->width,
  FONT_H + 8
);
```

## 2. Arabic Rendering Strategy (Pre-shaping)

Since Pebble lacks a shaping engine, the strings placed in `text_on` and `text_off` **must** be pre-shaped using **Arabic Presentation Forms-B** (Unicode range FB50–FDFF / FE70–FEFF) and stored **Right-to-Left in memory** so the Left-to-Right renderer draws them correctly.

*Example:* 
The word "الساعة" must be stored as `ﺔ` `ﻋ` `ﺎ` `ﺴ` `ﻟ` `ﺍ` (but using their correct connected Unicode codepoints). This is a standard workaround for embedded systems.

## 3. Pixel-Based Grid Layout (144x168 Screen)

The screen is divided into 9 rows (Y=0 to Y=144, assuming `ROW_HEIGHT = 18`). Each row contains multiple word-layers positioned sequentially by `x_offset`.

*Note: The widths (`w`) provided below are estimates. The developer/designer must adjust these pixel values based on the final generated bitmap font to ensure rows total ~144px.*

**Row 0:**
- `الحمدلله` (x: 0, w: 96)
- `أربع` (x: 96, w: 48)

**Row 1:**
- `الساعة` (x: 0, w: 72)
- `واحدة` (x: 72, w: 60)
- `[Filler]` (x: 132, w: 12)

**Row 2:**
- `اثناعشر` (x: 0, w: 84)
- `ثنتين` (x: 84, w: 60)

**Row 3:**
- `أحدعشر` (x: 0, w: 72)
- `ثلاث` (x: 72, w: 48)
- `ست` (x: 120, w: 24)

**Row 4:**
- `صباحا` (x: 0, w: 60)
- `مساء` (x: 60, w: 48)
- `تسع` (x: 108, w: 36)

**Row 5:**
- `إلا` (x: 0, w: 36)
- `و` (x: 36, w: 12)
- `خمس` [Minute] (x: 48, w: 36)
- `خمس` [Hour] (x: 84, w: 36)
- `[Filler]` (x: 120, w: 24)

**Row 6:**
- `إلا` (x: 0, w: 36)
- `و` (x: 36, w: 12)
- `ربع` (x: 48, w: 36)
- `ثمان` (x: 84, w: 48)
- `[Filler]` (x: 132, w: 12)

**Row 7:**
- `إلا` (x: 0, w: 36)
- `و` (x: 36, w: 12)
- `ثلث` (x: 48, w: 36)
- `سبع` (x: 84, w: 36)
- `[Filler]` (x: 120, w: 24)

**Row 8:**
- `عشر` [Hour] (x: 0, w: 36)
- `و` (x: 36, w: 12)
- `نص` (x: 48, w: 24)
- `عشر` [Minute] (x: 72, w: 36)
- `[Filler]` (x: 108, w: 36)

## 4. Interval Logic Array (`intervals`)

The `intervals` array maps the words to be highlighted for each 5-minute interval. The logic allows up to 4 words to be toggled per interval.

```c
static const uint8_t intervals[13][5] = {
  // Always on (Index 0)
  { 0, LAYER_AR_ALHAMDULILLAH, LAYER_AR_ASSAA, 0, 0 },
  
  // XX:00 - XX:04
  { 0, 0, 0, 0, 0 },
  
  // XX:05 - XX:09 (وخمس)
  { 0, LAYER_AR_WA_5, LAYER_AR_KHAMS_M, 0, 0 },
  
  // XX:10 - XX:14 (وعشر)
  { 0, LAYER_AR_WA_8, LAYER_AR_ASHR_M, 0, 0 },
  
  // XX:15 - XX:19 (وربع)
  { 0, LAYER_AR_WA_6, LAYER_AR_RUBA, 0, 0 },
  
  // XX:20 - XX:24 (وثلث)
  { 0, LAYER_AR_WA_7, LAYER_AR_THULUTH, 0, 0 },
  
  // XX:25 - XX:29 (ونص إلا خمس)
  { 0, LAYER_AR_WA_8, LAYER_AR_NUSS, LAYER_AR_ILLA_5, LAYER_AR_KHAMS_M },
  
  // XX:30 - XX:34 (ونص)
  { 0, LAYER_AR_WA_8, LAYER_AR_NUSS, 0, 0 },
  
  // XX:35 - XX:39 (ونص وخمس)
  { 0, LAYER_AR_WA_8, LAYER_AR_NUSS, LAYER_AR_WA_5, LAYER_AR_KHAMS_M },
  
  // XX:40 - XX:44 (إلا ثلث)
  { 1, LAYER_AR_ILLA_7, LAYER_AR_THULUTH, 0, 0 },
  
  // XX:45 - XX:49 (إلا ربع)
  { 1, LAYER_AR_ILLA_6, LAYER_AR_RUBA, 0, 0 },
  
  // XX:50 - XX:54 (إلا عشر)
  { 1, LAYER_AR_ILLA_7, LAYER_AR_ASHR_M, 0, 0 },
  
  // XX:55 - XX:59 (إلا خمس)
  { 1, LAYER_AR_ILLA_5, LAYER_AR_KHAMS_M, 0, 0 },
};
```

## 5. AM / PM Logic Modification

The original ChronoCode logic does not handle AM/PM indicators dynamically within the 5-minute intervals. To implement the user's `صباحا` and `مساء` requirement, modify the `prv_update_display` function in `src/chronocode.c` to toggle the AM/PM words based on the 24-hour time.

**Required C Code Modification:**
Add the following logic immediately after the interval words are toggled in `prv_update_display`:

```c
// Toggle AM/PM indicators
if (time->tm_hour < 12) {
  prv_toggle_word(LAYER_AR_SABAHAN, 1);
} else {
  prv_toggle_word(LAYER_AR_MASAAN, 1);
}
```

## 6. Build Tools and Font Generation

1. **Font Generation:** 
   The developer must create a custom bitmap font containing the pre-shaped Arabic glyphs. Tools like BMFont can be used to generate the `.pfo` or `.ttf` files required by the Pebble SDK.
2. **Language Pack Update:**
   Update the `cclp/src/cclp.c` tool to handle the new `word_t` struct (specifically the `x_offset` and `width` bytes) when packing the binary resource file.
3. **Settings UI:**
   Add the Arabic language option to `settings.html` and map it to a new language ID in `chronocode.h` (e.g., `LANG_AR_SA = 11`).

## 7. Development Workflow (Cursor -> GitHub -> Manus)

Because Pebble SDK requires a specific environment (Python 3.12/3.13, Rebble SDK tools, ARM cross-compilers) that is difficult to set up on standard operating systems like Windows or modern macOS without issues, we will use a collaborative workflow between **Cursor** (for AI-assisted coding) and **Manus** (for building and compiling).

### Step 1: Local Development in Cursor
1. The developer clones the original `pebble-chronocode` repository locally.
2. The developer opens the project in **Cursor** to write the C code, define the new Arabic struct, update the `intervals` array, and modify the AM/PM logic as detailed in this specification.
3. The developer also generates and adds the custom Arabic `.pfo` or `.ttf` font files to the `resources/fonts/` directory.
4. **No local building is required.** Cursor is used purely as an intelligent code editor.

### Step 2: Push to GitHub
1. Once the code modifications are complete, the developer commits the changes and pushes the repository to GitHub (either a public fork or a private repository).
2. The user provides the GitHub repository link to **Manus**.

### Step 3: Compilation and Build via Manus
1. **Manus** has the full Pebble SDK (`pebble-tool v5.0.37` and SDK `4.9.169`) pre-installed and fully functional in its isolated Ubuntu sandbox.
2. Manus will clone the provided GitHub repository.
3. Manus will execute `pebble build` to compile the C code, generate the resource packs, and link the binaries for all Pebble platforms (aplite, basalt, chalk, diorite, emery).
4. Upon a successful build, Manus will extract the final `.pbw` (Pebble Watchapp) file and deliver it directly to the user for installation on the Pebble watch or emulator.
