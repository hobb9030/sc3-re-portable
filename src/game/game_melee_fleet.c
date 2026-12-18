/* The fleet editor of HyperMelee: the fleet slots and the ship-select screen.
 *
 * The bodies are ../src's (mfleet.c, mfleet2.c, fslotnr.c) and the drafts of
 * ../src/wip (mfgrbwip.c, mfltwip.c, mshslwip.c); what changes is the names of
 * the port's own modules (the sprite and the picture cache, the widget bar and
 * the input) and the way the image's variables are reached - through the
 * pointers `melee_fleet_bind` binds, as the orbit view reads `orbit_planet`.
 *
 * The screen, in the draft's words: "*slot < 0: the player chooses - with the
 * mouse (a click on a ship or on the button), or with the cursor keys over the
 * slots (the ship under the cursor flashes; diagonal keys, Home/End/PgUp/PgDn,
 * jump across; leaving the slots returns to the button), Enter takes it, Esc or
 * the button (Exit, or Configure Hardware in the game) gives up (*slot = -1).
 * *slot 0..24: that slot is taken at once (the computer); 30: the computer of
 * the game chooses (pictures 0x30 and 0x2E/0x2F, up to 100 s or a key); other:
 * the choice of the remote player is received.  Before that, if the counts of
 * the ship classes do not add up to the fleet size the slots are refilled - with
 * the slot numbers themselves, not the classes (as in the original)."
 *
 * Port notes, each said next to the code it belongs to:
 *
 *  - `melee_edit_side` is a macro over the image's own short (0x0C169E);
 *    `melee_player`, `melee_names`, `melee_score` and `melee_device` are the
 *    battle's accessors (game_melee_battle.h) and the same image variables.
 *  - the draft's `struct ev` is `struct ui_event`, and `ev.x`/`ev.y` are its
 *    `pos.x`/`pos.y`.
 *  - `pic + 0xC` is `&pic->surf`: struct sprite's first frame.
 *  - `o->owner[0x2D]` is the ship's energy in the port's `struct melee_ship`.
 *  - the draft's `struct mship` (4 bytes, a fleet slot's ship) is
 *    `struct melee_roster_ship` over the port's `melee_rosters`.
 *  - the draft builds "Opponent" into its buffer with `sprintf(buf, fmt)` where
 *    `fmt` is the image's own string; the port copies it (`strcpy`) so no format
 *    string of the data object reaches the C library.
 */
#include "game_melee_fleet.h"

#include "game_audio.h"
#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_input.h"
#include "game_melee.h"
#include "game_menubar.h"
#include "game_piccache.h"
#include "game_sprite.h"
#include "game_video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the image's variables ----------------------------------------------- */
#define VA_MELEE_EDIT_SIDE    0x000C169Eu
#define VA_CATALOGUE_HILITE   0x000E5FE6u
#define VA_FLASH_TIMER        0x000C198Cu

/* The strings of the fleet screen, at the addresses the original's code reads
 * (../src/mfleet.h names them dat_0a9080, dat_0a9090, ...). */
#define VA_STR_UPGRADED       0x000A908Cu   /* " U"                    */
#define VA_STR_EMPTY          0x000A9090u   /* ""                      */
#define VA_STR_CREW           0x000A9094u   /* "%2d%s"                 */
#define VA_STR_EXIT           0x000A9104u   /* "Exit"                  */
#define VA_STR_OPPONENT       0x000A910Cu   /* "Opponent"              */
#define VA_STR_CONFIG         0x000A90F0u   /* "Configure Hardware"    */
#define VA_STR_REMOTE         0x000A9118u   /* "Remote selecting ship" */

/* The battle's accessors, under the names ../src uses, so a ported body reads
 * the way the draft reads. */
#define melee_player melee_player_ptr()
#define melee_names melee_names_ptr()
#define melee_score melee_score_ptr()
#define melee_device melee_device_ptr()
#define melee_catalogue_hilite (*melee_catalogue_hilite_ptr())

static char *fleet_str(uint32_t va)
{
    return (char *)MELEE_AT(va);
}

const melee_point *melee_slot_pos;
const struct melee_class_info *melee_class_info;

int melee_fleet_bind(const struct sc3_data *exe_image)
{
    const void *pos;
    const void *classes;

    melee_slot_pos = NULL;
    melee_class_info = NULL;
    if (exe_image == NULL)
        return -1;
    pos = sc3_data_at_n(exe_image, SC3_FLEET_SLOT_POS_VA, SC3_FLEET_SLOTS * 4);
    classes = sc3_data_at_n(exe_image, SC3_FLEET_CLASS_VA,
                            MELEE_CLASSES * SC3_FLEET_CLASS_RECORD);
    if (pos == NULL || classes == NULL)
        return -1;
    melee_slot_pos = (const melee_point *)pos;
    melee_class_info = (const struct melee_class_info *)classes;
    return 0;
}

int melee_fleet_is_bound(void)
{
    return melee_slot_pos != NULL && melee_class_info != NULL;
}

short *melee_catalogue_hilite_ptr(void)
{
    return &MW(VA_CATALOGUE_HILITE);
}

unsigned short *melee_edit_side_ptr(void)
{
    return &MWS(VA_MELEE_EDIT_SIDE);
}

short *melee_flash_timer_ptr(void)
{
    return &MW(VA_FLASH_TIMER);
}

/* --- ../src/mfleet.c: the side being edited ------------------------------ */
int fleet_get_current_side(void)
{
    return melee_edit_side;
}

/* --- ../src/mfleet2.c ---------------------------------------------------- */

/* 0x38C70: the ship of a slot flashes through the flashing colours (15, then
 * 17, 19 ... up to 0x1D) - 5 ticks a colour - and ends painted in colour 0: its
 * silhouette is black, the ship has left its slot.  This is how the player sees
 * that the ship they picked is gone (`fleet_ship_slot_grab`, the ship-select
 * screen's choice), and the picture stays on the screen while the take-off sound
 * plays (`melee_launch_next_ship`).
 *
 * PORT-ONLY: every step is presented (`game_video_present_now`).  The original
 * draws into video memory, so each colour is on the screen the moment it is
 * drawn; the port draws into the surface and the window shows it only at the
 * next pumped frame - and after a pick by the keyboard nothing pumps before the
 * launch, so the flash and the black silhouette were never shown: the window kept
 * the ship in its slot through the take-off sound and went straight to the
 * battle (play test, "the ship's sprite should disappear when it is chosen"). */
void fleet_slot_flash(unsigned short slot)
{
    unsigned short cls;
    int f;

    cls = (unsigned short)melee_names[melee_edit_side][slot];
    f = 0xF;
    for (;;) {
        fleet_draw_ship_slot(1, (short)f, cls, slot);
        game_video_present_now();
        delay_ticks(5);
        if (f == 0)
            break;
        if (f < 0x1D)
            f += 2;
        else
            f = 0;
    }
}

/* 0x38Dxx: every ship of the side being edited, in its slot. */
void fleet_slots_redraw_all(void)
{
    short i;
    short c;

    draw_begin();
    for (i = 0; i < 25; i++) {
        c = melee_names[melee_edit_side][i];
        if (c >= 0)
            fleet_draw_ship_slot(0, -1, (unsigned short)c, (unsigned short)i);
    }
    draw_end();
}

/* --- wip/mfltwip.c: a ship of the fleet, drawn into its slot -------------
 * The class's picture (its catalogue sprite) is scaled to 0x32/100 at the
 * slot's position; a class whose sprite is 0x00080000 gets a second picture
 * over it (0x00080088).  With the game running (the interface's battles) the
 * ship's crew from the roster is written over it, "%2d%s" with " U" when the
 * hull is upgraded.  (`k = cls * 0x16` of the draft is the byte offset into the
 * image's catalogue; the port's `melee_class_info` is the array itself.) */
void fleet_draw_ship_slot(char redraw, short flash, unsigned short cls, unsigned short slot)
{
    struct melee_roster_ship *s;
    int x;
    int y;
    char buf[16];
    struct sprite *pic;

    if (redraw)
        draw_begin();
    x = melee_slot_pos[slot].x;
    y = melee_slot_pos[slot].y;
    pic = get_cached_picture(melee_class_info[cls].sprite, 1);
    melee_blit_sprite_scaled(flash, &pic->surf, x, y, 0x32, 100);
    if (melee_class_info[cls].sprite == 0x80000) {
        pic = get_cached_picture(0x80088, 1);
        melee_blit_sprite_scaled(flash, &pic->surf, x, y, 0x32, 100);
    }
    if (interface_is_running()
        && (s = (struct melee_roster_ship *)melee_rosters[melee_edit_side][slot]) != NULL) {
        sprintf(buf, fleet_str(VA_STR_CREW), s->crew,
                s->upgraded ? fleet_str(VA_STR_UPGRADED) : fleet_str(VA_STR_EMPTY));
        load_font(2);
        draw_text_shadowed(flash == 0 ? 0 : 0xF, x + 0xF, y + 0x1D, (unsigned char *)buf);
    }
    if (redraw)
        draw_end();
}

/* --- wip/mfgrbwip.c: taking the ship of a slot (0x38E80) -----------------
 * `slot < 0`: the nearest slot of the side being edited whose picture holds
 * (x, y) - it flashes, and with `remove` its ship leaves the fleet (the last
 * ship takes the slot) and the side's score loses the class's cost.  `slot >=
 * 0`: that slot is taken at once - the mouse is moved there and the ship is
 * drawn fading (13 steps of 10 ticks).  The result is the slot, or -1.
 *
 * The remove branch of the slot >= 0 case takes the cost of *class 10* off the
 * score, whatever the class in the slot is: the original's `t` is both the
 * fading loop's step and the index it subtracts, and the draft kept it (as the
 * port does); the slot < 0 case uses the class it removed, as the original. */
short fleet_ship_slot_grab(short x, short y, short slot, short remove, short shift)
{
    unsigned best;
    int t;
    unsigned d;
    int dy;
    struct sprite *p;
    short cls, i, k, ns = 0;
    int dx;

    if (slot < 0) {
        best = 640000;
        for (i = 0; i < 25; i++) {
            if (melee_names[melee_edit_side][i] >= 0) {
                dx = abs(melee_slot_pos[i].x - x);
                dy = abs(melee_slot_pos[i].y - y);
                d = (unsigned)(dx * dx + dy * dy);
                if (d < best) {
                    best = d;
                    ns = i;
                }
            }
        }
        cls = melee_names[melee_edit_side][ns];
        p = get_cached_picture(melee_class_info[cls].sprite, 1);
        x -= (short)(melee_slot_pos[ns].x - p->surf.w / 4);
        y -= (short)(melee_slot_pos[ns].y - p->surf.h / 4);
        if (x >= 0 && x * 2 <= p->surf.w && y >= 0 && y * 2 <= p->surf.h) {
            if (remove)
                play_sfx(0xF1F, 1, NULL);
            fleet_slot_flash((unsigned short)ns);
            if (shift)
                fleet_slot_flash((unsigned short)(melee_player[melee_edit_side][0] - 1));
            if (remove) {
                melee_player[melee_edit_side][1 + cls]--;
                melee_player[melee_edit_side][0]--;
                melee_score[melee_edit_side] -= melee_class_info[cls].cost;
                melee_names[melee_edit_side][ns] =
                    melee_names[melee_edit_side][melee_player[melee_edit_side][0]];
                if (interface_is_running()) {
                    melee_rosters[melee_edit_side][ns] =
                        melee_rosters[melee_edit_side][melee_player[melee_edit_side][0]];
                    melee_rosters[melee_edit_side][melee_player[melee_edit_side][0]] = NULL;
                }
                melee_names[melee_edit_side][melee_player[melee_edit_side][0]] = -1;
                if (shift) {
                    draw_begin();
                    set_clip_rect(0, 0, 0x255, 0x1DF);
                    set_color(0);
                    fill_rect(2, 0, 0, 0x255, 0x1DF);
                    game_melee_draw_starfield(0x19);
                    fleet_slots_redraw_all();
                    reset_clip_rect();
                    draw_end();
                }
            }
            return ns;
        }
    } else {
        ns = melee_names[melee_edit_side][slot];
        t = 10;
        mouse_warp(melee_slot_pos[slot].x, melee_slot_pos[slot].y);
        /* PORT-ONLY: each step of the fade is presented, see fleet_slot_flash.
         * This branch is the computer's choice (`melee_launch_next_ship` passes
         * its random slot): the ship-select screen is drawn and the chosen ship
         * fades out of its slot (0x391A1-0x391D4: colours 0x12 down to 0, 10
         * ticks each), and nothing of it pumps a frame - so the player never saw
         * which ship the computer took, only heard the take-off sound (play
         * test: "the next ship is chosen without showing the panel").  The first
         * present shows the whole screen, the last one the empty slot, which
         * then stays up through the take-off sound like the original's. */
        for (k = 0x12; k >= 0; k--) {
            fleet_draw_ship_slot(1, k, (unsigned short)ns, (unsigned short)slot);
            game_video_present_now();
            delay_ticks(t);
        }
        if (remove) {
            melee_player[melee_edit_side][1 + ns]--;
            melee_player[melee_edit_side][0]--;
            melee_score[melee_edit_side] -= melee_class_info[t].cost;
            melee_names[melee_edit_side][slot] =
                melee_names[melee_edit_side][melee_player[melee_edit_side][0]];
            if (interface_is_running()) {
                melee_rosters[melee_edit_side][ns] =
                    melee_rosters[melee_edit_side][melee_player[melee_edit_side][0]];
                melee_rosters[melee_edit_side][melee_player[melee_edit_side][0]] = NULL;
            }
            melee_names[melee_edit_side][melee_player[melee_edit_side][0]] = -1;
        }
        return slot;
    }
    return -1;
}

/* --- ../src/fslotnr.c: the nearest slot in a direction (0x3A000) ---------
 * A slot whose name is set, not the skipped one, on the far side of (x, y) in
 * each of the two directions (dx: +1 right, -1 left; dy: +1 down, -1 up); the
 * distance doubles an axis that is constrained.  -1 when the fleet has no ships
 * or nothing lies that way. */
short fleet_slot_find_nearest(short skip, short x, short y, short dx, short dy)
{
    short i;
    short found;
    short ay;
    short ax;
    unsigned best;
    unsigned d;

    if (melee_player[melee_edit_side][0] != 0) {
        found = -1;
        best = 0x9BB42;
        for (i = 0; i < 25; i++) {
            if (i == skip)
                continue;
            if (melee_names[melee_edit_side][i] < 0)
                continue;
            if (dx != 0) {
                if (dx > 0) {
                    if (x >= melee_slot_pos[i].x)
                        continue;
                } else if (x <= melee_slot_pos[i].x)
                    continue;
                ax = (short)(abs(x - melee_slot_pos[i].x) * 2);
            } else
                ax = (short)abs(x - melee_slot_pos[i].x);
            if (dy != 0) {
                if (dy > 0) {
                    if (y >= melee_slot_pos[i].y)
                        continue;
                } else if (y <= melee_slot_pos[i].y)
                    continue;
                ay = (short)(abs(y - melee_slot_pos[i].y) * 2);
            } else
                ay = (short)abs(y - melee_slot_pos[i].y);
            d = (unsigned)(ax * ax + ay * ay);
            if (d < best) {
                found = i;
                best = d;
            }
        }
        return found;
    }
    return -1;
}

/* --- wip/mshslwip.c: the ship-select screen (0x3BDA0) -------------------- */
short net_recv_msg(void);           /* netplay: no link in the port           */

char melee_ship_select_screen(short *slot, short *done, unsigned short side)
{
    char buf[32];
    struct ui_event ev;
    struct melee_obj *ships[2];
    struct melee_obj *o;
    /* The original leaves all of these to whatever its stack held; the port
     * starts them at 0 so a /W4 build stays clean - no path reads one before
     * the screen's own set-up wrote it (the set-up runs unless *slot is 30 and
     * the interface is running, and that path never enters the event loop). */
    short i = 0, c, sel = -1, prev = -1, cur = -1, on_slots = 0, flash = 0, cx = 0, cy = 0;
    short old, old2, old3;
    short mx = 0, my = 0;
    unsigned short sum, n;
    int t = 0;

    clear_screen(0);
    ui_tooltip_reset();
    if (*slot != 30 || !interface_is_running()) {
        set_draw_origin(0, 0);
        *melee_flash_timer_ptr() = 10000;
        if (melee_device[0] == -1 && melee_device[1] == -1)
            game_melee_starfield_init();
        game_melee_draw_starfield(0x19);
        draw_sprite(get_cached_picture(5, 1));
        ui_button_bar[ui_button_count].x = 0x259;
        ui_button_bar[ui_button_count].y = 0x1B9;
        ui_button_bar[ui_button_count].w = 0x24;
        ui_button_bar[ui_button_count].h = 0x24;
        ui_button_bar[ui_button_count].color = 7;
        ui_button_bar[ui_button_count].hi = 0xF;
        ui_button_bar[ui_button_count].lo = 0x4D;
        ui_button_bar[ui_button_count].enabled = 1;
        ui_button_bar[ui_button_count].label = fleet_str(VA_STR_EMPTY);
        ui_button_bar[ui_button_count].tooltip =
            fleet_str(interface_is_running() ? VA_STR_CONFIG : VA_STR_EXIT);
        if (*slot < 0)
            for (i = (short)ui_button_count; i <= (short)ui_button_count; i++)
                ui_widget_draw(i, 0x1E);
        else
            for (i = (short)ui_button_count; i <= (short)ui_button_count; i++)
                ui_widget_draw(i, i == (short)ui_button_count ? 0xC : 0x1E);
        load_font(2);
        melee_get_player_ships(&ships[0], &ships[1]);
        if (*slot != 30) {
            t = 1 - side;
            o = ships[t];
            if (o != NULL && o->owner->energy) {
                /* the draft writes "Opponent" into the buffer with sprintf and
                 * then measures it; the port copies the image's own string */
                strcpy(buf, fleet_str(VA_STR_OPPONENT));
                mx = (short)((0x29 - text_width((unsigned char *)buf)) / 2 + 599);
                my = (short)(0xDE - cursor_h);
                my--;
                set_text_pos(mx + 1, my + 1);
                set_text_colors(0xD5, -1);
                draw_text((unsigned char *)buf);
                set_text_pos(mx, my);
                set_text_colors(0x1E, -1);
                draw_text((unsigned char *)buf);
                set_draw_origin(0x259, 0xDE);
                draw_sprite(get_cached_picture(0x31, 1));
                set_draw_origin(0x25A, 0xDF);
                draw_sprite(get_cached_picture(
                    melee_class_info[melee_names[t][melee_device[t]]].icon, 1));
            }
            set_draw_origin(0, 0);
        }
        if (*slot < 0) {
            sel = -1;
            prev = -1;
            melee_catalogue_hilite = -1;
        } else {
            sel = -1;
            prev = (short)ui_button_count;
            melee_catalogue_hilite = (short)ui_button_count;
        }
        melee_edit_side = side;
        sum = 0;
        for (c = 0; c < 27; c++)
            sum = (unsigned short)(sum + melee_player[side][1 + c]);
        if (sum != (unsigned short)melee_player[side][0]) {
            /* the counts do not add up to the fleet size: the slots are
             * refilled with the slot numbers themselves (the original's own
             * repair, and the reason `melee_names` holds a *slot* there) */
            for (i = 0; i < 25; i++)
                melee_names[side][i] = -1;
            n = 0;
            for (c = 0; c < 27; c++)
                for (my = 0; my < melee_player[side][1 + c]; my++) {
                    if (n == 25) {
                        if (*slot < 0)
                            return 0;
                        /* the dead load of the original: the loop counter is
                         * reloaded and the class loop ended before the break */
                        my = melee_player[side][1 + c];
                        c = 27;
                        break;
                    }
                    melee_names[side][n] = n;
                    n++;
                }
        }
        if (interface_is_running()) {
            push_draw_origin(ui_button_bar[ui_button_count].x + 1,
                             ui_button_bar[ui_button_count].y + 1);
            draw_picture_id(0x2D);
            pop_draw_origin();
        }
        fleet_slots_redraw_all();
        if (*slot < 0) {
            cx = melee_slot_pos[0].x;
            on_slots = 1;
            cur = 0;
            cy = melee_slot_pos[0].y;
            flash = 0;
            t = get_ticks();
        } else {
            on_slots = 0;
            cur = -1;
        }
    }
    set_cursor_arrow();
    ui_tooltip_reset();
    if (*slot < 0) {
        melee_play_battle_music();
        do {
            sel = -1;
            if (melee_ui_frame_spent()) {
                /* PORT-ONLY: a headless driver has no hand to press Esc, and this
                 * loop's only exits are Esc, a click and the "done" of a launch.
                 * Leaving it the way Esc does answers `slot = -1`, which
                 * `melee_launch_next_ship` reads as "this player launched
                 * nothing". */
                sel = (short)ui_button_count;
                break;
            }
            ui_get_event(0x7FFF, &ev);
            if (getenv("SC3_PROGRESS") != NULL) {
                static int trace_n;
                if (trace_n++ < 30)
                    fprintf(stderr, "  fleet screen: ev type %d key %d at %d,%d (slot %d)\n",
                            (int)ev.type, (int)ev.key, (int)ev.pos.x, (int)ev.pos.y, (int)*slot);
            }
            switch (ev.type) {
            case 1:
                switch (ev.key) {
                case 0x1FF:
                    save_screenshot_pcx();
                    break;
                case 0x1B:
                    sel = (short)ui_button_count;
                    break;
                case 0xD:
                    if (on_slots) {
                        sel = (short)(ui_button_count + 1);
                        mx = melee_slot_pos[cur].x;
                        my = melee_slot_pos[cur].y;
                    } else
                        sel = melee_catalogue_hilite;
                    break;
                case 0x148:
                case 0x150:
                    if (on_slots) {
                        old = cur;
                        cur = fleet_slot_find_nearest(old, cx,
                                                      (short)((ev.key == 0x148 ? -0x28 : 0x28)
                                                              + melee_slot_pos[old].y),
                                                      0, (short)(ev.key == 0x148 ? -1 : 1));
                        if (cur < 0) {
                            cur = fleet_slot_find_nearest(old, melee_slot_pos[old].x,
                                                          (short)(ev.key == 0x148 ? 0x1DF : 0), 0,
                                                          (short)(ev.key == 0x148 ? -1 : 1));
                            if (cur < 0)
                                cur = old;
                        }
                        cx = (short)((melee_slot_pos[cur].x + melee_slot_pos[old].x) / 2);
                        cy = (short)((melee_slot_pos[cur].y + melee_slot_pos[old].y) / 2);
                        if (flash) {
                            flash = 0;
                            fleet_draw_ship_slot(1, -1,
                                                 (unsigned short)melee_names[melee_edit_side][old],
                                                 (unsigned short)old);
                        }
                    } else if (ev.key == 0x148) {
                        if (--melee_catalogue_hilite < (short)ui_button_count)
                            melee_catalogue_hilite = (short)ui_button_count;
                    } else if (ev.key == 0x150) {
                        if (++melee_catalogue_hilite > (short)ui_button_count)
                            melee_catalogue_hilite = (short)ui_button_count;
                    }
                    break;
                case 0x14B:
                case 0x14D:
                    if (!on_slots) {
                        cur = fleet_slot_find_nearest(
                            -1, (short)(ev.key == 0x14D ? 0 : ui_button_bar[ui_button_count].x),
                            (short)(ui_button_bar[ui_button_count].h / 2
                                    + ui_button_bar[ui_button_count].y),
                            0, 0);
                        if (cur >= 0) {
                            cx = melee_slot_pos[cur].x;
                            cy = melee_slot_pos[cur].y;
                            ui_tooltip_erase();
                            on_slots = 1;
                            t = -1;
                            flash = 0;
                            ui_widget_draw_label((short)ui_button_count, 0x1E);
                            ui_tooltip_set_hover();
                        }
                    } else {
                        old2 = cur;
                        cur = fleet_slot_find_nearest(old2, melee_slot_pos[old2].x, cy,
                                                      (short)(ev.key == 0x14D ? 1 : -1), 0);
                        if (cur < 0) {
                            if (flash)
                                fleet_draw_ship_slot(1, -1,
                                                     (unsigned short)melee_names[melee_edit_side][old2],
                                                     (unsigned short)old2);
                            ui_tooltip_erase();
                            ui_widget_draw_label((short)ui_button_count, 0xC);
                            on_slots = 0;
                            cur = -1;
                            flash = 0;
                            melee_catalogue_hilite = (short)ui_button_count;
                            ui_tooltip_set_hover();
                        } else {
                            cx = (short)((melee_slot_pos[cur].x + melee_slot_pos[old2].x) / 2);
                            cy = (short)((melee_slot_pos[cur].y + melee_slot_pos[old2].y) / 2);
                            if (flash) {
                                flash = 0;
                                fleet_draw_ship_slot(1, -1,
                                                     (unsigned short)melee_names[melee_edit_side][old2],
                                                     (unsigned short)old2);
                            }
                        }
                    }
                    break;
                case 0x147:
                case 0x149:
                case 0x14F:
                case 0x151:
                    if (!on_slots) {
                        cur = fleet_slot_find_nearest(
                            -1,
                            (short)(ev.key == 0x149 || ev.key == 0x151
                                        ? 0
                                        : ui_button_bar[ui_button_count].x),
                            (short)((ev.key == 0x147 || ev.key == 0x149
                                         ? -ui_button_bar[ui_button_count].h
                                         : ui_button_bar[ui_button_count].h * 3)
                                    / 2 + ui_button_bar[ui_button_count].y),
                            0, 0);
                        if (cur >= 0) {
                            cx = melee_slot_pos[cur].x;
                            cy = melee_slot_pos[cur].y;
                            ui_tooltip_erase();
                            on_slots = 1;
                            flash = 0;
                            ui_widget_draw_label((short)ui_button_count, 0x1E);
                            ui_tooltip_set_hover();
                            t = -1;
                        }
                    } else {
                        old3 = cur;
                        cur = fleet_slot_find_nearest(old3, melee_slot_pos[old3].x, melee_slot_pos[old3].y,
                                                      (short)(ev.key == 0x149 || ev.key == 0x151 ? 1 : -1),
                                                      (short)(ev.key == 0x14F || ev.key == 0x151 ? 1 : -1));
                        if (cur < 0) {
                            cur = fleet_slot_find_nearest(
                                old3,
                                (short)(ev.key == 0x14F || ev.key == 0x147
                                            ? melee_slot_pos[old3].x + 0x90
                                            : melee_slot_pos[old3].x - 0x90),
                                (short)(ev.key == 0x14F || ev.key == 0x151
                                            ? melee_slot_pos[old3].y - 400
                                            : melee_slot_pos[old3].y + 400),
                                (short)(ev.key == 0x149 || ev.key == 0x151 ? 1 : -1),
                                (short)(ev.key == 0x14F || ev.key == 0x151 ? 1 : -1));
                            if (cur < 0)
                                cur = old3;
                        }
                        if (cur == old3) {
                            if (flash)
                                fleet_draw_ship_slot(1, -1,
                                                     (unsigned short)melee_names[melee_edit_side][old3],
                                                     (unsigned short)old3);
                            ui_tooltip_erase();
                            ui_widget_draw_label((short)ui_button_count, 0xC);
                            ui_tooltip_set_hover();
                            on_slots = 0;
                            cur = -1;
                            flash = 0;
                            melee_catalogue_hilite = (short)ui_button_count;
                        } else {
                            cx = (short)((melee_slot_pos[cur].x + melee_slot_pos[old3].x) / 2);
                            cy = (short)((melee_slot_pos[cur].y + melee_slot_pos[old3].y) / 2);
                            if (flash) {
                                flash = 0;
                                fleet_draw_ship_slot(1, -1,
                                                     (unsigned short)melee_names[melee_edit_side][old3],
                                                     (unsigned short)old3);
                            }
                        }
                    }
                    break;
                }
                break;
            case 2:
                mx = ev.pos.x;
                my = ev.pos.y;
                tooltip_hover = -1;
                for (i = (short)ui_button_count; i <= (short)ui_button_count; i++)
                    if (mx >= ui_button_bar[i].x && mx <= ui_button_bar[i].x + ui_button_bar[i].w &&
                        my >= ui_button_bar[i].y && my <= ui_button_bar[i].y + ui_button_bar[i].h) {
                        tooltip_hover = i;
                        break;
                    }
                ui_tooltip_set_hover();
                break;
            case 4:
                mx = ev.pos.x;
                my = ev.pos.y;
                for (i = (short)ui_button_count; i <= (short)ui_button_count; i++)
                    if (mx >= ui_button_bar[i].x && mx <= ui_button_bar[i].x + ui_button_bar[i].w &&
                        my >= ui_button_bar[i].y && my <= ui_button_bar[i].y + ui_button_bar[i].h) {
                        sel = i;
                        break;
                    }
                if (mx < 0x256)
                    sel = (short)(ui_button_count + 1);
                break;
            }
            ui_tooltip_draw();
            if (sel >= 0) {
                ui_tooltip_erase();
                if (sel > ui_button_count) {
                    *slot = fleet_ship_slot_grab(mx, my, *slot, 0, 0);
                    if (*slot >= 0)
                        *done = 1;
                } else if (ui_button_bar[sel].enabled) {
                    ui_widget_highlight(sel, prev);
                    melee_catalogue_hilite = sel;
                    prev = sel;
                    if (!ui_widget_run_button(sel, NULL, (char)(ev.type == 4)))
                        sel = -1;
                    *done = 1;
                }
            } else if (melee_catalogue_hilite != prev) {
                ui_tooltip_erase();
                ui_widget_highlight(melee_catalogue_hilite, prev);
                prev = melee_catalogue_hilite;
            } else if (on_slots && get_ticks() >= t + (flash ? 0x19 : 100)) {
                fleet_draw_ship_slot(1, (short)(flash ? -1 : 0x12),
                                     (unsigned short)melee_names[melee_edit_side][cur],
                                     (unsigned short)cur);
                flash = (short)!flash;
                t = get_ticks();
            }
        } while (sel != (short)ui_button_count && !*done);
    } else {
        if (*slot < 25) {
            *slot = fleet_ship_slot_grab(mx, my, *slot, 0, 0);
            if (*slot < 0)
                goto end;
        } else if (*slot == 30) {
            if (!interface_is_running()) {
                draw_begin();
                push_draw_origin(0xBF, 0x90);
                draw_picture_id(0x30);
                pop_draw_origin();
                push_draw_origin(0xAC, 0x63);
                draw_picture_id((melee_edit_side != 0) + 0x2E);
                pop_draw_origin();
                draw_end();
                t = get_ticks();
                while (get_ticks() < t + 10000 && !poll_event())
                    ;
                mouse_wait_release();
                poll_input_event();
            }
        } else {
            draw_begin();
            melee_message_banner(1, fleet_str(VA_STR_REMOTE));
            draw_end();
            *slot = net_recv_msg();
            if (*slot >= 0 && *slot < 25 && melee_names[melee_edit_side][*slot] >= 0) {
                draw_begin();
                set_clip_rect(0, 0, 0x255, 0x1DF);
                set_color(0);
                fill_rect(2, 0, 0, 0x255, 0x1DF);
                game_melee_draw_starfield(0x19);
                fleet_slots_redraw_all();
                reset_clip_rect();
                draw_end();
                *slot = fleet_ship_slot_grab(mx, my, *slot, 0, 0);
            }
        }
        *done = 1;
    }
end:
    if ((melee_device[0] != -1 || melee_device[1] != -1) && (*slot != 30 || !interface_is_running()))
        mouse_wait_release();
    hide_mouse_cursor();
    if (sel == (short)ui_button_count)
        *slot = -1;
    ui_tooltip_erase();
    return (char)*done;
}
