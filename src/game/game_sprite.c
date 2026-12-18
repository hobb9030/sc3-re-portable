/* The game's sprite module: picture packs, sprites, sequences, drawing. */
#include "game_sprite.h"

#include "game_draw.h"
#include "game_files.h"
#include "game_mem.h"
#include "game_piccache.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- state of the module (../src/sprite.h) ------------------------------- */
int picture_file;
short draw_x, draw_y;
short draw_saved_x, draw_saved_y;
int sprite_keep_packed;
struct picture_pack picture_packs[3];
struct picture_pack *picture_pack;
struct palette_range picture_palette;
struct picture_entry picture_header;

static int mouse_on;            /* no cursor layer in the port yet */

/* --- ../src/sprite.c: open_picture_pack ---------------------------------- */
int open_picture_pack(int id)
{
    int i;
    int best;

    for (i = 0; i < 3; i++)
        picture_packs[i].age++;
    i = 0;
    while (i < 3) {
        /* The original's cache starts with every pack marked `id = -1`, so a
         * closed pack never matches.  The port's array is zeroed instead, and a
         * zeroed pack *does* match pack 0 - which made `read_picture_header(1)`,
         * the main menu's background and the first picture id of the whole game,
         * fail until something had opened another pack.  The `file != 0` test is
         * exactly what the -1 stands for. */
        if (picture_packs[i].file != 0 && id == picture_packs[i].id) {
            picture_file = picture_packs[i].file;
            picture_packs[i].age = 0;
            picture_pack = &picture_packs[i];
            return 1;
        }
        i++;
    }
    best = picture_packs[0].age;
    picture_pack = &picture_packs[0];
    for (i = 1; i < 3; i++) {
        if (picture_packs[i].age > best) {
            best = picture_packs[i].age;
            picture_pack = &picture_packs[i];
        }
    }
    if (picture_pack->file != 0) {
        file_close(picture_pack->file);
        picture_pack->file = 0;
        picture_pack->age = 0;
        picture_pack->id = -1;
        picture_pack->count = 0;
        if (picture_pack->index != NULL) {
            mem_free(picture_pack->index);
            picture_pack->index = NULL;
        }
    }
    if ((picture_file = open_asset_file(0, id)) == 0)
        return 0;
    read_handle(picture_file, &picture_pack->count, 2);
    picture_pack->index = (struct picture_entry **)mem_alloc(
        (unsigned)picture_pack->count * (unsigned)sizeof(struct picture_entry));
    mem_set_owner(picture_pack->index, 7);
    if (picture_pack->index == NULL) {
        file_close(picture_file);
        picture_pack->count = 0;
        return 0;
    }
    file_read(picture_file, *picture_pack->index,
              (unsigned)picture_pack->count * (unsigned)sizeof(struct picture_entry));
    picture_pack->id = id;
    picture_pack->age = 0;
    picture_pack->file = picture_file;
    return 1;
}

/* --- ../src/sprite.c: read_picture_header -------------------------------- */
int read_picture_header(int id)
{
    if (!open_picture_pack((unsigned short)(id >> 16)))
        return 0;
    if ((unsigned short)id >= picture_pack->count)
        return 0;
    picture_header = (*picture_pack->index)[(unsigned short)id];
    seek_asset(picture_file, picture_header.offset);
    if (picture_header.has_palette) {
        read_handle(picture_file, &picture_palette, 4);
        if (picture_palette.count) {
            read_handle(picture_file, palette_lut + picture_palette.first, picture_palette.count);
            palette_lut_changed();
        }
    }
    /* SC3_PIC_TRACE=<file>: every header read, its palette range and the picture
     * - the cheapest way to name what overwrote a screen's palette */
    {
        const char *trace = getenv("SC3_PIC_TRACE");

        if (trace != NULL && *trace != '\0') {
            FILE *t = fopen(trace, "a");

            if (t != NULL) {
                fprintf(t, "read_picture_header(0x%08X) pack %u rec %u has_palette %d first %d count %d\n",
                        (unsigned)id, (unsigned)(id >> 16) & 0xFFFFu, (unsigned)id & 0xFFFFu,
                        (int)picture_header.has_palette, (int)picture_palette.first,
                        (int)picture_palette.count);
                fclose(t);
            }
        }
    }
    return 1;
}

/* --- ../src/sprite.c: sprite_init ---------------------------------------- */
struct sprite sprite_init(void)
{
    struct sprite s;

    s.magic = SPRITE_MAGIC;
    s.id = 0;
    s.used = 0;
    s.cur = 0;
    s.frames = NULL;
    memset(&s.surf, 0, sizeof(s.surf));
    s.mode = 0;
    return s;
}

/* --- ../src/sprload.c ---------------------------------------------------- */
int sprite_set_keep_packed(int keep)
{
    int old = sprite_keep_packed;

    sprite_keep_packed = keep;
    return old;
}

int load_sprite(struct sprite *s, unsigned id)
{
    unsigned char **pixels;
    struct surface *u;

    if (s == NULL || s->magic != SPRITE_MAGIC)
        return 0;
    if (s->used)
        return 0;
    s->id = id;
    if (!read_picture_header(id))
        return 0;
    if (picture_header.w != 0 && picture_header.h != 0) {
        if ((pixels = mem_alloc(picture_header.size)) == NULL)
            return 0;
        init_surface(&s->surf, pixels, picture_header.x, picture_header.y,
                     picture_header.w, picture_header.h, picture_header.size);
        s->surf.packed = (char)((picture_header.w * picture_header.h != (int)picture_header.size)
                                    ? 1 : 0);
        if ((unsigned)file_read(picture_file, *pixels, picture_header.size) != picture_header.size) {
            sprite_free(s);
            return 0;
        }
        if (!sprite_keep_packed && s->surf.packed) {
            if ((u = decompress_surface(&s->surf, 1)) == NULL)
                return 0;
            s->surf = *u;
        }
        mem_set_owner(s->surf.pixels, s->surf.packed ? 9 : 10);
    }
    s->used = 1;
    s->frames = &s->surf;
    s->mode = picture_header.mode;
    return 1;
}

int load_sprite_unpacked(struct sprite *s, unsigned id)
{
    int old = sprite_set_keep_packed(0);
    int r = load_sprite(s, id);

    sprite_set_keep_packed(old);
    return r;
}

int load_sprite_packed(struct sprite *s, unsigned id)
{
    int old = sprite_set_keep_packed(1);
    int r = load_sprite(s, id);

    sprite_set_keep_packed(old);
    return r;
}

/* --- ../src/sprload.c: sprite_blit_into / sprite_array_free -------------- */
void sprite_blit_into(struct sprite *dst, struct sprite *src)
{
    struct surface *f, *d;

    if (dst == NULL || src == NULL || dst->magic != SPRITE_MAGIC || src->magic != SPRITE_MAGIC)
        return;
    f = next_sprite_frame(src);
    d = next_sprite_frame(dst);
    if (d->packed)
        return;
    /* A frame's x/y are where the picture sits on the screen, not an offset into
     * its surface: the original's frames are whole-screen stamps, while a ported
     * frame is a tight w*h surface (draw_sprite reads them the same way).  So the
     * source starts at 0,0 and the picture lands at its own screen position,
     * measured from the destination's placement.  Taking the original's offset
     * arithmetic literally made the swap empty: sw - f->x went negative. */
    blit_engine((short)src->mode, f, 0, 0, (short)(f->w - 1), (short)(f->h - 1),
                d, (short)(d->x + f->x), (short)(d->y + f->y));
}

void sprite_array_free(struct sprite *a, int n)
{
    int i;

    if (a == NULL)
        return;
    for (i = 0; i < n; i++)
        sprite_free(&a[i]);
}

/* 0x64000: a picture by id, blitted into another sprite (../src/sprload.c).
 * The original trusts the pack; the port checks what load_sprite answers. */
int sprite_draw_picture_into(struct sprite *dst, unsigned id)
{
    struct sprite s;

    s = sprite_init();
    if (!load_sprite(&s, id))
        return 0;
    sprite_blit_into(dst, &s);
    sprite_free(&s);
    return 1;
}

/* --- ../src/wip/sprfree.c ------------------------------------------------ */
void sprite_free(struct sprite *s)
{
    int i;

    if (s == NULL || s->magic != SPRITE_MAGIC || !s->used)
        return;
    if (s->frames) {
        if (s->frames == &s->surf) {
            release_surface_pixels(s->frames);
        } else {
            /* ../src releases a pair of frames that share their pixels once
             * (`repeat` 2).  Frames share them in other ways too: an empty
             * picture (w or h 0) in a sequence keeps the previous frame's surface
             * (`load_sprite` allocates nothing for it), so a sequence can hold
             * the same block three times, or apart.  The DOS heap shrugged a
             * second free of a handle off (`*handle` was already 0); the port's
             * `mem_free` frees the handle itself, and the second free read freed
             * memory - a crash in the battle's `sprite_sets_gc` after a ship's
             * death.  So every block is released once, at its last frame (the
             * release clears that frame's pointer, so the test looks ahead, at
             * frames that still hold theirs). */
            for (i = 0; i < s->used; i++) {
                int k;

                for (k = i + 1; k < s->used; k++)
                    if (s->frames[k].pixels == s->frames[i].pixels)
                        break;
                if (k == s->used)
                    release_surface_pixels(&s->frames[i]);
            }
            free(s->frames);
        }
    }
    s->id = 0;
    s->used = 0;
    s->cur = 0;
    s->frames = NULL;
    memset(&s->surf, 0, sizeof(s->surf));
    s->mode = 0;
}

/* --- ../src/wip/sprseq.c: load_sprite_sequence --------------------------- */
int load_sprite_sequence(struct sprite *s, unsigned id, int count, int repeat)
{
    struct sprite tmp;
    int n, j;

    if (s == NULL || s->magic != SPRITE_MAGIC)
        return 0;
    if (s->used)
        return 0;
    s->id = id;
    if (count < 2) {
        s->frames = &s->surf;
    } else {
        if ((s->frames = (struct surface *)malloc((size_t)count * sizeof(struct surface))) == NULL)
            return 0;
    }
    tmp = sprite_init();
    for (n = 0; n < count;) {
        if (!load_sprite(&tmp, id))
            break;
        for (j = 0; j < repeat && n < count; j++) {
            s->frames[n++] = tmp.surf;
            id++;
        }
        tmp.used = 0;
    }
    s->used = (unsigned char)n;
    s->mode = picture_header.mode;
    return n;
}

/* --- ../src/sprdraw.c ---------------------------------------------------- */
struct surface *next_sprite_frame(struct sprite *s)
{
    int n;
    unsigned char c;

    n = s->used;
    if (n < 2)
        return s->frames;
    c = s->cur;
    s->cur = (unsigned char)(c + 1 < n ? c + 1 : 0);
    return &s->frames[c];
}

void sprite_get_rect(struct sprite *s, struct rect *r)
{
    if (!s->used) {
        r->x = 0;
        r->y = 0;
        r->w = 0;
        r->h = 0;
        return;
    }
    if (s->used == 1) {
        r->x = s->frames->x;
        r->y = s->frames->y;
        r->w = (short)s->frames->w;
        r->h = (short)s->frames->h;
    } else {
        r->x = s->frames[s->cur].x;
        r->y = s->frames[s->cur].y;
        r->w = (short)s->frames[s->cur].w;
        r->h = (short)s->frames[s->cur].h;
    }
}

void set_sprite_xy(struct sprite *s, short x, short y)
{
    struct surface *f;

    if (s == NULL || s->magic != SPRITE_MAGIC || !s->used)
        return;
    if (s->used == 1)
        f = s->frames;
    else
        f = &s->frames[s->cur];
    f->x = x;
    f->y = y;
}

void draw_sprite_at(struct sprite *s, short x, short y)
{
    set_sprite_xy(s, x, y);
    draw_sprite(s);
}

/* 0x63FD0: a picture by id, through the cache.  The original trusts the cache to
 * always answer; the port has to check, because a run without the CD's packs
 * asks for a picture that is not there. */
int draw_picture_id(unsigned id)
{
    struct sprite *s = get_cached_picture(id, 1);

    if (s == NULL || !s->used)
        return 0;
    draw_sprite(s);
    return 1;
}

void draw_sprite(struct sprite *s)
{
    struct surface *f;
    int x1, y1, x2, y2;

    if (s == NULL || s->magic != SPRITE_MAGIC || !s->used)
        return;
    f = next_sprite_frame(s);
    if (f->w == 0 || f->h == 0)
        return;
    x1 = f->x + draw_x;
    y1 = f->y + draw_y;
    x2 = x1 + f->w - 1;
    y2 = y1 + f->h - 1;
    draw_begin_rect((short)x1, (short)y1, (short)x2, (short)y2);
    blit_clipped((short)s->mode, f, 0, 0, (short)x1, (short)y1, (short)x2, (short)y2);
    draw_end();
}

/* --- the cursor bracket (../src/mousedrw.c) ------------------------------ */
void draw_begin_rect(short x1, short y1, short x2, short y2)
{
    short t;

    (void)x2;
    (void)y2;
    if (!mouse_on)
        return;
    draw_busy++;
    if (x1 > x2) {
        t = x1;
        x1 = x2;
        x2 = t;
    }
    if (y1 > y2) {
        t = y1;
        y1 = y2;
        y2 = t;
    }
}

void draw_end(void)
{
    if (!mouse_on)
        return;
    draw_busy--;
}

/* The same bracket without a rectangle (0x067D00, 84 callers in the original:
 * it hides the cursor before drawing and lets draw_end present the frame).
 * The text contexts use it around their output. */
void draw_begin(void)
{
    if (!mouse_on)
        return;
    draw_busy++;
}

/* ../src/mousedrw.c:34: how many draw brackets are open.  `orbit_object_menu`
 * uses it to start a bracket only when nobody above it did. */
short get_draw_depth(void)
{
    return (short)draw_busy;
}

/* The draw origin of the original's drawing layer (the cursor and viewport
 * module at 0x067xxx, never decompiled): every sprite, capture_rect and the
 * dialog's text are offset by it.  The port keeps it in draw_x/draw_y. */
void set_draw_origin(int x, int y)
{
    draw_x = (short)x;
    draw_y = (short)y;
}

void get_draw_origin(int *x, int *y)
{
    if (x != NULL)
        *x = draw_x;
    if (y != NULL)
        *y = draw_y;
}

/* ../src/sprite.c:195 - one level of saved origin, which is all the original
 * has (`draw_saved_x`/`draw_saved_y`). */
void push_draw_origin(int x, int y)
{
    draw_saved_x = draw_x;
    draw_saved_y = draw_y;
    draw_x = (short)x;
    draw_y = (short)y;
}

/* ../src/sprite.c:203. */
void pop_draw_origin(void)
{
    draw_x = draw_saved_x;
    draw_y = draw_saved_y;
}

/* --- ../src/sprcap.c ----------------------------------------------------- */
int capture_rect(struct sprite *s, int x1, int y1, int x2, int y2)
{
    int h, w;
    int r;

    if (s == NULL || s->magic != SPRITE_MAGIC)
        return 0;
    if (s->used)
        return 0;
    s->id = 0x7FFF0000u;
    w = x2 - x1 + 1;
    h = y2 - y1 + 1;
    if (w < 1 || h < 1)
        return 0;
    x1 += draw_x;
    x2 += draw_x;
    y2 += draw_y;
    y1 += draw_y;
    r = create_surface(&s->surf, (short)x1, (short)y1, (short)w, (short)h);
    if (r)
        return 0;
    draw_begin_rect((short)x1, (short)y1, (short)x2, (short)y2);
    blit_raw((short)x1, (short)y1, (short)x2, (short)y2, &s->surf, 0, 0);
    draw_end();
    s->used = 1;
    s->frames = &s->surf;
    return 1;
}

int clone_sprite(struct sprite *src, struct sprite *dst)
{
    int r;

    if (src == NULL || src->magic != SPRITE_MAGIC)
        return 0;
    if (src->used != 1)
        return 0;
    if (dst == NULL || dst->magic != SPRITE_MAGIC)
        return 0;
    if (dst->used)
        sprite_free(dst);
    *dst = *src;
    r = create_surface(&dst->surf, src->surf.x, dst->surf.y, (short)src->surf.w,
                       (short)src->surf.h);
    if (r)
        return 0;
    memcpy(*dst->surf.pixels, *src->surf.pixels, src->surf.size);
    dst->frames = &dst->surf;
    return 1;
}
