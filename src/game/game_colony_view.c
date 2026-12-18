/* The colony screen - see game_colony_view.h. */
#include "game_colony_view.h"

#include "game_colony.h"
#include "game_draw.h"
#include "game_font.h"
#include "game_iface.h"     /* interface_set_mode, SC3_EV_* */
#include "game_uishade.h"
#include "game_hooks.h"
#include "game_objects.h"
#include "game_piccache.h"
#include "game_sprite.h"
#include "game_video.h"
#include "game_world.h"

#include <string.h>

/* --- the tables of the image -------------------------------------------- */
static struct widget1 *buttons;         /* 0x0B09BC */
static struct widget2 *w2a;             /* 0x0B0A54 */
static struct widget2 *w2b;             /* 0x0B0B08 */
static struct widget4 *bars;            /* 0x0B0B64 */
static struct widget3 *sliders;         /* 0x0B0C60 */
static const unsigned char *slider_actions;    /* 0x0B03C0 */
static const unsigned *build_none;      /* 0x0B03C8 */
static const unsigned *store_none;      /* 0x0B03D8 */
static const int *facility_sliders;     /* 0x0B0184 */
static const struct cv_facility *kind_tables[4];
static const signed char *count_objects;        /* 0x0B0988: 3 object ids */

int colony_view_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    buttons = (struct widget1 *)sc3_data_at_n(data, SC3_CV_BUTTONS_VA, 5 * 0x1E);
    w2a = (struct widget2 *)sc3_data_at_n(data, SC3_CV_W2A_VA, 6 * 0x1E);
    w2b = (struct widget2 *)sc3_data_at_n(data, SC3_CV_W2B_VA, 3 * 0x1E);
    bars = (struct widget4 *)sc3_data_at_n(data, SC3_CV_BARS_VA, SC3_CV_BAR_COUNT * 0x2A);
    sliders = (struct widget3 *)sc3_data_at_n(data, SC3_CV_SLIDERS_VA,
                                             SC3_CV_SLIDER_COUNT * 0x26);
    slider_actions = (const unsigned char *)sc3_data_at_n(data, SC3_CV_SLIDER_ACTIONS_VA, 7);
    build_none = (const unsigned *)sc3_data_at_n(data, SC3_CV_BUILD_NONE_VA, 4 * sizeof(unsigned));
    store_none = (const unsigned *)sc3_data_at_n(data, SC3_CV_STORE_NONE_VA, 4 * sizeof(unsigned));
    facility_sliders = (const int *)sc3_data_at_n(data, SC3_CV_FAC_SLIDERS_VA,
                                                  SC3_CV_FACILITY_COUNT * sizeof(int));
    count_objects = (const signed char *)sc3_data_at_n(data, SC3_CV_COUNT_OBJECTS_VA, 3);
    kind_tables[0] = (const struct cv_facility *)sc3_data_at_n(data, SC3_CV_KIND0_VA,
                                                              SC3_CV_FACILITY_COUNT * 0x1E);
    kind_tables[1] = (const struct cv_facility *)sc3_data_at_n(data, SC3_CV_KIND1_VA,
                                                              SC3_CV_FACILITY_COUNT * 0x1E);
    kind_tables[2] = (const struct cv_facility *)sc3_data_at_n(data, SC3_CV_KIND2_VA,
                                                              SC3_CV_FACILITY_COUNT * 0x1E);
    kind_tables[3] = (const struct cv_facility *)sc3_data_at_n(data, SC3_CV_KIND3_VA,
                                                              SC3_CV_FACILITY_COUNT * 0x1E);
    if (buttons == NULL || w2a == NULL || w2b == NULL || bars == NULL || sliders == NULL
            || slider_actions == NULL || build_none == NULL || store_none == NULL
            || facility_sliders == NULL || kind_tables[0] == NULL || kind_tables[1] == NULL
            || kind_tables[2] == NULL || kind_tables[3] == NULL) {
        buttons = NULL;
        return -1;
    }
    return 0;
}

int colony_view_world_ready(void)
{
    return buttons != NULL;
}

/* --- the state of the view (0xE2xxx / 0x0B00xx in the image) ------------- */
static struct colony *view_colony;       /* 0x0B0018 */
static struct sv_facility_local {
    unsigned pic, pic2;
    char pad8[0x16];
} facilities[SC3_CV_FACILITY_COUNT];      /* 0x0B0258: the working copy */
static struct sprite icon_sprites[SC3_CV_FACILITY_COUNT];   /* 0xE1F00 */
static struct sprite number_saves[SC3_CV_SLIDER_COUNT];
static char dirty;                       /* colony_view_dirty */

void colony_view_set_colony(struct colony *c)
{
    view_colony = c;
}

static struct colony *view(void)
{
    return view_colony;
}

int colony_view_slider_action(int i)
{
    if (slider_actions == NULL || i < 0 || i >= SC3_CV_SLIDER_COUNT)
        return -1;
    return slider_actions[i];
}

int colony_view_slider_value(int i)
{
    return slider_get_value(i);
}

int colony_view_background(int planet)
{
    return planet % 21 + 0x2CB0000;
}

/* --- ../src/colview2.c: colony_update_facility_icon --------------------- */
/* the icon of facility I at its level (LEVEL 1 shows the icon's first frame,
 * every level adds two), or the "not built" frame for the four that have one */
void colony_update_facility_icon(int i, unsigned char anim)
{
    struct colony *c = view();

    if (c == NULL || i < 0 || i >= SC3_CV_FACILITY_COUNT)
        return;
    if (i == 2) {
        sprite_free(&icon_sprites[i]);
        load_sprite(&icon_sprites[i], facilities[i].pic + 1);
    } else if (c->level[i] != 0 || anim) {
        sprite_free(&icon_sprites[i]);
        load_sprite(&icon_sprites[i],
                    anim + (unsigned)(c->level[i] * 2 + (int)facilities[i].pic - 1));
    } else {
        switch (i) {
        case 3:
        case 6:
        case 9:
        case 11:
            sprite_free(&icon_sprites[i]);
            load_sprite(&icon_sprites[i], facilities[i].pic);
            break;
        default:
            break;
        }
    }
}

/* --- ../src/colview2.c: colony_update_facility_slider ------------------ */
/* the red part of the facility's slider is on when it has a level (and, for the
 * industry, when something is being built) */
void colony_update_facility_slider(int i)
{
    struct colony *c = view();

    if (c == NULL || i < 0 || i >= SC3_CV_FACILITY_COUNT)
        return;
    widget3_set_flags(facility_sliders[i], 0x80,
                      (char)(c->level[i] > 0 && (i != 2 || c->building != (signed char)-1)));
}

/* --- ../src/colview2.c: colony_select_facility -------------------------- */
void colony_select_facility(unsigned i)
{
    struct colony *c = view();

    if (c == NULL)
        return;
    if ((int)i != (int)c->building) {
        colony_update_facility_icon((int)i, 0);
        switch (i) {
        case 11:
            colony_update_facility_icon(10, 0);
            break;
        case 2:
            colony_update_facility_icon(1, 0);
            break;
        default:
            break;
        }
    }
    switch ((unsigned char)c->building) {
    case 2:
        colony_update_facility_icon(2, 0);
        colony_update_facility_icon(1, 1);
        break;
    case 11:
        colony_update_facility_icon(11, 1);
        colony_update_facility_icon(10, 1);
        break;
    case 0xFF:
        break;
    default:
        colony_update_facility_icon((int)c->building, 1);
        break;
    }
    dirty = 1;
}

/* --- ../src/colview2.c: colony_load_facility_icons --------------------- */
void colony_load_facility_icons(void)
{
    struct colony *c = view();
    const struct cv_facility *set;
    int i, kind;

    if (c == NULL)
        return;
    kind = race_get_kind(c->race);
    if (kind < 0 || kind > 3)
        kind = 0;
    set = kind_tables[kind];
    for (i = 0; i < SC3_CV_FACILITY_COUNT; i++) {
        facilities[i].pic = set[i].pic;
        facilities[i].pic2 = set[i].pic2;
        icon_sprites[i] = sprite_init();
        if (i != c->building)
            colony_update_facility_icon(i, 0);
    }
    colony_select_facility((unsigned char)c->building);
    if (c->building != (signed char)-1)
        widget2_set_picture(3, facilities[(int)c->building].pic2);
    else
        widget2_set_picture(3, build_none[kind]);
}

/* --- ../src/colview.c: the counters --------------------------------------
 * The numbers of the seven sliders' labels: the colony's population, its raw and
 * material, and the three building progresses (each with the "%" of 0x0A5F18). */
void colony_draw_counters(void)
{
    struct colony *c = view();
    struct widget2 *w;
    int x, y, i;

    if (c == NULL)
        return;
    for (i = 0; i < SC3_CV_SLIDER_COUNT; i++) {
        w = widget2_ptr(i);
        if (w == NULL)
            continue;
        x = w->x2;
        y = w->y2 - 6;
        load_font(2);
        set_text_pos(x, y);
        set_text_colors(0xF, -1);
        set_text_outline_color(-1);
        if (i == 0)
            sub_015b60((int)c->pop, x, y);
        else if (i == 2)
            sub_015b60(c->material, x, y);
        else if (i == 1)
            sub_015b60(c->raw, x, y);
        else if (i == 3 && c->building != (signed char)-1) {
            x -= text_width((unsigned char *)"%");
            sub_015b60(c->progress_build / 1000, x, y);
            draw_text((unsigned char *)"%");
        } else if (i == 4) {
            x -= text_width((unsigned char *)"%");
            sub_015b60(c->progress_ship / 1000, x, y);
            draw_text((unsigned char *)"%");
        } else if (i == 5 && c->stored_object != 0) {
            x -= text_width((unsigned char *)"%");
            sub_015b60(c->progress_store / 1000, x, y);
            draw_text((unsigned char *)"%");
        }
    }
}

/* ../src/colview.c: the points of the seven sliders above them, each with the
 * small saved rectangle behind it so the number can be redrawn on its own */
void colony_update_facility_numbers(char capture)
{
    struct colony *c = view();
    int points[12];
    struct widget3 *w;
    struct sprite *s;
    int x, y, i;

    if (c == NULL)
        return;
    s = number_saves;
    colony_apportion_points(c, points);
    for (i = 0; i < SC3_CV_SLIDER_COUNT; i++) {
        w = slider_ptr(i);
        if (w == NULL)
            break;
        x = w->x2;
        y = w->y1;
        set_draw_origin(0, 0);
        if (capture) {
            sprite_free(s);
            capture_rect(s, x, y - 10, x + 0x12, y - 2);
        }
        draw_sprite(s);
        load_font(2);
        set_text_pos(x, y - 10);
        set_text_colors(0xF, -1);
        set_text_outline_color(-1);
        sub_015b40(points[slider_actions[i]]);
        s++;
    }
}

/* --- ../src/colview2.c: colony_update_sliders -------------------------- */
/* the six bars: population over its cost, the raw and the material over theirs,
 * and the three progresses */
void colony_update_sliders(void)
{
    struct colony *c = view();
    int cost, v;

    if (c == NULL)
        return;
    cost = build_action_cost(0, c->level[0]);
    cost = cost < 1 ? 1 : cost;
    v = c->pop * 100 / cost;
    bar_set_value(0, v < 1 ? 1 : v);
    build_action_cost(4, c->level[4]);
    v = c->raw / 1000;
    if (v < 1)
        v = 1;
    bar_set_value(1, v);
    cost = build_action_cost(7, c->level[7]) / 100;
    cost = cost < 1 ? 1 : cost;
    v = c->material / cost;
    if (v < 1)
        v = 1;
    bar_set_value(2, v);
    bar_set_value(3, c->progress_build / 1000);
    bar_set_value(4, c->progress_ship / 1000);
    bar_set_value(5, c->progress_store / 1000);
    set_draw_origin(0, 0);
    if (c->stored_object == (signed char)-1)
        widget2_set_picture(5, store_none[race_get_kind(c->race)]);
    gui_draw_all();
    colony_draw_counters();
}

/* --- ../src/colview2.c: colony_view_open / close ----------------------- */
void colony_view_open(void)
{
    struct colony *c = view();
    int i;

    if (c == NULL || buttons == NULL)
        return;
    for (i = 0; i < SC3_CV_SLIDER_COUNT; i++)
        number_saves[i] = sprite_init();
    widget1_add_n(buttons, 5);
    widget1_set_flags(0, 2, (char)!system_is_navigable());
    widget3_add_n(sliders, SC3_CV_SLIDER_COUNT);
    for (i = 0; i < SC3_CV_SLIDER_COUNT; i++) {
        slider_set_value(i, c->prio[slider_actions[i]]);
        widget3_set_flags(i, 0x80, (char)(c->level[slider_actions[i]] > 0
                                          && (i != 0 || c->building != (signed char)-1)));
    }
    widget4_add_n(bars, SC3_CV_BAR_COUNT);
    widget2_add_n(w2a, 6);
    widget2_add_n(w2b, 3);
    widget2_set_picture(0, (unsigned)object_value_by_compact(c->race));
    widget2_set_picture(1, 0xDC001B);
    widget2_set_picture(2, 0xC80022);
    if (c->level[11])
        widget2_set_picture(4, (unsigned)res_value(c->ship_race));
    else
        widget2_set_picture(4, (unsigned)res_value(c->ship_race) + 2);
    if (c->stored_object == (signed char)-1)
        widget2_set_picture(5, store_none[race_get_kind(c->race)]);
    else
        widget2_set_picture(5, (unsigned)object_value(c->stored_object));
    colony_load_facility_icons();
    read_picture_header((unsigned)(*orbit_planet_ptr() % 21) + 0x2CB0015u);
    sub_015040(0xFF, 0xFF);              /* ../src/colview2.c:202: the screen's tint */
    colony_view_redraw();
}

void colony_view_close(void)
{
    int i;

    gui_shutdown();
    for (i = 0; i < SC3_CV_FACILITY_COUNT; i++)
        sprite_free(&icon_sprites[i]);
    for (i = 0; i < SC3_CV_SLIDER_COUNT; i++)
        sprite_free(&number_saves[i]);
    view_colony = NULL;
}

/* --- ../src/colview2.c: colony_view_redraw / toggle -------------------- */
/* the parts of the redraw that need no shading: the planet's surface picture,
 * the panel picture and the twelve facility icons at their origin (0x14, 0x14).
 * The efficiency panel, the slider shading and the counters are counted. */
/* --- ../src/coleff.c: the colony's efficiency panel ----------------------
 * The shaded box at (0x1FA, 0x1B0)-(0x252, 0x1DC) with the title and the four
 * rates the colony runs at ("%3d%% OVERALL", "FACTORY", "RESEARCH",
 * "STAR BASE"), the values being `colony->rate[0..3]`.  The unused label `row2`
 * of the original is a basic-block boundary there (it keeps wcc386's scheduler
 * from hoisting the moves above the sprintf); the port needs no such thing. */
void colony_draw_efficiency_panel(void)
{
    static const char *const rate_fmt[4] = {
        "%3d%% OVERALL", "%3d%% FACTORY", "%3d%% RESEARCH", "%3d%% STAR BASE"
    };
    char buf[80];
    struct colony *c = view();
    int x;
    int y;
    int i;

    if (c == NULL)
        return;
    load_font(2);
    sub_015170(0x1FA, 0x252, 0x1B0, 0x1DC, 3, 7);
    sub_015210(0x1FA, 0x252, 0x1B0, 0x1DC, 10, 1);
    draw_text_shadowed(0xF, 0x1FE, 0x1B4, (unsigned char *)"COLONY EFFICIENCY:");
    x = cursor_w * 3 + 0x1FE;
    y = cursor_h + 0x1B6;
    for (i = 0; i < 4; i++) {
        snprintf(buf, sizeof(buf), rate_fmt[i], c->rate[i]);
        draw_text_shadowed(0xF, x, y, (unsigned char *)buf);
        y += cursor_h + 2;
    }
}

/* --- ../src/wip/colvwip.c: colony_draw_object_counts (0x185A0) -----------
 * The three counters over the facility icons.  Widget2 6..8 are the counters -
 * the port keeps `w2a` (6 records) and `w2b` (3) apart, so index 6 is `w2b[0]` -
 * and `colony_count_objects` (0x0B0988, three signed bytes of the image) says
 * which object each one shows: its amount goes bottom-right, on a black bar,
 * in font 2.  The original draws only when `object->f2` is not zero. */
void colony_draw_object_counts(void)
{
    char buf[12];
    short i;
    signed char id;
    struct widget2 *w;
    struct object *o;
    int x1, x2, y2;
    int y, yb;

    if (count_objects == NULL)
        return;
    load_font(2);
    for (i = 0; i < 3; i++) {
        w = widget2_ptr_checked((int)i + 6);
        if (w == NULL)
            continue;
        x1 = w->x1;
        x2 = w->x2;
        y2 = w->y2;
        id = (signed char)count_objects[i];
        o = object_get(id);
        if (o != NULL && o->value != 0) {
            x1++;
            y = y2 - cursor_h;
            yb = y2 - 1;
            set_color(0);
            fill_rect(2, x1, y - 1, x2 - 1, yb);
            set_text_colors(0xF, -1);
            snprintf(buf, sizeof buf, "%u", o->amount);
            set_text_pos(x2 - text_width((unsigned char *)buf), y2 - cursor_h);
            draw_text((unsigned char *)buf);
        }
    }
}

void colony_view_redraw(void)
{
    struct colony *c = view();
    int i;

    if (c == NULL)
        return;
    if (c->level[11])
        widget2_set_picture(4, (unsigned)res_value(c->ship_race));
    else
        widget2_set_picture(4, (unsigned)res_value(c->ship_race) + 2);
    draw_sprite(get_cached_picture((unsigned)colony_view_background(*orbit_planet_ptr()), 1));

    draw_sprite(get_cached_picture(0xDC001Fu, 1));
    colony_draw_efficiency_panel();
    set_draw_origin(0x14, 0x14);
    for (i = 0; i < SC3_CV_FACILITY_COUNT; i++)
        draw_sprite(&icon_sprites[i]);
    /* `../src/colview2.c:22-30`: each of the seven priority sliders gets the two
     * shading passes around its record, then its label 8 left and 10 up of it in
     * font 2 with no outline */
    for (i = 0; i < SC3_CV_SLIDER_COUNT; i++) {
        const struct widget3 *w = slider_ptr(i);

        if (w == NULL)
            continue;
        sub_015170((short)(w->x1 - 15), (short)(w->x2 + 15), (short)(w->y1 - 15),
                   (short)(w->y1 + 15), 3, 7);
        sub_015210((short)(w->x1 - 15), (short)(w->x2 + 15), (short)(w->y1 - 15),
                   (short)(w->y1 + 15), 10, 1);
        load_font(2);                    /* the original's font for the labels */
        set_text_pos((short)(w->x1 - 8), (short)(w->y1 - 10));
        set_text_colors(0xF, -1);
        set_text_outline_color(-1);
        /* the label is a *virtual address* of the image, like every string in the
         * data object: it goes through `world_at`, not through a cast - and
         * `draw_text` resolves ids through `text_get`, which a raw VA would not
         * survive */
        if (w->label != NULL)
            draw_text((unsigned char *)world_at((uint32_t)(uintptr_t)w->label));
    }
    colony_update_facility_numbers((char)1);
    colony_draw_object_counts();          /* ../src/colview2.c:33 - the three slot numbers */
    colony_update_sliders();
}

void colony_toggle_redraw(void)
{
    if (dirty) {
        dirty = 0;
        colony_view_redraw();
    } else {
        colony_update_sliders();
    }
}

/* whether facility I has a picture: the view gives all twelve a sprite,
 * four of them the "not built" frame (../src/colview2.c:
 * colony_update_facility_icon) */
int colony_view_facility_loaded(int i)
{
    if (i < 0 || i >= SC3_CV_FACILITY_COUNT)
        return 0;
    return icon_sprites[i].magic == SPRITE_MAGIC;
}

struct colony *colony_view_get_colony(void)
{
    return view_colony;
}

unsigned colony_view_facility_pic2(int i)
{
    if (i < 0 || i >= SC3_CV_FACILITY_COUNT)
        return 0;
    return facilities[i].pic2;
}

/* the icon of level 0 of facility i, as the image's table gives it */
unsigned colony_view_facility_pic(int i)
{
    if (i < 0 || i >= SC3_CV_FACILITY_COUNT)
        return 0;
    return facilities[i].pic;
}

/* the picture id the facility's icon sprite really holds (0 = no picture) */
unsigned colony_view_facility_icon_pic(int i)
{
    if (i < 0 || i >= SC3_CV_FACILITY_COUNT)
        return 0;
    return icon_sprites[i].used ? icon_sprites[i].id : 0;
}

/* the size of the facility's icon sprite, for the test that catches an icon that
 * is really a full-screen picture (see the packed-record note in the header) */
void colony_view_facility_size(int i, int *w, int *h)
{
    if (w != NULL)
        *w = (i >= 0 && i < SC3_CV_FACILITY_COUNT) ? icon_sprites[i].surf.w : 0;
    if (h != NULL)
        *h = (i >= 0 && i < SC3_CV_FACILITY_COUNT) ? icon_sprites[i].surf.h : 0;
}

/* the "nothing is being built yet" picture of the colony's race family */
unsigned colony_view_build_none_pic(void)
{
    int kind;

    if (view_colony == NULL)
        return 0;
    kind = race_get_kind(view_colony->race);
    if (kind < 0 || kind > 3)
        kind = 0;
    return build_none[kind];
}

/* --- 0x18310: the events of interface mode 4 ----------------------------
 * The view's colony is looked up on every event, as the original does
 * (`dat_0b0018 = colony_find(orbit_planet)`), so a colony that appeared or went
 * away under the screen is picked up without a reload. */
void colony_view_handle_event(struct ui_event *e)
{
    struct colony *c;
    int action;

    colony_view_set_colony(colony_find(*orbit_planet_ptr()));
    c = view();
    if (e == NULL)
        return;
    switch (e->type) {
    case 0x10:
        colony_view_redraw();
        return;
    case 0x20:
        colony_update_sliders();
        return;
    case 0x40:
        /* a facility icon was clicked: `key` is the widget2 index, which is the
         * facility's own number here */
        if (c == NULL)
            return;
        if (c->building == (signed char)-1) {
            widget2_set_picture(3, colony_view_build_none_pic());
            widget3_set_flags(0, 0x80, 0);
        } else {
            widget2_set_picture(3, colony_view_facility_pic2((int)(unsigned char)c->building));
        }
        action = (int)(unsigned char)e->key;
        colony_update_facility_slider(action);
        colony_select_facility((unsigned)action);
        play_sfx(0xF1C, 1, NULL);
        return;
    case SC3_EV_ENTER_VIEW:
        colony_view_open();
        return;
    case SC3_EV_LEAVE_VIEW:
        colony_view_close();
        return;
    case SC3_EV_FRAME:
        colony_toggle_redraw();
        return;
    case SC3_EV_WIDGET:
        if (e->key == 3) {
            /* the command panel's five buttons */
            switch (e->f8) {
            case 0:
                interface_set_mode(1);
                return;
            case 1:
                interface_set_mode(2);
                return;
            case 2:
                interface_set_mode(3);
                return;
            case 4:
                interface_set_mode(6);
                return;
            default:
                return;
            }
        }
        if (e->key == 5) {
            /* one of the seven sliders: its value is the action's priority */
            if (c == NULL || e->f8 < 0 || e->f8 >= SC3_CV_SLIDER_COUNT)
                return;
            action = colony_view_slider_action(e->f8);
            if (action < 0 || action >= SC3_COLONY_ACTIONS)
                return;
            c->prio[action] = (unsigned char)slider_get_value(e->f8);
            colony_update_facility_numbers(0);
        }
        return;
    case SC3_EV_REFRESH:
        if (e->key != 0 && e->key < 4)
            colony_draw_object_counts();
        return;
    default:
        return;
    }
}
