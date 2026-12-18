/* The game's save files - ../src savegame.c and the chunk modules
 * (savechunks, loadchunks), SC3.EXE 0x17F20-0x182CD plus a chunk writer and a
 * chunk reader per subsystem.
 *
 * A save is a flat list of chunks: `save_game` opens the file, calls each
 * `save_chunk_*` in a fixed order (each writes its own bytes) and appends a
 * 4-byte stamp, `0x42861537` little-endian.  `load_game` does the same in
 * reverse.  There are no tags or lengths in the file - the order *is* the
 * format, which is why the layout below is the contract:
 *
 *   header 0x50 | GOLB 323 | DIAG 8736 | QUEU 260 | SYST 792 | PLAN 2056
 *   RACE 145 | OBJS 984 | DIGS 336 | COLO 4+n*0x50+4 | FLEE ... | stamp 4
 *
 * (the header is written only when a header buffer is set - the retail
 * `RESTART.DAT` has none, which is why its GOLB starts at offset 0).  The
 * numbers are not guesses: `test_saveload` walks the retail file chunk by chunk
 * and checks that the stamp lands on the last byte.
 *
 * `save_write_raw`/`load_read_raw` are the two primitives.  With a handle open
 * they read and write the file; with no handle they copy through the image's
 * transfer buffer (0x0B0004..-0x0B0008), which is how a save is collected for
 * the netplay code without touching the disk.
 *
 * Two things do not survive a round trip, because they are *code* addresses of
 * the original and the port's are host functions: the fleet callbacks
 * (+0x23/+0x27) and the scheduled queue events.  The original stores each as an
 * offset from 0x010010; the port stores 0 and restores NULL, and the two fleet
 * callbacks the scenario installs (`sub_011e70`, `sub_011e80`) are recognised by
 * their offset and re-bound, so a save from the retail game keeps them.
 */
#ifndef SC3_GAME_SAVELOAD_H
#define SC3_GAME_SAVELOAD_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#define SC3_SAVE_STAMP        0x42861537u
#define SC3_SAVE_HEADER_VA    0x000B0004u   /* the 0x50-byte header block  */
#define SC3_SAVE_HEADER_SIZE  0x50
#define SC3_SAVE_HANDLE_VA    0x000B0010u   /* the open handle, 0 = none   */
#define SC3_SAVE_GOLB_TABLE_VA 0x00028AFCu  /* in the *code* object: 159 x {ptr, short} */

int  saveload_init_world(const sc3_data *data);
int  saveload_ready(void);

/* --- the two primitives (../src 0x18230 and 0x18290) --------------------- */
void save_write_raw(const void *p, unsigned n);
void load_read_raw(void *p, unsigned n);

/* --- the whole file (../src 0x17FC0 and 0x180D0) -------------------------
 * `name` NULL means "no file": the bytes go to (or come from) the transfer
 * buffer only.  Both return 1 on success, 0 when the file cannot be opened. */
/* ../src/savegame.c: the two calls `save_game`/`load_game` walk their chunk
 * list with - they call the body they are given (the tag is ignored) */
void save_register_chunk(char *tag, void (*f)(void));
void load_register_chunk(char *tag, void (*f)(void));
/* ../src/savegame.c: a save collected in memory (the netplay pair) */
char sub_017f60(void);
void sub_017f90(void);
const unsigned char *save_memory_bytes(unsigned *len);
int  save_game(const char *name);
int  load_game(const char *name);

/* The chunk writers and readers, in the order the file holds them. */
void save_chunk_header(void);
void save_chunk_golb(void);
void save_chunk_diag(void);
void save_chunk_queu(void);
void save_chunk_syst(void);
void save_chunk_plan(void);
void save_chunk_race(void);
void save_chunk_objs(void);
void save_chunk_digs(void);
void save_chunk_colo(void);
void save_chunk_flee(void);

void load_chunk_header(void);
void load_chunk_golb(void);
void load_chunk_diag(void);
void load_chunk_queu(void);
void load_chunk_syst(void);
void load_chunk_plan(void);
void load_chunk_race(void);
void load_chunk_objs(void);
void load_chunk_digs(void);
void load_chunk_colo(void);
void load_chunk_flee(void);

/* How many bytes each chunk holds, for a test that walks a file.  0 for the
 * header when no header buffer is set, which is the retail file's case. */
long saveload_chunk_size(int index);   /* 0 header, 1 golb … 10 flee */
int  saveload_chunk_count(void);

/* The stamp the loader reads, and whether the last `load_game` found it right. */
int  saveload_stamp_ok(void);

/* The 0x50-byte header block (0x0B0004).  It is NULL until the save or load
 * dialog allocates one, so a file the port writes has no header chunk - which is
 * what the retail `RESTART.DAT` looks like too. */
extern char *save_header;

#endif /* SC3_GAME_SAVELOAD_H */
