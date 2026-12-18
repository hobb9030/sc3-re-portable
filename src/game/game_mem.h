/* The game's movable-memory API, without DOS.
 *
 * The original manager (../src/mem.c) carves one block of protected memory and
 * one of conventional memory, keeps a sorted table of 16-byte block records,
 * compacts movable blocks and lets owners register purge functions.  None of
 * that has a meaning outside DOS: the host allocator is already a manager, and
 * nothing here is ever locked, moved or purged.
 *
 * What has to survive is the *shape* of the API, because ported code keeps its
 * signature: `mem_alloc` returns a handle (`unsigned char **`, the way
 * `struct surface.pixels` is declared), and the memory behind it is reached as
 * `*handle`.
 */
#ifndef SC3_GAME_MEM_H
#define SC3_GAME_MEM_H

#include "sc3/sc3_types.h"

/* A movable block: the handle the game stores, already zeroed. */
unsigned char **mem_alloc(unsigned size);
void mem_free(void *handle);

/* No-ops of the original: an owner is only interesting for purging, and a
 * movable block is never actually moved.  Kept so ported code compiles and
 * reads like the original. */
void mem_set_owner(void *handle, int owner);
void mem_lock(void *handle);
void mem_unlock(void *handle);

/* Diagnostics for the self tests: a leak shows up as a non-zero block count. */
unsigned mem_bytes_allocated(void);
int mem_live_blocks(void);

/* ../src/mem.c: an owner registers a purge function that the manager may call
 * when memory runs short ("PIC (CACHE)", 15 owners in the original).  The port
 * has nothing to purge - the host allocates - so this only hands out a non-zero
 * id, which is all a caller checks. */
int mem_add_owner(int (*fn)(void *p), const char *name);

/* ../src/memxor.c */
void memxor(unsigned char *p, int c, int n);
unsigned char *memxor2(unsigned char *d, unsigned char *s, int n);

#endif /* SC3_GAME_MEM_H */
