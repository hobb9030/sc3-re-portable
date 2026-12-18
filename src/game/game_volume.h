/* The volume control panel - the F5 key and the mode-6 menu's Volume entry.
 *
 * The screen is `../src/wip/uivolwip.c`'s `ui_volume_control` (0x16400) and
 * `../src/wip/upanwip.c`'s `ui_draw_slider` (0x16330) - drafts, because `../src`
 * has neither body; the state is the image's own six-row table (`volume_items`,
 * 0x0AF040), which the original reads *and writes back*.
 */
#ifndef SC3_GAME_VOLUME_H
#define SC3_GAME_VOLUME_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* Binds the table and the five strings.  Returns 0, or -1 when the image has no
 * `volume_items` (a driver that never calls it leaves the screen a no-op). */
int  volume_init_world(const sc3_data *data);

/* The panel (F5).  Returns when the player presses OK, Cancel or Esc. */
void ui_volume_control(void);

/* ../src/wip/upanwip.c: one slider of the panel - also the volume bars' drawer. */
void ui_draw_slider(short x1, short y1, short x2, short y2, char active,
                    unsigned char value);

/* For the self test: the panel's state *is* the image's table, so a test can read
 * it back after driving the events.  -1 for a bad index. */
int   volume_item_count(void);
int   volume_item_on(int i);
int   volume_item_volume(int i);
char *volume_item_label(int i);

#endif /* SC3_GAME_VOLUME_H */
