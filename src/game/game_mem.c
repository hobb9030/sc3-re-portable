/* The game's movable-memory API on top of the host allocator. */
#include "game_mem.h"

#include <stdlib.h>
#include <string.h>

typedef struct mem_header {
    unsigned size;
} mem_header;

static unsigned live_bytes;
static int live_blocks;

unsigned char **mem_alloc(unsigned size)
{
    unsigned char **handle;
    unsigned char *data;

    if (size == 0)
        size = 1;

    handle = (unsigned char **)malloc(sizeof(unsigned char *));
    if (handle == NULL)
        return NULL;

    data = (unsigned char *)malloc(sizeof(mem_header) + (size_t)size);
    if (data == NULL) {
        free(handle);
        return NULL;
    }
    ((mem_header *)data)->size = size;
    *handle = data + sizeof(mem_header);
    memset(*handle, 0, (size_t)size);   /* create_surface zeroes it again, like the original */

    live_bytes += size;
    live_blocks++;
    return handle;
}

void mem_free(void *h)
{
    unsigned char **handle = (unsigned char **)h;
    unsigned char *data;
    mem_header *header;

    if (handle == NULL || *handle == NULL)
        return;
    data = *handle - sizeof(mem_header);
    header = (mem_header *)data;
    live_bytes -= header->size;
    live_blocks--;
    free(data);
    *handle = NULL;
    free(handle);
}

void mem_set_owner(void *handle, int owner)
{
    (void)handle;
    (void)owner;
}

void mem_lock(void *handle)
{
    (void)handle;
}

void mem_unlock(void *handle)
{
    (void)handle;
}

unsigned mem_bytes_allocated(void)
{
    return live_bytes;
}

int mem_live_blocks(void)
{
    return live_blocks;
}

/* ../src/mem.c: the owner table of the original (15 slots, a purge function and
 * a name each).  The port keeps no table - there is nothing to purge - but it
 * has to answer "an owner id" because callers store it and test it against 0. */
int mem_add_owner(int (*fn)(void *p), const char *name)
{
    static int next_owner = 0x100;

    (void)fn;
    (void)name;
    return next_owner++;
}

void memxor(unsigned char *p, int c, int n)
{
    while (n-- != 0)
        *p++ ^= (unsigned char)c;
}

unsigned char *memxor2(unsigned char *d, unsigned char *s, int n)
{
    while (n-- != 0)
        *d++ ^= *s++;
    return d;
}
