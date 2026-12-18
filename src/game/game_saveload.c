/* The game's save files - see game_saveload.h.
 *
 * The chunk bodies are the original's: `../src` already carries save_chunk_diag /
 * load_chunk_diag (game_dialog.c) and save_chunk_queu / load_chunk_queu
 * (game_queue.c); the rest come from the decompilation, where each one is a run
 * of `load_read_raw` calls over a table.  The offsets below are that
 * decompilation's, and `test_saveload` walks the retail `RESTART.DAT` chunk by
 * chunk to prove the layout: GOLB 323, DIAG 8736, QUEU 260, SYST 792, PLAN 2056,
 * RACE 145, OBJS 984, DIGS 336, then COLO (26 colonies) and FLEE (98 fleets,
 * 256 ships), with the stamp on the last four bytes.
 */
#include "game_saveload.h"
#include "game_log.h"
#include "game_savefn.h"

#include "game_colony.h"
#include "game_dialog.h"
#include "game_files.h"
#include "game_fleet.h"
#include "game_mem.h"    /* mem_alloc, mem_free */
#include "game_hooks.h"
#include "game_iface.h"     /* restore_loaded_view */
#include "game_objects.h"
#include "game_queue.h"
#include "game_story.h"     /* the scenario fleets' handlers */
#include "game_world.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* A fleet's two callbacks are stored as code offsets, `fn - 0x010010`
 * (../src/fleetsav.c); game_savefn.c maps the port's functions to them. */
static const sc3_data *sl_data;
static int sl_handle;                   /* 0x0B0010: the open save handle, 0 = none */
static int sl_buffer_use;               /* 0x0B000C: the transfer buffer's cursor   */
static int sl_eof;                      /* PORT-ONLY: a read ran past the file's end */
static int sl_stamp_ok;
static long sl_chunk_bytes[16];
char *save_header;                      /* 0x0B0004: the 0x50-byte block, or NULL */

int saveload_init_world(const sc3_data *data)
{
    sl_data = data;
    sl_handle = 0;
    sl_buffer_use = 0;
    sl_stamp_ok = 0;
    memset(sl_chunk_bytes, 0, sizeof(sl_chunk_bytes));
    return data != NULL ? 0 : -1;
}

int saveload_ready(void)
{
    return sl_data != NULL;
}

int saveload_stamp_ok(void)
{
    return sl_stamp_ok;
}

/* --- the two primitives (0x18230, 0x18290) ------------------------------
 * With a handle the bytes go to the file; without one they move through the
 * image's transfer buffer at `*0x0B0008 + *0x0B000C`.  The retail build has no
 * buffer set there, so the port copies nothing and only advances the cursor -
 * which is exactly what the original does, and why `save_game(NULL)` produces
 * nothing on a build without the netplay buffer. */
static void *transfer_buffer(void)
{
    int **pp = (int **)sc3_data_at(sl_data, 0x000B0008u);
    uint8_t *base;

    if (pp == NULL || *pp == NULL)
        return NULL;
    base = (uint8_t *)(uintptr_t)*pp;
    return base + sl_buffer_use;
}

void save_write_raw(const void *p, unsigned n)
{
    if (sl_handle != 0) {
        write_handle(sl_handle, p, (int)n);
        return;
    }
    {
        uint8_t *dst = (uint8_t *)transfer_buffer();

        if (dst != NULL && p != NULL)
            memcpy(dst, p, n);
    }
    sl_buffer_use += (int)n;
}

void load_read_raw(void *p, unsigned n)
{
    if (p != NULL)
        memset(p, 0, n);
    if (sl_handle != 0) {
        /* PORT-ONLY: a read that comes up short means the file ended inside a
         * chunk.  The original cannot tell - its reads return nothing - and the
         * sentinel loops of the chunks (`idx == -1` ends them) then read zeros
         * for ever: loading a file whose chunk layout does not match the shape
         * the loader assumes (an 80-byte header it does not have, a colony count
         * that is not one) HUNG the game with no output at all.  `sl_eof` is what
         * the loops below stop on, and `load_game` refuses the file. */
        if (read_handle(sl_handle, p, (int)n) < (int)n)
            sl_eof = 1;
        return;
    }
    {
        const uint8_t *src = (const uint8_t *)transfer_buffer();

        if (src != NULL && p != NULL)
            memcpy(p, src, n);
    }
    sl_buffer_use += (int)n;
}

/* --- the chunk file ----------------------------------------------------- */

typedef void (*chunk_fn)(void);

static const chunk_fn save_order[] = {
    save_chunk_header, save_chunk_golb, save_chunk_diag, save_chunk_queu,
    save_chunk_syst, save_chunk_plan, save_chunk_race, save_chunk_objs,
    save_chunk_digs, save_chunk_colo, save_chunk_flee
};

static const chunk_fn load_order[] = {
    load_chunk_header, load_chunk_golb, load_chunk_diag, load_chunk_queu,
    load_chunk_syst, load_chunk_plan, load_chunk_race, load_chunk_objs,
    load_chunk_digs, load_chunk_colo, load_chunk_flee
};

#define SAVE_CHUNKS ((int)(sizeof(save_order) / sizeof(save_order[0])))

int saveload_chunk_count(void)
{
    return SAVE_CHUNKS;
}

long saveload_chunk_size(int index)
{
    if (index < 0 || index >= SAVE_CHUNKS)
        return 0;
    return sl_chunk_bytes[index];
}

int save_game(const char *name)
{
    uint8_t stamp[4];
    int i;

    sl_buffer_use = 0;
    memset(sl_chunk_bytes, 0, sizeof(sl_chunk_bytes));
    game_log("save: %s", name != NULL ? name : "(the transfer buffer)");
    if (name != NULL) {
        sl_handle = game_files_open_path(name, (char *)"w+b");
        if (sl_handle == 0) {
            game_log("save: cannot create %s", name);
            return 0;
        }
    }
    for (i = 0; i < SAVE_CHUNKS; i++) {
        unsigned before = tell_handle(sl_handle);

        save_order[i]();
        sl_chunk_bytes[i] = (long)tell_handle(sl_handle) - (long)before;
    }
    stamp[0] = (uint8_t)(SC3_SAVE_STAMP & 0xFF);
    stamp[1] = (uint8_t)((SC3_SAVE_STAMP >> 8) & 0xFF);
    stamp[2] = (uint8_t)((SC3_SAVE_STAMP >> 16) & 0xFF);
    stamp[3] = (uint8_t)((SC3_SAVE_STAMP >> 24) & 0xFF);
    save_write_raw(stamp, 4);
    if (name != NULL) {
        close_handle(sl_handle);
        sl_handle = 0;
    }
    return 1;
}

int load_game(const char *name)
{
    uint8_t stamp[4];
    int i;

    sl_buffer_use = 0;
    sl_stamp_ok = 0;
    sl_eof = 0;
    memset(sl_chunk_bytes, 0, sizeof(sl_chunk_bytes));
    game_log("load: %s", name != NULL ? name : "(the transfer buffer)");
    if (name != NULL) {
        sl_handle = game_files_open_path(name, (char *)"rb");
        if (sl_handle == 0) {
            game_log("load: cannot open %s", name);
            return 0;
        }
    }
    for (i = 0; i < SAVE_CHUNKS; i++) {
        unsigned before = tell_handle(sl_handle);

        load_order[i]();
        sl_chunk_bytes[i] = (long)tell_handle(sl_handle) - (long)before;
    }
    load_read_raw(stamp, 4);
    sl_stamp_ok = (stamp[0] == (uint8_t)(SC3_SAVE_STAMP & 0xFF)
                   && stamp[1] == (uint8_t)((SC3_SAVE_STAMP >> 8) & 0xFF)
                   && stamp[2] == (uint8_t)((SC3_SAVE_STAMP >> 16) & 0xFF)
                   && stamp[3] == (uint8_t)((SC3_SAVE_STAMP >> 24) & 0xFF)) ? 1 : 0;
    if (name != NULL) {
        close_handle(sl_handle);
        sl_handle = 0;
    }
    /* PORT-ONLY, and the reason is a hang, not a nicety: a file whose chunks
     * ended early (`sl_eof`) or whose stamp is not the game's has been loaded
     * into the live world already, and the original would go on and play that
     * garbage.  Refusing it here is what makes the menu answer "no game was
     * loaded" instead of entering a half-built world - and it is the check the
     * Load dialog needed: a save written with a name header (the dialog's) read
     * through a loader that assumed no header, or the other way round, is caught
     * here instead of in the sentinel loops. */
    if (sl_eof || !sl_stamp_ok) {
        restore_loaded_view();
        return 0;
    }
    restore_loaded_view();
    return 1;
}

/* --- the chunks --------------------------------------------------------- */

/* HEADER: 0x50 bytes from the buffer the save/load dialog allocates (../src
 * savedlg4.c: `if (save_header) save_write_raw(save_header, 0x50)`).  It is NULL
 * until a dialog runs, which is why the retail `RESTART.DAT` starts with the GOLB
 * bytes at offset 0 and a saved file has no header either. */
void save_chunk_header(void)
{
    if (save_header != NULL)
        save_write_raw(save_header, SC3_SAVE_HEADER_SIZE);
}

void load_chunk_header(void)
{
    if (save_header != NULL)
        load_read_raw(save_header, SC3_SAVE_HEADER_SIZE);
}

/* GOLB: 159 records of {pointer, size} in the *code* object at 0x28AFC, each
 * naming one mutable global of the image and how many bytes of it a save keeps
 * (323 bytes in all).  Nothing here needs to know which global is which. */
#define GOLB_TABLE_BYTES 0x3BA

void save_chunk_golb(void)
{
    const uint8_t *tbl = (const uint8_t *)sc3_data_code_at(sl_data, SC3_SAVE_GOLB_TABLE_VA,
                                                          GOLB_TABLE_BYTES);
    int i;

    if (tbl == NULL)
        return;
    for (i = 0; i < GOLB_TABLE_BYTES; i += 6) {
        uint32_t ptr;
        unsigned short size;
        const void *src;

        memcpy(&ptr, tbl + i, 4);
        memcpy(&size, tbl + i + 4, 2);
        src = sc3_data_at(sl_data, ptr);
        if (src != NULL)
            save_write_raw(src, size);
    }
}

void load_chunk_golb(void)
{
    const uint8_t *tbl = (const uint8_t *)sc3_data_code_at(sl_data, SC3_SAVE_GOLB_TABLE_VA,
                                                          GOLB_TABLE_BYTES);
    int i;

    if (tbl == NULL)
        return;
    for (i = 0; i < GOLB_TABLE_BYTES; i += 6) {
        uint32_t ptr;
        unsigned short size;
        void *dst;

        memcpy(&ptr, tbl + i, 4);
        memcpy(&size, tbl + i + 4, 2);
        dst = sc3_data_at(sl_data, ptr);
        if (dst != NULL)
            load_read_raw(dst, size);
    }
}

/* SYST: three 2-byte fields of every 0x1A-byte star system - +0x08, +0x10 and
 * +0x12. */
void save_chunk_syst(void)
{
    int i;

    for (i = 0; i < SC3_SYSTEM_COUNT; i++) {
        const uint8_t *rec = (const uint8_t *)system_get((short)i);

        if (rec == NULL)
            continue;
        save_write_raw(rec + 0x08, 2);
        save_write_raw(rec + 0x10, 2);
        save_write_raw(rec + 0x12, 2);
    }
}

void load_chunk_syst(void)
{
    int i;

    for (i = 0; i < SC3_SYSTEM_COUNT; i++) {
        uint8_t *rec = (uint8_t *)system_get((short)i);

        if (rec == NULL)
            continue;
        load_read_raw(rec + 0x08, 2);
        load_read_raw(rec + 0x10, 2);
        load_read_raw(rec + 0x12, 2);
    }
}

/* PLAN: one 2-byte field of every 0x2C-byte planet - +0x02, its flags. */
void save_chunk_plan(void)
{
    int i;

    for (i = 0; i < SC3_PLANET_COUNT; i++) {
        const uint8_t *rec = (const uint8_t *)planet_get((short)i);

        if (rec == NULL)
            continue;
        save_write_raw(rec + 0x02, 2);
    }
}

void load_chunk_plan(void)
{
    int i;

    for (i = 0; i < SC3_PLANET_COUNT; i++) {
        uint8_t *rec = (uint8_t *)planet_get((short)i);

        if (rec == NULL)
            continue;
        load_read_raw(rec + 0x02, 2);
    }
}

/* RACE: 5 of the 0x15 bytes of every race - +0x00 (the flags), +0x02 (the class)
 * and +0x03 (the dialogue node). */
void save_chunk_race(void)
{
    int i;

    for (i = 0; i < SC3_RACE_COUNT; i++) {
        const uint8_t *rec = (const uint8_t *)race_get((signed char)i);

        if (rec == NULL)
            continue;
        save_write_raw(rec, 2);
        save_write_raw(rec + 2, 1);
        save_write_raw(rec + 3, 2);
    }
}

void load_chunk_race(void)
{
    int i;

    for (i = 0; i < SC3_RACE_COUNT; i++) {
        uint8_t *rec = (uint8_t *)race_get((signed char)i);

        if (rec == NULL)
            continue;
        load_read_raw(rec, 2);
        load_read_raw(rec + 2, 1);
        load_read_raw(rec + 3, 2);
    }
}

/* OBJS: 8 of the 0x22 bytes of every object - +0x00 (where it is), +0x08 (its
 * flags) and +0x0A (its amount). */
void save_chunk_objs(void)
{
    int i;

    for (i = 0; i < SC3_OBJECT_COUNT; i++) {
        const uint8_t *rec = (const uint8_t *)object_get((signed char)i);

        if (rec == NULL)
            continue;
        save_write_raw(rec, 2);
        save_write_raw(rec + 0x08, 2);
        save_write_raw(rec + 0x0A, 4);
    }
}

void load_chunk_objs(void)
{
    int i;

    for (i = 0; i < SC3_OBJECT_COUNT; i++) {
        uint8_t *rec = (uint8_t *)object_get((signed char)i);

        if (rec == NULL)
            continue;
        load_read_raw(rec, 2);
        load_read_raw(rec + 0x08, 2);
        load_read_raw(rec + 0x0A, 4);
    }
}

/* DIGS: 0xC bytes of every 0x16-byte dig site - +0x06 the object, +0x0D the
 * progress, +0x11 the rate, +0x0B the flags, +0x12 the kind, +0x13 the spare
 * byte and +0x14 the crew.  `needed` (+0x07) and `planet` are not saved. */
void save_chunk_digs(void)
{
    int i;

    for (i = 0; i < SC3_DIGSITE_COUNT; i++) {
        const uint8_t *rec = (const uint8_t *)digsite_get((short)i);

        if (rec == NULL)
            continue;
        save_write_raw(rec + 0x06, 1);
        save_write_raw(rec + 0x0D, 4);
        save_write_raw(rec + 0x11, 1);
        save_write_raw(rec + 0x0B, 2);
        save_write_raw(rec + 0x12, 1);
        save_write_raw(rec + 0x13, 1);
        save_write_raw(rec + 0x14, 2);
    }
}

void load_chunk_digs(void)
{
    int i;

    for (i = 0; i < SC3_DIGSITE_COUNT; i++) {
        uint8_t *rec = (uint8_t *)digsite_get((short)i);

        if (rec == NULL)
            continue;
        load_read_raw(rec + 0x06, 1);
        load_read_raw(rec + 0x0D, 4);
        load_read_raw(rec + 0x11, 1);
        load_read_raw(rec + 0x0B, 2);
        load_read_raw(rec + 0x12, 1);
        load_read_raw(rec + 0x13, 1);
        load_read_raw(rec + 0x14, 2);
    }
}

/* COLO: the count, that many 0x50-byte records, and the colony clock.  The list
 * is the port's own host array, so it is reallocated rather than read into the
 * image (the original does the same: free + malloc + read). */
void save_chunk_colo(void)
{
    int count = colony_count;

    save_write_raw(&count, 4);
    if (count > 0 && colony_list != NULL)
        save_write_raw(colony_list, (unsigned)count * 0x50u);
    save_write_raw(colony_time_ptr(), 4);
}

void load_chunk_colo(void)
{
    int count;

    load_read_raw(&count, 4);
    /* the original mallocs whatever the file says; a negative or absurd count is
     * a corrupt save, so the port keeps the list empty there instead */
    if (count < 0 || count > 0x1000)
        count = 0;
    free(colony_list);
    colony_list = NULL;
    colony_count = count;
    if (count > 0) {
        colony_list = (struct colony *)malloc((size_t)count * 0x50u);
        if (colony_list == NULL) {
            colony_count = 0;
        } else {
            memset(colony_list, 0, (size_t)count * 0x50u);
            load_read_raw(colony_list, (unsigned)count * 0x50u);
        }
    }
    load_read_raw(colony_time_ptr(), 4);
}

/* FLEE: the fleet array size, then per fleet an index and 0x2B bytes of its
 * record (everything but the count at +0x2B and the ship list at +0x2C, with the
 * two callback slots stored as code offsets), then a -1; then per ship an index
 * and its 4 bytes, then a -1. */
#define FLEE_BYTES 0x2Bu

void save_chunk_flee(void)
{
    int n = fleet_count();
    int i;

    save_write_raw(&n, 4);
    for (i = 0; i < n; i++) {
        struct fleet *f = fleet_get(i);
        uint8_t rec[FLEE_BYTES];
        int off;

        if (f == NULL)
            continue;
        save_write_raw(&i, 4);
        memcpy(rec, f, 0x23);
        off = savefn_offset(SAVEFN_KIND_ARRIVE, (savefn_any)f->on_arrive);
        memcpy(rec + 0x23, &off, 4);
        off = savefn_offset(SAVEFN_KIND_MEET, (savefn_any)f->on_meet);
        memcpy(rec + 0x27, &off, 4);
        save_write_raw(rec, FLEE_BYTES);
    }
    i = -1;
    save_write_raw(&i, 4);
    for (i = 0; i < n; i++) {
        struct ship *s;

        for (s = fleet_ship_next(i, NULL); s != NULL; s = s->next) {
            save_write_raw(&i, 4);
            save_write_raw(s, 4);
        }
    }
    i = -1;
    save_write_raw(&i, 4);
}

void load_chunk_flee(void)
{
    int n;
    int idx;

    /* the original destroys every fleet, frees the array, reads the new size and
     * mallocs that many records */
    fleets_free_for_load();
    load_read_raw(&n, 4);
    if (n < 0 || n > 0x4000)
        n = 0;
    fleets_alloc_for_load(n);

    for (;;) {
        uint8_t rec[FLEE_BYTES];
        struct fleet *f;
        int arrive_off, meet_off;

        load_read_raw(&idx, 4);
        if (idx == -1 || sl_eof)
            break;                      /* PORT-ONLY: no sentinel, no loop for ever */
        load_read_raw(rec, FLEE_BYTES);
        f = fleet_slot(idx);
        if (f == NULL)
            continue;
        memcpy(f, rec, 0x23);
        memcpy(&arrive_off, rec + 0x23, 4);
        memcpy(&meet_off, rec + 0x27, 4);
        f->on_arrive = (int (*)(int, short))savefn_from_offset(SAVEFN_KIND_ARRIVE, arrive_off);
        f->on_meet = (int (*)(int, int))savefn_from_offset(SAVEFN_KIND_MEET, meet_off);
        f->count = 0;
        f->ships = NULL;
    }
    for (;;) {
        uint8_t ship[4];
        struct ship *s;

        load_read_raw(&idx, 4);
        if (idx == -1 || sl_eof)
            break;                      /* PORT-ONLY: the same bound for the ships */
        load_read_raw(ship, 4);
        if (fleet_slot(idx) == NULL)
            continue;
        s = fleet_add_ship(idx, (signed char)ship[0], (signed char)ship[1]);
        if (s != NULL) {
            s->b2 = ship[2];
            s->kind = ship[3];
        }
    }
}

/* --- ../src/savegame.c: the chunk "registration" -------------------------
 * The names are the original's, and so is what they do: `save_register_chunk`
 * and `load_register_chunk` *call* the body they are handed (the `tag` is
 * ignored - in the original the table is a straight call list, which is why the
 * order of the chunks is the format).  The port keeps its own `save_order` /
 * `load_order` arrays; these wrappers are how `save_game`/`load_game` now walk
 * them, so a ported body reads exactly like ../src's. */
void save_register_chunk(char *tag, void (*f)(void))
{
    SC3_UNUSED(tag);
    if (f != NULL)
        f();
}

void load_register_chunk(char *tag, void (*f)(void))
{
    SC3_UNUSED(tag);
    if (f != NULL)
        f();
}

/* --- ../src/savegame.c: a save collected in memory -----------------------
 * `sub_017f60` is the "save, then hand me the bytes" pair the netplay link
 * uses: `save_game(NULL)` writes through the port's buffer handles (the
 * original's `save_mem_pos` is the length the first pass measured) and the
 * second pass fills the block that was allocated for it.  The port has no link,
 * but the mechanism is the same one `save_game(NULL)` already is - the two
 * functions are ported so a caller that wants the bytes has them. */
static unsigned char **save_mem_block;
static unsigned save_mem_pos;

/* the length of the last save: the chunk lengths and the four stamp bytes */
static unsigned save_mem_length(void)
{
    unsigned total = 4;
    int i;

    for (i = 0; i < SAVE_CHUNKS; i++)
        total += (unsigned)sl_chunk_bytes[i];
    return total;
}

char sub_017f60(void)
{
    sub_017f90();
    save_game(NULL);                    /* the first pass measures */
    save_mem_pos = save_mem_length();
    save_mem_block = mem_alloc(save_mem_pos);
    if (save_mem_block == NULL)
        return 0;
    save_game(NULL);                    /* the second pass fills */
    return 1;
}

void sub_017f90(void)
{
    if (save_mem_block != NULL) {
        mem_free(save_mem_block);
        save_mem_block = NULL;
    }
    save_mem_pos = 0;
}

/* the collected save, for a caller (and the test): its bytes and its length */
const unsigned char *save_memory_bytes(unsigned *len)
{
    if (len != NULL)
        *len = save_mem_pos;
    return save_mem_block != NULL ? *save_mem_block : NULL;
}
