/* Battle objects and battle sprite sets: `../src/mentity*.c`, `../src/sprset*.c`
 * and the two vector helpers of `../src/mobject.c` / `../src/wip/vecwip.c`.
 *
 * A sprite *set* (`struct melee_sprset`, 0x17 bytes in the image, 93 of them at
 * 0x0C1994) is a named group of `count` sprites of `frames` frames each, loaded
 * from two picture ids (`pic1` the normal one, `pic2` the flash variant the
 * battle uses for the "hit" frames).  `frames == 0x40` means the group is a
 * *facing* table: one frame per 4 of the 256 angles, chosen by
 * `entity_get_sprite_rect`.  Sets are loaded on demand and freed again by the
 * collector `sprite_sets_gc`, exactly as `../src/sprset3.c` does it.
 *
 * The sets live in the port's own array, converted once from the image
 * (`melee_battle_bind`); the image's `dat_0c1994` is never written, so a battle
 * in the port cannot change what a later battle reads.
 */
#include "game_melee_battle.h"

#include "game_melee_fleet.h"
#include "game_melee_menubar.h"
#include "game_video.h"

#include "sc3/sc3_data.h"
#include "sc3/sc3_fixed.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned char *melee_image;
uint32_t melee_image_base;
uint32_t melee_image_end;

struct melee_sprset melee_sets[MELEE_SETS];

static const int32_t *sin_table;    /* 0x0C2220: 256 entries in 16.16 */
static const int32_t *tan_table;    /* 0x0C2620: 129 entries, tan(i * pi / 128) in 16.16 */
static int melee_bound;

/* The image's own tables and variables, by address (../src/names.csv). */
#define VA_SETS         0x000C1994u
#define VA_SIN_TABLE    0x000C2220u
#define VA_TAN_TABLE    0x000C2620u
#define VA_SHIP_DEFS    0x000C1218u
#define VA_CLASS_INFO   0x000C16A4u
#define SPRITE_SET_SIZE 0x17

/* --- the arithmetic the whole battle module is written in ---------------- */
int fixmul(int a, int b)
{
    return sc3_fixmul(a, b);
}

int fixdiv(int a, int b)
{
    return sc3_fixdiv(a, b);
}

int fsin(unsigned short a)
{
    return sc3_fsin(sin_table, a);
}

int fcos(unsigned short a)
{
    return sc3_fcos(sin_table, a);
}

/* The tangent table `vec_angle_from_xy` searches (../src/vecangle.c), or NULL
 * while the image is not bound. */
const int32_t *melee_tan_table(void)
{
    return tan_table;
}

/* 0x3D890's speed of an object: ../src/mcollide.c starts with it.
 * `isqrt32` (0x419B0, ../src/wip/vecwip.c:52-74, equivalent in unicorn): a
 * starting guess by halving, then at most 8 Newton steps that round up, so it
 * is NOT the floor square root - isqrt32(2) = 2, isqrt32(8) = 3, isqrt32(0) = 1
 * (about 3 in 4 values are one more than the floor).  The port called the
 * standard floor root here, one unit short in every distance of the battle:
 * the Exquivan Blockers' wall distance and their "in the slot" test
 * (../src/wip/w4cawip.c), the collision bounce speed (../src/mcollide.c), the
 * AI's distances and the 3D camera's zoom.  `(x >> 1) + n` wraps in 32 bits
 * as the original's `add eax, esi` does. */
unsigned isqrt32(unsigned n)
{
    unsigned x, t;
    unsigned short i;

    x = 0x10000;
    t = 0xFFFFFFFFu;
    for (;;) {
        if (x <= 1)
            break;
        t >>= 2;
        x >>= 1;
        if (n > t)
            break;
    }
    for (i = 0; i < 8; i++) {
        t = (((x >> 1) + n) / x + x + 1) >> 1;
        if (t == x)
            break;
        x = t;
    }
    return t;
}

/* --- binding the image ---------------------------------------------------- */
static char *image_string(uint32_t va)
{
    if (melee_image == NULL || va < melee_image_base || va >= melee_image_end)
        return NULL;
    return (char *)(melee_image + (va - melee_image_base));
}

int melee_battle_bind(const struct sc3_data *exe_image)
{
    int i;
    void *p0;

    melee_image = NULL;
    melee_image_base = 0;
    melee_image_end = 0;
    melee_bound = 0;
    sin_table = NULL;
    tan_table = NULL;
    melee_rosters_bind(NULL);
    if (exe_image == NULL)
        return -1;
    melee_image = (unsigned char *)sc3_data_at_n(exe_image, exe_image->blob_base, 1);
    if (melee_image == NULL)
        return -1;
    melee_image_base = exe_image->blob_base;
    melee_image_end = exe_image->blob_base + exe_image->blob_size;
    /* the rosters are the image's own array, shared with the encounters */
    p0 = sc3_data_at_n(exe_image, 0x000E5E50u, 2 * 25 * 4);
    if (p0 == NULL)
        return -1;
    melee_rosters_bind(p0);
    sin_table = sc3_data_int_table(exe_image, VA_SIN_TABLE, 256);
    if (sin_table == NULL)
        return -1;
    tan_table = sc3_data_int_table(exe_image, VA_TAN_TABLE, 129);
    if (tan_table == NULL)
        return -1;
    if (sc3_data_at_n(exe_image, VA_CLASS_INFO, MELEE_CLASSES * 0x16) == NULL)
        return -1;

    /* --- the 93 sprite sets ---------------------------------------------- */
    for (i = 0; i < MELEE_SETS; i++) {
        const unsigned char *p = (const unsigned char *)sc3_data_at_n(
            exe_image, VA_SETS + (uint32_t)i * SPRITE_SET_SIZE, SPRITE_SET_SIZE);

        if (p == NULL)
            return -1;
        memset(&melee_sets[i], 0, sizeof(melee_sets[i]));
        melee_sets[i].name = image_string(*(const uint32_t *)(p + 0x00));
        melee_sets[i].frames = p[0x04];
        melee_sets[i].count = p[0x05];
        melee_sets[i].pic1 = *(const uint32_t *)(p + 0x06);
        melee_sets[i].pic2 = *(const uint32_t *)(p + 0x0A);
        melee_sets[i].used = p[0x16];
    }

    /* --- the 27 ship templates ------------------------------------------- */
    if (melee_battle_load_ship_defs(exe_image) != 0)
        return -1;
    /* --- the fleet editor's tables: the slots, the catalogue, the side --- */
    if (melee_fleet_bind(exe_image) != 0)
        return -1;
    /* --- the menu bar's row tables (they live in _TEXT) ------------------ */
    if (melee_menubar_bind(exe_image) != 0)
        return -1;
    melee_bound = 1;
    return 0;
}

int melee_battle_is_bound(void)
{
    return melee_bound;
}

const struct melee_sprset *melee_battle_sprite_set(int n)
{
    if (n < 0 || n >= MELEE_SETS)
        return NULL;
    return &melee_sets[n];
}

/* --- sprite sets (../src/sprset2.c, sprset3.c) --------------------------- */
void sprite_set_free_frames(struct melee_sprset *s)
{
    if (s->sets1 != NULL) {
        sprite_array_free(s->sets1, s->count);
        free(s->sets1);
        s->sets1 = NULL;
    }
    if (s->sets2 != NULL) {
        sprite_array_free(s->sets2, s->count);
        free(s->sets2);
        s->sets2 = NULL;
    }
}

void sprite_set_load_frames(struct melee_sprset *s)
{
    unsigned id;
    int i;

    if (s == &melee_sets[0] || (s->sets1 != NULL && s->sets2 != NULL))
        return;
    if (s->count == 0)
        return;
    if (s->sets1 == NULL) {
        s->sets1 = (struct sprite *)malloc((size_t)s->count * sizeof(struct sprite));
        if (s->sets1 == NULL)
            return;
        for (i = 0; i < s->count; i++)
            s->sets1[i] = sprite_init();
        id = s->pic1;
        for (i = 0; i < s->count; i++) {
            if (load_sprite_sequence(&s->sets1[i], id, s->frames, 1) != s->frames) {
                sprite_set_free_frames(s);
                return;
            }
            id += s->frames;
        }
    }
    if (s->sets2 == NULL) {
        s->sets2 = (struct sprite *)malloc((size_t)s->count * sizeof(struct sprite));
        if (s->sets2 == NULL)
            return;
        for (i = 0; i < s->count; i++)
            s->sets2[i] = sprite_init();
        id = s->pic2;
        for (i = 0; i < s->count; i++) {
            if (load_sprite_sequence(&s->sets2[i], id, s->frames, 1) != s->frames) {
                sprite_set_free_frames(s);
                return;
            }
            id += s->frames;
        }
    }
}

void sprite_sets_gc(void)
{
    static const unsigned char keep[] = { 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13 };
    struct melee_obj *o;
    size_t k;
    int i;

    for (i = 0; i < MELEE_SETS; i++)
        melee_sets[i].used = 0;
    for (k = 0; k < sizeof(keep); k++)
        melee_sets[keep[k]].used = 1;
    for (o = game_melee_object_first(); o != NULL; o = o->next) {
        struct melee_sprset *s = (struct melee_sprset *)o->set;

        if (s != NULL)
            s->used = 1;
        if (o->owner != NULL) {
            for (i = 0; i < 5; i++)
                if (o->owner->sprites[i] != 0)
                    melee_sets[o->owner->sprites[i]].used = 1;
        }
    }
    for (i = 1; i < MELEE_SETS; i++)
        if (!melee_sets[i].used)
            sprite_set_free_frames(&melee_sets[i]);
}

void sprite_sets_free_all(void)
{
    int i;

    for (i = 1; i < MELEE_SETS; i++)
        sprite_set_free_frames(&melee_sets[i]);
}

void sprite_sets_preload_list(unsigned char *list, int n)
{
    int i;

    for (i = 0; i < n; i++)
        sprite_set_load_frames(&melee_sets[list[i]]);
}

/* --- ../src/mentity.c ---------------------------------------------------- */
void entity_set_sprite_set(struct melee_obj *o, unsigned char set)
{
    struct melee_sprset *s;

    if (set >= MELEE_SETS)
        return;
    s = &melee_sets[set];
    sprite_set_load_frames(s);
    o->frame = 0;
    o->f48 = 0;
    o->set = s;
}

char entity_get_sprite_set_idx(struct melee_obj *o)
{
    struct melee_sprset *s = (struct melee_sprset *)o->set;

    if (s != NULL)
        return (char)(s - melee_sets);
    return 0;
}

/* --- ../src/mentity2.c --------------------------------------------------- */
/* An object's `frame` picks one of the set's `count` sprites (`sets1[frame]`,
 * byte +0x05 of the set: `mov bl,[edx+5]` at 0x3EAB7, `mov dl,[edx+5]` at
 * 0x3EAE0), not one of the `frames` (+0x04) a sprite holds - those are the
 * facings of a 0x40 set.  Wrapping at `frames` kept every animated set
 * (1 frame x N sprites: the Zapsat, the explosions, the asteroids) on its
 * first sprite and ran a facing set's index past its one sprite. */
void entity_next_frame(struct melee_obj *o)
{
    struct melee_sprset *s = (struct melee_sprset *)o->set;

    if (s == NULL)
        return;
    if ((signed char)++o->frame >= (int)s->count)
        o->frame = 0;
}

void entity_prev_frame(struct melee_obj *o)
{
    struct melee_sprset *s = (struct melee_sprset *)o->set;

    if (s == NULL)
        return;
    if ((signed char)--o->frame < 0)
        o->frame = (unsigned char)(s->count - 1);
}

/* The "ship queues" of a side (`melee_queue_ship_push` and friends,
 * `../src/mentity2.c:29-59`): in fact the status icons of the side's ship in
 * the top bar - one picture per thing stuck on it: 0x87 an Orz marine
 * (`../src/w51490.c:68`), 0x88 an Owa paralysis (`../src/w521d0.c:132`), 0x89 a VUX
 * limpet (`../src/w54cd0.c:26`), 0x8A an Xchagger confusion (`../src/w55780.c:195`).
 * `melee_draw_hud_ships` draws them 7 pixels apart beside the side's crew box
 * (`../src/wip/mhudwip.c:79-81`), cleared when the side launches a ship.
 * The queue index is `(side & 2) >> 1` of the object flags (1 = player 0,
 * 2 = player 1).  PORT FIX (round 5): every change sets the IMAGE's
 * `dat_0c2204`, the byte `melee_frame_step` tests to redraw the bar
 * (game_melee_loop.c) and `melee_draw_hud_ships` clears (game_melee_view.c).
 * The port used to set a private `melee_queue_dirty` that nothing read, so the
 * bar was repainted only by a full `melee_redraw_scene` (a ship's launch, the
 * end of a pause, some hot keys) and a token that hit never showed. */
#define MELEE_QUEUE_SLOTS 16
#define VA_QUEUE_DIRTY    0x000C2204u   /* dat_0c2204: a queue changed */
static int queue_count[2];
static int queue_items[2][MELEE_QUEUE_SLOTS];

static void queue_changed(void)
{
    if (melee_image != NULL)
        MU(VA_QUEUE_DIRTY) = 1;
}

void melee_queue_ship_push(int side, int n)
{
    int k = (side & 2) >> 1;

    if ((unsigned)queue_count[k] < MELEE_QUEUE_SLOTS) {
        queue_items[k][queue_count[k]++] = n;
        queue_changed();
    }
}

void melee_queue_ship_remove(int side, int n)
{
    int k = (side & 2) >> 1;
    int i;

    for (i = 0; i < queue_count[k]; i++) {
        if (queue_items[k][i] == n) {
            queue_count[k]--;
            memmove(&queue_items[k][i], &queue_items[k][i + 1],
                    (size_t)(queue_count[k] - i) * sizeof(int));
            queue_changed();
            break;
        }
    }
}

void melee_queue_ship_clear(int side)
{
    queue_count[(side & 2) >> 1] = 0;
    queue_changed();
}

/* The two readers take the PLAYER (0/1), as `melee_draw_hud_ships` indexes
 * `dat_0c21fc[i]` / `dat_0e5ff0[i][j]` (`../src/wip/mhudwip.c:79-81`).  PORT FIX
 * (round 5): they used to take side flags and map 0 and 1 both to queue 0, so
 * player 1's box showed player 0's icons and its own never. */
int melee_queue_ship_count(int player)
{
    return queue_count[player & 1];
}

int melee_queue_ship_item(int player, int i, short *out)
{
    int k = player & 1;

    if (i < 0 || i >= queue_count[k])
        return 0;
    if (out != NULL)
        *out = (short)queue_items[k][i];
    return 1;
}

/* --- ../src/mentity4.c --------------------------------------------------- */
int entity_sprite_bottom_offset(struct melee_obj *o)
{
    struct melee_sprset *s = (struct melee_sprset *)o->set;
    struct surface *f;

    if (s != NULL && s->sets1 != NULL) {
        struct sprite *sp = &s->sets1[(signed char)o->frame];

        if (sp->used == 0 || sp->frames == NULL)
            return 0;
        f = sp->frames;
        return fixmul(((f->y - 0xF0) + (int)f->h) << 16, 0x2BDC1) >> 16;
    }
    return 0;
}

/* --- ../src/mentity5.c --------------------------------------------------- */
struct surface *entity_get_sprite_rect(struct melee_obj *o, struct srect *r)
{
    struct melee_sprset *s;
    struct sprite *sp;
    struct surface *f = NULL;

    if (o->f48 > 0) {
        r->x0 = (short)-o->f48;
        r->y0 = (short)-o->f48;
        r->x1 = o->f48;
        r->y1 = o->f48;
    } else if (o->set != NULL && (s = (struct melee_sprset *)o->set)->sets1 != NULL
               && (sp = &s->sets1[(signed char)o->frame])->used != 0 && sp->frames != NULL) {
        if (s->frames == 0x40) {
            unsigned idx = (unsigned char)(o->facing + 0x42) / 4;

            if (idx >= sp->used)
                idx = 0;
            f = &sp->frames[idx];
        } else {
            f = sp->frames;
        }
        r->x0 = (short)(fixmul((int)(f->x - 0x140) << 16, 0x2BDC1) >> 16);
        r->y0 = (short)(fixmul((int)(f->y - 0xF0) << 16, 0x2BDC1) >> 16);
        r->x1 = (short)(fixmul((int)((f->w + (f->x - 0x140))) << 16, 0x2BDC1) >> 16);
        r->y1 = (short)(fixmul((int)((f->h + (f->y - 0xF0))) << 16, 0x2BDC1) >> 16);
    } else {
        r->x0 = (short)(-fixmul(0xA0000, 0x2BDC1) >> 16);
        r->y0 = r->x0;
        r->x1 = (short)(fixmul(0xA0000, 0x2BDC1) >> 16);
        r->y1 = r->x1;
    }
    return f;
}

/* --- ../src/mship3.c: entity_play_animation ------------------------------ */
void entity_play_animation(struct melee_obj *o)
{
    if (o->wait > 0) {
        o->wait--;
        return;
    }
    entity_next_frame(o);
    o->wait = o->wait2;
    o->flags |= 0x20;
}

/* --- ../src/mobject.c: the two vector helpers the battle adds ------------- */
void vec_set_polar(struct melee_vec *v, int len, unsigned char a)
{
    v->angle = a;
    v->x = fixmul(len, fcos(a));
    v->y = fixmul(len, fsin(a));
}

void vec_get_scaled(struct melee_vec *v, int *x, int *y, short n)
{
    *x = v->x * n;
    *y = v->y * n;
}

/* --- ../src/mentity.c: the class and the colour ------------------------- */
void entity_set_class(struct melee_obj *o, unsigned char c)
{
    o->f48 = 0;
    switch (c) {
    case 1:
        entity_set_sprite_set(o, 1);
        break;
    case 2:
        o->f48 = (short)fixmul(0x10000, 0x2BDC1);        /* a circle's radius */
        break;
    }
    o->cls = c;
}

void entity_set_color(struct melee_obj *o, unsigned char c)
{
    o->color = c;
}

char entity_get_class(struct melee_obj *o)
{
    return (char)o->cls;
}

char entity_get_color(struct melee_obj *o)
{
    return (char)o->color;
}

/* --- ../src/mobject.c, wip/vecwip.c: the two arithmetic helpers a 64-bit
 * division and a square need ---------------------------------------------- */
int fixsq(int a)
{
    return fixmul(a, a);
}

/* `div64(lo, hi, d)` is the original's `idiv ebx` over edx:eax: a 64-bit
 * dividend of hi:lo divided by d, truncated to 32 bits. */
int div64(int lo, int hi, int d)
{
    long long n = ((long long)hi << 32) | (unsigned int)lo;

    if (d == 0)
        return 0;
    return (int)(int32_t)(n / d);
}

/* --- ../src/mrescale.c: a sprite set redrawn at another scale -------------
 * Every sprite of set N and its second picture (the collision mask) is scaled
 * by `sprite_scale_blit` into a new picture that replaces the old one; both are
 * centred on (320, 240) - the mask by the size of the *frame*, the original's
 * own quirk.  The destination surface comes from `capture_rect` of a corner of
 * the screen, which is how the original gets a scratch buffer (the blit then
 * overwrites every pixel of it). */
void melee_rescale_sprite_set(int n, int scale)
{
    struct sprite a, b;
    struct melee_sprset *s;
    int k, cnt;

    if (n < 0 || n >= MELEE_SETS || scale <= 0)
        return;
    s = &melee_sets[n];
    cnt = s->count;
    for (k = 0; k < cnt; k++) {
        if (s->sets1 == NULL || s->sets2 == NULL)
            return;
        if (s->sets1[k].frames == NULL || s->sets2[k].frames == NULL)
            continue;
        a = sprite_init();
        b = sprite_init();
        capture_rect(&a, 0, 0, s->sets1[k].frames->w * scale / 100,
                     s->sets1[k].frames->h * scale / 100);
        sprite_scale_blit(&a.surf, &s->sets1[k].surf, scale);
        sprite_free(&s->sets1[k]);
        clone_sprite(&a, &s->sets1[k]);
        s->sets1[k].surf.x = (short)(0x140 - a.surf.w / 2);
        s->sets1[k].surf.y = (short)(0xF0 - a.surf.h / 2);
        s->sets1[k].frames->x = (short)(0x140 - a.surf.w / 2);
        s->sets1[k].frames->y = (short)(0xF0 - a.surf.h / 2);
        sprite_free(&a);
        capture_rect(&b, 0, 0, s->sets2[k].frames->w * scale / 100,
                     s->sets2[k].frames->h * scale / 100);
        sprite_scale_blit(&b.surf, &s->sets2[k].surf, scale);
        sprite_free(&s->sets2[k]);
        clone_sprite(&b, &s->sets2[k]);
        s->sets2[k].surf.x = (short)(0x140 - a.surf.w / 2);
        s->sets2[k].surf.y = (short)(0xF0 - a.surf.h / 2);
        s->sets2[k].frames->x = (short)(0x140 - a.surf.w / 2);
        s->sets2[k].frames->y = (short)(0xF0 - a.surf.h / 2);
        sprite_free(&b);
    }
}
