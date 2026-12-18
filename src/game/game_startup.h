/* The game's start - see game_startup.c for what is ported and what replaced.
 *
 * The driver (`main.c`'s run_play) fills the two structs, calls
 * `game_startup_init`, then `game_startup_run`, then `game_startup_shutdown`.
 * That order is the DOS `main`'s own: system_init + init_game_paths, the chain
 * (splash, messages, music, init_game_subsystems, the save, the menu), and the
 * teardown the original leaves to `atexit`.
 */
#ifndef SC3_GAME_STARTUP_H
#define SC3_GAME_STARTUP_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"
#include "sc3/sc3_platform.h"

typedef struct game_startup_config {
    const sc3_platform *platform;
    struct sc3_data *image;         /* the loaded SC3.EXE, owned by the driver */
    const char *data_dir;           /* --data; NULL = the port draws nothing   */
    const char *game_dir;           /* where SC3.EXE, LEGEND.INI and SC3STR.DAT are */
    const char *exe_path;           /* the image to load (game_dir + SC3.EXE)  */
    int scale;                      /* the window's scale factor               */
    int system;                     /* the system the camera starts on         */
} game_startup_config;

typedef struct game_startup_options {
    int menu_choice;                /* --menu-choice N, or -1                   */
    int max_frames;                 /* the menu's frame budget, 0 = none        */
    int menu_frames;                /* the menu's own budget when it is not max_frames
                                     * (the scripted run: the menu presses New Game
                                     * once, then the interface loop owns the run) */
    int no_intro;                   /* skip the splash and the three messages   */
    int startup_save;               /* let the chain write RESTART.DAT          */
    int state_save;                 /* the oracle's state file (ORACLE.md)      */
    int state_save_startup;         /* ... at the moment init_game_subsystems ends */
    const char *state_save_path;    /* where it goes                            */
    /* The pump the *menu* sees.  It has to go in after the intro, because the
     * chain's own key tests (`poll_key` between the three start-up messages)
     * must see a hand that has pressed nothing; a caller that wants to drive the
     * Load entry's dialog headlessly installs its pump this way.  NULL = the
     * driver's own pump stays installed. */
    int (*menu_pump)(void);
} game_startup_options;

/* system_init + init_game_paths: the image, the modules, the INI, the platform,
 * the screen, the key tables, the paths, the sound and the fonts.
 * Returns 0, or -1 with `err` set (the driver frees what it opened). */
int  game_startup_init(const game_startup_config *cfg, char *err, size_t errcap);

/* Every module that reads the image, bound in one list - the drivers that do
 * not go through `system_init` (the `--dialog` and `--melee` walks) call this
 * too, so no driver can be short of a subsystem.  Returns 0, or -1 with `err`
 * set.  Idempotent: binding twice is harmless (each `*_init_world` re-points). */
int  sc3_worlds_bind(const sc3_data *data, char *err, size_t errcap);

/* The chain of `main` (0x12D40) up to the menu. */
int  game_startup_run(const game_startup_options *opt);

/* PORT-ONLY: may this run write the chain's `RESTART.DAT`?  The DOS build writes
 * it on every start, and `New Game` is `load_game("RESTART.DAT")` - so a folder
 * that has none (every folder the Unpack makes: the file is not one of the
 * volume's 46 members, the DOS build generates it) cannot start a game at all.
 * The port writes the file when the driver asks (`startup_save`, the oracle's
 * switch) *or* when the folder has none, and never over the retail file the
 * oracle compares against - which is why the answer is "asked or absent" and not
 * "always".  `dir` is the game's directory; an empty one means the port cannot
 * tell and writes nothing, as it did before. */
int  game_startup_restart_save_needed(int startup_save, const char *dir);

/* PORT-ONLY: the platform the chain runs on, so a module that must pace itself
 * (the timer's `delay_ticks`) can sleep and pull that platform's clock. */
const sc3_platform *game_startup_platform(void);

/* sub_012ff0 + sub_013000 + the platform's teardown. */
void game_startup_shutdown(void);

/* --- the ported bodies, for the self test -------------------------------- */
int   system_init(const game_startup_config *cfg, char *err, size_t errcap);
int   init_game_paths(void);
void  game_quit(void);
int   game_is_running(void);
void  system_shutdown(void);
int   parse_hex(char *s);
char *date_string(char *buf);
char *time_string(char *buf);
void  init_autorun_demo(void);
void  sub_012ff0(void);
void  sub_013000(void);
void  load_audio_options(void);
void  sub_016b10(void);
/* The LEGEND.INI load of `system_init`: the game directory's file, or an empty
 * INI.  On its own so the self test can drive the path the port got wrong. */
void  startup_load_ini(void);

#endif /* SC3_GAME_STARTUP_H */
