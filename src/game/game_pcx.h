/* Screenshots - the screenshot key's 256-colour PCX writer.
 *
 * The bodies are `../src/pcx.c` (`pcx_write_rle_pair`, 0x647F0),
 * `../src/pcxwrite.c` (`write_pcx_file`, "match" per `../src/README.md`) and
 * `../src/pcxshot.c` (`save_screenshot_pcx`, 0x64AB0): the whole 640x480 screen
 * goes to the first free `SCREENnn.PCX` in the game's directory, RLE-encoded,
 * with the 768-byte palette after a 0x0C byte.
 *
 * This reverses a curated verdict of `PORTING-BACKLOG.md` ("screenshots are not
 * written") - the encoder turned out to be in `../src` after all.
 */
#ifndef SC3_GAME_PCX_H
#define SC3_GAME_PCX_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* Binds the two strings of the image ("wb" at 0x0ABCF8, "SCREEN%02u.PCX" at
 * 0x0ABCFC).  Without it the screenshot key is a no-op. */
int  pcx_init_world(const sc3_data *data);

/* The screenshot key: capture the screen and write the next free SCREENnn.PCX. */
void save_screenshot_pcx(void);

/* 1 on success, 0 when the file cannot be opened.  `pal` is the 6-bit LUT the
 * file wants (the writer expands it with *4+3), `pixels` is `w x h` 8-bit. */
int  write_pcx_file(char *name, unsigned char *pixels, unsigned char *pal, int w, int h);

/* The original beeps the PC speaker; the port has none, so this is a no-op and
 * exists to keep the call sites readable. */
void pc_speaker_beep(int divisor, int ticks);

#endif /* SC3_GAME_PCX_H */
