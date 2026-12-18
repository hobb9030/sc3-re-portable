/* The game's text ids on top of SC3STR.DAT. */
#include "game_text.h"

#include "sc3/sc3_path.h"

#include <stdio.h>
#include <string.h>

#define TEXT_CACHE_SIZE  0xC00      /* the original's cache buffer (3072 bytes) */
#define TEXT_CACHE_SLOTS 32         /* the original's (id, offset, age) records  */

typedef struct text_cache_entry {
    unsigned       id;
    unsigned short off;
    unsigned short age;
} text_cache_entry;

static sc3_strdat database;
static int database_open;

static char cache_buf[TEXT_CACHE_SIZE];
static unsigned short cache_used;
static text_cache_entry cache[TEXT_CACHE_SLOTS];
static int cache_count;

int text_database_open(const char *path, char *err, size_t errcap)
{
    text_database_close();
    if (sc3_strdat_open(path, &database, err, errcap) != 0)
        return -1;
    database_open = 1;
    cache_used = 0;
    cache_count = 0;
    memset(cache, 0, sizeof(cache));
    return 0;
}

void text_database_close(void)
{
    sc3_strdat_close(&database);
    database_open = 0;
    cache_used = 0;
    cache_count = 0;
}

int text_database_is_open(void)
{
    return database_open;
}

const sc3_strdat *text_database(void)
{
    return database_open ? &database : NULL;
}

/* ../src/gwfile.c:164 - drop the oldest text from the cache: its bytes leave
 * `cache_buf` (the rest moves down), its slot leaves the list and every later
 * slot's offset moves down by its length. */
static void sub_013430(void)
{
    unsigned short i, best, n, rest, off;
    short idx;

    if (cache_count == 0)
        return;
    idx = -1;
    best = 0;
    for (i = 0; i < (unsigned short)cache_count; i++) {
        if (best < cache[i].age) {
            best = cache[i].age;
            idx = (short)i;
        }
    }
    if (idx < 0)
        return;
    off = cache[idx].off;
    for (n = 0; cache_buf[off + n]; n++)
        ;
    n++;
    rest = (unsigned short)(cache_used - off - n);
    if (rest)
        memmove(cache_buf + off, &cache_buf[off + n], rest);
    cache_used = (unsigned short)(cache_used - n);
    rest = (unsigned short)(cache_count - idx - 1);
    if (rest)
        memmove(&cache[idx], &cache[idx + 1], (size_t)rest * sizeof(cache[0]));
    cache_count--;
    for (i = (unsigned short)idx; i < (unsigned short)cache_count; i++)
        cache[i].off = (unsigned short)(cache[i].off - n);
}

unsigned char *text_get(unsigned char *id)
{
    unsigned key;
    unsigned file;
    unsigned num;
    int i;
    int j;
    int len;
    char scratch[TEXT_CACHE_SIZE];

    if (((unsigned)(size_t)id & 0xFF000000u) != 0xF0000000u)
        return id;                          /* a plain string */
    if (!database_open)
        return NULL;

    key = (unsigned)(size_t)id & 0xFFFFFFu;
    for (i = 0; i < cache_count; i++) {
        if (cache[i].id == key) {
            for (j = 0; j < i; j++)
                cache[j].age++;
            for (j = i + 1; j < cache_count; j++)
                cache[j].age++;
            cache[i].age = 0;
            return (unsigned char *)cache_buf + cache[i].off;
        }
    }

    file = key >> 16;
    num = key & 0xFFFFu;
    if ((int)file >= sc3_strdat_segments(&database)
            || (int)num >= sc3_strdat_records(&database, (int)file))
        return NULL;

    len = sc3_strdat_get(&database, (int)file, (int)num, scratch, sizeof(scratch));
    if (len < 0)
        return NULL;

    /* ../src/wip/gwfilwip.c:207-215 - make room by dropping the oldest texts,
     * then one more slot when the id list is nearly full */
    while (cache_used + (unsigned short)len >= TEXT_CACHE_SIZE) {
        if (cache_count == 0) {
            fprintf(stderr, "text cache: %u + %d does not fit %d bytes\n",
                    cache_used, len, TEXT_CACHE_SIZE);
            return NULL;
        }
        sub_013430();
    }
    if ((unsigned)(cache_count + 1) >= 0x20u)
        sub_013430();
    /* the original's strcpy writes len + 1 bytes; its own bound is one short
     * (PORTING.md item 5), so the port keeps it from overrunning */
    if (cache_used + (size_t)len + 1u > TEXT_CACHE_SIZE)
        return NULL;

    memcpy(cache_buf + cache_used, scratch, (size_t)len + 1);
    for (i = 0; i < cache_count; i++)
        cache[i].age++;
    cache[cache_count].id = key;
    cache[cache_count].off = cache_used;
    cache[cache_count].age = 0;
    cache_count++;
    cache_used = (unsigned short)(cache_used + len + 1);
    return (unsigned char *)cache_buf + cache[cache_count - 1].off;
}
