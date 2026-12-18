/* PORT-ONLY: sc3_port.cfg - what an installed copy of the port needs to know.
 *
 * The original had no such file.  Its install directory was the compile-time
 * "C:\SC3\" (`menu_str(SC3_MENU_STR_HOME)`), its data drives came from
 * LEGEND.INI's PICDATA / VOCDATA / QDATA, and a player never chose anything:
 * the game was installed by its own installer and started by its own launcher.
 *
 * A portable copy is dropped wherever someone unzips it - a memory stick, a
 * folder on another drive, a shortcut - so the few facts that must be known
 * *before* the game can start live in one file next to the executable:
 *
 *   * where the game's own directory is (SC3.EXE, *.FNT, SC3STR.DAT, *.VOC) -
 *     it cannot come from LEGEND.INI, because LEGEND.INI is *found* through it;
 *   * where the CD data is (STAR###.PIC, STAR001.VOC, Q\);
 *   * and how the port should present the screen (backend, window scale,
 *     whether the intro is skipped).
 *
 * The rule that keeps this file and LEGEND.INI from fighting (see
 * portable_docs/LAUNCHER.md):
 *
 *   sc3_port.cfg - where the game is, and how the port shows it;
 *   LEGEND.INI   - how the game *plays*: volumes, the map filters, the players'
 *                  key layouts, the graphics mode.
 *
 * Nothing here duplicates a key of the game's own INI.  The launcher offers the
 * game's own screens (the volume panel of game_volume.c) for those, so every
 * setting has exactly one owner and there is no "which file wins" question.
 */
#ifndef SC3_CFG_H
#define SC3_CFG_H

#include "sc3_types.h"
#include "sc3_path.h"

#define SC3_CFG_NAME    "sc3_port.cfg"
#define SC3_CFG_VERSION 1

/* The scale factors the launcher offers: 640x480 times 1, 2 or 3. */
#define SC3_CFG_SCALE_MIN 1
#define SC3_CFG_SCALE_MAX 3

typedef struct sc3_cfg {
    int  version;
    /* [paths] */
    char root[SC3_PATH_MAX];      /* the folder the player picked, for the UI  */
    char game_dir[SC3_PATH_MAX];  /* SC3.EXE, *.FNT, SC3STR.DAT, *.VOC          */
    char data_dir[SC3_PATH_MAX];  /* STAR###.PIC, STAR001.VOC, Q\               */
    char volume[SC3_PATH_MAX];    /* STARCON3.001 - the packed game half        */
    /* [port] */
    char backend[32];             /* "auto" | "win32" | "sdl3" | "null"         */
    int  scale;                   /* SC3_CFG_SCALE_MIN..SC3_CFG_SCALE_MAX       */
    int  skip_intro;              /* 1: no splash and no start-up messages      */
    int  audio_muted;             /* 1: silence the game after its own options  */
    char log_path[SC3_PATH_MAX];  /* "" = no run log                            */
    /* where this was read from (and where save() writes) */
    char path[SC3_PATH_MAX];
} sc3_cfg;

/* What a launch needs to know about the two directories.  Every field is the
 * answer to a question a player asks when the game does not start ("is SC3.EXE
 * there?", "is the CD data there?"), which is why they are counted and named
 * rather than reduced to one boolean. */
typedef struct sc3_cfg_check {
    int  exe_ok;                  /* SC3.EXE found in game_dir               */
    int  text_ok;                 /* SC3STR.DAT found in game_dir            */
    int  fonts;                   /* how many *.FNT were found (0..32)       */
    int  data_ok;                 /* STAR000.PIC found in data_dir           */
    int  save_ok;                 /* the game folder takes files: saves land there */
    int  volume_ok;               /* a STARCON3.001 was found and parsed     */
    int  game_ok;                 /* the game half is unpacked (exe + text + fonts) */
    char exe_path[SC3_PATH_MAX];  /* the SC3.EXE that was found              */
    char volume_path[SC3_PATH_MAX];/* the volume that was found              */
    int  members;                 /* how many members that volume holds      */
    char note[192];               /* the first problem, in words             */
} sc3_cfg_check;

/* --- the file ------------------------------------------------------------- */

/* Every field at its default. */
void sc3_cfg_defaults(sc3_cfg *c);

/* The directory sc3_port.cfg belongs in: the executable's own directory when it
 * takes files, else the current directory, else %APPDATA%\sc3_portable (created
 * on demand).  Writes the directory (no trailing separator) into `out`. */
int sc3_cfg_home(char *out, size_t cap);

/* Reads `path`.  Returns 0 when it was read, -1 when there is no such file (the
 * defaults stay).  A file of a *newer* version is read but marked read-only by
 * save() (see below). */
int sc3_cfg_load(sc3_cfg *c, const char *path);

/* The normal start-up path: look for the file in the home directory, then in
 * the current directory.  Either way `c` ends up usable; the return value says
 * whether a file was found (0) or the defaults are all there is (-1). */
int sc3_cfg_load_default(sc3_cfg *c);

/* Writes the file atomically (a .tmp next to it, then a rename).  Refuses when
 * the file on disk carries a version this build does not understand: a newer
 * copy of the port wrote it, and dropping its keys would be a silent loss. */
int sc3_cfg_save(const sc3_cfg *c);

/* The parser and the writer on their own, so the self test can drive them
 * without a disk.  `format` never writes more than `cap` bytes and returns the
 * length, or -1. */
int sc3_cfg_parse(sc3_cfg *c, const char *text);
int sc3_cfg_format(const sc3_cfg *c, char *out, size_t cap);

/* --- the directories ------------------------------------------------------ */

/* SC3.EXE as it was found in game_dir (case-insensitive, the CD is 8.3), or
 * game_dir + "SC3.EXE" when it was not found at all. */
int sc3_cfg_exe_path(const sc3_cfg *c, char *out, size_t cap);

/* Fills `out` with what is and is not there.  Returns 1 when the game can be
 * started (the executable and the data are both there), 0 otherwise. */
int sc3_cfg_validate(const sc3_cfg *c, sc3_cfg_check *out);

/* Looks for the game around the executable - the two-folder layout the port is
 * shipped in (`sc3_game\` and `sc3_data\` next to it), then the folder itself,
 * then up to three levels above.  Fills what it finds and leaves the rest as it
 * was; returns 1 when both halves were found. */
int sc3_cfg_probe(sc3_cfg *c);

/* PORT-ONLY, after an unpack: the folder the volume was read from is the game's
 * data folder - the retail layout keeps `STAR###.PIC` on the disc, so a copy that
 * has just unpacked the game half can be played without the player having to find
 * the data folder too.  Fills `c->data_dir` when it is empty or holds no data *and*
 * the disc's own folder does; a `data_dir` that already works is the player's and
 * is left alone.  Returns 1 when it was set. */
int sc3_cfg_data_dir_from_volume(sc3_cfg *c);

/* --- the packed game half (PORT-ONLY: the retail CD) ----------------------
 * The game half lives in `STARCON3.001` on the disc and is written into the folder
 * that holds `sc3_portable.exe` - one optional step, after which the disc is only
 * needed for its loose data half.  These are the "where is it" questions. */

/* Sets c->volume: the path that was named, else the one remembered in the cfg,
 * else `STARCON3.001` in the data folder, in the executable's folder, or in the
 * game folder.  Each candidate is *parsed*, so a file of the wrong shape is not
 * accepted.  Returns 1 when a volume was found (c->volume filled), 0 otherwise. */
int sc3_cfg_find_volume(sc3_cfg *c);

/* The disc, found rather than asked for: walks the drives and takes the first whose
 * root holds `STAR000.PIC` and `Q\` - which is precisely what the retail launcher's
 * `autorun.loc` did.  Fills `out` (the root, with its separator).  Returns 1 when
 * one was found.  A `data_dir` that is already set and valid is left alone. */
int sc3_cfg_probe_disc(char *out, size_t cap);

/* Where the packed game half is written: the folder that holds `sc3_portable.exe`
 * - the one place a player chooses by putting the exe there - or, when that folder
 * does not take files (a disc, Program Files), `%LOCALAPPDATA%\sc3_portable\game`,
 * created on demand.  Returns 0 on success with `out` filled. */
int sc3_cfg_unpack_dir(char *out, size_t cap);

/* PORT-ONLY, and a limitation of the file layer rather than of this module:
 * every path in this port goes through fopen / FindFirstFileA, so a path with
 * characters outside ASCII (a Cyrillic folder name, most often) does not work.
 * The launcher says so instead of failing with "cannot open". */
int sc3_cfg_ascii_safe(const char *path);

#endif /* SC3_CFG_H */
