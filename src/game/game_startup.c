/* The game's start: the DOS `main` of SC3.EXE (0x12D40) and the modules it
 * drives - ../src/gamemain.c, system.c, mainpath.c, upanel2.c's
 * load_audio_options, and the graphics lifecycle of sprite.c (game_video.c).
 *
 * The original's `main` is eight lines of calls, and every one of them is here:
 *
 *     system_init(argc, argv, env);          -> system_init()
 *     init_game_paths();                     -> init_game_paths()
 *     detect_performance_mode();             -> game_movie.c
 *     splash 0x8B + fade in + 2500 ms        -> game_startup_run()
 *     show_message_by_id(0x39B/0x39C/0x39D)  -> game_movie.c
 *     music_play_with_trigger(0x19, 0)       -> game_audio.c
 *     init_game_subsystems();                -> game_iface.c
 *     save_game("RESTART.DAT");              -> game_saveload.c
 *     shutdown_game_subsystems();            -> game_iface.c
 *     main_menu_loop();                      -> game_menubar.c
 *     restore_text_mode(); exit_game(0);     -> game_video.c, game_quit()
 *
 * What the port replaces, and why (the host layer of SESSION-START.md's S6):
 *
 *   mem_init          - no DOS memory manager: the image is one host buffer.
 *   kbd_init          - game_input.c and the platform's key events.
 *   crit_handler_*    - DOS int 24h; a host cannot resume a failed write.
 *   AIL_startup/delay - game_audio_ail.c over sc3_mixer.
 *   timer_init        - sc3_clock (the platform's milliseconds).
 *   init_mouse        - the platform's own mouse.
 *   sub_09009a        - the AIL/VESA library's setup at 0x9009A, outside the
 *                       reconstructed range: the backend presents the frame.
 *   enable_drawing    - the software cursor's switch (../src/wip/mcurwip.c).
 *   exit_game         - the driver returns; the platform shuts down there.
 *
 * Two deviations a reader must know about:
 *
 *   - the start-up save writes `RESTART.DAT` only when the driver asks
 *     (`startup_save`), because a --play run must not overwrite the retail file
 *     the oracle compares against (portable_docs/ORACLE.md);
 *   - `--no-intro` skips the splash and the three messages, which the tests and
 *     a headless run want; the original has no such switch (its key checks are
 *     the `poll_key()` guards, which stay).
 */
#include "game_startup.h"

#include "game_audio.h"
#include "game_battle.h"
#include "game_colony.h"
#include "game_colony_view.h"
#include "game_credits.h"
#include "game_dialog.h"   /* dialog_text_mode_set/get, dialog_set_clips */
#include "game_encounter.h"
#include "game_files.h"
#include "game_fleet.h"
#include "game_font.h"
#include "game_gameover.h"
#include "game_galaxy.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_ini.h"
#include "game_input.h"
#include "game_melee.h"
#include "game_menu.h"
#include "game_menubar.h"
#include "game_movie.h"
#include "game_objects.h"
#include "game_orbit.h"
#include "game_pcx.h"      /* the screenshot's name format (0x0ABCFC) */
#include "game_piccache.h"
#include "game_player_cfg.h"
#include "game_plasma.h"
#include "game_queue.h"
#include "game_random.h"
#include "game_savedlg.h"
#include "game_saveload.h"
#include "game_sprite.h"
#include "game_story.h"
#include "game_system.h"
#include "game_tctx.h"
#include "game_text.h"
#include "game_uihelp.h"
#include "game_volume.h"   /* the volume panel's table (0x0AF040) */
#include "game_video.h"
#include "game_widget.h"
#include "game_world.h"

#include "sc3/sc3_clock.h"
#include "sc3/sc3_data.h"
#include "sc3/sc3_path.h"
#include "sc3/sc3_platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* the screen the game draws into (the original's VESA 0x101) */
#define STARTUP_SCREEN_W 640
#define STARTUP_SCREEN_H 480

/* The original's globals this module owns. */
static int game_running = 1;            /* ../src/system.c's `game_running`      */
static int autorun_handle;              /* ../src/mainpath.c's `dat_0ae7d0`      */
static const sc3_platform *startup_platform;
static const sc3_data *startup_image;

/* ======================================================================== */
/* ../src/system.c: the small helpers                                       */
/* ======================================================================== */

/* 0x61A?? - a number out of hex text, spaces skipped */
int parse_hex(char *s)
{
    int v = 0;
    int d;

    while (*s == ' ')
        s++;
    for (;;) {
        if (*s >= '0' && *s <= '9')
            d = *s - '0';
        else if (*s >= 'A' && *s <= 'F')
            d = *s - 'A' + 10;
        else if (*s >= 'a' && *s <= 'f')
            d = *s - 'a' + 10;
        else
            break;
        v = (v << 4) | d;
        s++;
    }
    return v;
}

/* 0x61A40: the date as "%02d/%02d/%02d" - month, day, year, from the clock */
char *date_string(char *buf)
{
    time_t t;
    struct tm *tm;

    t = time(NULL);
    tm = localtime(&t);
    sprintf(buf, "%02d/%02d/%02d", tm->tm_mon + 1, tm->tm_mday, tm->tm_year & 0xFF);
    return buf;
}

/* 0x61A70: the time as "%02d:%02d:%02d" */
char *time_string(char *buf)
{
    time_t t;
    struct tm *tm;

    t = time(NULL);
    tm = localtime(&t);
    sprintf(buf, "%02d:%02d:%02d", tm->tm_hour, tm->tm_min, tm->tm_sec);
    return buf;
}

/* ../src/system.c:69 - the way out: the fonts go, the graphics are closed with
 * the text mode restored, and the game stops.  The original ends in `exit_game`;
 * the port returns to its driver, which shuts the platform down. */
void system_shutdown(void)
{
    game_running = 0;
    font_cache_free_all();
    graphics_close(1);
}

void game_quit(void)
{
    system_shutdown();
}

int game_is_running(void)
{
    return game_running;
}

/* ======================================================================== */
/* ../src/mainpath.c: the autorun demo file                                 */
/* ======================================================================== */

/* The original opens AUTORUN.LOC - creating it, flags 0x20, when it is not
 * there - because it *records* a demo into it.  The port plays no demos and
 * records none, so it opens the file only when it exists: no handle, nothing
 * recorded, and no file created in the player's directory. */
void init_autorun_demo(void)
{
    if (file_exists("AUTORUN.LOC"))
        autorun_handle = game_files_open_path("AUTORUN.LOC", "rb");
    else
        autorun_handle = 0;
}

/* 0x12FF0 - the two things init_game_paths opened that outlive the game */
void sub_012ff0(void)
{
    game_movie_shutdown();
    text_database_close();
}

/* 0x13000 - the demo file's handle, registered with atexit in the original */
void sub_013000(void)
{
    if (autorun_handle != 0) {
        close_handle(autorun_handle);
        autorun_handle = 0;
    }
}

/* ======================================================================== */
/* ../src/upanel2.c: the audio options of LEGEND.INI                        */
/* ======================================================================== */

/* CONFIG = "music sound voice text-mode music-vol sound-vol voice-vol".
 * The original asks `ini_get_fallback(CONFIG, 0, ...)` for "is the line
 * there at all" first. */
void load_audio_options(void)
{
    if (ini_get_fallback("CONFIG", 0, NULL, 0) == -1)
        return;
    music_enable((char)ini_get_fallback("CONFIG", 1, NULL, 0));
    sound_enable((char)ini_get_fallback("CONFIG", 2, NULL, 0));
    voice_enable((char)ini_get_fallback("CONFIG", 3, NULL, 0));
    dialog_text_mode_set((char)ini_get_fallback("CONFIG", 4, NULL, 0));
    set_music_volume((unsigned char)ini_get_fallback("CONFIG", 5, NULL, 0));
    set_sound_volume((unsigned char)ini_get_fallback("CONFIG", 6, NULL, 0));
    set_voice_volume((unsigned char)ini_get_fallback("CONFIG", 7, NULL, 0));
}

/* ../src/upanel2.c:28 - write the options back, "CONFIG=%d %d %d %d %d %d %d\r\n" */
void sub_016b10(void)
{
    char buf[0x50];

    sprintf(buf, "CONFIG=%d %d %d %d %d %d %d\r\n",     /* 0x0A113C */
            (unsigned char)music_enabled(), (unsigned char)sound_enabled(),
            (unsigned char)voice_enabled(), (unsigned char)dialog_text_mode_get(),
            music_volume(), sound_volume(), voice_volume());
    ini_delete("CONFIG");
    ini_set(1, buf);
}

/* ======================================================================== */
/* ../src/system.c:57 - the machine, ready                                   */
/* ======================================================================== */

/* Every module that reads the image, bound in one place.
 *
 * Why it is a function of its own: it used to be a block inside `system_init`,
 * and each driver that does not go through `system_init` wrote its own, shorter
 * list.  Two of those lists were short of the melee module, and the symptom was
 * an access violation the moment the game touched it - the main menu's
 * HyperMelee entry and a `--dialog` walk of a race that asks the fleet
 * directory both died on `MELEE_AT` with a NULL image.  One list, called by
 * every driver, is what stops that from happening a third time.
 *
 * Returns 0, or -1 with `err` set (the caller frees what it opened). */
int sc3_worlds_bind(const sc3_data *data, char *err, size_t errcap)
{
    if (data == NULL) {
        snprintf(err, errcap, "the image is not loaded");
        return -1;
    }
    startup_image = data;
    if (random_init_world(data) != 0 || plasma_init_world(data) != 0) {
        snprintf(err, errcap, "the random or plasma tables are not in this SC3.EXE");
        return -1;
    }
    if (world_init(data) != 0 || objects_init_world(data) != 0) {
        snprintf(err, errcap, "the world tables are not in this SC3.EXE");
        return -1;
    }
    if (colony_init_world(data) != 0 || fleet_init_world(data) != 0) {
        snprintf(err, errcap, "the colony or fleet tables are not in this SC3.EXE");
        return -1;
    }
    if (orbit_init(data) != 0 || system_view_init_world(data) != 0
            || colony_view_init_world(data) != 0 || galaxy_init_world(data) != 0) {
        snprintf(err, errcap, "the templates of the screens are not in this SC3.EXE");
        return -1;
    }
    if (queue_init(data) != 0) {
        snprintf(err, errcap, "the event queue's day is not in this SC3.EXE");
        return -1;
    }
    if (interface_init_world(data) != 0 || menu_init_world(data) != 0
            || menubar_init_world(data) != 0) {
        snprintf(err, errcap, "the interface's own tables are not in this SC3.EXE");
        return -1;
    }
    if (saveload_init_world(data) != 0) {
        snprintf(err, errcap, "the save module has no image");
        return -1;
    }
    if (story_init_world(data) != 0 || battle_init_world(data) != 0) {
        snprintf(err, errcap, "the story or battle tables are not in this SC3.EXE");
        return -1;
    }
    if (encounter_init_world(data) != 0) {
        snprintf(err, errcap, "the melee's globals are not in this SC3.EXE");
        return -1;
    }
    /* The battle's own binding: the 27 templates, the catalogue and the 93
     * sprite sets.  The main menu's HyperMelee entry reaches them without a
     * game ever being started. */
    if (game_melee_init(data) != 0) {
        snprintf(err, errcap, "the melee's templates are not in this SC3.EXE");
        return -1;
    }
    if (game_over_init_world(data) != 0) {
        snprintf(err, errcap, "the game-over texts are not in this SC3.EXE");
        return -1;
    }
    if (credits_init_world(data) != 0) {
        snprintf(err, errcap, "the credits are not in this SC3.EXE");
        return -1;
    }
    if (game_uihelp_init_world(data) != 0) {
        snprintf(err, errcap, "the help pages are not in this SC3.EXE");
        return -1;
    }
    if (volume_init_world(data) != 0) {
        snprintf(err, errcap, "the volume panel's rows are not in this SC3.EXE");
        return -1;
    }
    if (pcx_init_world(data) != 0) {
        snprintf(err, errcap, "the screenshot's name format is not in this SC3.EXE");
        return -1;
    }
    if (ini_init_world(data) != 0) {
        snprintf(err, errcap, "the INI globals are not in this SC3.EXE");
        return -1;
    }
    /* the players of HyperMelee: the device table, the key names, the two
     * players' keys and the serial/modem settings that LEGEND.INI's PLAYERn=
     * lines write (`load_player_configs`, 0x2EF20) */
    if (player_cfg_init_world(data) != 0) {
        snprintf(err, errcap, "the player configuration tables are not in this SC3.EXE");
        return -1;
    }
    return 0;
}

/* The original's order: mem_init, the INI and the command line, the keyboard,
 * the critical-error handler, AIL_startup, AIL_delay(2), atexit(sound_shutdown),
 * timer_init.  In the port the first thing is the *image*: every game table is a
 * pointer into the loaded SC3.EXE, so "the machine" is one host buffer plus the
 * modules bound to it.  Returns 0, or -1 with `err` set. */
int system_init(const game_startup_config *cfg, char *err, size_t errcap)
{
    const sc3_data *data = cfg->image;

    startup_platform = cfg->platform;
    game_files_set_game_dir(cfg->game_dir);
    if (cfg->data_dir != NULL)
        game_files_set_data_dir(cfg->data_dir);

    /* mem_init: no DOS memory manager - the image is the driver's sc3_data,
     * loaded before this call and alive until the driver closes it, because
     * every binding is a pointer into it */
    if (data == NULL) {
        snprintf(err, errcap, "the image is not loaded");
        return -1;
    }
    /* every module that reads the image, in one list (see sc3_worlds_bind) */
    if (sc3_worlds_bind(data, err, errcap) != 0)
        return -1;

    /* load_ini_and_cmdline_overrides: the game directory's LEGEND.INI.  The
     * original exits when the file is missing (its INSTALL path); the port reads
     * an empty INI then, so a fresh tree still starts. */
    startup_load_ini();

    /* the movies' decoder table and the platform's clock */
    game_movie_bind_image(data);
    /* The dialogue engine's tables (../src/dlgeng.c, the flags of ../src/dlg*.c).
     * The port keeps the three flag tables in local arrays copied from the image,
     * so the module has to be bound *before* the start-up chain's save: without
     * this the DIAG chunk of `RESTART.DAT` was all zeros where the image - and
     * the retail file - have 1s.  It also installs the ported slots. */
    if (dialog_init(data) != 0) {
        snprintf(err, errcap, "the dialogue tables are not in this SC3.EXE");
        return -1;
    }
    /* dialog_init resets the three dialogue switches to the module's own
     * defaults, one of which is "clips off" - so the clip player is enabled
     * *after* it, or the talking heads of the own-portrait races never run
     * (the original's `dialog_clip_enabled` is on in its image). */
    dialog_set_clips(1);
    /* the movies' clocks: `q_movie_sync_frame` (../src/qmovie.c:599) busy-waits
     * on `get_ticks()`, which in the original is the free-running PIT.  The
     * port's game clock only moves when the pump polls, so the player must be
     * given the backend's wall clock instead - with `sc3_clock_ms` the sync
     * loop saw a frozen time and burned its 1000-iteration guard (1 frame a
     * second, the "the intro plays at 1 fps" bug). */
    game_movie_set_clock(cfg->platform->ticks_ms, cfg->platform->sleep_ms);

    /* the platform: the window (or the null backend) the game draws into */
    {
        sc3_platform_config pcfg;

        memset(&pcfg, 0, sizeof(pcfg));
        pcfg.title = "Star Control 3";
        pcfg.width = STARTUP_SCREEN_W;
        pcfg.height = STARTUP_SCREEN_H;
        pcfg.scale = cfg->scale > 0 ? cfg->scale : 1;
        if (cfg->platform->init(&pcfg, err, errcap) != 0)
            return -1;
    }
    if (game_video_init(STARTUP_SCREEN_W, STARTUP_SCREEN_H) != 0) {
        snprintf(err, errcap, "out of memory for the screen");
        return -1;
    }
    reset_palette_lut();
    palette_set_defaults();
    clear_screen(0);
    hooks_reset();

    /* kbd_init: the key tables of the image and the platform's key events */
    if (input_init(data) != 0) {
        snprintf(err, errcap, "the key tables are not in this SC3.EXE");
        return -1;
    }
    if (cfg->data_dir == NULL) {
        fprintf(stderr, "play: no --data: the screens are built but not drawn\n");
        gui_set_draw_enabled(0);
    }

    /* The driver's own two settings: the system the camera starts on and the
     * generator's seed.  The system is only *forced* when the caller names one
     * (`--system`): the image's own initial value at 0x0B4850 is the system the
     * story starts in - 0x3D, Helios - and the original never writes that global
     * before the first save, so a fresh `RESTART.DAT` carries 0x3D.  Writing 0
     * here is what made the port's GOLB chunk differ at +0x8. */
    if (cfg->system >= 0)
        *current_system_ptr() = (short)cfg->system;
    hooks_seed_rng(1);

    return 0;
}

/* load_ini_and_cmdline_overrides: the game directory's LEGEND.INI, or an empty
 * INI when there is none (the original exits on its INSTALL path; a fresh tree
 * has to start).  A function of its own so the self test can drive it: the
 * `sc3_path_join` return convention here was the bug that kept every CONFIG
 * switch of the original (voice, text mode, the three volumes) from ever being
 * applied - the join answers with the length it wrote, or -1, and the old test
 * for "== 0" read a *successful* join as a missing file. */
void startup_load_ini(void)
{
    char dbpath[SC3_PATH_MAX];
    const char *gd = game_files_game_dir();
    int joined = gd != NULL ? sc3_path_join(dbpath, sizeof(dbpath), gd, "LEGEND.INI") : -1;

    if (gd != NULL && *gd && joined >= 0 && sc3_file_exists(dbpath))
        load_ini_and_cmdline_overrides(1, NULL, (char *)gd);
    else
        load_ini_and_cmdline_overrides(1, NULL, (char *)"");
}

/* ======================================================================== */
/* ../src/mainpath.c:38 - the paths and the graphics                        */
/* ======================================================================== */

/* Returns 0, or -1 where the original exits: no pictures, or no text database
 * (../src/mainpath.c:58 and ../src/gwfile.c:97 both print and exit_game(1)). */
int init_game_paths(void)
{
    char dir[SC3_PATH_MAX];
    long t;
    char dbpath[SC3_PATH_MAX];

    init_autorun_demo();
    /* set_ini_base(dat_0a0060): the *prefix* the assets are named with */
    set_ini_base("STAR");
    ini_get_fallback("PICDATA", 1, dir, sizeof(dir));
    set_game_path(0, dir);
    ini_get_fallback("QDATA", 1, dir, sizeof(dir));
    set_game_path(4, dir);
    ini_get_fallback("VOCDATA", 1, dir, sizeof(dir));
    set_game_path(3, dir);
    ini_get_fallback("SAVEDATA", 1, dir, sizeof(dir));
    set_game_path(5, dir);

    /* sub_061740(time(0)): the generator's seed, once per game */
    t = (long)time(NULL);
    hooks_seed_rng((unsigned)t);

    /* init_audio + load_audio_options */
    {
        char err[256];

        err[0] = '\0';
        if (audio_init(startup_platform, startup_image, err, sizeof(err)) != 0)
            fprintf(stderr, "play: no sound: %s\n",
                    err[0] != '\0' ? err : "the sound bank is missing");
    }
    load_audio_options();

    /* sub_09009a(0, 1): the AIL/VESA library's own screen setup, at 0x9009A -
     * outside ../src's reconstructed range (0x010010-0x06E6B0).  The backend
     * presents the frame, so there is nothing to port; the call site is kept. */

    /* init_graphics: the mode and no pictures at all */
    init_graphics((short)ini_get_fallback("MODE", 1, NULL, 0));

    /* the picture the check reads: record 1 of pack 0 - the main menu's
     * background - which is what tells "the data set is not there" */
    if (!read_picture_header(1)) {
        restore_text_mode();
        fprintf(stderr, "ERROR: Unable to find the game's pictures "
                "(PICDATA/PIC in LEGEND.INI)\n");
        return -1;
    }

    /* init_mouse: the platform's mouse (no software cursor to install) */

    /* init_text_system + q_movie_init(0, 0, palette_lut) + text_contexts_reset
     * + load_text_db: the port's text layer, the movie viewport and the fonts */
    init_text_system();
    game_movie_set_viewport(0, 0);
    text_contexts_reset();
    if (sc3_path_join(dbpath, sizeof(dbpath), game_files_game_dir() != NULL
                      ? game_files_game_dir() : ".", "SC3STR.DAT") < 0) {
        fprintf(stderr, "play: the game directory has no name\n");
        return -1;
    }
    {
        char err[256];

        err[0] = '\0';
        if (text_database_open(dbpath, err, sizeof(err)) != 0) {
            fprintf(stderr, "Can't open file %s: %s\n", dbpath, err);
            return -1;
        }
    }
    /* enable_drawing: the software cursor's switch (../src/wip/mcurwip.c) */
    return 0;
}

/* ======================================================================== */
/* ../src/gamemain.c:32 - the chain                                         */
/* ======================================================================== */

/* The original's `while (!timer_expired() && !poll_event());` - the splash's
 * 2 500 ms and the two 1 000 ms gaps.  There the PIT keeps `timer_expired`
 * moving; in the port `get_ticks()` is the game clock, which only advances when
 * the platform is polled, so the bare loop spun for ever headless (and would
 * have in a window too, because nothing polls while it waits).  The port
 * therefore sleeps and pulls the platform's clock in - a headless run's virtual
 * clock advances by the sleep, a window's really waits. */
static void startup_wait(void)
{
    int guard = 0;
    int present_in = 0;

    while (!timer_expired() && !poll_event()) {
        if (startup_platform == NULL || startup_platform->sleep_ms == NULL)
            break;
        startup_platform->sleep_ms(1);
        sc3_clock_update(startup_platform->ticks_ms());
        /* PORT-ONLY: the window is shown while the chain waits.  The original
         * had a screen that kept its own content; here a window only holds what
         * was blitted into it last, and this wait - 2 500 ms for the splash,
         * three 1 000 ms messages - is the longest stretch of the whole game in
         * which nothing is drawn.  Without this the splash played to an empty
         * window (white before, black after the repaint was fixed), and any
         * system repaint in the gap showed the same.  16 iterations of the 1 ms
         * sleep is one frame at 60 Hz. */
        if (--present_in <= 0) {
            game_video_present_now();
            present_in = 16;
        }
        if (++guard > 20000)            /* a clock that does not move is not a wait */
            break;
    }
}

/* The platform the chain runs on, for the modules that must pace themselves
 * (the timer's `delay_ticks` sleeps and pulls this clock). */
const sc3_platform *game_startup_platform(void)
{
    return startup_platform;
}


int game_startup_init(const game_startup_config *cfg, char *err, size_t errcap)
{
    if (system_init(cfg, err, errcap) != 0)
        return -1;
    if (init_game_paths() != 0) {
        snprintf(err, errcap, "the game's assets are not where LEGEND.INI says");
        return -1;
    }
    return 0;
}

int game_startup_restart_save_needed(int startup_save, const char *dir)
{
    char path[SC3_PATH_MAX];

    if (startup_save)
        return 1;
    if (dir == NULL || dir[0] == '\0')
        return 0;                   /* nowhere named: write nothing */
    /* -1 on a miss, the length of the joined path when it is there (the
     * convention every other caller of this call uses). */
    if (sc3_path_resolve_ci(dir, "RESTART.DAT", path, sizeof(path)) <= 0)
        return 1;                   /* not there: this is a first start */
    return sc3_file_exists(path) ? 0 : 1;
}

int game_startup_run(const game_startup_options *opt)
{
    /* detect_performance_mode */
    detect_performance_mode();

    if (!opt->no_intro && !poll_key() && ini_get_fallback("TWI", 0, NULL, 0) != -1) {
        reset_palette_lut();
        draw_picture_id(0x8B);
        fade_in_palette((signed char *)palette_lut, 2);
        set_timer(0x9C4);
        startup_wait();
        fade_out_palette(palette_lut, 2);
        set_timer(1000);
        startup_wait();
    }
    if (!opt->no_intro && !poll_key()) {
        game_movie_set_viewport(0, 0x50);
        show_message_by_id(0x39B);
        set_timer(1000);
        startup_wait();
    }
    if (!opt->no_intro && !poll_key()) {
        game_movie_set_viewport(0, 0);
        show_message_by_id(0x39C);
    }
    if (!opt->no_intro && !poll_key()) {
        show_message_by_id(0x39D);
        set_timer(1000);
        startup_wait();
    }
    poll_input_event();

    /* the menu music (the trigger callback is silent: there is no OPL3 core) */
    music_play_with_trigger(0x19, 0);

    if (opt->state_save && opt->state_save_path != NULL) {
        /* The oracle's mirror of the DOS build (portable_docs/ORACLE.md): the
         * retail RESTART.DAT is what this moment writes. */
        ui_tooltip_free();
        init_game_subsystems();
        if (opt->state_save_startup) {
            printf("play: the state after init_game_subsystems: save_game -> %s\n",
                   opt->state_save_path);
            save_game(opt->state_save_path);
        } else {
            read_picture_header(2);
            if (load_game("RESTART.DAT")) {
                sub_010320();
                printf("play: the state after the prologue: save_game -> %s\n",
                       opt->state_save_path);
                save_game(opt->state_save_path);
            } else {
                fprintf(stderr, "play: RESTART.DAT did not load\n");
            }
        }
        shutdown_game_subsystems();
        restore_text_mode();
        return 0;
    }

    init_game_subsystems();

    /* save_game("RESTART.DAT"): what the DOS build writes on every start.  The
     * retail file is the oracle's reference, so the driver decides whether this
     * run may overwrite it. */
    if (game_startup_restart_save_needed(opt->startup_save,
                                         game_files_game_dir())) {
        if (!opt->startup_save)
            printf("play: the start-up save is written - this folder had none, "
                   "and New Game loads it\n");
        save_game("RESTART.DAT");
    } else {
        printf("play: the start-up save is skipped (--allow-startup-save "
               "writes RESTART.DAT)\n");
    }

    shutdown_game_subsystems();

    /* main_menu_loop: the five entries, New Game being the way in.  A caller
     * with its own hand for the Load entry's dialog installs it here - after the
     * intro, whose `poll_key` guards must see no key that nobody pressed. */
    if (opt->menu_pump != NULL)
        input_set_pump(opt->menu_pump);
    main_menu_set_frame_limit(opt->menu_frames > 0 ? opt->menu_frames : opt->max_frames);
    main_menu_set_choice(opt->menu_choice);
    main_menu_loop();

    restore_text_mode();
    return 0;
}

void game_startup_shutdown(void)
{
    sub_012ff0();
    sub_013000();
    shutdown_game_subsystems();
    audio_shutdown();
    input_reset();
    picture_cache_flush();
    font_cache_free_all();
    game_video_shutdown();
    if (startup_platform != NULL) {
        startup_platform->shutdown();
        startup_platform = NULL;
    }
    startup_image = NULL;
    game_running = 0;
}
