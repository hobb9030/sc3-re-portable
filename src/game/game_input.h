/* The game's keyboard, mouse and UI events, portable.
 *
 * Ported from ../src: kbd.c (the int 9 handler's state machine, the four scan
 * code tables, the 16-key buffer with auto repeat, `key_pressed`, `key_get`,
 * `key_unget`, `key_flush`, `key_down`, `key_last_scan`, `key_last_code`,
 * `poll_key`, `poll_input_event`, `key_shift_state`), mousedrw.c
 * (`mouse_get_state`, `mouse_buttons`, `mouse_moved`, `mouse_motion_delta`,
 * `mouse_wait_release`, `mouse_arm_button_wait`, `mouse_poll_button_press`) and
 * uievent.c (the event queue: `ui_post_event`, `ui_get_event`, `ui_wait_event`
 * and the four helpers, 0x14-byte records), plus `poll_event` of pcxshot.c.
 *
 * What changes, and why:
 *
 *  - The keyboard is no longer an interrupt handler.  `input_frame` is the IRQ:
 *    the embedder hands it the `sc3_input` its backend filled, and every pressed
 *    scan code runs through the ported state machine (shift/ctrl/alt/caps, lock
 *    keys, extended prefixes, auto repeat) into the same key code the original
 *    pushes: the four tables are the game's own, bound from the data object at
 *    0x0DBD92 / 0x0DBE94 / 0x0DBF46 / 0x0DBFF8.
 *  - The mouse is `sc3_input.mouse_*` instead of int 33h.  The game's *software*
 *    cursor (a 60 Hz AIL timer that saves the background, blits the shape and
 *    presents) is not drawn: the window's own cursor is.  `set_cursor_arrow`,
 *    `set_cursor_shape3` and friends are therefore no-ops, and that keeps the
 *    frames of the backends byte identical.
 *  - `ui_get_event` never blocks in the original - it returns 0 and the callers
 *    loop.  The loop has to service the window, so `input_set_pump` installs the
 *    embedder's "poll the backend, present the frame" function and ui_get_event
 *    calls it whenever it has no event to report.
 */
#ifndef SC3_GAME_INPUT_H
#define SC3_GAME_INPUT_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"
#include "sc3/sc3_input.h"

/* Where the game keeps its keyboard, in the retail image. */
#define SC3_KEY_TABLE_VA       0x0DBD92u      /* short[0x59] */
#define SC3_KEY_TABLE_SHIFT_VA 0x0DBE94u
#define SC3_KEY_TABLE_CTRL_VA  0x0DBF46u
#define SC3_KEY_TABLE_ALT_VA   0x0DBFF8u
#define SC3_KEY_TABLE_LEN      0x59

/* The players' key bindings and the mouse's settings of a device (../src
 * `player_keys`, `mouse_rel_x/y`, `mouse_left/right`). */
#define SC3_PLAYER_KEYS_VA     0x0C2830u      /* int[2][5]: turn left, turn
                                               * right, thrust, fire, special */
#define SC3_MOUSE_REL_X_VA     0x0E5E45u
#define SC3_MOUSE_REL_Y_VA     0x0E5E44u
#define SC3_MOUSE_LEFT_VA      0x0F8460u
#define SC3_MOUSE_RIGHT_VA     0x0F8462u

#define SC3_KEY_KBUF_SIZE      16             /* the original's key buffer */
#define SC3_KEY_SCREENSHOT     0x1FF          /* Alt+Ctrl+Del: the screenshot key */

/* Event types, ../src/uievent.c. */
#define UI_EVENT_KEY          1
#define UI_EVENT_MOVED        2
#define UI_EVENT_BUTTON_DOWN  4
#define UI_EVENT_BUTTON_UP    8
#define UI_EVENT_POSTED       0x4000          /* ui_post_event's own events */

SC3_PACK_PUSH
struct sc3_point {                            /* ../src `struct point` */
    short x, y;
};

struct ui_event {                             /* uievent.c `struct ev`, 0x14 bytes */
    int type;                                 /* +0x00 */
    int key;                                  /* +0x04: the key or the buttons */
    int f8;                                   /* +0x08 */
    struct sc3_point pos;                     /* +0x0C */
    int time;                                 /* +0x10 */
};
SC3_PACK_POP

/* --- setup ---------------------------------------------------------------- */
/* Binds the four key tables inside the loaded image.  0 on success. */
int  input_init(const sc3_data *data);
int  input_ready(void);

/* The embedder's frame pump: polls the backend, presents the frame and calls
 * input_frame.  Returns 0 when the window was closed.  ui_get_event and
 * poll_event call it while they wait for something to happen. */
typedef int (*sc3_input_pump)(void);
void input_set_pump(sc3_input_pump pump);

/* The port's replacement for the int 9 handler and the int 33h polls: takes the
 * backend's input, runs the scan codes through the keyboard state machine and
 * remembers the mouse.  Called by the pump, once per frame. */
void input_frame(sc3_input *in);

/* Everything back to "no key pressed, no event queued" (a new screen). */
void input_reset(void);

/* --- ../src/kbd.c --------------------------------------------------------- */
int  key_pressed(void);
int  key_get(void);
int  key_unget(int c);
void key_flush(void);
int  poll_key(void);
int  poll_input_event(void);
int  key_down(int scan);
int  key_last_scan(void);
int  key_last_code(void);
int  key_shift_state(void);

/* The port's own path into the state machine: one scan code, as the IRQ would
 * have delivered it (the self tests and a replay use it). */
void input_scan_code(int scan);

/* --- ../src/mousedrw.c ---------------------------------------------------- */
int  mouse_get_state(short *x, short *y);
int  mouse_buttons(void);
void mouse_warp(short x, short y);    /* 0x6???: the pointer jumps (clamped) */
int  mouse_moved(void);
void mouse_motion_delta(short *dx, short *dy);
void mouse_wait_release(void);
void mouse_arm_button_wait(short b);
int  mouse_poll_button_press(short b);
void mouse_set_moved(int on);                 /* the port's: force mouse_moved() */

/* --- a player's device: the button bits of a battle ----------------------
 * `../src/keybtn.c` (0x41D60/0x41D90, matched), `../src/joybtn.c` (0x41C20,
 * `inp(0x201)` - the core never touches a port, so the port answers "no
 * stick", as `joy_buttons` does) and the mouse of `../src/wip/inputwip.c`
 * (0x41E20, verified with equiv.py).  The bits are 1 left, 2 right, 4 thrust,
 * 8 fire, 0x10 special; the menu bar installs one of these into
 * `player_input[n].button_state` (`../src/mmenubar.c`) and the battle polls it.
 * The keyboard bindings are the image's own `player_keys` (0x0C2830); the
 * mouse axes are `mouse_rel_x`/`mouse_rel_y` (0x0E5E44/45), which
 * `load_player_configs` sets - the port's stand-in leaves them 0, i.e. the
 * absolute mouse. */
int  player1_button_state(void);            /* 0x41D60 */
int  player2_button_state(void);            /* 0x41D90 */
unsigned char joy1_button_state(void);      /* 0x41C20 (a stand-in) */
unsigned char joy2_button_state(void);      /* 0x41CC0 (a stand-in) */
int  mouse_button_state(void);              /* 0x41E20 */
/* The five key bindings of a player (0x0C2830: turn left, turn right, thrust,
 * fire, special) - scan codes, set by load_player_configs in the original. */
const int *player_key_bindings(int p);

/* --- ../src/uievent.c, ../src/pcxshot.c ----------------------------------- */
void ui_post_event(int type, int key);
/* ../src/uievent.c:81 - an event with an explicit time (sub_015ca0) */
void sub_015ca0(int type, int key, int f8, struct sc3_point pos, int t);
int  ui_get_event(int mask, struct ui_event *e);
void ui_wait_event(void);
int  poll_event(void);
char ui_queue_is_empty(void);                 /* uievent.c sub_015d20 */
void ui_flush_events(void);                   /* the port's: drop the queue */

#endif /* SC3_GAME_INPUT_H */
