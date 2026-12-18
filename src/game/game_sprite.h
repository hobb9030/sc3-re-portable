/* The game's sprite module, portable.
 *
 * Ported from ../src: sprite.c (open_picture_pack, read_picture_header,
 * sprite_init), sprload.c (load_sprite, load_sprite_unpacked/packed,
 * sprite_blit_into, sprite_array_free), sprdraw.c (next_sprite_frame,
 * sprite_get_rect, set_sprite_xy, draw_sprite, draw_sprite_at), sprcap.c
 * (capture_rect, clone_sprite), sprfree.c and sprseq.c
 * (load_sprite_sequence) - all of them byte-exact in the reconstruction except
 * the two drafts, which were verified behaviourally with equiv.py.
 *
 * A picture id is the game's encoding: `(pack << 16) | record`, e.g.
 * 210 << 16 | 4 is record 4 of STAR210.PIC.  Records with a palette update
 * `palette_lut` the way read_picture_header does (only the range the record
 * names), and packed records go through the ported LZ+Huffman decoder.
 */
#ifndef SC3_GAME_SPRITE_H
#define SC3_GAME_SPRITE_H

#include "sc3/sc3_types.h"

#include "game_video.h"

#define SPRITE_MAGIC 0xA712

/* ../src/sprite.h, unchanged: 0x1E bytes. */
SC3_PACK_PUSH
struct sprite {
    unsigned short magic;       /* +0x00 */
    unsigned id;                /* +0x02: picture id (pack << 16 | record) */
    unsigned char used;         /* +0x06: number of frames, 0 = empty       */
    unsigned char cur;          /* +0x07: next frame to draw                */
    struct surface *frames;     /* +0x08: &surf or an allocated array       */
    struct surface surf;        /* +0x0C */
    unsigned char mode;         /* +0x1D: blit mode                         */
};

struct rect {
    short x, y, w, h;
};

struct picture_entry {          /* 0x14 bytes, one record of a pack's index */
    unsigned offset;
    unsigned size;
    unsigned char mode;
    char has_palette;
    short x, y;
    short w, h;
    short f12;
};

struct picture_pack {
    short age;
    int id;
    int file;
    unsigned short count;
    struct picture_entry **index;
};

struct palette_range {
    short first, count;
};
SC3_PACK_POP

/* --- state --------------------------------------------------------------- */
extern int picture_file;
extern short draw_x, draw_y;
extern int sprite_keep_packed;
extern struct picture_pack picture_packs[3];
extern struct picture_pack *picture_pack;
extern struct palette_range picture_palette;
extern struct picture_entry picture_header;

/* --- ../src/sprite.c ----------------------------------------------------- */
int  open_picture_pack(int id);
int  read_picture_header(int id);
struct sprite sprite_init(void);

/* --- ../src/sprload.c ---------------------------------------------------- */
int  load_sprite(struct sprite *s, unsigned id);
int  load_sprite_unpacked(struct sprite *s, unsigned id);
int  load_sprite_packed(struct sprite *s, unsigned id);
int  sprite_set_keep_packed(int keep);
void sprite_blit_into(struct sprite *dst, struct sprite *src);
void sprite_array_free(struct sprite *a, int n);
/* 0x64000: a picture by id, blitted into another sprite (1 when it was). */
int  sprite_draw_picture_into(struct sprite *dst, unsigned id);

/* --- ../src/sprfree.c, ../src/wip/sprseq.c ------------------------------- */
void sprite_free(struct sprite *s);
int  load_sprite_sequence(struct sprite *s, unsigned id, int count, int repeat);

/* --- ../src/sprdraw.c ---------------------------------------------------- */
struct surface *next_sprite_frame(struct sprite *s);
void sprite_get_rect(struct sprite *s, struct rect *r);
void set_sprite_xy(struct sprite *s, short x, short y);
void draw_sprite(struct sprite *s);
void draw_sprite_at(struct sprite *s, short x, short y);
/* 0x63FD0: a picture by id through the cache (1 when it was drawn). */
int  draw_picture_id(unsigned id);

/* --- ../src/sprcap.c ----------------------------------------------------- */
int  capture_rect(struct sprite *s, int x1, int y1, int x2, int y2);
int  clone_sprite(struct sprite *src, struct sprite *dst);

/* The cursor bracket of draw_sprite.  The port has no mouse-cursor layer yet,
 * so these are the original's path for "the cursor is not installed":
 * draw_begin_rect returns immediately and draw_end has nothing to present. */
void draw_begin_rect(short x1, short y1, short x2, short y2);
void draw_begin(void);
void draw_end(void);

/* The draw origin (../src: the cursor/viewport module, 0x067xxx): sprites,
 * capture_rect and the dialog text are offset by it. */
void set_draw_origin(int x, int y);
void get_draw_origin(int *x, int *y);
/* ../src/mousedrw.c:34 - how many draw brackets are open (the port's `draw_busy`) */
short get_draw_depth(void);
/* ../src/sprite.c:195 and :203 - the one-level save every screen uses around a
 * sprite (`push_draw_origin(x - r, y - r); draw_sprite(...); pop_draw_origin();`) */
void push_draw_origin(int x, int y);
void pop_draw_origin(void);

#endif /* SC3_GAME_SPRITE_H */
