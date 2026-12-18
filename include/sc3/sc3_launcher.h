/* PORT-ONLY: the screen a player sees when the port does not know where the
 * game is - or when they ask for it with --launcher.
 *
 * Why it exists at all: `sc3_portable.exe` used to open with a demo loop (a
 * starfield and a ring, the port's own frame-loop self check) and the game only
 * started with `--play`, with `SC3_ROOT` set or with the data next to the
 * working directory.  That is three pieces of dark magic in a row for a player
 * who just unzipped the thing.  This screen replaces all three: pick the two
 * folders once, press Play, and the answer is remembered in sc3_port.cfg next to
 * the executable.
 *
 * Two states, one model:
 *   * the launcher proper - six settings rows and four buttons;
 *   * the folder browser - one directory listing, `..` to walk up, the first
 *     entry of a listing always being "use this folder".
 * The drawing and the hit testing share the same layout helpers, so a click can
 * never land on a row that is drawn somewhere else.
 *
 * It is drawn with the surface primitives and the port's own 8x8 font
 * (sc3_font8.c): it has to work *before* the game's font files are known, and
 * the game's video module belongs to the game, which has not started yet.
 */
/* The guard is _INCLUDED, not _H: SC3_LAUNCHER_H is the screen's height. */
#ifndef SC3_LAUNCHER_H_INCLUDED
#define SC3_LAUNCHER_H_INCLUDED

#include "sc3_cfg.h"
#include "sc3_platform.h"
#include "sc3_surface.h"

#define SC3_LAUNCHER_W 640
#define SC3_LAUNCHER_H 480

enum {
    SC3_LAUNCHER_QUIT = 0,
    SC3_LAUNCHER_PLAY = 1,
    SC3_LAUNCHER_CONTINUE = 2        /* the game's own Load dialog, straight away */
};

/* The rows, in the order they are drawn. */
enum {
    SC3_LROW_GAME = 0,
    SC3_LROW_DATA,
    SC3_LROW_SCALE,
    SC3_LROW_INTRO,
    SC3_LROW_AUDIO,
    SC3_LROW_PLAY,
    SC3_LROW_CONTINUE,
    SC3_LROW_QUIT,
    SC3_LROW_UNPACK,                 /* the retail CD's packed game half      */
    SC3_LROW_COUNT
};

#define SC3_LAUNCHER_LIST_MAX 96
#define SC3_LAUNCHER_NAME_MAX 48

typedef struct sc3_launcher {
    sc3_cfg       cfg;
    sc3_cfg_check chk;
    int  row;                        /* the cursor                           */
    int  action;                     /* -1 until a button is pressed         */
    int  browsing;                   /* the folder browser is up             */
    int  browse_target;              /* the row the browser is editing       */
    char browse_dir[SC3_PATH_MAX];
    int  browse_cur;
    int  browse_count;
    char browse_names[SC3_LAUNCHER_LIST_MAX][SC3_LAUNCHER_NAME_MAX];
    char note[192];                  /* the last thing that went wrong       */
    int  saves;                      /* *.SAV files in the save directory    */
    int  frames;                     /* frames drawn (the harness' bound)    */
} sc3_launcher;

/* Fills the state from `cfg`: the folders are probed when they are empty, the
 * save directory is created, and the table of checks is run. */
void sc3_launcher_init(sc3_launcher *l, const sc3_cfg *cfg);

/* Re-runs the checks and the save count (after a folder was chosen). */
void sc3_launcher_refresh(sc3_launcher *l);

/* One key press from the game's own scan-code set (sc3_input.h). */
void sc3_launcher_key(sc3_launcher *l, int scancode);

/* A mouse click at (x, y) of the 640x480 screen. */
void sc3_launcher_click(sc3_launcher *l, int x, int y);

/* The whole screen, into a 640x480 surface. */
void sc3_launcher_draw(const sc3_launcher *l, sc3_surface *s);

/* May that button be pressed?  The drawing greys a button out with this and the
 * keyboard refuses it with the same answer, so the screen cannot offer
 * something the model will not do.  (The self test asks it too.) */
int sc3_launcher_button_enabled(const sc3_launcher *l, int row);

/* PORT-ONLY: the retail CD's packed game half.
 *
 * Writes the 46 members of `STARCON3.001` into the folder that holds
 * `sc3_portable.exe` - the one place a player chooses by dropping the exe there -
 * and then points the configuration at it.  When that folder does not take files
 * (a disc, Program Files) the destination becomes
 * `%LOCALAPPDATA%\sc3_portable\game`.  Afterwards the checks are run again, so Play
 * lights up on its own.  Returns 0 when every member is written or already correct,
 * -1 when one failed, -2 when no volume is configured (the note says which). */
int sc3_launcher_unpack(sc3_launcher *l);

/* The palette the screen is presented with: the grey/blue/warm ramp the port's
 * own demo loop uses, so that a machine without the game still shows one style. */
void sc3_launcher_palette(sc3_palette *pal);

/* Runs the screen on `platform` and answers the chosen action.  On PLAY,
 * CONTINUE and SETTINGS the configuration (with the folders the player picked)
 * is written to disk first, and `*cfg` is updated.  QUIT still writes it: the
 * folders chosen on the way out are worth keeping.
 *
 * Headless (backend "null") there is no hand: the screen validates what it was
 * given and answers PLAY or QUIT, printing one line - that is the form ctest
 * runs.
 *
 * `dump_path` (may be NULL) writes the screen as a PPM the way `--dump` does
 * everywhere else in this port: `--launcher --dump launcher.ppm` is how one
 * looks at the screen without a window. */
int sc3_launcher_run(const sc3_platform *platform, sc3_cfg *cfg, int max_frames,
                     const char *dump_path);

const char *sc3_launcher_action_name(int action);

#endif /* SC3_LAUNCHER_H_INCLUDED */
