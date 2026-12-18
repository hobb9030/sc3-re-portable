/* The game's picture cache, portable.
 *
 * Ported from ../src/piccache.c (0x6E430-0x6E6B0): 128 loaded pictures, each
 * kept as a sprite sequence together with the palette part it brought
 * (`picture_palette`), reused oldest first.  `get_cached_picture` is what every
 * screen uses to put a picture or a portrait on the screen: it either returns the
 * cached one - restoring the palette bytes it saved - or loads the sequence,
 * evicting the least recently used entry.
 *
 * The only thing that does not survive is the purge hook: the original registers
 * `picture_cache_purge` with the DOS memory manager under the owner "PIC
 * (CACHE)" so that a low-memory situation can drop pictures.  The port's mem
 * layer has no owner table (see game_mem.h), so nothing purges the cache and the
 * registry call is a no-op that returns a non-zero id.
 */
#ifndef SC3_GAME_PICCACHE_H
#define SC3_GAME_PICCACHE_H

#include "sc3/sc3_types.h"

#include "game_sprite.h"

#define PICTURE_CACHE_MAX 128

SC3_PACK_PUSH
struct picture_cache_entry {                /* 0x28 bytes */
    unsigned short age;                     /* +0x00 */
    struct sprite spr;                      /* +0x02 */
    void *pal;                              /* +0x20: the palette part saved with it */
    short pal_first, pal_count;             /* +0x24 */
};
SC3_PACK_POP

extern struct picture_cache_entry picture_cache[PICTURE_CACHE_MAX];
extern int picture_cache_owner;

/* --- ../src/piccache.c --------------------------------------------------- */
void picture_cache_free_entry(struct picture_cache_entry *e);
int  picture_cache_purge(void *p);
void init_picture_cache(void);
struct sprite *get_cached_picture(unsigned id, unsigned count);
void picture_cache_flush(void);

#endif /* SC3_GAME_PICCACHE_H */
