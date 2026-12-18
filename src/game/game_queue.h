/* The game's event queue, portable.
 *
 * Ported from ../src/queue.c (0x10010-0x1022F: `queue_clear`,
 * `queue_schedule_event`, `queue_cancel_event`, `queue_is_scheduled`,
 * `queue_run_due_events`) and ../src/queue2.c (`save_chunk_queu`,
 * `load_chunk_queu`).
 *
 * The queue is a small sorted list of "call this function on this world day"
 * records: 32 entries of (function pointer, day), ordered by day.  The game uses
 * it for the story and for the dialogue slots ("the ship leaves in N days").
 *
 * The state is the game's workspace, not data of the image, so the port keeps its
 * own array - except `world_day`, which the rest of the game advances and which
 * therefore stays the image's own variable (0x0E5820, bound by game_colony).
 */
#ifndef SC3_GAME_QUEUE_H
#define SC3_GAME_QUEUE_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#define SC3_QUEUE_MAX 32

SC3_PACK_PUSH
struct qevent {
    int (*fn)(void);            /* +0x00: the callback, called when the day comes */
    int day;                    /* +0x04: the world day it is due                 */
};
SC3_PACK_POP

extern struct qevent event_queue[SC3_QUEUE_MAX];
extern int queue_count;
extern int queue_last_day;      /* 0x0AE574: the day the queue last ran */

/* Binds `world_day` inside the loaded image.  0 on success. */
int  queue_init(const sc3_data *data);
int  queue_ready(void);

/* --- ../src/queue.c ------------------------------------------------------ */
void queue_clear(void);
void queue_schedule_event(int (*fn)(void), int delay);
void queue_cancel_event(int (*fn)(void));
char queue_is_scheduled(int (*fn)(void));
void queue_run_due_events(void);

/* --- ../src/queue2.c (the save layer is a stand-in: game_hooks.c) -------- */
void save_chunk_queu(void);
void load_chunk_queu(void);

/* The world day the queue compares against (the image's `world_day`). */
int  world_day(void);
int  world_day(void);
int *queue_world_day_ptr(void);   /* the bound variable itself, for the tests */

#endif /* SC3_GAME_QUEUE_H */
