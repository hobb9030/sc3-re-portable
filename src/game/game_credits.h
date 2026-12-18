/* The credits screen - ../src/halfswip.c's `sub_013ff0` (SC3.EXE 0x13FF0) and
 * ../src/halfspr.c's `sub_013df0`/`sub_013f60`, with 0x13FB0 `palette_set_black`.
 *
 * The credits are a list of 0x110 entries of the image (`dat_0ae82c` at
 * 0x0AE82C): kinds 0-3 are pictures drawn at half size in one of four corners
 * (`dat_0ae80c` at 0x0AE80C: 25,25 / 400,25 / 25,295 / 400,295), kind 4 a
 * title, kind 5 a line - a "Name: Role" line splits at its colon and draws the
 * role at the right edge.  Each group is faded in, waits, the palette is faded
 * to black and the next group starts; any key or click leaves.
 *
 * Two callers: the main menu's Credits entry (`credits_screen(0)`) and the
 * plot's ending (`credits_screen(1)` - the slow one, with its four voice-overs
 * 0xF0C..0xF0F on the four intro pictures).
 *
 * The port reads the table through `sc3_data_at`; a kind-4/5 entry's 4-byte
 * field is the *image address* of its text (converted), while kinds 0-3 keep a
 * picture id (0x3200000|record) in it - the original stores both in one field.
 * A headless run has no pump, so `poll_event` answers "a key arrived" and the
 * screen does its intro and outro only.
 */
#ifndef SC3_GAME_CREDITS_H
#define SC3_GAME_CREDITS_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* Binds the credit table (0x0AE82C) and the four corner positions (0x0AE80C).
 * 0 on success. */
int  credits_init_world(const sc3_data *data);

/* 0x13FF0: the credits screen; `slow` adds the four voice-overs of the CD's
 * credits.  A key or a click leaves. */
void credits_screen(char slow);

#endif /* SC3_GAME_CREDITS_H */
