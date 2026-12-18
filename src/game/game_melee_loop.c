/* The battle's wrapper: the round loop, the frame step, the hot keys and the end
 * of a battle - `../src/melee.c`, `mscene2.c`, `mframe.c`, `mhotkey.c`,
 * `mloop.c` and the drafts `wip/meleewip.c` (the frame loop) and
 * `wip/inputwip.c` (the input of the two ships).
 *
 * The structure is the original's: `game_main_loop` sets the battle's settings
 * up once (PALETTE / NOMASK / SELECT from LEGEND.INI, the timing counts, the
 * pool), then round after round: a paused round respawns the two ships, an
 * active one launches the next ship of a side that has none, and
 * `game_frame_update` runs the battle until it is over:
 *
 *     keys of both ships -> collision pass -> world -> one frame -> the keys;
 *
 * with `melee_abort` as the way out of all of it.  `melee_frame_step` draws one
 * frame (the bars when a queue changed, the scene, the pacing) and
 * `melee_hotkey_handler` is the battle's keys (Esc, the screenshot key, Pause,
 * F4 Lightning Mode, F5-F8 the view, Alt-F1/F2 a fresh ship).
 *
 * What the port does not have, and what stands in for it here:
 *
 *  - the 3D view (`miso*.c`, `isocam.c`): the F3 key and the grid hot keys set
 *    their flags, but `melee_camera_iso_update`/`melee_grid_*` do nothing, so a
 *    battle stays in the flat view.  `dat_0c197c` is forced to 0 by the port's
 *    renderer for the same reason.
 *  - netplay: `link_active` is 0, so the `net_*` calls of the loop never run.
 *  - the joystick (`joy_buttons`) and LEGEND.INI (`ini_get_fallback`): the port
 *    has no stick and no INI yet, so the loop's settings take the game's
 *    defaults.
 */
#include "game_melee_battle.h"
#include "game_log.h"

#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_input.h"
#include "game_melee.h"        /* melee_ui_frame_spent: the port's frame budget */
#include "game_menubar.h"
#include "game_piccache.h"
#include "game_random.h"        /* rand_state_ptr: the trace records the RNG */
#include "game_trace.h"
#include "game_video.h"

#include "game_melee_w_api.h"

#include <stdio.h>

/* --- the battle's own variables of the image ----------------------------- */
#define VA_MELEE_PAUSED       0x000C1202u
#define VA_MELEE_LOCKSTEP     0x000C1203u
#define VA_MELEE_ABORT        0x000C1204u
#define VA_ROUND_OVER         0x000C1205u
#define VA_NO_FRAME_TIMING    0x000C1206u   /* dat_0c1206: no frame pacing     */
#define VA_SELECT_AT_ONCE     0x000C1207u   /* dat_0c1207: the computer selects */
#define VA_MELEE_QUIT         0x000C1208u
#define VA_MELEE_STATE        0x000C120Au
#define VA_MELEE_COUNT_A      0x000C120Cu
#define VA_MELEE_COUNT_B      0x000C120Eu
#define VA_MELEE_SCALE        0x000C1212u
#define VA_HUD_DIRTY          0x000C2204u   /* dat_0c2204: a queue changed     */
#define VA_SPRITE_SETS        0x000C1300u
#define VA_SFX_LIST           0x000C130Cu
#define VA_MELEE_FRAME        0x000C1318u
#define VA_FRAME_SKIPPED      0x000C1982u   /* dat_0c1982                     */
#define VA_NEXT_FRAME         0x000C1984u   /* dat_0c1984                     */
#define VA_RADAR_ON           0x000C1978u
#define VA_VIEW_ALL           0x000C1979u
#define VA_VIEW_3D            0x000C197Cu
#define VA_VIEW_SMOOTH        0x000C197Eu
#define VA_GRID_ON            0x000C1980u
#define VA_INVERT_ROWS        0x000C198Eu
#define VA_LINK_KIND          0x000C2874u
#define VA_LINK_ACTIVE        0x000C2876u
#define VA_NET_REMOTE         0x000C282Eu   /* dat_0c282e: two remote players */
#define VA_NET_SWAPPED        0x000C28BCu   /* dat_0c28bc                     */
#define VA_LINK_DEVICE        0x000F84DAu
#define VA_MELEE_KEYS         0x000F84DCu
#define VA_LAST_ABORT_FLAGS   0x000F84DCu   /* melee_keys doubles as the flags */

#define MB_AT(va) (*(signed char *)(melee_image + ((va) - melee_image_base)))
#define MW_AT(va) (*(short *)(melee_image + ((va) - melee_image_base)))

#define MELEE_PAUSED()   MB_AT(VA_MELEE_PAUSED)
#define LOCKSTEP_OFF()   MB_AT(VA_MELEE_LOCKSTEP)
#define ABORT()          MB_AT(VA_MELEE_ABORT)
#define ROUND_OVER()     MB_AT(VA_ROUND_OVER)
#define NO_FRAME_TIMING() MB_AT(VA_NO_FRAME_TIMING)
#define SELECT_AT_ONCE() MB_AT(VA_SELECT_AT_ONCE)
#define MELEE_QUIT()     MB_AT(VA_MELEE_QUIT)
#define MELEE_STATE()    MW_AT(VA_MELEE_STATE)
#define MELEE_COUNT_A()  (*(unsigned short *)(melee_image + (VA_MELEE_COUNT_A - melee_image_base)))
#define MELEE_COUNT_B()  (*(unsigned short *)(melee_image + (VA_MELEE_COUNT_B - melee_image_base)))
#define MELEE_SCALE()    (*(unsigned short *)(melee_image + (VA_MELEE_SCALE - melee_image_base)))
#define SPRITE_SETS()    (melee_image + (VA_SPRITE_SETS - melee_image_base))
#define SFX_LIST()       ((short *)(melee_image + (VA_SFX_LIST - melee_image_base)))
#define MELEE_FRAME()    (*(int *)(melee_image + (VA_MELEE_FRAME - melee_image_base)))
#define FRAME_SKIPPED()  MB_AT(VA_FRAME_SKIPPED)
#define NEXT_FRAME()     (*(int *)(melee_image + (VA_NEXT_FRAME - melee_image_base)))
#define LINK_ACTIVE()    MW_AT(VA_LINK_ACTIVE)
#define LINK_KIND()      MB_AT(VA_LINK_KIND)
#define NET_REMOTE()     MB_AT(VA_NET_REMOTE)
#define NET_SWAPPED()    MB_AT(VA_NET_SWAPPED)
#define LINK_DEVICE()    (*(unsigned short *)(melee_image + (VA_LINK_DEVICE - melee_image_base)))
#define MELEE_KEYS()     (*(short *)(melee_image + (VA_MELEE_KEYS - melee_image_base)))

/* --- the calls of the loop the port does not have ------------------------ */
void net_send_abort(void)
{
}

void net_send_ready(void)
{
}

short net_wait_ready(char master)
{
    (void)master;
    return 1;
}

void net_melee_process_packets(void)
{
}

void net_link_abort(unsigned char a, unsigned char reason)
{
    (void)a;
    (void)reason;
}

char net_melee_ready_handshake(char first)
{
    (void)first;
    return 1;
}

short net_recv_msg(void)
{
    return -1;
}

/* ../src/wip/netwip2.c's remote-control sync: the two ends exchange the ships'
 * buttons every frame.  There is no link in the port, so the answer is "no
 * keys" - the same shape the netplay stand-ins above have. */
short net_melee_frame_sync(void)
{
    return 0;
}

int net_link_open(void)
{
    return 0;
}

void melee_swap_player_state(void)
{
}

unsigned char joy_buttons(int mask)
{
    (void)mask;
    return 0;
}

/* The 3D view of the original is ported now (game_melee_iso.c: the projection,
 * the iso camera, the scene and the star plane), so `melee_grid_init`,
 * `melee_grid_clear(_checked)`, `melee_camera_iso_update` and `melee_view_reset`
 * live there.  What is left of that group is the inverted play area's own switch
 * (`melee_invert_play_area`), which the port does not draw. */
void melee_invert_play_area(void)
{
}

void sub_06e910(int n)
{
    (void)n;
}

unsigned mem_total_free(unsigned min)
{
    (void)min;
    return 0x1000000;                   /* P7 reads the real thing from DOS   */
}

/* --- the port's presentation hook ---------------------------------------
 * `melee_frame_step` presents a frame and paces it; the port has no platform
 * handle here, so the driver installs a function that shows the frame (and the
 * palette) and sleeps, exactly what its own loop did.  A headless battle never
 * installs one. */
static void (*melee_present_hook)(void);

void melee_set_present(void (*fn)(void))
{
    melee_present_hook = fn;
}

/* How many frames the wrapper ran, for a driver that wants the number. */
static int loop_frames;

int melee_frames_run(void)
{
    return loop_frames;
}

/* --- the trace of the oracle (game_trace.h) ------------------------------
 * One `M` line per simulated frame: everything the two sides of a differential
 * comparison can produce identically - the RNG state the frame ended on, the
 * melee's own counters, and a hash of the object list (its classes, positions,
 * velocities and hit points).  `tools/oracle/compare.py` diffs two of them. */
static int trace_frame_no;

static unsigned trace_objects_hash(int *count_out)
{
    struct melee_obj *o;
    unsigned hash = 2166136261u;            /* FNV-1a over the object list */
    unsigned char bytes[20];
    int count = 0;
    int i;

    for (o = game_melee_object_first(); o != NULL; o = o->next) {
        int vx = 0, vy = 0;

        vec_get(&o->vel, &vx, &vy);
        bytes[0] = o->cls;
        bytes[1] = o->facing;
        bytes[2] = o->hp;
        bytes[3] = o->color;
        bytes[4] = (unsigned char)(o->pos.x & 0xFF);
        bytes[5] = (unsigned char)((o->pos.x >> 8) & 0xFF);
        bytes[6] = (unsigned char)(o->pos.y & 0xFF);
        bytes[7] = (unsigned char)((o->pos.y >> 8) & 0xFF);
        bytes[8] = (unsigned char)(vx & 0xFF);
        bytes[9] = (unsigned char)((vx >> 8) & 0xFF);
        bytes[10] = (unsigned char)(vy & 0xFF);
        bytes[11] = (unsigned char)((vy >> 8) & 0xFF);
        bytes[12] = (unsigned char)(o->owner != NULL);
        bytes[13] = o->wait;
        bytes[14] = o->wait2;
        bytes[15] = o->f47;
        /* `flags` and `life` drive the ion trail's chain and the removals, and
         * `flags` also says whether an object is a ship - the first divergence
         * the oracle found was in exactly this pair, so they are hashed too. */
        bytes[16] = (unsigned char)(o->flags & 0xFF);
        bytes[17] = (unsigned char)((o->flags >> 8) & 0xFF);
        bytes[18] = (unsigned char)(o->life & 0xFF);
        bytes[19] = (unsigned char)((o->life >> 8) & 0xFF);
        for (i = 0; i < 20; i++)
            hash = (hash ^ bytes[i]) * 16777619u;
        count++;
    }
    if (count_out != NULL)
        *count_out = count;
    return hash;
}

static void trace_melee_frame(void)
{
    int objects = 0;
    unsigned hash;
    struct melee_ship *s0 = melee_fleet[0];
    struct melee_ship *s1 = melee_fleet[1];

    if (!game_trace_enabled())
        return;
    hash = trace_objects_hash(&objects);
    trace_frame_no++;
    game_trace_line("M %d mframe=%d loop=%d rng=%u objs=%d hash=%08x state=%d"
                    " abort=%d quit=%d paused=%d a=%d b=%d"
                    " s0=%d,%d,%d,%d,%d,%d s1=%d,%d,%d,%d,%d,%d",
                    trace_frame_no, (int)MELEE_FRAME(), loop_frames,
                    rand_value(), objects, hash,
                    (int)MELEE_STATE(), (int)ABORT(), (int)MELEE_QUIT(),
                    (int)MELEE_PAUSED(), (int)melee_player_count(0),
                    (int)melee_player_count(1),
                    s0 != NULL ? (int)s0->keys : -1, s0 != NULL ? (int)s0->crew : -1,
                    s0 != NULL ? (int)s0->energy : -1, s0 != NULL ? (int)s0->f47 : -1,
                    s0 != NULL ? (int)s0->f1d : -1, s0 != NULL ? (int)s0->f1e : -1,
                    s1 != NULL ? (int)s1->keys : -1, s1 != NULL ? (int)s1->crew : -1,
                    s1 != NULL ? (int)s1->energy : -1, s1 != NULL ? (int)s1->f47 : -1,
                    s1 != NULL ? (int)s1->f1d : -1, s1 != NULL ? (int)s1->f1e : -1);
}



/* --- the two players' records of the image ------------------------------
 * `struct melee_player` is 0x38 bytes: `active` at +0, `f8` at +8, and the
 * per-class counts from +0 (the flat `short[2][0x1C]` the launcher uses). */
int melee_player_f8(int side)
{
    return (int)melee_player_ptr()[side & 1][4];
}

void melee_player_set_count(int side, int n)
{
    melee_player_ptr()[side & 1][0] = (short)n;
}

/* --- the ship-select screen ---------------------------------------------
 * `../src/wip/mshslwip.c`'s `melee_ship_select_screen` is ported now: the loop
 * calls it after a round to ask which fleet fights next (`*slot` 30 there, the
 * computer choosing) and `melee_launch_next_ship` calls it for the ship of a
 * player.  The screen lives in game_melee_fleet.c. */
/* --- ../src/melee.c: melee_end (0x2EA30) -------------------------------- */
void melee_end(unsigned char reason)
{
    struct melee_obj *o;

    if (LINK_ACTIVE())
        net_link_abort(0, reason);
    MELEE_STATE() = 0;
    while ((o = melee_object_first()) != NULL)
        melee_object_free(o);
    sprite_sets_free_all();
    game_melee_starfield_free();
    if (LINK_ACTIVE() && NET_SWAPPED())
        melee_swap_player_state();
    melee_device_ptr()[1] = -1;
    melee_device_ptr()[0] = -1;
}

/* --- ../src/mscene2.c --------------------------------------------------- */
char melee_force_frame_if_needed(void)
{
    struct melee_obj *o;

    for (o = melee_object_first(); o; o = o ? o->next : NULL)
        if (o->cls && (o->flags & 0x400) == 0x400 && o->wait == 0) {
            melee_frame_step(1);
            return 0;
        }
    return 1;
}

void melee_show_paused(void)
{
    melee_message_banner(4, "GAME PAUSED!");
}

/* --- ../src/mframe.c: melee_frame_step (0x3FBE0) ------------------------ */
char melee_frame_step(short n)
{
    struct melee_obj *a, *b;
    short y1, y2;

    melee_get_player_ships(&a, &b);
    melee_hotkey_handler(a, b);
    if (MU(VA_HUD_DIRTY)) {
        draw_begin();
        melee_draw_hud_ships(0);
        melee_draw_player_crew_bar(0);
        melee_draw_player_crew_bar(1);
        draw_end();
    }
    if (!FRAME_SKIPPED() && n == 0 && get_ticks() >= NEXT_FRAME()) {
        FRAME_SKIPPED() = 1;
        if (NO_FRAME_TIMING())
            NEXT_FRAME() = get_ticks();
        else
            NEXT_FRAME() = get_ticks() + 0x28;
    } else {
        FRAME_SKIPPED() = (signed char)n;
        /* `../src/mframe.c:58-66`: the 3D view draws itself (`melee_camera_iso_update`
         * = the camera, the projection and the scene), the flat one clears the arena
         * and renders it.  The port used to force the flat view here; the image's
         * data says the 3D one (`dat_0c197c` = 1), and F5 switches between them. */
        if (MW_AT(VA_VIEW_3D)) {
            melee_camera_iso_update(a, b);
        } else {
            if (!MU(VA_RADAR_ON) && !MW_AT(VA_INVERT_ROWS)) {
                set_color(0);
                fill_rect_engine(0, 0x18, 0x27F, 0x1DF, 2);
            }
            melee_render_2d_scene(a, b);
        }
        /* the pacing: the original waits for the frame's deadline, and a game
         * with dat_0c1206 set does not wait at all.  PORT-ONLY: the wait is
         * `delay_ticks`, which sleeps a millisecond whenever the clock has not
         * moved - the bare `while (get_ticks() < NEXT_FRAME());` of ../src never
         * ended with the headless backend, whose clock only a poll or a sleep
         * advances (a `--play` run that reached a fight hung here) */
        if (!NO_FRAME_TIMING() && get_ticks() < NEXT_FRAME())
            delay_ticks(NEXT_FRAME() - get_ticks());
        if (NO_FRAME_TIMING())
            NEXT_FRAME() = get_ticks();
        else
            NEXT_FRAME() = get_ticks() + 0x28;
        if (MW_AT(VA_INVERT_ROWS) && graphics_mode == 5) {
            y1 = dirty_top < 0 ? dirty_top : 0;
            y2 = dirty_bottom > 0x14 ? dirty_bottom : 0x14;
            (void)y1;
            (void)y2;
            /* the changed-row path of mode 5 redraws the bar and the rows that
             * moved; the port presents the whole frame, so it only has to
             * repaint the bar here */
            draw_begin();
            melee_draw_hud_ships(0);
            draw_end();
        }
        if (melee_present_hook != NULL)
            melee_present_hook();
        present_screen_cursor();
    }
    set_clip_rect(0, 0, 0x27F, 0x1DF);
    if (MU(VA_RADAR_ON)) {
        set_color(0);
        fill_rect_engine(0, 0x18, 0x27F, 0x1DF, 2);
    }
    return FRAME_SKIPPED();
}

/* --- ../src/mhotkey.c: melee_hotkey_handler (0x3F770) ------------------- */
void melee_hotkey_handler(struct melee_obj *a, struct melee_obj *b)
{
    struct melee_obj *o;
    unsigned short side;
    void *input;
    char f, f2;

    switch (key_last_code()) {
    case 0x1B:                          /* Esc: leave the battle              */
        MELEE_QUIT() = 1;
        melee_redraw_scene();
        key_flush();
        return;
    case 0x1FF:                         /* Print Screen                       */
        save_screenshot_pcx();
        key_flush();
        return;
    case 0x1FE:                         /* Pause                              */
        melee_show_paused();
        if (LINK_ACTIVE())
            net_send_abort();
        while (key_last_code() == 0x1FE)
            if (!net_wait_ready(1)) {
                melee_end(1);
                ABORT() = 1;
                break;
            }
        if (LINK_ACTIVE()) {
            net_send_ready();
            net_exchange_player_device(1, 1);
            melee_redraw_scene();
            key_flush();
            return;
        }
        break;
    case 0x5C:                          /* backslash: stop both ships         */
        if (LINK_ACTIVE())
            return;
        if (a)
            vec_zero(&a->vel);
        if (b)
            vec_zero(&b->vel);
        return;
    case 0x13E:                         /* F4: Lightning Mode                 */
        if (LINK_ACTIVE())
            goto flush;
        if (!LOCKSTEP_OFF()) {
            LOCKSTEP_OFF() = 1;
            melee_message_banner(1, "Lightning Mode Engaged!");
        } else {
            LOCKSTEP_OFF() = 0;
            melee_message_banner(1, "Lightning Mode Disengaged!");
        }
        delay_ticks(600);
        key_flush();
        return;
    case 0x13F:                         /* F5: isometric <-> flat view         */
        /* `../src/mhotkey.c:96-107`: entering the 3D view clears `dat_0c197a`; both
         * directions redraw, because the two views have nothing in common on the
         * screen (the image's `dat_0c197c` is 1, so a battle starts isometric) */
        if (MW_AT(VA_VIEW_3D) == 0) {
            melee_view_entering_iso();
            MW_AT(VA_VIEW_3D) = 1;
        } else {
            MW_AT(VA_VIEW_3D) = 0;
        }
        melee_redraw_scene();
        key_flush();
        return;
    case 0x140:                         /* F6: the star plane of the 3D view   */
        MW_AT(VA_GRID_ON) = (short)(MW_AT(VA_GRID_ON) == 0);
        if (MW_AT(VA_VIEW_3D)) {
            if (MW_AT(VA_GRID_ON))
                melee_grid_init();
            else
                melee_grid_clear();
            melee_redraw_scene();
        }
        key_flush();
        return;
    case 0x141:                         /* F7: 1.5x the view distance          */
        if (MW_AT(VA_VIEW_3D)) {        /* the 3D view has its own zoom        */
            key_flush();
            return;
        }
        MW_AT(VA_VIEW_SMOOTH) = (short)(MW_AT(VA_VIEW_SMOOTH) == 0);
        melee_redraw_scene();
        key_flush();
        return;
    case 0x142:                         /* F8: the whole arena                 */
        MB_AT(VA_VIEW_ALL) = (signed char)(MB_AT(VA_VIEW_ALL) == 0);
        key_flush();
        return;
    case 0x168:                         /* Alt-F5: the radar area              */
        MB_AT(VA_RADAR_ON) = (signed char)(MB_AT(VA_RADAR_ON) == 0);
        if (!MB_AT(VA_RADAR_ON))
            goto flush;
        MW_AT(VA_INVERT_ROWS) = 0;
        key_flush();
        return;
    case 0x169:                         /* Alt-F6: the inverted play area      */
        /* PORT-ONLY: the mode is not implemented, and switching it on drew every
         * frame over the previous one (see `game_main_loop`: with `dat_0c198e`
         * set, `melee_frame_step` skips the clear and repaints changed rows, and
         * the port has no such path).  The key is swallowed rather than left to
         * smear the arena. */
        key_flush();
        return;
    case 0x170:                         /* Alt-F9: a fresh ship for side 0     */
        if (LINK_ACTIVE())
            goto flush;
        while ((o = melee_object_first()) != NULL)
            melee_object_free(o);
        if (melee_fleet[0] && melee_fleet[0]->cls > 0) {
            f = (char)(melee_fleet[0]->f1c == 0);
            side = melee_fleet[0]->side;
            input = melee_fleet[0]->input;
            *melee_fleet[0] = *melee_ship_defs[melee_fleet[0]->cls - 1];
            melee_fleet[0]->f1c = (unsigned char)f;
            melee_fleet[0]->input = input;
            melee_fleet[0]->side = side;
            melee_spawn_ship(melee_fleet[0], 0);
        }
        melee_spawn_ship(melee_fleet[1], 1);
        break;
    case 0x171:                         /* Alt-F10: a fresh ship for side 1    */
        if (LINK_ACTIVE())
            goto flush;
        while ((o = melee_object_first()) != NULL)
            melee_object_free(o);
        melee_spawn_ship(melee_fleet[0], 0);
        if (melee_fleet[1] && melee_fleet[1]->cls > 0) {
            f2 = (char)(melee_fleet[1]->f1c == 0);
            input = melee_fleet[1]->input;
            side = melee_fleet[1]->side;
            *melee_fleet[1] = *melee_ship_defs[melee_fleet[1]->cls - 1];
            melee_fleet[1]->f1c = (unsigned char)f2;
            melee_fleet[1]->input = input;
            melee_fleet[1]->side = side;
            melee_spawn_ship(melee_fleet[1], 1);
        }
        melee_redraw_scene();
        key_flush();
        return;
    default:
        return;
    }
    melee_redraw_scene();
flush:
    key_flush();
}

/* --- ../src/wip/inputwip.c: melee_poll_player_input (0x2E8D0) ----------- */
short melee_poll_player_input(struct melee_ship **ships)
{
    unsigned short i;
    struct melee_ship *a, *b;
    short r;
    short k;

    r = 0;
    /* the original picks the side whose device answered last over a link; with
     * no link, side 0 goes first */
    i = 0;
    a = ships[i];
    b = ships[1 - i];
    if (NET_REMOTE() && LINK_DEVICE())
        ship_ai_scan_targets(b);
    if (a->input != NULL) {
        unsigned char (*device)(void) = (unsigned char (*)(void))a->input;

        k = (short)device();
        MELEE_KEYS() = k;
        r = k;
        a->keys = (signed char)k;
    } else {
        ship_ai_scan_targets(a);
        MELEE_KEYS() = (short)a->keys;
    }
    if (NET_REMOTE()) {
        if (!LINK_DEVICE())
            ship_ai_scan_targets(b);
        if (b->input != NULL) {
            unsigned char (*device)(void) = (unsigned char (*)(void))b->input;

            r = (short)device();
            b->keys = (signed char)r;
        }
    } else if (b->input != NULL) {
        unsigned char (*device)(void) = (unsigned char (*)(void))b->input;

        r = (short)device();
        b->keys = (signed char)r;
    } else {
        ship_ai_scan_targets(b);
    }
    return r;
}

/* --- ../src/wip/meleewip.c: game_frame_update (0x2EAA0) ----------------- */
void game_frame_update(struct melee_ship **ships)
{
    unsigned i;
    struct melee_obj *o;
    short key;
    short sel;
    short sel2;
    int j;

    key = 0;
    if (MELEE_STATE() == 1) {
        for (i = 0; i < 12; i++) {
            sprite_sets_preload_list(SPRITE_SETS() + i, 1);
            /* `../src/wip/meleewip.c:79-85`: the three sets a scaled battle uses
             * (3, 4 and 5) are rescaled to the game's scale - the body is
             * `melee_rescale_sprite_set` of game_melee_entity.c. */
            if (MELEE_SCALE() != 100
                && (SPRITE_SETS()[i] == 3 || SPRITE_SETS()[i] == 4 || SPRITE_SETS()[i] == 5))
                melee_rescale_sprite_set((int)SPRITE_SETS()[i], (int)MELEE_SCALE());
        }
    }
    if (!MELEE_PAUSED())
        sfx_prepare_list(SFX_LIST(), 5);
    if (MELEE_STATE() == 1 || MELEE_PAUSED()) {
        NEXT_FRAME() = 0;
        FRAME_SKIPPED() = 0;
        MELEE_FRAME() = 0;
        for (j = 0; j < MELEE_COUNT_A(); j++)
            sub_0508a0();
        for (j = 0; j < MELEE_COUNT_B(); j++)
            sub_050770();
        MELEE_STATE() = 2;
    } else if (LINK_ACTIVE() && MELEE_STATE() && melee_device_ptr()[0] != -1
               && melee_device_ptr()[1] != -1) {
        net_send_ready();
        net_exchange_player_device(1, 1);
    }
    if (MELEE_PAUSED()) {
        MELEE_PAUSED() = 0;
        melee_redraw_scene();
    }
    ABORT() = 0;
    MELEE_QUIT() = 0;
    while (melee_player_count(0) && melee_player_count(1) && !ABORT()) {
        if (melee_ui_frame_spent()) {
            /* PORT-ONLY: the port's own answer for a driver with no hand on the
             * keyboard - the same one the quit key gives.  A fight in which the
             * player's ship is never steered (nobody launches, nobody turns) need
             * never end, and `ui_get_event`/`game_frame_update` cannot report that
             * nobody is there.  A run that sets no budget (the game itself,
             * `--melee --loop`) never reaches this. */
            MELEE_QUIT() = 1;
            break;
        }
        loop_frames++;
        ROUND_OVER() = ABORT();
        net_melee_process_packets();
        melee_collision_pass();
        net_melee_process_packets();
        if (ABORT())
            continue;
        melee_update_world();
        net_melee_process_packets();
        if (ABORT())
            continue;
        if ((!LINK_ACTIVE() || LINK_KIND() == (char)3) && !LOCKSTEP_OFF()
            || MELEE_FRAME() % 2 == 0) {
            if (melee_frame_step(0))
                melee_force_frame_if_needed();
        }
        net_melee_process_packets();
        /* `../src/wip/meleewip.c:124` (0x2ECA8-0x2ECE5): with no link (or IPX)
         * and Lightning Mode off - the normal game - the keys of both ships are
         * read EVERY frame and `melee_frame` is not counted at all (the `||`
         * stops before `melee_frame++`); only a modem/cable link or F4's
         * Lightning Mode reads them on every other frame, the one that was not
         * drawn (the test is on the value before the increment).  The port used
         * to count the frame unconditionally and read the keys on odd frames
         * only: the computer decided on half of the frames and its keys stayed
         * held through the other half - the Herald's AI never let go of the
         * cloak key in time (its 7-frame reload ends on a frame without a read,
         * and `sub_04e8f0` takes the held key as "uncloak"), so it blinked out
         * and in every 12 frames; every AI turned, thrust and aimed at half
         * rate, and a human's keys were sampled at 12.5 Hz. */
        if (((!LINK_ACTIVE() || LINK_KIND() == (char)3) && !LOCKSTEP_OFF())
            || MELEE_FRAME()++ % 2) {
            key = melee_poll_player_input(ships);
            if (key == 0x400 || MELEE_PAUSED()) {
                MELEE_QUIT() = 0;
                break;
            }
        }
        trace_melee_frame();
        if (MELEE_QUIT() && MELEE_FRAME() % 2 == 0)
            break;
    }
    sfx_stop(-1);
    if (MELEE_QUIT() && LINK_ACTIVE())
        net_send_abort();
    ABORT() = 0;
    if (interface_is_running() && !melee_player_f8(0))
        melee_player_set_count(0, 0);
    if (MELEE_PAUSED() || !melee_player_count(0) || !melee_player_count(1)) {
        if (!MELEE_PAUSED()) {
            sel = 0x1E;
            if (LINK_ACTIVE() && NET_SWAPPED())
                melee_swap_player_state();
            MB_AT(VA_MELEE_QUIT) = 0;
            MELEE_STATE() = 0;
            if (interface_is_running()) {
                for (i = 0; i < 2; i++)
                    if (melee_player_count((int)i))
                        melee_rosters[i][melee_device_ptr()[i]][1] =
                            (unsigned char)melee_fleet[i]->crew;
            }
            melee_ship_select_screen(&sel, &sel2, (unsigned short)(melee_player_count(0) == 0));
            game_melee_starfield_free();
            sprite_sets_free_all();
            melee_device_ptr()[1] = -1;
            melee_device_ptr()[0] = -1;
        }
        while ((o = melee_object_first()) != NULL)
            melee_object_free(o);
    } else if (key == 0x400) {
        melee_redraw_scene();
        melee_end((unsigned char)((MW_AT(VA_LAST_ABORT_FLAGS) & 0x400) == 0));
    } else {
        if (LINK_ACTIVE() && NET_SWAPPED())
            melee_swap_player_state();
        key_flush();
    }
    sel = 0;                            /* keep the slots the original keeps */
    (void)sel;
}

/* --- ../src/mloop.c: game_main_loop (0x2F910) -------------------------- */
void game_main_loop(void)
{
    game_crumb("game_main_loop: the battle starts");
    int i;
    unsigned short k;
    struct melee_ship *s;

    hide_mouse_cursor();
    sfx_stop(-1);
    melee_play_battle_music();
    if (MELEE_STATE() == 0) {
        /* LEGEND.INI's PALETTE / NOMASK / SELECT, which the port has no file
         * for (P7): the defaults of `../src/mloop.c` are what a fresh game uses.
         * `../src/mloop.c:76-90` does not touch `dat_0c197e` (F7, the flat view's
         * smooth zoom): it is **1** in SC3.EXE's data and only F7 changes it
         * (`../src/mhotkey.c:122`; the net code reads it).  The port cleared it
         * here, so its flat view jumped between the 100/50/25 % ranges where the
         * game zooms smoothly (1.5 x the distance, 1250..5000, at 125000 / range). */
        MELEE_SCALE() = 100;
        MELEE_COUNT_A() = 5;
        MELEE_COUNT_B() = 1;
        /* dat_0c1206 (no frame pacing) is left as the driver set it: the port
         * has no LEGEND.INI, and a headless battle must not wait 40 ms a frame */
    }
    /* The view is the image's own choice: `dat_0c197c` is **1**, so a battle starts
     * in the isometric view (Tools/game_sim/battle.py says the same) and F5 takes it
     * to the flat one.  The port used to force the flat view here. */
    if (MW_AT(VA_VIEW_3D))
        melee_view_reset();             /* the camera's defaults + the star plane */
    read_picture_header(0);
    if (mem_total_free(0x10) < 2000000) {
        MB_AT(0x000C1200u) = 1;
        MB_AT(0x000C1201u) = 1;
    } else if (mem_total_free(0x10) < 3000000) {
        MB_AT(0x000C1200u) = 1;
    }
    if (MELEE_STATE() == 0) {
        if (LINK_ACTIVE())
            LOCKSTEP_OFF() = 0;
        /* The original seeds the generator from the clock here, so a battle is
         * never the same twice - which is why `--melee --loop` cannot be
         * repeatable unless the clock is (the trace records the seed source). */
        if (game_trace_enabled())
            game_trace_line("B 0 ticks=%d rng=%u seed_source=clock",
                            (int)get_ticks(),
                            rand_value());
        sub_061740((int)get_ticks());
        if (game_trace_enabled())
            game_trace_line("B 1 seed=%d rng=%u", (int)get_ticks(),
                            rand_value());
        trace_frame_no = 0;
        game_melee_pool_init();
    }
    if (melee_present_hook != NULL)
        melee_present_hook();
    do {
        if (MELEE_PAUSED()) {
            net_sync_control_state((char)(LINK_KIND() == (char)3 ? LINK_DEVICE() == 0 : LINK_DEVICE()));
            for (i = 0; i < 2; i++) {
                melee_fleet[i]->pre = melee_ship_defs[melee_fleet[i]->cls - 1]->pre;
                melee_spawn_ship(melee_fleet[i], (unsigned short)i);
            }
        }
        if (!MELEE_PAUSED()) {
            if (MELEE_STATE()) {
                for (k = 0; k < 2; k++) {
                    if (melee_device_ptr()[k] == -1) {
                        s = melee_launch_next_ship(k ? 2 : 1, 0);
                        if (!s)
                            goto out;
                        if (melee_fleet[k] == NULL)
                            melee_fleet[k] = s;
                        if (MELEE_STATE() == 2) {
                            if (LINK_ACTIVE())
                                net_exchange_player_device((char)(LINK_KIND() == (char)3
                                                                      ? LINK_DEVICE() == 0
                                                                      : LINK_DEVICE()), 0);
                            break;
                        }
                    }
                }
                for (k = 0; k < 2; k++)
                    if (melee_fleet[k] != NULL)
                        melee_fleet[k]->input = melee_player_inputs[k].button_state;
            } else if (melee_player_inputs[0].kind == 4 || melee_player_inputs[1].kind == 4) {
                /* a remote player's device arrives over the link, which the port
                 * does not have: the battle cannot start */
                fprintf(stderr, "melee: a remote player needs the link, which is not ported\n");
                goto out;
            }
        }
        if (!MELEE_PAUSED() && MELEE_STATE() == 0 && !melee_start_round()) {
            goto out;
        }
        melee_play_battle_music();
        melee_redraw_scene();
        game_frame_update(melee_fleet);
    } while (MELEE_PAUSED());
    while (joy_buttons(0xF0))
        ;
    mouse_wait_release();
    key_flush();
out:
    set_cursor_arrow();
}
