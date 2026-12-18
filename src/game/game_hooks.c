/* Stand-ins for the subsystems that are not ported yet.
 *
 * What used to be here and is not any more:
 *   - the story (`../src/story.c` .. `story8.c`): game_story.c has all of it, its
 *     callbacks, its fleet handlers and the six hooks `init_game_subsystems`
 *     installs;
 *   - the scenario's two meeting handlers (`sub_011e70`/`sub_011e80`), which are
 *     story functions too;
 *   - the random generator (game_random.c).
 */
#include "game_hooks.h"

#include "game_dialog.h"
#include "game_random.h"
#include "game_startup.h"   /* game_startup_platform: the timer sleeps on it */

#include "sc3/sc3_clock.h"
#include "sc3/sc3_platform.h"

int hook_ui_events;
int hook_fleet_arrivals;
int hook_text_pages;
int hook_dialog_slots;
int hook_widget_kinds;
int hook_dialog_choices;
int hook_artifact_verbs;

void hooks_reset(void)
{
    game_movie_reset();
    hook_ui_events = 0;
    hook_fleet_arrivals = 0;
    hook_text_pages = 0;
    hook_dialog_slots = 0;
    hook_dialog_choices = 0;
    hook_widget_kinds = 0;
    hook_artifact_verbs = 0;
}

int get_ticks(void)
{
    return (int)sc3_clock_ms();
}

/* --- the screens, the galaxy map and the sound --------------------------- */

/* The sound is ported now: `play_sfx`, `sfx_stop`, the `music_*` and `voice_*`
 * calls of this file live in game_audio.c (P2).  What stays a stand-in of that
 * group is the VQA clip player below, which belongs to P3. */

/* --- fleet movement (`../src/wip/fleetwip.c`, ported in game_fleet.c) ----
 * `fleet_arrive` and `fleet_meet` are real now: they live in game_fleet.c, with
 * the encounter state of game_encounter.c. */

/* --- the dialogue engine's unported neighbours -------------------------- */
/* The tables of the original store *code pointers* for these; the port keeps
 * the index and records that the tree reached a callback, a dynamic handler or
 * a computed text.  Nothing of the dialogue content exists yet, so the answers
 * are "no further node" and "no text". */
void dialog_node_slot(int index, unsigned short node)
{
    if (dialog_slot_node_run(index, node))
        return;
    fprintf(stderr, "UNPORTED node callback %d\n", index);
    hook_dialog_slots++;
}

void dialog_list_slot(int index, unsigned short list, unsigned short item)
{
    if (dialog_slot_list_run(index, list, item))
        return;
    fprintf(stderr, "UNPORTED list callback %d\n", index);
    hook_dialog_slots++;
}

unsigned short dialog_dyn_node(int index, unsigned short node)
{
    unsigned short next = 0xFFFFu;

    (void)node;

    if (dialog_slot_dyn_run(index, &next))
        return next;
    fprintf(stderr, "UNPORTED dynamic handler %d\n", index);
    hook_dialog_slots++;
    return 0xFFFFu;
}

/* ../src/sysmisc.c's quests are ported now: `quests_all_done`,
 * `quest_any_planet_marked` and `quest_all_planets_marked` live in game_story.c
 * over the image's nine quest records (0x0B4950), so the plot's "is the quest
 * finished" tests answer for real instead of 0. */

unsigned char *dialog_dyn_text(unsigned short index)
{
    unsigned char *text = NULL;

    if (dialog_slot_text_run(index, &text))
        return text;
    fprintf(stderr, "TXT unported index %u\n", (unsigned)index);
    hook_dialog_slots++;
    return NULL;
}

/* ../src/savegame.c: the primitives and the chunk bodies are real now, in
 * game_saveload.c. */

/* The mouse cursor and the status bar of the original's UI. */
void set_cursor_shape3(void)
{
}

void set_cursor_arrow(void)
{
}

/* The original hides its software cursor while the fuel view of the galaxy map
 * is up (mousedrw.c); the window's own cursor does not hide, and nothing else
 * in the port depends on it. */
void hide_mouse_cursor(void)
{
}

/* The hover panel of the widget engine is ported now: gui_draw_tooltip is
 * game_widget.c's (0x23680, `wip/guiwip.c`), and it is what draws the clock. */

/* --- the volume control -------------------------------------------------
 * Ported: `ui_volume_control` and `ui_draw_slider` are game_volume.c's (from the
 * drafts `../src/wip/uivolwip.c` and `upanwip.c`), so F5 and the mode-6 menu's
 * Volume entry open the panel for real.  (The help screens are ported too:
 * game_uihelp.c.  The save and load dialogs are game_savedlg.c.) */

/* --- the main menu's last unported entries ------------------------------
 * None are left: the player configuration files (0x2EF20) are game_player_cfg.c's
 * now (`../src/wip/plcfgwip.c`), the credits is ported (game_credits.c), so are
 * the help screens (game_uihelp.c) and the volume panel (game_volume.c), and New
 * Game and Load work.  The stub that stood here for `load_player_configs` did
 * nothing at all, which is why no LEGEND.INI of the player's ever reached the
 * melee's devices or its key bindings. */

/* LEGEND.INI is ported now (game_ini.c): the melee screens' PLAYERn= lines go
 * through the real `ini_set`/`ini_delete`, and the reader is `ini_get_fallback`. */

/* --- the artifact verbs' neighbours -------------------------------------
 * `sub_015fd0` is the original's "wait until the player has read this" (it
 * polls the event queue); with no screen to poll for, a verb's text is printed
 * and the call returns at once.  (The game-over screen is ported now -
 * game_gameover.c - and the story functions the verbs schedule are in
 * game_story.c.) */
int sub_015fd0(int ticks)
{
    (void)ticks;
    hook_ui_events++;
    return 0;
}

/* ../src/pcxshot.c's screenshot is ported now: `save_screenshot_pcx` and the
 * PCX writer live in game_pcx.c (the two image strings included). */

/* ../src/timer.c: one deadline, on the port's 100 Hz clock. */
static int timer_deadline;

void set_timer(int ms)
{
    timer_deadline = get_ticks() + ms;
}

int timer_expired(void)
{
    return get_ticks() >= timer_deadline;
}

/* 0x619B0: ../src/savedlg.h calls it `delay_ticks`.  The original is a busy wait
 * on the 100 Hz tick counter with a 1 500 000 spin guard, so a machine whose
 * timer does not move still leaves the wait; the port keeps the guard, but not
 * the bare spin: `get_ticks()` is the *game* clock, which only moves when the
 * platform is polled, so spinning on it burned the guard instead of waiting -
 * the splash's fade and every `delay_ticks` of the start-up chain took minutes.
 * Sleeping is what advances a headless run's virtual clock; a window really
 * waits. */
void delay_ticks(int ms)
{
    int start = get_ticks();
    int last = 0;
    int spins = 0;
    int now;
    const sc3_platform *pf = game_startup_platform();

    do {
        now = get_ticks();
        if (now == last) {
            spins++;
            if (pf != NULL && pf->sleep_ms != NULL) {
                pf->sleep_ms(1);
                sc3_clock_update(pf->ticks_ms());
            }
        } else {
            spins = 0;
            last = now;
        }
    } while (now < start + ms && spins < 1500000);
}

/* The story's slot helpers: the quest questions are game_story.c's now; the
 * orbit hook below is still the port's own (game_orbit.c marks the planet). */
void orbit_planet_mark(void)
{
    hook_ui_events++;
}
