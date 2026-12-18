/* The battle itself: ships, weapons, the AI and the collisions (P5).
 *
 * The object model is `../src/mship.h` - `struct mobj` (an object of the arena,
 * game_melee.h's `struct melee_obj`), `struct mship` (a ship's own record, the
 * 0x5A bytes of `melee_ship_defs`), `struct laser`/`struct missile` (the two
 * templates the weapon code fills) and `struct aitgt` (what an AI sees).  The
 * port keeps the fields of every one of them, and keeps the original's field
 * names where the reconstruction has them: `sub_05xxxx` code reads `f1d` and
 * friends, and a "better" name would only make the ported bodies harder to
 * compare with `../src`.
 *
 * Two things of the original are *data*, not code:
 *
 *  - `melee_ship_defs` (0xC1218): 27 pointers to the 0x5A-byte templates.  The
 *    port reads them out of the image at start-up (`melee_battle_bind`), so a
 *    ship's speed, crew, cost and sprite sets are the image's own numbers.
 *  - `class_collision_kind` (0xC1970) and the rest of the small tables the
 *    collision code ors and looks up.
 *
 * The templates' five function pointers are addresses of the original.  The
 * port translates them through `melee_class_ops` - one entry per class, the
 * shape `art_verbs[]` and the dialogue's callback tables have - and the entry
 * keeps the address it stands for, so the self test can prove the table is the
 * image's table and not a guess.
 *
 * Globals of the original that are plain bytes and words of its data section
 * are read and written *in place* through `MB`/`MW`/`MD`, exactly the way the
 * dialogue slots do it: the game's own state stays the game's own state, and a
 * ported body needs no per-variable statics.
 */
#ifndef SC3_GAME_MELEE_BATTLE_H
#define SC3_GAME_MELEE_BATTLE_H

#include "sc3/sc3_surface.h"
#include "sc3/sc3_types.h"

#include "game_audio.h"
#include "game_melee.h"
#include "game_random.h"
#include "game_sprite.h"

struct sc3_data;

/* --- the port's names of ../src's object API -----------------------------
 * P4 called these `game_melee_object_*`; the battle's ported bodies (which are
 * translations of ../src) say `melee_object_*`, as the original does.  The
 * aliases keep the two spellings one implementation. */
#define melee_object_new            game_melee_object_new
#define melee_object_first          game_melee_object_first
#define melee_object_last           game_melee_object_last
#define melee_object_append         game_melee_object_append
#define melee_object_insert_before  game_melee_object_insert_before
#define melee_object_free           game_melee_object_free
#define melee_object_clear_owner    game_melee_object_clear_owner
#define melee_object_count          game_melee_object_count

/* --- the image's bytes --------------------------------------------------- */
/* `melee_battle_bind` binds the loaded image; MB/MW/MD read and write its data
 * section in place (the port's `dat_0XXXXXX`).  Unaligned on purpose: the
 * original's structures are packed and these are its own offsets. */
extern unsigned char *melee_image;
extern uint32_t melee_image_base;
extern uint32_t melee_image_end;

#define MELEE_AT(va) (melee_image + ((uint32_t)(va) - melee_image_base))
#define MB(va) (*(signed char *)MELEE_AT(va))       /* a `char` of the image  */
#define MU(va) (*(unsigned char *)MELEE_AT(va))
#define MW(va) (*(short *)MELEE_AT(va))
#define MWS(va) (*(unsigned short *)MELEE_AT(va))
#define MD(va) (*(int *)MELEE_AT(va))
#define MP(va) (*(void **)MELEE_AT(va))

/* --- sprite sets (../src/sprset.h: 0x17 bytes each, 93 of them) ----------- */
struct melee_sprset {
    char *name;                     /* +0x00                                  */
    unsigned char frames;           /* +0x04: frames per set, 0x40 = a facing */
    unsigned char count;            /* +0x05: how many sets                   */
    unsigned int pic1;              /* +0x06: the first picture id            */
    unsigned int pic2;              /* +0x0A: the second (the flash variant)  */
    struct sprite *sets1;           /* +0x0E: `count` sprites                 */
    struct sprite *sets2;           /* +0x12                                  */
    unsigned char used;             /* +0x16: the garbage collector's mark    */
};

#define MELEE_SETS 0x5D             /* dat_0c1994[0x5D]                       */

extern struct melee_sprset melee_sets[MELEE_SETS];

void sprite_set_load_frames(struct melee_sprset *s);            /* 0x3E380  */
/* ../src/mrescale.c: redraw a whole set at another scale (percent) */
void melee_rescale_sprite_set(int n, int scale);                 /* 0x3DD10  */
void sprite_set_free_frames(struct melee_sprset *s);
void sprite_sets_gc(void);                                      /* 0x3E620  */
void sprite_sets_free_all(void);
void sprite_sets_preload_list(unsigned char *list, int n);

/* --- what an AI sees (../src/mship.h: `struct aitgt`, 8 bytes) ------------
 * The slots an AI routine gets are this, and `struct ai` is three of them in a
 * row (`ship`, `other`, `threat`) - a routine the image declares with `struct
 * ai *` reads `a->ship` where the scanner of `../src/mshipai3.c` fills an array
 * of `struct aitgt`; the two views are the same memory. */
struct melee_aitgt {
    struct melee_obj *obj;          /* +0x00                                   */
    unsigned char f4;               /* +0x04: an angle                         */
    unsigned short dist;            /* +0x05                                   */
    unsigned char mode;             /* +0x07: 0 fly at it, 1/2 dodge or attack */
};

struct melee_ai {
    struct melee_aitgt ship;
    struct melee_aitgt other;
    struct melee_aitgt threat;
};

/* The five bits of an object's keys (`s->keys & 0x1F`) and the three of the
 * thrust (`../src/projimp5.c`'s bitfield view of the same byte). */
struct melee_kbits {
    unsigned char k : 5, r : 3;
};

/* --- a ship in battle (../src/mship.h: struct mship, 0x5A bytes) ---------- */
struct melee_ship {
    unsigned short cls;             /* +0x00: 1..27                           */
    char *name;                     /* +0x02: the race ("Chmmr")              */
    char *tooltip;                  /* +0x06: the ship's own name ("Avatar")  */
    char *f0a;                      /* +0x0A: unused in the image             */
    char *catalogue;                /* +0x0E: the fleet catalogue's name      */
    struct melee_obj *ent;          /* +0x12: the object in the arena         */
    signed char keys;               /* +0x16: 1 left, 2 right, 4 thrust, 8 fire */
    unsigned char flags;            /* +0x17                                   */
    unsigned char flags2;           /* +0x18                                   */
    signed char weapon_wait;        /* +0x19                                   */
    signed char special_wait;       /* +0x1A                                   */
    signed char regen_wait;         /* +0x1B                                   */
    unsigned char f1c;              /* +0x1C: "this class has an init/behaviour" */
    unsigned char f1d;              /* +0x1D: top speed (x2, world units)     */
    unsigned char f1e;              /* +0x1E: acceleration (x2)               */
    signed char regen;              /* +0x1F: energy per regeneration          */
    signed char weapon_cost;        /* +0x20                                   */
    signed char f21;                /* +0x21: unused in the image              */
    signed char regen_reload;       /* +0x22                                   */
    unsigned char turn_reload;      /* +0x23                                   */
    unsigned char turn_rate;        /* +0x24                                   */
    unsigned char thrust_reload;    /* +0x25                                   */
    signed char weapon_reload;      /* +0x26                                   */
    signed char special_reload;     /* +0x27                                   */
    unsigned char mass;             /* +0x28                                   */
    unsigned short side;            /* +0x29: 1 left, 2 right, plus the flags  */
    signed char crew;               /* +0x2B                                   */
    signed char max_crew;           /* +0x2C                                   */
    signed char energy;             /* +0x2D                                   */
    signed char max_energy;         /* +0x2E                                   */
    void (*pre)(struct melee_obj *o);                               /* +0x2F */
    void (*special)(struct melee_obj *o);                           /* +0x33 */
    unsigned char (*weapon)(struct melee_obj *o, struct melee_obj **out); /* +0x37 */
    void (*init)(struct melee_obj *o);                              /* +0x3B */
    void *input;                    /* +0x3F: the player's button state        */
    void (*ai)(struct melee_obj *o, struct melee_ai *a, int n);     /* +0x43 */
    unsigned short f47;             /* +0x47: the AI's "how good is the ship"  */
    unsigned short f49;             /* +0x49: 660, 200, 4000, ... its class's  */
    unsigned char sprites[5];       /* +0x4B: the sprite sets of the ship      */
    short sfx[4];                   /* +0x50: [0] the weapon, [2] the special  */
    short death_sfx;                /* +0x58                                   */
};

/* The image's 27 templates, converted: the port's own copies, so a battle never
 * writes into the data section through a ship record.  `melee_ship_defs` keeps
 * the image's shape - an array of *pointers* - so a ported body that says
 * `*ship = *melee_ship_defs[n]` still reads as it does in ../src. */
#define MELEE_SHIP_CLASSES 27
extern struct melee_ship melee_ship_templates[MELEE_SHIP_CLASSES];
extern struct melee_ship *melee_ship_defs[MELEE_SHIP_CLASSES];

/* The two records of the ships in play (../src: `melee_ships[2]`), the rosters
 * of the two sides (`char *[2][25]`) and the catalogue (`melee_classes[27]`). */
extern struct melee_ship melee_ships[2];
extern unsigned char *(*melee_rosters)[25];  /* [2][25], the image's 0x0E5E50 */
void melee_rosters_bind(void *image_array);  /* NULL: a private array */
extern struct melee_ship_class {
    short avail;                    /* +0x00: 1 = in the catalogue            */
    unsigned short cost;            /* +0x02                                  */
} melee_classes[MELEE_SHIP_CLASSES];

/* A player's input device: the game's own `player_input` (0x0C2824, 5 bytes:
 * +0 the button state function, +4 its kind - 1..3 human, 4 remote, 5..7
 * computer).  The port owns the two records (a host function pointer does not
 * fit in the image's data), and the menu bar, the battle and the weapons code
 * all read and write the one array: ../src has a single `player_input[2]`, and
 * `#define player_input melee_player_inputs` in game_melee_w_globals.h is the
 * other spelling of it. */
#include "game_menubar.h"
#define melee_player_inputs player_input

/* A pair of offsets of the image (`struct offs`, 8 bytes). */
struct melee_offs {
    int x, y;
};

/* The 16-bit state of a ship at +0x17, as ../src/mship.h:132 does it: one word
 * over `flags` (+0x17) and `flags2` (+0x18) - NOT over `keys` (+0x16).  The low
 * byte is `flags`: 0x1F the keys of the frame (`ship_update_movement` copies
 * `keys & 0x1F` into it), 0xC0 the thrust state `ship_apply_thrust` returns; the
 * high byte is `flags2`: 0x100 the planet's pull (`sub_050550` sets `flags2 |=
 * 1`), 0x200 "this ship won the round" (`ship_start_explosion` sets `flags2 |=
 * 2`, `ship_death_sequence` plays the winner's victory ditty on it), 0x800
 * `sub_04f500`'s flag.  The port had the word one byte early (over `keys` and
 * `flags`), so 0x200 read `flags & 2` and the victory ditty never played, the
 * pull and the thrust state were lost with every frame's new keys
 * (KNOWN-ISSUES, the victory ditty). */
#define SHIP_STATE(s) (*(unsigned short *)&(s)->flags)
_Static_assert(offsetof(struct melee_ship, flags2) == offsetof(struct melee_ship, flags) + 1,
               "SHIP_STATE is one word over flags and flags2");

/* --- the templates the weapon code fills (../src/mship.h) ----------------- */
/* `struct hitpt` of the original is `struct melee_pos`: two 16.16 coordinates
 * of the point a shot hit.  The port uses the one type for both. */
typedef struct melee_pos melee_hitpt;

struct melee_laser {                /* 0x16 bytes */
    int x, y;
    int dx, dy;
    unsigned short flags;
    short life;
    unsigned char facing;
    unsigned char color;
};

struct melee_missile {              /* 0x1D bytes */
    int x, y;
    unsigned short flags;
    short dist;
    short speed;
    short hp;
    short mass;
    unsigned char facing;
    unsigned short life;
    void (*update)(struct melee_obj *o);
    short wait2;
    unsigned char sprite;
    unsigned char f47;
};


/* --- the behaviour of a class --------------------------------------------
 * `melee_class_ops[cls]` (1..27) is the class's five routines, plus the five
 * addresses the image's template holds for them.  The self test compares the
 * addresses with the image, so a wrong wiring of the table cannot pass.
 */
struct melee_class_ops {
    uint32_t va_pre;
    uint32_t va_special;
    uint32_t va_weapon;
    uint32_t va_init;
    uint32_t va_ai;
    void (*pre)(struct melee_obj *o);
    void (*special)(struct melee_obj *o);
    unsigned char (*weapon)(struct melee_obj *o, struct melee_obj **out);
    void (*init)(struct melee_obj *o);
    void (*ai)(struct melee_obj *o, struct melee_ai *a, int n);
};

const struct melee_class_ops *melee_class_behaviour(int cls);

/* --- start-up ------------------------------------------------------------ */
/* Binds the image, reads the 27 templates and the sprite sets, and clears the
 * battle's own state.  Returns 0, or -1 when the image is not the one the
 * battle needs. */
int  melee_battle_bind(const struct sc3_data *exe_image);
int  melee_battle_template_va(int cls);      /* where the image keeps it       */
int  melee_battle_load_ship_defs(const struct sc3_data *exe_image);
int  melee_battle_is_bound(void);
const struct melee_sprset *melee_battle_sprite_set(int n);
int  melee_template_addresses(int cls, uint32_t *pre, uint32_t *special, uint32_t *weapon,
                             uint32_t *init, uint32_t *ai);

/* 0x49F30: the update of a ship's crew pod (../src/projimp.c). */
void sub_049f30(struct melee_obj *o);

/* --- the battle's wrapper (game_melee_loop.c: ../src/mloop.c, mframe.c,
 * mhotkey.c, melee.c, mscene2.c and the drafts wip/meleewip.c, inputwip.c) -- */
void game_main_loop(void);
void game_frame_update(struct melee_ship **ships);
char melee_frame_step(short n);
void melee_hotkey_handler(struct melee_obj *a, struct melee_obj *b);
void melee_end(unsigned char reason);
char melee_force_frame_if_needed(void);
void melee_show_paused(void);
short melee_poll_player_input(struct melee_ship **ships);
char melee_ship_select_screen(short *slot, short *done, unsigned short side);
int  melee_player_f8(int side);
void melee_player_set_count(int side, int n);
void melee_set_present(void (*fn)(void));
int  melee_frames_run(void);
/* ../src/joybtn.c: the BIOS stick readout.  The core never touches a port, so
 * game_melee_loop.c answers "no stick" (and the device setup's joystick dialog
 * says so). */
unsigned char joy_buttons(int mask);
/* --- the battle's driver (game_melee_battle.c) --------------------------- */
char melee_start_round(void);
int  game_melee_battle_start(unsigned seed, int kind0, int kind1, int cls0, int cls1,
                             int fleet_limit);
int  game_melee_battle_prepare_fleets(unsigned seed, int kind0, int kind1, int fleet_limit);
int  game_melee_battle_frame(void);
short game_melee_poll_input(void);
int  game_melee_battle_frames(void);
int  game_melee_battle_over(void);
int  game_melee_battle_winner(void);
int  game_melee_battle_ship_count(void);
struct melee_obj *game_melee_battle_ship(int side);
struct melee_ship *game_melee_battle_ship_record(int side);
void game_melee_battle_render(void);
short melee_fleet_generate(unsigned short side);
void melee_reset_player_fleet(unsigned short side);
void melee_entity_update(struct melee_obj *o);
void sub_044bb0(struct melee_obj *o);
unsigned short melee_entity_collisions(struct melee_obj *p, struct melee_obj *self,
                                       unsigned short kind, unsigned short mask);
void melee_collision_pass(void);
void melee_update_world(void);
void melee_message_banner(unsigned short color, char *s);

/* --- battle objects (../src/mentity*.c) ---------------------------------- */
struct srect {
    short x0, y0, x1, y1;
};

void entity_set_sprite_set(struct melee_obj *o, unsigned char set);   /* 0x3E7E0 */
char entity_get_sprite_set_idx(struct melee_obj *o);
void entity_next_frame(struct melee_obj *o);                          /* 0x3EAB0 */
void entity_prev_frame(struct melee_obj *o);
int  entity_sprite_bottom_offset(struct melee_obj *o);                /* 0x3E8D0 */
struct surface *entity_get_sprite_rect(struct melee_obj *o, struct srect *r); /* 0x3E920 */
void entity_play_animation(struct melee_obj *o);                      /* 0x47270 */
void melee_queue_ship_push(int side, int n);
void melee_queue_ship_remove(int side, int n);
void melee_queue_ship_clear(int side);
int  melee_queue_ship_count(int player);                  /* player 0/1 */
int  melee_queue_ship_item(int player, int i, short *out);

/* --- vectors (../src/mobject.c, wip/vecwip.c) ----------------------------- */
void vec_set_polar(struct melee_vec *v, int len, unsigned char a);
void vec_get_scaled(struct melee_vec *v, int *x, int *y, short n);
unsigned isqrt32(unsigned n);
const int32_t *melee_tan_table(void);       /* 0x0C2620, NULL until bound    */

/* --- collisions (../src/mcollwip.c, mpixhit.c, wip/mpixwip.c) ------------- */
unsigned short melee_check_collision(struct melee_obj *a, struct melee_obj *b,
                                     unsigned short steps, melee_hitpt *at);
int  melee_sprites_overlap(int x0, int y0, int x1, int y1, int ax, int ay,
                           struct surface *sa, int bx, int by, struct surface *sb,
                           melee_hitpt *at);
int  melee_ray_hit_test(int x0, int y0, int x1, int y1, int bx, int by,
                        struct surface *s, melee_hitpt *at);
void melee_collision_response(struct melee_obj *a, struct melee_obj *b);   /* 0x3D890 */
short melee_object_speed(struct melee_obj *o);                            /* 0x3D890 */

/* --- ships (../src/mship*.c, wip/mthrust.c, wip/mshipwip.c) -------------- */
void ship_add_crew_energy(struct melee_ship *s, signed char crew, signed char energy);
char ship_add_energy(struct melee_ship *s, signed char e);
char ship_add_crew(struct melee_ship *s, signed char c);
void entity_take_damage(struct melee_obj *o, signed char dmg);
void melee_get_player_ships(struct melee_obj **a, struct melee_obj **b);
struct melee_obj *melee_get_other_ship(struct melee_obj *s);
void ship_ion_trail(struct melee_obj *o);
void ship_warp_update(struct melee_obj *o);
void ship_update_movement(struct melee_obj *o);
void ship_update_weapons(struct melee_obj *o);
unsigned short ship_apply_thrust(struct melee_obj *o);
void ship_death_sequence(struct melee_obj *o);
void ship_start_explosion(struct melee_obj *o);
void ship_spawn_explosion(struct melee_obj *o);
void ship_on_hit(struct melee_obj *o, struct melee_obj *by, melee_hitpt at);
void melee_spawn_ship(struct melee_ship *s, unsigned short player);
struct melee_ship *melee_launch_next_ship(int side, short lost);
char sub_050550(struct melee_obj *o);
char sub_050700(struct melee_obj *o);
void melee_play_battle_music(void);
void melee_battle_background_setup(void);

/* --- the AI (../src/mshipai*.c, wip/mshaiwip.c) --------------------------- */
short sub_0480a0(struct melee_obj *o, struct melee_obj *t, unsigned char n, short r);
char sub_048230(struct melee_obj *o, unsigned char ang);
char sub_048290(struct melee_obj *o, unsigned char ang);
void sub_048320(struct melee_obj *o, struct melee_aitgt *t);
void sub_048610(struct melee_obj *o, struct melee_aitgt *t);
void sub_048aa0(struct melee_obj *o, struct melee_aitgt *t);
void sub_048c00(struct melee_obj *o, struct melee_aitgt *a, int n);
void sub_048d40(struct melee_ship *s);
void ship_ai_scan_targets(struct melee_ship *s);
char ship_ai_weapon_would_hit(struct melee_obj *o, struct melee_obj *t, short range);

/* --- the class catalogue of the image (0x0C16A4, 0x16 bytes per class) ----
 * The fleet editor's picture and the HUD's two pictures of a class, plus the
 * cost/availability `melee_classes` views (its +0x12). */
/* ../src/w4dbd0.c and friends name the type of a projectile's hit handler. */
typedef void (*hitfn)(struct melee_obj *o, struct melee_obj *by, melee_hitpt at);

SC3_PACK_PUSH
struct melee_class_info {
    uint32_t sprite;                /* +0x00: the catalogue's picture          */
    uint32_t icon;                  /* +0x04: the fleet list's icon            */
    uint32_t hud;                   /* +0x08: the ship in the HUD bar          */
    uint32_t hud2;                  /* +0x0C: its second picture               */
    uint16_t f10;                   /* +0x10: 0x40                             */
    uint16_t available;             /* +0x12: 1 = in the catalogue             */
    uint16_t cost;                  /* +0x14: the fleet points it costs        */
};
SC3_PACK_POP

/* The record of class `cls` (1..27), or NULL.  (The image's own array, which
 * the fleet module binds as `melee_class_info` - ../src/mfleet.h's name - is
 * game_melee_fleet.h's; this accessor is the battle's way to one record.) */
const struct melee_class_info *melee_class_record(int cls);

/* The ships of the two sides, `melee_fleet[2]` of ../src: pointers to the two
 * records a battle uses (side 0 and side 1). */
extern struct melee_ship *melee_fleet[2];

/* --- the battle's state, which lives in the image ------------------------
 * `../src` reaches these as globals; the port hands out pointers, and a battle
 * reads and writes the game's own variables through them. */
signed char   *melee_abort_ptr(void);       /* 0x0C1204 melee_abort          */
signed char   *melee_round_over_ptr(void);  /* 0x0C1205 a round is over      */
unsigned short *melee_state_ptr(void);      /* 0x0C120A 0 none, 1/2 running  */
short         *melee_device_ptr(void);      /* 0x0C1284 short[2]             */
short        (*melee_player_ptr(void))[0x1C];   /* 0x0C1288 short[2][0x1C]   */
short        (*melee_names_ptr(void))[25];      /* 0x0C162C short[2][25]     */
unsigned short *melee_score_ptr(void);      /* 0x0C1694 unsigned short[2]    */
unsigned char *melee_explosion_sets(void);  /* 0x0C2DA8 the 5 explosion sets */
int   melee_player_count(int side);         /* melee_player[side][0]         */
int   melee_link_active(void);              /* 0x0C2876: a link is up        */
int   melee_link_kind(void);                /* 0x0C2874                      */
signed char *melee_link_kind_ptr(void);     /* the same byte, to write it    */
void  melee_set_link(int active, int kind);

/* --- the arithmetic (../src/mship.h, ../src/mcollwip.c) ------------------- */
int  fixmul(int a, int b);
int  fixdiv(int a, int b);
int  fsin(unsigned short a);
int  fcos(unsigned short a);
int  fixsq(int a);                          /* the square of a 16.16 number   */
int  div64(int lo, int hi, int d);          /* (hi:lo) / d                    */

/* --- the drawers a weapon uses (../src/mworld.c, mentity3.c) -------------- */
void melee_draw_world_line(int x1, int y1, int x2, int y2, int color);
void melee_draw_world_rect(int x1, int y1, int x2, int y2, int color);
void melee_draw_player_crew_bar(unsigned short p);
void melee_draw_bar_segments(int x, int y, int n, short c1, short c2, int filled);
void melee_redraw_scene(void);
void present_screen_cursor(void);

/* --- netplay, which the port does not have --------------------------------
 * The original's battle asks the link for the other player's device and hands
 * its own over.  `link_active` (0x0C2876) is 0 in the port, so none of these is
 * ever reached; they exist so that a ported body reads as it does in ../src. */
char net_exchange_player_device(char send_first, char one_way);
short net_send_msg(unsigned short v);
char net_sync_control_state(char master);
short net_exchange_fleet(unsigned short side);
short net_melee_frame_sync(void);       /* wip/netwip2.c: the remote controls */
/* --- the weapon helpers (../src/projimp*.c) ------------------------------- */
struct melee_obj *weapon_spawn_laser(struct melee_laser *l);
struct melee_obj *weapon_spawn_missile(struct melee_missile *m);

#endif /* SC3_GAME_MELEE_BATTLE_H */

