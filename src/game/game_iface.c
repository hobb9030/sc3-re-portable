/* The game's interface shell - see game_iface.h.
 *
 * Ported from ../src/iface.c (0x14530-0x14AFF) and ../src/ifkeys.c
 * (0x14B00-0x14CCF), with the parts of the loop that reach subsystems the port
 * does not have replaced by the counted stand-ins of game_hooks.c.
 */
#include "game_iface.h"
#include "game_log.h"

#include "game_clock.h"
#include "game_colony.h"
#include "game_colony_view.h"
#include "game_dialog.h"
#include "game_draw.h"
#include "game_fleet.h"
#include "game_galaxy.h"
#include "game_hooks.h"
#include "game_volume.h"  /* ui_volume_control: the F5 panel */
#include "game_input.h"
#include "game_menu.h"
#include "game_objects.h"
#include "game_orbit.h"     /* colony_actions_available */
#include "game_savedlg.h"   /* the save/load dialogs of the keys */
#include "game_saveload.h"  /* save_game: the loop's end-save (--state-save-loop) */
#include "game_startup.h"   /* sub_016b10: the audio options the loop writes back */
#include "game_story.h"
#include "game_queue.h"
#include "game_system.h"
#include "game_trace.h"     /* the oracle's per-frame trace */
#include "game_uishade.h"   /* sub_015a50 */
#include "game_video.h"
#include "game_widget.h"
#include "game_world.h"

#include "sc3/sc3_path.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the state of the interface (0x0AEE9A.. in the image) --------------- */
static char mode;                       /* interface_mode                    */
static char pending;                    /* interface_pending_mode            */
static char next_mode;                  /* dat_0aee9a: the mode being entered */
static char depth;                      /* interface_depth                   */
static char running;                    /* interface_running                 */

static int fullscreen_depth;            /* 0x0AEE90: interface_enter/leave    */
static char speed_open;                 /* 0x0AEEB2: the speed slider is up  */
static int speed_before;                /* 0x0AEF18: the speed it opened at  */

/* The templates of the interface, bound inside the loaded image.  The speed
 * slider's record is *writable*: the original stores its minimum (1), its value
 * (the current clock speed) and its maximum (4000) into the record itself at
 * 0x0AEF14/+18/+1C, which is why the port keeps the pointer and not a copy.
 *
 * The group's `title` is a *virtual address* of the image (0x0A1074) and not a
 * host pointer, which the original does not have to care about.  The port keeps
 * its own copy of the descriptor with that pointer resolved once, because
 * `gui_group_draw` would otherwise dereference an address of the DOS image (an
 * access violation at the first push of the group - `--play` crashed on it). */
static const struct widget6 *clock_widget;      /* 0x0AEE9C */
static const struct gui_group *speed_group_tmpl; /* 0x0AEEB4 */
static struct gui_group speed_group;            /* its relocated copy     */
static struct widget3 *speed_slider;            /* 0x0AEF00 */

/* The driver's frame budget: `--play` in a window runs until the window closes
 * or the menu quits; headless it must stop somewhere.  0 = no limit. */
static int loop_frames;
static int loop_colonies;
static int loop_fleets;
static int loop_frame_limit;
/* PORT-ONLY: the embedder's pace of the loop's passes (interface_loop_set_pace). */
static void (*pace_fn)(void);
/* The mode the loop was in at its last frame boundary - `interface_redraw`'s
 * shutdown branch zeroes `mode` on the way out, so the caller cannot read the
 * screen it actually ran. */
static char loop_last_mode;
/* How many times each mode was entered (index = mode), for the self test: the
 * loop that switches screens must be seen doing it. */
static int loop_mode_entries[8];
/* The loop frame each mode was first entered on (index = mode, 0 = never).  The
 * scripted playthrough's acceptance is "every screen reached in a fixed number
 * of frames", so the driver prints these. */
static int loop_mode_first_frame[8];
/* The end-of-loop save the oracle asks for (`interface_loop_set_end_save`):
 * saved where the DOS main saves, before the menu frees the scenario. */
static char loop_end_save_path[SC3_PATH_MAX];

#define SC3_IFACE_CLOCK_WIDGET_VA  0x000AEE9Cu
#define SC3_IFACE_SPEED_GROUP_VA   0x000AEEB4u
#define SC3_IFACE_SPEED_SLIDER_VA  0x000AEF00u

int interface_init_world(const sc3_data *data)
{
    clock_widget = (const struct widget6 *)sc3_data_at_n(
        data, SC3_IFACE_CLOCK_WIDGET_VA, sizeof(struct widget6));
    speed_group_tmpl = (const struct gui_group *)sc3_data_at_n(
        data, SC3_IFACE_SPEED_GROUP_VA, sizeof(struct gui_group));
    speed_slider = (struct widget3 *)sc3_data_at_n(
        data, SC3_IFACE_SPEED_SLIDER_VA, sizeof(struct widget3));
    if (speed_group_tmpl == NULL)
        return -1;
    speed_group = *speed_group_tmpl;
    /* the descriptor's strings are virtual addresses of the image */
    if (speed_group.title != NULL)
        speed_group.title = (char *)world_at((uint32_t)(uintptr_t)speed_group.title);
    speed_open = 0;
    speed_before = 0;
    loop_frames = 0;
    loop_frame_limit = 0;
    loop_last_mode = 0;
    memset(loop_mode_entries, 0, sizeof(loop_mode_entries));
    return (clock_widget != NULL && speed_group_tmpl != NULL && speed_slider != NULL) ? 0 : -1;
}

int interface_world_ready(void)
{
    return clock_widget != NULL && speed_group_tmpl != NULL && speed_slider != NULL;
}

char interface_speed_slider_open(void)
{
    return speed_open;
}

/* the scenario's size when the session started (see game_interface_loop) */
int interface_loop_colonies(void)
{
    return loop_colonies;
}

int interface_loop_fleets(void)
{
    return loop_fleets;
}

int interface_loop_frames(void)
{
    return loop_frames;
}

char interface_loop_last_mode(void)
{
    return loop_last_mode;
}

int interface_loop_mode_entries(int m)
{
    if (m < 0 || m > 7)
        return 0;
    return loop_mode_entries[m];
}

int interface_loop_mode_first_frame(int m)
{
    if (m < 0 || m > 7)
        return 0;
    return loop_mode_first_frame[m];
}

void interface_loop_set_end_save(const char *path)
{
    if (path == NULL)
        loop_end_save_path[0] = '\0';
    else
        snprintf(loop_end_save_path, sizeof(loop_end_save_path), "%s", path);
}

void interface_loop_set_frame_limit(int frames)
{
    loop_frame_limit = frames;
}

/* PORT-ONLY: the pace of the loop's passes.
 *
 * The original's loop has no wait of its own (../src/iface.c:321-361, and
 * nothing under it waits either: `ui_get_event`, ../src/uievent.c:135, polls;
 * `draw_end` presents), so its pace was the cost of a pass on a DOS machine -
 * above all `draw_end`, which copied the redrawn screen into video memory every
 * pass.  Everything the loop advances *per pass* runs at that pace: the galaxy
 * map turns one degree a pass (`galaxy_map_update`, ../src/galdraw.c:68).  The
 * port's pass costs microseconds and its pump presents only every few
 * milliseconds, so a window run turned the quadrant thousands of degrees a
 * second (KNOWN-ISSUES A1).  The embedder's hook ends every pass by waiting for
 * the next presented frame: one pass, one picture, as in the original. */
void interface_loop_set_pace(void (*fn)(void))
{
    pace_fn = fn;
}

int interface_mode_get(void)
{
    return mode;
}

char interface_is_mode(char m)
{
    return (char)(m == mode);
}

int interface_depth_get(void)
{
    return depth;
}

char interface_is_running(void)
{
    return running;
}

void interface_stop(void)
{
    running = 0;
}

/* 0x14990: the mode does not change here - the current one is told it is
 * leaving (event 0x100) and the next one is remembered, for the loop to enter
 * once the screen has closed itself. */
/* PORT-ONLY: a mode's name for the run log and the breadcrumbs. */
static const char *iface_mode_name(char m)
{
    switch (m) {
    case 0: return "no screen";
    case 1: return "galaxy map";
    case 2: return "system";
    case 3: return "orbit";
    case 4: return "colony";
    case 5: return "mode 5";
    case 6: return "menu";
    default: return "mode ?";
    }
}

void interface_set_mode(char m)
{
    if (m != mode)
        game_log("screen: %s -> %s", iface_mode_name(mode), iface_mode_name(m));
    if (m != mode) {
        pending = mode;
        ui_post_event(SC3_EV_LEAVE_VIEW, (int)(unsigned char)mode);
        next_mode = m;
    }
}

void interface_set_pending_mode(char m)
{
    pending = m;
}

/* The image keeps the mode in a plain variable, and both `interface_redraw`'s
 * 0x100 branch and `interface_pop` write it directly.  A driver that restores a
 * saved game and the tests need the same door. */
void interface_set_mode_direct(char m)
{
    mode = m;
}

/* dat_0aee9a: the mode the interface is about to enter (the loop reads it
 * once the current screen has closed itself) */
char interface_next_mode_get(void)
{
    return next_mode;
}

char interface_get_pending_mode(void)
{
    return pending;
}

/* 0x149F0: a fresh interface - no stack, mode 0, a black screen. */
void interface_reset(void)
{
    depth = 0;
    mode = 0;
    pending = 0;
    next_mode = 0;
    draw_begin();
    reset_palette_lut();
    clear_screen(0);
    draw_end();
    poll_input_event();
}

/* 0x14920: what a loaded game may show - the galaxy map if the saved view is
 * not reachable from where the player is now. */
void restore_loaded_view(void)
{
    if (pending == (char)0 || pending == (char)6
            || (pending == (char)1 && !system_is_navigable())
            || (pending == (char)3 && !colony_actions_available())
            || (pending == (char)4 && !colony_is_player_active()))
        pending = 2;
    system_view_sfx_update();
}

/* 0x14A10: a view goes on top (the orbit view over the system screen, a
 * dialogue over anything): the first push redraws the current screen once more,
 * drops the interface to mode 0 and freezes the clock. */
void interface_push(void)
{
    struct ui_event e;

    game_crumb("interface_push (depth %d -> %d), %s", depth, depth + 1, iface_mode_name(mode));
    if (++depth == 1) {
        pending = mode;
        draw_end();
        if (mode != (char)6) {
            short x = 0, y = 0;

            mouse_get_state(&x, &y);
            memset(&e, 0, sizeof(e));
            e.type = SC3_EV_LEAVE_VIEW;
            e.key = 0;
            e.pos.x = x;
            e.pos.y = y;
            e.time = get_ticks();
            interface_redraw(&e);
            mode = 0;
            clock_pause();
        }
    }
}

/* 0x14AB0: and it comes back: the pending mode is entered with event 0x80. */
void interface_pop(void)
{
    struct ui_event e;

    game_crumb("interface_pop (depth %d -> %d)", depth, depth - 1);
    if (--depth == 0 && running) {
        draw_begin();
        if (pending != (char)6) {
            short x = 0, y = 0;

            mode = pending;
            mouse_get_state(&x, &y);
            memset(&e, 0, sizeof(e));
            e.type = SC3_EV_ENTER_VIEW;
            e.key = 0;
            e.pos.x = x;
            e.pos.y = y;
            e.time = get_ticks();
            interface_redraw(&e);
            clock_resume();
        }
    }
}

/* 0x14A50: the first fullscreen view widens the clip to the 640-pixel mode. */
void interface_enter_fullscreen(char full)
{
    if (++fullscreen_depth == 1)
        sub_015a50(0, 0, full ? 0x280 : 0x256, 0x1E0);
}

void interface_leave_fullscreen(void)
{
    fullscreen_depth--;
}

/* --- 0x14B00: the keys and the widget events every mode sees first --------
 * The original runs this before the mode's own handler and, when it returns 1,
 * the handler does not run.  Four of the keys and the game-speed slider's
 * widget events live here. */
char interface_key_handler(struct ui_event *e)
{
    if (e->type == UI_EVENT_KEY) {
        switch (e->key) {
        case 0x12E:                     /* the screenshot key */
            save_screenshot_pcx();
            return 1;
        case 0x13B:
        case 0x186:                     /* F1 and the help key */
            show_help_screen(mode);
            return 1;
        case 0x13C:                     /* F2: save */
            interface_push();
            save_game_dialog();
            interface_pop();
            return 1;
        case 0x13D:                     /* F3: load */
            if (!any_save_file_exists())
                break;
            interface_push();
            load_game_dialog();
            interface_pop();
            return 1;
        case 0x13E:                     /* F5: volume */
            interface_push();
            ui_volume_control();
            interface_pop();
            return 1;
        case 0x13F:                     /* the ICOM call, at its own node */
            race_dialog_start(0xB, 0xD2B);
            break;
        case 0x1B:                      /* Esc: the mode-6 menu */
            if (interface_is_mode(6))
                break;
            interface_set_mode(6);
            return 0;
        default:
            break;
        }
    } else if (e->type == SC3_EV_WIDGET && e->key == 6) {
        /* the clock widget was clicked: the game speed slider opens next to it */
        struct sc3_point p;

        speed_before = clock_get_speed();
        speed_slider->min = 1;
        speed_slider->value = speed_before;
        speed_slider->max = 4000;
        p.x = 0;
        p.y = 0x1D5;
        gui_group_push_record(&speed_group, p);
        widget3_add_n(speed_slider, 1);
        gui_draw_all();
        speed_open = 1;
        return 1;
    }
    if (speed_open) {
        /* while the slider is up the only event that matters is its own release */
        if (e->type == SC3_EV_WIDGET && e->key == 1) {
            clock_set_speed(slider_get_value_group(0, 0));
            gui_group_pop();
            speed_open = 0;
        }
        return 1;
    }
    return 0;
}

/* --- 0x147A0: one event to the screen of the current mode ----------------- */
void interface_redraw(struct ui_event *e)
{
    struct ui_event copy;

    /* SC3_IFACE_TRACE=<file>: every event the interface dispatches, with the mode
     * and whether a conversation is on the screen.  The original freezes the
     * screen under a dialogue (`interface_push`: mode 0, clock paused), so a trace
     * that shows redraws *while* `dialog_is_running()` is the evidence that this
     * port paints underneath the conversation. */
    {
        const char *trace = getenv("SC3_IFACE_TRACE");

        if (trace != NULL && *trace != '\0') {
            FILE *t = fopen(trace, "a");

            if (t != NULL) {
                fprintf(t, "iface: type 0x%X mode %d depth %d dialog %d\n", (unsigned)e->type,
                        (int)mode, depth, dialog_is_running());
                fclose(t);
            }
        }
    }
    /* PORT-ONLY: the breadcrumbs of the crash report (game_log.h) - every event
     * the screens get, except the per-pass frame tick; a run of one event type
     * (mouse moves) keeps one entry */
    if (e->type != SC3_EV_FRAME)
        game_crumb_tagged(0x10000u | (unsigned)e->type, "event 0x%X key 0x%X at %d,%d, %s",
                          (unsigned)e->type, (unsigned)e->key, (int)e->pos.x, (int)e->pos.y,
                          iface_mode_name(mode));
    if (interface_key_handler(e))
        return;
    switch (mode) {
    case 1:
        galaxy_map_handle_event(e);
        break;
    case 2:
        system_view_handle_event(e);
        break;
    case 3:
        orbit_view_handle_event(e);
        break;
    case 4:
        colony_view_handle_event(e);
        break;
    case 6:
        interface_menu_handler(e);
        break;
    default:
        break;
    }
    if (e->type == SC3_EV_ENTER_VIEW) {
        /* a screen has just drawn itself: put the clock back on it, and swap the
         * palette from black to the screen's own */
        if (mode >= 0 && mode < 8) {
            if (loop_mode_first_frame[(int)mode] == 0)
                loop_mode_first_frame[(int)mode] = loop_frames + 1;
            loop_mode_entries[(int)mode]++;
        }
        if (mode != (char)6) {
            widget6_add_one((struct widget6 *)clock_widget);
            clock_resume();
        }
        clear_palette();
        draw_end();
        set_palette(palette_lut);
        draw_begin();
        melee_play_menu_music();
    }
    if (e->type == SC3_EV_LEAVE_VIEW) {
        clock_pause();
        gui_shutdown();
        if (depth == 0) {
            mode = next_mode;
            next_mode = 0;
            if (mode != 0) {
                copy = *e;
                copy.type = SC3_EV_ENTER_VIEW;
                interface_redraw(&copy);
            }
        }
    }
}

/* --- 0x14890: the start-up of a game ------------------------------------- */
/* What the original runs before the main menu: the GUI, the event queue and the
 * clock reset, the icons of the galaxy map and the system screen loaded, the
 * planet bounds computed (the plasma surface and the temperature need them),
 * the scenario the game begins with (26 colonies, 101 fleets) and the hooks the
 * fleets report through. */
void init_game_subsystems(void)
{
    gui_init();
    ui_flush_events();
    clock_reset();
    galaxy_map_load_icons();             /* ../src/galload.c */
    system_view_load_sprites();
    planet_compute_bounds();
    colonies_init_scenario();
    fleets_init_scenario();
    dialog_palette_save();               /* ../src/dlgeng.c:12 */
    /* The fleets of the plot and the orbit view report through these six hooks
     * (../src/iface.c:280-286), and all six are ported now: the arrive hook, the
     * meeting hook, the two "entering a system" hooks of ../src/story5.c /
     * story7.c and the two orbit hooks of ../src/story.c.  `story_install_hooks`
     * installs them in the original's order. */
    story_install_hooks();
}

void shutdown_game_subsystems(void)
{
    gui_shutdown();
    galaxy_map_free_icons();             /* ../src/galmap.c */
    system_view_free_ship_sprites();
    /* ../src/iface.c:293-294 - the scenario goes away with its hooks.  The chain
     * runs init -> save -> shutdown -> the menu -> init again, so without these
     * two the second init would build a second colony list and a second fleet
     * array over the first (the port counted them as stand-ins until the
     * start-up chain needed them for real). */
    colonies_free();
    fleets_shutdown();
}

/* --- 0x14940: the loop --------------------------------------------------- */
/* The original's main adventure loop: one event at a time through
 * `interface_redraw`, a frame event every pass, the clock, the due queue
 * events and the tooltip; and three timers - the production tick once a second,
 * the galaxy map's statistics every two, and the fleets every 500 ms (every
 * 50 ms on the system screen, where they are drawn moving). */
void game_interface_loop(void)
{
    struct ui_event e;
    int t1, t2, t3, lim;

    t1 = 0;
    running = 1;
    loop_frames = 0;
    memset(loop_mode_first_frame, 0, sizeof(loop_mode_first_frame));
    /* the scenario the session starts with: the menu shuts it down when the
     * loop returns (../src/mmenu.c:207), so this is the only moment a driver or
     * a test can read it */
    loop_colonies = colony_count;
    loop_fleets = fleet_count();
    game_log("the game's interface loop starts: %d colonies, %d fleet slots, day %d",
             colony_count, fleet_count(), world_day_ptr() != NULL ? *world_day_ptr() : 0);
    galaxy_map_load_toggles();
    interface_reset();
    pending = 1;
    restore_loaded_view();
    t2 = 0;
    t3 = 0;
    interface_set_mode(pending);
    while (interface_is_running()) {
        draw_begin();
        gui_draw_deferred();
        if (ui_queue_is_empty()) {
            /* nothing queued: the pump the embedder installed runs here (it
             * polls the backend and presents the frame), and the one event it
             * found goes to the widgets before it goes to the screen */
            ui_get_event(0xF, &e);
            if (!gui_dispatch_event((struct gui_event *)&e))
                interface_redraw(&e);
        }
        while (ui_get_event(0x7FF0, &e))
            interface_redraw(&e);
        memset(&e, 0, sizeof(e));
        e.type = SC3_EV_FRAME;
        e.key = 1;
        mouse_get_state(&e.pos.x, &e.pos.y);   /* the tooltip's anchor is the mouse */
        interface_redraw(&e);
        clock_advance();
        queue_run_due_events();
        gui_draw_tooltip(e.pos);
        draw_end();
        loop_frames++;
        loop_last_mode = mode;
        if (game_trace_enabled())
            game_trace_line("F %d mode=%d day=%d time=%d rng=%u colonies=%d",
                            loop_frames, (int)mode,
                            world_day_ptr() != NULL ? *world_day_ptr() : 0,
                            world_time_ptr() != NULL ? *world_time_ptr() : 0,
                            rand_state_ptr() != NULL ? *rand_state_ptr() : 0u,
                            colony_count);
        if (!interface_is_running())
            break;
        if (loop_frame_limit > 0 && loop_frames >= loop_frame_limit)
            break;
        if (!clock_is_paused() && get_ticks() - t1 > 1000) {
            draw_begin();
            production_advance();
            digsite_advance();
            sub_01e680();                /* ../src/orbicon.c: an empty hook slot */
            draw_end();
            t1 = get_ticks();
        }
        if (get_ticks() - t2 > 2000) {
            if (interface_is_mode(1))
                ui_post_event(SC3_EV_REFRESH, 0x20);
            t2 = get_ticks();
        }
        lim = interface_is_mode(2) ? 50 : 500;
        if (get_ticks() - t3 > lim) {
            draw_begin();
            fleet_update_all();
            draw_end();
            t3 = get_ticks();
        }
        if (pace_fn != NULL)
            pace_fn();
    }
    game_log("the game's interface loop ends after %d frame(s)", loop_frames);
    sfx_stop(-2);
    memset(&e, 0, sizeof(e));
    e.type = SC3_EV_LEAVE_VIEW;
    next_mode = 0;
    interface_redraw(&e);
    galaxy_map_save_toggles();
    /* ../src/iface.c:367: the audio options go back to LEGEND.INI (the body is
     * `sub_016b10` of game_startup.c).  The port counted this call as a
     * stand-in until the scripted run needed the loop to really end. */
    sub_016b10();
    ini_save(NULL);
    /* The oracle's second moment (portable_docs/ORACLE.md): the state the loop
     * ends with, saved before the menu frees the scenario.  A scripted run
     * saves here, a second run must reproduce the file byte for byte. */
    if (loop_end_save_path[0] != '\0')
        save_game(loop_end_save_path);
}
