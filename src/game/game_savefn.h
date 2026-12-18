/* The story callbacks a save file stores as code offsets - see game_savefn.c. */
#ifndef SC3_GAME_SAVEFN_H
#define SC3_GAME_SAVEFN_H

/* What a callback is used as: the three slots a save file holds. */
#define SAVEFN_KIND_QUEUE   'Q'     /* an event of the queue: int (*)(void)          */
#define SAVEFN_KIND_ARRIVE  'A'     /* a fleet's on_arrive: int (*)(int, short)      */
#define SAVEFN_KIND_MEET    'M'     /* a fleet's on_meet: int (*)(int, int)          */

typedef void (*savefn_any)(void);

/* The offset the original writes for FN (`fn - sub_010010`), 0 for NULL.  A
 * function the table does not know is written as 0 and reported on stderr. */
int savefn_offset(int kind, savefn_any fn);

/* The function a saved offset stands for, NULL for 0.  An offset the table does
 * not know (or one of the wrong kind) is reported and comes back NULL. */
savefn_any savefn_from_offset(int kind, int off);

/* FN's address in SC3.EXE, 0 when the table does not know it (no message). */
unsigned savefn_address(int kind, savefn_any fn);

/* How many offsets the loads since the last reset could not resolve. */
int  savefn_unresolved(void);
void savefn_reset_unresolved(void);

#endif /* SC3_GAME_SAVEFN_H */
