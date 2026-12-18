/* The game's asset-file layer, backed by memory instead of DOS handles.
 *
 * `../src/files2.c` builds an asset path from LEGEND.INI's directory keys and
 * opens it with a DOS handle; every reader in the game then uses
 * `file_read`/`read_handle`/`seek_asset`/`file_close` on that handle.  The port
 * keeps those four calls and their semantics, but a "handle" is a slot holding a
 * file already read into memory, so seeking is an index and reading is a memcpy.
 *
 * The only real difference is the file name: the game formats an asset as
 * "%s%03d.%s" (PICDATA + "210" + "PIC"), while the CD data shipped as
 * "STAR210.PIC".  Both spellings are tried.
 */
#ifndef SC3_GAME_FILES_H
#define SC3_GAME_FILES_H

#include "sc3/sc3_types.h"

/* Where the CD data lives (the directory LEGEND.INI calls PICDATA). */
void game_files_set_data_dir(const char *dir);
const char *game_files_data_dir(void);

/* The game's own directory (where SC3.EXE and the .FNT files live); searched
 * after the data directory, the way build_asset_path falls back to
 * game_path_join. */
void game_files_set_game_dir(const char *dir);
const char *game_files_game_dir(void);

/* PORT-ONLY: where *this copy* keeps its LEGEND.INI.
 *
 * In the original the INI lived in the install directory (`menu_str(
 * SC3_MENU_STR_HOME)`, "C:\SC3\"), and its own screens wrote it back there.  A
 * portable copy is dropped into a folder the player owns, next to a game tree
 * that may be read-only (a CD image, a GOG folder under Program Files) or simply
 * not ours to change - and the port's runs *did* change it: `ini_save` resolved
 * a bare "LEGEND.INI" against the game directory, so a session rewrote the
 * player's 100-byte file into whatever the port's settings came to (the 8
 * failures of `docs/82` §82.6 in the parent project).  With this set, both the
 * reader and the writer use "<ini home>\LEGEND.INI" and the game's own file is
 * only ever read, once, as the seed.
 *
 * Unset (NULL) keeps the original's behaviour, which is what the self tests
 * drive. */
void game_files_set_ini_home(const char *dir);
const char *game_files_ini_home(void);

/* --- ../src/files2.c: the asset path layer --------------------------------
 * `set_ini_base` is LEGEND.INI's install directory (the original's "C:\SC3\")
 * and `set_game_path` the six per-kind directories (0 PIC, 1 RGN, 2 FNT,
 * 3 VOC, 4 Q, 5 SAV).  `init_game_paths` sets all five from the INI; until it
 * does, an asset is looked for under the data and game directories only, which
 * is what the port did before this layer existed. */
void set_ini_base(char *base);
void set_game_path(int n, char *path);
/* the kind's LEGEND.INI directory, or NULL when unset (for the tests) */
const char *game_files_kind_dir(int n);
char *game_path_join(int n, char *name);
char *build_asset_path(int kind, int n);
int  file_exists(char *path);

/* Asset kinds of the game's table: 0 PIC, 1 RGN, 2 FNT, 3 VOC, 4 Q, 5 SAV.
 * A handle is either the whole file in memory (pictures, fonts: small) or a
 * stream over the file (kind 3: STAR001.VOC is 276 MB). */
int  open_asset_file(int kind, int n);
/* The same asset as a *stream*: `read_handle`/`seek_handle` then read the file
 * where it lies.  Never loads the whole thing - that is what the sound bank
 * needs (`file_read_word`, `seek_handle`, `read_handle`, `handle_length`). */
int  open_asset_file_stream(int kind, int n);
void file_close(int fh);

int  file_read(int fh, void *buf, unsigned n);
int  read_handle(int fh, void *buf, int n);
int  file_read_word(int fh);                         /* a little-endian u16   */
void seek_asset(int fh, unsigned pos);
int  seek_handle(int fh, long pos, int how);         /* ../src/files.h        */
unsigned tell_handle(int fh);
int  file_getc(int fh);

/* --- ../src 0x6AA70 / 0x6ABB0 / 0x6AC00 / 0x66FD0: a *path* handle --------
 * The save and load dialogs open a file by name rather than an asset number, and
 * write to it.  A handle here is still a memory buffer: `game_files_open_path`
 * reads the whole file (or starts empty when writing) and `close_handle` writes
 * it back, so the game's sequential `read_handle`/`write_handle` pairs see
 * exactly what they expect.  A NULL name opens an anonymous buffer - the
 * original's "no file, keep the bytes" - which is how `save_game(NULL)` collects
 * a save for a network transfer. */
int  game_files_open_path(const char *name, char *mode);   /* "rb" / "w+b"  */
void write_handle(int fh, const void *buf, int n);
void close_handle(int fh);                         /* writes a w+b slot back */
long handle_length(int fh);
/* The slot's buffer, for a caller that wants the bytes without the file. */
const unsigned char *game_files_buffer(int fh, size_t *len);

/* Number of open handles, for the self tests (must be 0 at the end). */
int  game_files_open_count(void);

#endif /* SC3_GAME_FILES_H */
