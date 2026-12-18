/* LEGEND.INI and the command line's overrides - ../src/ini.c (0x6246F-0x62C26).
 *
 * The file is "KEY value value ..." lines ("KEY=VALUE" and "KEY VALUE" both,
 * the field separators are tab, space, '=' and either line ending), searched in
 * the game's directory first and then in `home` + "LEGEND.INI", and uppercased
 * once read.  The command line's overrides (the original's argv) are searched
 * before the file.  `ini_set` writes a line at the front (or the end), deleting
 * the previous one, and `ini_save` writes the text back - the HyperMelee screen
 * stores its PLAYERn= lines that way.
 *
 * The port keeps the parser and the file behaviour: the DOS handle functions
 * are game_files_open_path/read_handle/write_handle/close_handle (a handle is a
 * buffer read into memory, `close_handle` writes a "w+b" slot back).  The
 * globals the original keeps in the image's _DATA (ini_text 0x0DC0B8, its size
 * 0x0DC0B4, the command line's buffer at 0x114F90, the three cursors at
 * 0x115010/14/18) are host state here - nothing else in the port reads them,
 * and host state survives an `sc3_data` a test may close (the game's own INI
 * text is malloc'd and the cursors are only reachable through this module).
 * The separator strings the parser reads are the image's own bytes, copied to
 * literals (the same approach as game_tctx's strings).  The path buffer is
 * SC3_PATH_MAX instead of the original's 32 bytes (its overflow is not
 * reproduced), and the `strupr` is the same upper-casing as a local loop.
 */
#ifndef SC3_GAME_INI_H
#define SC3_GAME_INI_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* Binds the image's INI globals.  0 on success. */
int  ini_init_world(const sc3_data *data);

/* 0x6246F: reads LEGEND.INI from the game directory (or `home` + the name)
 * and uppercases it; `argv` is the original's command line (pass argc 1 for
 * none).  A missing file prints the INSTALL.EXE message and exits - the port
 * only calls it when the file is there. */
void load_ini_and_cmdline_overrides(int argc, char **argv, char *home);

/* 0x625xx: the text is written back to `home` + LEGEND.INI. */
void ini_save(char *home);

/* 0x62A9C: the value of `index` after `key`, `out` gets the field (-1 = no
 * line, the caller's fallback). */
int  ini_get_fallback(char *key, int index, char *out, int outmax);
/* The sequential window: ini_get_next/ini_find_next walk from a cursor. */
int  ini_get_next(char *key, int index, char *out, int outmax);
int  ini_find_next(char *key, int index, char *out, int outmax);
void ini_rewind(void);

/* 0x62B4C: `line` replaces the previous line with the same key (at the front
 * unless `at_end`).  ini_delete removes it. */
void ini_set(short at_end, char *line);
void ini_delete(char *key);

/* The whole parser: a value out of `text` (the original's 0x62Axx). */
int  ini_get(char *text, char *key, int index, char *out, int outmax);
void ini_free(void);

/* PORT-ONLY, for the tests: the module's own text (the original's `ini_text`,
 * 0x0DC0B8) and the figure the writers keep next to it (`ini_text_size`,
 * 0x0DC0B4).  A test that checks what `ini_set`/`ini_delete` did needs the
 * bytes themselves - going through the reader cannot see a missing terminator,
 * which is exactly the bug `test_ini` pins. */
const char *ini_text_get(void);
int  ini_text_size_get(void);

#endif /* SC3_GAME_INI_H */
