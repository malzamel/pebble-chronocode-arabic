/**
 * CCLP - ChronoCode Language Packer (Arabic, pixel-based layout)
 *
 * Parses a language pack file (written as a C file) and writes it out to a
 * binary file ready to be read as a raw Pebble resource. The Arabic layout
 * stores each word's pixel position (row, x_offset, width) followed by two
 * 32-byte UTF-8 text fields holding the pre-shaped, pre-reversed word.
 *
 * NOTE: For this repository the canonical packer is tools/gen_arabic.py, which
 * also performs the Arabic shaping/reversal and writes
 * resources/l10n/chronocode.ar_SA.cclp directly. This C tool is kept for parity
 * with upstream ChronoCode and documents the on-disk record format.
 *
 * @license New BSD License (please see LICENSE file)
 * @repo https://github.com/rexmac/pebble-chronocode
 * @author Rex McConnell <rex@rexmac.com>
 */
#include <stdio.h>
#include <stdint.h>

typedef struct {
  uint8_t row;
  uint8_t x_offset;
  uint8_t width;
  char text_on[32];
  char text_off[32];
} word_t;

#include "chronocode.ar_SA.c"

int main() {
  FILE *fp;
  fp = fopen("packed", "wb");
  uint8_t i;
  const word_t *w;
  for (i = 1; i < 34; i++) {
    w = &words[i];
    fwrite(&w->row, 1, 1, fp);
    fwrite(&w->x_offset, 1, 1, fp);
    fwrite(&w->width, 1, 1, fp);
    fwrite(w->text_on, sizeof(w->text_on[0]), sizeof(w->text_on) / sizeof(w->text_on[0]), fp);
    fwrite(w->text_off, sizeof(w->text_off[0]), sizeof(w->text_off) / sizeof(w->text_off[0]), fp);
  }
  // Interval logic follows the word records (13 rows x 5 bytes).
  for (i = 0; i < 13; i++) {
    fwrite(&intervals[i][0], 1, 1, fp);
    fwrite(&intervals[i][1], 1, 1, fp);
    fwrite(&intervals[i][2], 1, 1, fp);
    fwrite(&intervals[i][3], 1, 1, fp);
    fwrite(&intervals[i][4], 1, 1, fp);
  }
  fclose(fp);
  return 0;
}
