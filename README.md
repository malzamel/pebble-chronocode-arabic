# ChronoCode Arabic (ساعة كرونوكود بالعربية)

An Arabic localization of [Rex McConnell's ChronoCode](https://github.com/rexmac/pebble-chronocode)
watchface for the Pebble smartwatch. It tells the time in written Arabic words,
in the same "word-search" spirit as the original, e.g.

> الحمدلله الساعة واحدة و ربع صباحا — *"Praise be to God, it is a quarter past one, in the morning."*

## Why this is different from the Latin version

Latin ChronoCode lays out one fixed-width character per grid cell. Arabic
script is **cursive, context-dependent, and right-to-left**, and the Pebble text
renderer supports none of that (no shaping, no RTL). To keep the ChronoCode
methodology we therefore:

- Treat **each complete Arabic word as a single atomic visual unit** instead of
  a sequence of independent characters.
- **Pre-shape** every word into [Arabic Presentation Forms-B](https://en.wikipedia.org/wiki/Arabic_Presentation_Forms-B)
  and store the glyph sequence **reversed in memory**, so the left-to-right
  renderer paints the connected, right-to-left word correctly.
- Position words by **pixel offset** within each row rather than by character
  column, and use a **proportional Arabic Naskh font** (Amiri) instead of a
  monospace one.

| Aspect | Original (Latin) | This Arabic version |
|--------|------------------|---------------------|
| Grid unit | Single character (12px) | Complete word (variable width) |
| Positioning | Column index (`col * FONT_W`) | Pixel X offset within row |
| `text_on/off` | ASCII string | Pre-shaped, pre-reversed UTF-8 |
| Font | Monospace (Source Code Pro) | Proportional Naskh (Amiri) |
| Record size | 33 bytes/word | 67 bytes/word |

## How it works

### Layout

The 144×168 screen is divided into nine 18px rows. Each word is stored as:

```c
typedef struct {
  uint8_t row;       // Row index (0-8), Y = row * FONT_H
  uint8_t x_offset;  // X pixel offset within the row (0-144)
  uint8_t width;     // Word width in pixels
  char text_on[32];  // Pre-shaped, pre-reversed Arabic word (UTF-8)
  char text_off[32]; // Same string (dimming handled by the font weight)
} word_t;
```

Active ("on") words are drawn with **Amiri Bold**; inactive ("off") words with
**Amiri Regular**, so words dim even on 1-bit black-and-white displays. On color
displays the inactive color is additionally dimmed to gray.

### Telling the time

`prv_update_display()` selects a five-minute interval (e.g. `XX:15–XX:19`) and
turns on the corresponding words plus the current hour. AM/PM is shown by
toggling **صباحا** (before noon) or **مساء** (noon onward) based on the 24-hour
time. The 1–4 minutes past each five are indicated by a small box (or dots) in a
screen corner.

### The language pack

The Arabic words, their pixel layout, and the interval logic live in
[`tools/gen_arabic.py`](tools/gen_arabic.py). It is the single source of truth
and is the canonical packer for this repo. Running it regenerates:

- `resources/l10n/chronocode.ar_SA.cclp` — the binary resource the watch reads.
- `cclp/chronocode.ar_SA.c` — a human-readable language pack mirroring upstream.

```bash
pip install arabic-reshaper
python tools/gen_arabic.py
```

The script also prints the exact glyph set, which is used as the `characterRegex`
in `package.json` so only the ~48 needed presentation-form glyphs are embedded
(keeping the font resource tiny). `cclp/src/cclp.c` is kept for parity with
upstream and documents the on-disk record format.

## Building

The Pebble SDK is awkward to install on modern Windows/macOS, so **no local
build is required to edit this project** — it is developed in Cursor as a pure
code editor. To produce the installable `.pbw`, build with the Rebble/Pebble SDK
on a supported environment:

```bash
pebble build
pebble install --emulator basalt   # or install to a physical watch
```

Target platforms: `aplite`, `basalt`, `chalk`, `diorite`, `emery`. The pixel
layout is tuned for the 144×168 rectangular screen; on the round (chalk) and
larger (emery) displays the positions may need minor tuning.

> Note on widths: the `width` values are estimates. Depending on the final
> rendered Amiri metrics at 22px, some rows may need pixel tweaks in
> `tools/gen_arabic.py` to total ~144px without overlap.

## Settings

Configurable via the Pebble app (Clay):

- **Inverted colors** — black-on-white instead of white-on-black.
- **±2 minute dots** — show minute progress as dots and round to the nearest 5.

## Credits & license

- Original ChronoCode watchface © Rex McConnell — New BSD License (see
  [`LICENSE`](LICENSE)).
- Arabic localization: pre-shaping/pixel-layout strategy and language pack.
- [Amiri](https://github.com/alif-type/amiri) font © Khaled Hosny and the Amiri
  project — SIL Open Font License 1.1 (see
  [`resources/fonts/OFL-Amiri.txt`](resources/fonts/OFL-Amiri.txt)).
