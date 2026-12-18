/* The game's text ids: `text_get` and the database behind it.
 *
 * In the original, a text is addressed by a pointer whose top byte is 0xF0:
 * id `0xF0ffffnn` is record `nn` of segment `ff` of SC3STR.DAT.  text_get
 * decompresses it into a cache of 0xC00 bytes described by 32 (id, offset, age)
 * records, evicting by age when the buffer is full (../src/wip/gwfilwip.c).
 *
 * The port keeps that scheme; only the file access changed (the whole
 * SC3STR.DAT is in memory, see sc3_strdat.h).
 */
#ifndef SC3_GAME_TEXT_H
#define SC3_GAME_TEXT_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_strdat.h"

/* Opens SC3STR.DAT.  Returns 0 on success; without a database text ids resolve
 * to NULL and plain pointers still work. */
int  text_database_open(const char *path, char *err, size_t errcap);
void text_database_close(void);
int  text_database_is_open(void);
const sc3_strdat *text_database(void);

/* ../src/wip/gwfilwip.c: an id (0xF0ffffnn) is decompressed into the cache and
 * the pointer to it is returned; any other pointer is returned unchanged.
 * The returned string stays valid until the cache is evicted. */
unsigned char *text_get(unsigned char *id);

/* A text id as the game builds it: 0xF0000000 | record (segment 0). */
#define SC3_TEXT_ID(seg, rec) ((unsigned char *)(size_t)(0xF0000000u \
                                | (((unsigned)(seg) & 0xFFu) << 16) \
                                | ((unsigned)(rec) & 0xFFFFu)))

#endif /* SC3_GAME_TEXT_H */
