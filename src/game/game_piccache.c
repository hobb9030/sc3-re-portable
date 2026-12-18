/* The game's picture cache, portable.  See game_piccache.h. */
#include "game_piccache.h"

#include "game_mem.h"
#include "game_video.h"
#include "game_files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct picture_cache_entry picture_cache[PICTURE_CACHE_MAX];
int picture_cache_owner;

/* ../src/piccache.c: the palette part a picture brought is kept with it and
 * written back into palette_lut when the picture is reused. */
extern struct palette_range picture_palette;
extern struct picture_entry picture_header;

void picture_cache_free_entry(struct picture_cache_entry *e)
{
    e->age = 0;
    sprite_free(&e->spr);
    if (e->pal) {
        free(e->pal);
        e->pal = NULL;
    }
}

int picture_cache_purge(void *p)
{
    unsigned short age;
    int i;
    unsigned j;

    age = 0xFFFF;
    for (i = 0; i < PICTURE_CACHE_MAX; i++) {
        if (p == (void *)picture_cache[i].spr.surf.pixels) {
            age = picture_cache[i].age;
            break;
        }
    }
    for (j = 0; j < PICTURE_CACHE_MAX; j++) {
        if (age <= picture_cache[j].age)
            picture_cache_free_entry(&picture_cache[j]);
    }
    return age < 0xFFFFu;
}

void init_picture_cache(void)
{
    unsigned i;

    for (i = 0; i < PICTURE_CACHE_MAX; i++) {
        picture_cache[i].spr = sprite_init();
        picture_cache[i].age = 0;
        picture_cache[i].pal = NULL;
    }
    /* the original registers the purge function with the memory manager */
    picture_cache_owner = mem_add_owner(picture_cache_purge, "PIC (CACHE)");
}

struct sprite *get_cached_picture(unsigned id, unsigned count)
{
    struct picture_cache_entry *e, *best;
    unsigned i;
    int j, oldest;

    if (!picture_cache_owner)
        init_picture_cache();
    for (j = 0; j < PICTURE_CACHE_MAX; j++)
        picture_cache[j].age++;
    for (e = picture_cache, i = 0; i < PICTURE_CACHE_MAX; i++, e++) {
        best = e;
        if (id == e->spr.id && count == e->spr.used) {
            e->age = 0;
            if (e->pal) {
                memcpy(palette_lut + e->pal_first, e->pal, (size_t)e->pal_count);
                palette_lut_changed();
                {
                    const char *trace = getenv("SC3_PIC_TRACE");

                    if (trace != NULL && *trace != '\0') {
                        FILE *t = fopen(trace, "a");

                        if (t != NULL) {
                            fprintf(t, "cache HIT 0x%08X: restored %d byte(s) of palette at %d\n",
                                    (unsigned)id, (int)e->pal_count, (int)e->pal_first);
                            fclose(t);
                        }
                    }
                }
            }
            goto done;
        }
    }
    best = picture_cache;
    oldest = 0;
    for (e = picture_cache, i = 0; i < PICTURE_CACHE_MAX; i++, e++) {
        if (e->spr.used == 0) {
            best = e;
            break;
        }
        if (e->age > oldest) {
            oldest = e->age;
            best = e;
        }
    }
    picture_cache_free_entry(best);
    load_sprite_sequence(&best->spr, id, (int)count, 1);

    if (best->spr.used == 1 && picture_header.has_palette) {
        best->pal = malloc((size_t)picture_palette.count);
        if (best->pal != NULL) {
            memcpy(best->pal, palette_lut + picture_palette.first, (size_t)picture_palette.count);
            best->pal_first = picture_palette.first;
            best->pal_count = picture_palette.count;
        }
    }
done:
    return &best->spr;
}

void picture_cache_flush(void)
{
    unsigned i;

    for (i = 0; i < PICTURE_CACHE_MAX; i++)
        picture_cache_free_entry(&picture_cache[i]);
}
