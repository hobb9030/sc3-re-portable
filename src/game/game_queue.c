/* The game's event queue, portable.  See game_queue.h. */
#include "game_queue.h"

#include "game_colony.h"
#include "game_hooks.h"
#include "game_saveload.h"
#include "game_savefn.h"
#include "game_log.h"

#include <stdio.h>

#include <string.h>

struct qevent event_queue[SC3_QUEUE_MAX];
int queue_count;
int queue_last_day;

static int *world_day_var;      /* 0x0E5820, the game's own day counter */
static int queue_ok;

int queue_init(const sc3_data *data)
{
    queue_ok = 0;
    world_day_var = (int *)sc3_data_at_n(data, SC3_WORLD_DAY_VA, sizeof(int));
    if (world_day_var == NULL)
        return -1;
    queue_count = 0;
    queue_last_day = 0;
    memset(event_queue, 0, sizeof(event_queue));
    queue_ok = 1;
    return 0;
}

int queue_ready(void)
{
    return queue_ok;
}

int world_day(void)
{
    if (world_day_var == NULL)
        return 0;
    return *world_day_var;
}

int *queue_world_day_ptr(void)
{
    return world_day_var;
}

/* The start of the code: the saved callbacks are stored as offsets from it. */
void sub_010010(void)
{
}

void queue_clear(void)
{
    queue_count = 0;
}

void queue_schedule_event(int (*fn)(void), int delay)
{
    int i, n, day;

    if (fn == NULL || (unsigned)queue_count >= SC3_QUEUE_MAX)
        return;
    day = world_day() + delay;
    for (i = 0; i < queue_count; i++)
        if (day <= event_queue[i].day)
            break;
    for (n = queue_count; n > i; n--)
        event_queue[n] = event_queue[n - 1];
    event_queue[i].day = day;
    event_queue[i].fn = fn;
    queue_count++;
}

void queue_cancel_event(int (*fn)(void))
{
    int i;

    for (i = 0; i < queue_count; i++)
        if (fn == event_queue[i].fn)
            break;
    if (i < queue_count) {
        for (; i < queue_count; i++)
            event_queue[i] = event_queue[i + 1];
        event_queue[i].fn = NULL;
        event_queue[i].day = 0;
        queue_count--;
    }
}

char queue_is_scheduled(int (*fn)(void))
{
    int i;

    for (i = 0; i < queue_count; i++)
        if (fn == event_queue[i].fn)
            return 1;
    return 0;
}

void queue_run_due_events(void)
{
    int i, r;
    int (*fn)(void);

    if (queue_last_day == world_day())
        return;
    queue_last_day = world_day();
    for (i = 0; i < queue_count && world_day() >= event_queue[i].day;) {
        fn = event_queue[i].fn;
        /* PORT-ONLY: the run log names the story event by its address in
         * SC3.EXE (the save table's, game_savefn.c) */
        game_log("story event 0x%06X on day %d",
                 savefn_address(SAVEFN_KIND_QUEUE, (savefn_any)fn), world_day());
        r = fn();
        if (r == -1) {
            queue_cancel_event(fn);
        } else if (r > 0) {
            queue_cancel_event(fn);
            queue_schedule_event(fn, r);
        } else {
            event_queue[i].day = world_day();
            i++;
        }
    }
}

/* --- ../src/queue2.c ----------------------------------------------------
 * The save chunk stores each callback as an offset from the start of the code
 * (`fn - sub_010010`); the port's callbacks are host functions, and
 * game_savefn.c maps them to the address the same function has in SC3.EXE and
 * back.  The port used to write 0 and load NULL, and the first new day after a
 * load called that NULL (`queue_run_due_events`): the crash of "a save of the
 * port does not load". */
void save_chunk_queu(void)
{
    unsigned i;
    int e[2];

    save_write_raw(&queue_count, 4);
    for (i = 0; i < SC3_QUEUE_MAX; i++) {
        e[0] = savefn_offset(SAVEFN_KIND_QUEUE, (savefn_any)event_queue[i].fn);
        e[1] = event_queue[i].day;
        save_write_raw(e, 8);
    }
}

void load_chunk_queu(void)
{
    unsigned i;
    int e[2];
    int n, dropped;

    load_read_raw(&queue_count, 4);
    if (queue_count < 0 || queue_count > SC3_QUEUE_MAX)
        queue_count = 0;
    for (i = 0; i < SC3_QUEUE_MAX; i++) {
        load_read_raw(e, 8);
        event_queue[i].fn = (int (*)(void))savefn_from_offset(SAVEFN_KIND_QUEUE, e[0]);
        event_queue[i].day = e[1];
    }
    /* PORT-ONLY: an event whose callback did not resolve (a save of an older port,
     * which wrote 0 for every callback, or an offset the table lacks) cannot be
     * run - the original would jump to it.  It is dropped, so the queue keeps
     * only what can be called, and the loss is reported. */
    dropped = 0;
    for (i = 0, n = 0; i < (unsigned)queue_count; i++) {
        if (event_queue[i].fn == NULL) {
            dropped++;
            continue;
        }
        event_queue[n++] = event_queue[i];
    }
    for (i = (unsigned)n; i < (unsigned)queue_count; i++) {
        event_queue[i].fn = NULL;
        event_queue[i].day = 0;
    }
    queue_count = n;
    if (dropped > 0)
        fprintf(stderr, "load: %d story event(s) of the queue had no callback (a save of an "
                        "older port?) and were dropped\n", dropped);
}
