/* The game-over screen - ../src/gameover.c (SC3.EXE 0x601B0-0x602A0).
 *
 * The game's 22 game-over texts (`game_over_messages` 0xDBC24: "Your ship was
 * unlucky enough to be present at the...", "The last of your colonies has been
 * destroyed...", "Something went wrong..." for an index outside the table) and
 * the screen itself: the menu music, the palette faded to black, picture 1,
 * the text in a 0x50,0x78-0x230,0x140 context, a wait for any key and then the
 * interface stopped.
 *
 * The functions are the main menu's and the dialogue engine's endings: an
 * artifact verb (`game_artverbs.c`), a dialogue slot that sets
 * `dialog_end_game_over` (`game_dialog.c`) and the plot's own game over
 * (`game_story.c` calls `game_over_show(7)`).
 */
#ifndef SC3_GAME_GAMEOVER_H
#define SC3_GAME_GAMEOVER_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* Binds the texts and the table inside the loaded image.  0 on success. */
int  game_over_init_world(const sc3_data *data);

/* 0x601B0: the text of game-over reason n (`game_over_messages`), or the
 * "Something went wrong..." fallback. */
char *game_over_message(short n);
/* 0x601D0: show reason n (falls through into game_over_screen). */
void game_over_show(short n);
/* 0x601E0: the screen itself - the texts are the caller's. */
void game_over_screen(char *text);

#endif /* SC3_GAME_GAMEOVER_H */
