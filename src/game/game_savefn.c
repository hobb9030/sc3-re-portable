/* The story callbacks of a save file.
 *
 * The original stores a callback - an event of the queue (QUEU,
 * `../src/queue2.c`) and a fleet's two handlers (FLEE, `../src/fleetsav.c`,
 * `../src/fltload.c`) - as its distance from the start of the code,
 * `fn - sub_010010`, and adds `sub_010010` back on load.  The port's callbacks
 * are host functions, so the same offset needs a table: the address each of them
 * has in SC3.EXE (`game_savefn_table.h`, written by
 * `tools/generators/gensavefn.py` from the calls of the port's own sources).
 *
 * PORT-ONLY, and why it exists: the port used to write 0 for every callback and
 * read NULL back, so the first new day after a load called the queue's NULL
 * (`queue_run_due_events`, pc 0) - "a save of the port crashes when it is
 * loaded" - and every fleet of the story lost its meeting handler.  With the
 * table the port writes what the original writes, so the port's saves and the
 * DOS build's saves are the same thing again.
 */
#include "game_savefn.h"

#include <stdio.h>
#include <stddef.h>

#define SAVEFN_CODE_BASE 0x00010010

/* the declarations: the table's functions all live in game_story.c */
#define SAVEFN_Q(f, va) int f(void);
#define SAVEFN_A(f, va) int f(int, short);
#define SAVEFN_M(f, va) int f(int, int);
#include "game_savefn_table.h"
#undef SAVEFN_Q
#undef SAVEFN_A
#undef SAVEFN_M

struct savefn_entry {
    int        va;
    int        kind;
    savefn_any fn;
};

static const struct savefn_entry savefn_table[] = {
#define SAVEFN_Q(f, va) { va, SAVEFN_KIND_QUEUE, (savefn_any)f },
#define SAVEFN_A(f, va) { va, SAVEFN_KIND_ARRIVE, (savefn_any)f },
#define SAVEFN_M(f, va) { va, SAVEFN_KIND_MEET, (savefn_any)f },
#include "game_savefn_table.h"
#undef SAVEFN_Q
#undef SAVEFN_A
#undef SAVEFN_M
};

#define SAVEFN_COUNT ((int)(sizeof(savefn_table) / sizeof(savefn_table[0])))

static int savefn_misses;

int savefn_offset(int kind, savefn_any fn)
{
    int i;

    if (fn == NULL)
        return 0;
    for (i = 0; i < SAVEFN_COUNT; i++)
        if (savefn_table[i].fn == fn && savefn_table[i].kind == kind)
            return savefn_table[i].va - SAVEFN_CODE_BASE;
    fprintf(stderr, "save: a %c callback at %p is not in the save table - written as 0\n",
            kind, (void *)(size_t)fn);
    return 0;
}

unsigned savefn_address(int kind, savefn_any fn)
{
    int i;

    for (i = 0; fn != NULL && i < SAVEFN_COUNT; i++)
        if (savefn_table[i].fn == fn && savefn_table[i].kind == kind)
            return (unsigned)savefn_table[i].va;
    return 0;
}

savefn_any savefn_from_offset(int kind, int off)
{
    int i;
    int va;

    if (off == 0)
        return NULL;
    va = off + SAVEFN_CODE_BASE;
    for (i = 0; i < SAVEFN_COUNT; i++)
        if (savefn_table[i].va == va && savefn_table[i].kind == kind)
            return savefn_table[i].fn;
    savefn_misses++;
    fprintf(stderr, "load: the %c callback 0x%06X of the save is unknown - dropped\n", kind,
            (unsigned)va);
    return NULL;
}

int savefn_unresolved(void)
{
    return savefn_misses;
}

void savefn_reset_unresolved(void)
{
    savefn_misses = 0;
}
