/* The battle's data model and its scene: `../src/melee.c`, `mobject.c`,
 * `mcamera.c`, `sprset.c` (the projection), `mstarfld.c`/`mship4.c` (the
 * starfield) - the objects, the arena's wrap-around, the camera and the class
 * table of HyperMelee.
 *
 * P4 is the *scene*: a battle screen with the starfield, two hulls and the HUD,
 * drawn from the image's own data, with nothing moving yet.  The behaviour of a
 * ship (its `pre`/`special`/`weapon`/`init` handlers of `struct mship`) is P5's;
 * here a ship is only its class, its side and where it stands.
 */
#ifndef SC3_GAME_MELEE_H
#define SC3_GAME_MELEE_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_surface.h"

struct sc3_data;
struct surface;                    /* ../src/surface.h: a game surface */

/* The arena: 10000.0 in 16.16 wraps (0x27100000), half of it is the "nearer
 * across the edge" distance (0x13880000). */
#define MELEE_WORLD      0x27100000
#define MELEE_WORLD_HALF 0x13880000

/* A battle object, `struct mobj` of ../src/mship.h (0x51 bytes there; the port
 * keeps the fields, not the packing - the pool is the port's own array). */
struct melee_vec {
    unsigned char angle;
    int x, y;
};

struct melee_pos {
    int x, y;
};

struct melee_ship;                  /* the 0x5A-byte ship record (P5 binds it) */

struct melee_obj {
    char *name;
    struct melee_obj *prev;
    struct melee_obj *next;
    void (*update)(struct melee_obj *o);
    void (*commit)(struct melee_obj *o);
    void (*hit)(struct melee_obj *o, struct melee_obj *by, struct melee_pos at);
    void (*on_death)(struct melee_obj *o);
    unsigned short flags;
    unsigned char facing;
    unsigned char hp;
    unsigned short life;
    unsigned char mass;
    unsigned char wait;
    unsigned char f24;
    unsigned char wait2;
    struct melee_vec vel;
    struct melee_pos old;
    struct melee_pos pos;
    struct melee_ship *owner;
    void *f43;
    unsigned char f47;
    short f48;
    unsigned char color;
    unsigned char cls;              /* +0x4B: 0 hidden, 1 point, 2 line, 3 flashed
                                     * sprite, 4 sprite                          */
    void *set;                      /* +0x4C: the sprite set (`struct melee_sprset *`) */
    unsigned char frame;            /* +0x50                                       */
};

/* The catalogue of the 27 classes is `struct melee_class_info` of
 * game_melee_battle.h (the image's 0x0C16A4). */
#define MELEE_CLASSES 27

/* --- start-up ----------------------------------------------------------- */
int  game_melee_init(const struct sc3_data *exe_image);
void game_melee_shutdown(void);

/* --- the object model (../src/mobject.c) -------------------------------- */
void game_melee_pool_init(void);
struct melee_obj *game_melee_object_new(char *name);
void game_melee_object_append(struct melee_obj *o);
void game_melee_object_insert_before(struct melee_obj *o, struct melee_obj *next);
struct melee_obj *game_melee_object_first(void);
struct melee_obj *game_melee_object_last(void);
void game_melee_object_free(struct melee_obj *o);
void game_melee_object_clear_owner(void *t);
int  game_melee_object_count(void);

void vec_get(const struct melee_vec *v, int *x, int *y);
void vec_zero(struct melee_vec *v);
void vec_set_xy(struct melee_vec *v, int x, int y);
void vec_add(struct melee_vec *v, int x, int y);
int  coord_wrap_x(int x);
int  coord_wrap_y(int y);
int  coord_delta_wrap_x(int d);
int  coord_delta_wrap_y(int d);
int  vec_angle_from_xy(int y, int x);           /* ../src/vecmath.c        */

void entity_set_class(struct melee_obj *o, unsigned char c);
void entity_set_color(struct melee_obj *o, unsigned char c);
char entity_get_class(struct melee_obj *o);
char entity_get_color(struct melee_obj *o);

/* --- the view (../src/mcamera.c, sprset.c) ------------------------------ */
void game_melee_camera_center_on_ships(struct melee_obj *a, struct melee_obj *b,
                                       int *dx, int *dy);
int  game_melee_world_to_screen_x(int x);
int  game_melee_world_to_screen_y(int y);
int  game_melee_view_center_x(void);
int  game_melee_view_center_y(void);
int  game_melee_view_range(void);
void game_melee_set_view_all(int on);           /* F8: the whole arena     */
void game_melee_set_smooth_zoom(int on);        /* F7: 1.5x the distance   */
void game_melee_set_view_range(short range);    /* the 3D view's own range */

/* --- the 3D (isometric) view (game_melee_iso.c) ------------------------- */
/* ../src/wip/misowip.c's melee_iso_project, ../src/misocam.c's
 * melee_camera_iso_update, ../src/wip/misowp2.c's melee_render_iso_scene and
 * ../src/miso.c's grid and view reset.  The image's `dat_0c197c` is 1, so a battle
 * starts in this view; F5 switches to the flat one. */
int  game_melee_iso_init_world(const struct sc3_data *image);
int  game_melee_iso_ready(void);
void melee_iso_project(int cx, int cy, unsigned char angle, int x, int y, int z,
                       short *sx, short *sy);
void melee_camera_iso_update(struct melee_obj *a, struct melee_obj *b);
void melee_render_iso_scene(struct melee_obj *a, struct melee_obj *b, short cx,
                            short cy, short top, short bottom);
void melee_view_reset(void);
void melee_view_entering_iso(void);             /* F5's `dat_0c197a` byte  */
void melee_grid_init(void);
void melee_grid_clear(void);
void melee_grid_clear_checked(void);

/* The zoom of the view, chosen from the ships' distance the way
 * ../src/wip/mrendwip.c does it: 100 % at up to 1250 world units across the
 * 456-pixel play area, 50 % at up to 2500, 25 % at up to 5000, 12 % for the
 * whole arena (F8) and 1.5x the distance with F7.  Returns the zoom in
 * percent; game_melee_view_range() and the centre follow from it. */
int  game_melee_update_camera(struct melee_obj *a, struct melee_obj *b);

/* --- the starfield (../src/mship4.c, mstarfld.c) ------------------------ */
int  game_melee_starfield_init(void);
void game_melee_starfield_free(void);
void game_melee_draw_starfield(short zoom);
int  game_melee_star_count(void);
void game_melee_star(int i, short *x, short *y);

/* --- the scene (game_melee_view.c, game_melee_battle.c) ----------------- */
void melee_render_2d_scene(struct melee_obj *a, struct melee_obj *b);
void melee_draw_hud_ships(int y);
/* ../src/wip/vecwip.c: a 16.16 value as text, in one of four rotating buffers */
char *fix_to_str(int v, short digits);
/* ../src/mscene.c: the round's clock, "%02d:%02d:%02d.%d" */
char *melee_time_string(int ms);
void melee_blit_sprite_scaled(int flash, const struct surface *frame, int x, int y,
                              int num, int den);

/* --- PORT-ONLY: the frame budget of the melee's interactive screens ------ */
/* The wrapper's screens (`melee_ship_select_screen`, the fleet editor, the
 * device dialogs) and the round loop are `ui_get_event` loops whose only exits
 * are Esc, Quit, a click, or the end of a fight.  A driver with no hand on the
 * keyboard reaches none of them, and the pump cannot report "the budget is
 * spent" (its type is `void`), so a headless run that walks into a battle spins
 * for ever: that is what a `--play` run met when the plot's raid started a
 * fight, and what `--hypermelee-fight` met when Fight was pressed.  The budget
 * is the port's answer, the one `main_menu_loop` and `hyper_melee_screen`
 * already have; a caller that hits it leaves the loop the way its own Esc would.
 * Zero means "no budget", which is what the game itself has. */
void melee_ui_set_frame_limit(int frames);
/* Counts one frame of a screen; 1 when the budget is spent. */
int  melee_ui_frame_spent(void);
int  melee_ui_frames(void);
const char *melee_ui_left_by(void);            /* "quit" or "budget" */
void melee_ui_reset(void);

#endif /* SC3_GAME_MELEE_H */
