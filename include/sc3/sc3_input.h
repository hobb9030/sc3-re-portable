/* Input state, in the shape the game reads it.
 *
 * The original has its own keyboard driver (`kbd.c`: an int 9 handler that
 * fills `key_state[]` by SCAN CODE and keeps a 16-key buffer), the mouse
 * through int 33h and joysticks through int 15h AH=84h / port 0x201.  Ported
 * game logic therefore reads *scan codes*, not characters, so the backends are
 * required to produce scan codes: Win32 takes them straight out of lParam
 * (bits 16..23 of a WM_KEYDOWN), SDL3 from SDL_Scancode, which is the same
 * PC set-1 numbering.
 */
#ifndef SC3_INPUT_H
#define SC3_INPUT_H

#include "sc3_types.h"

#define SC3_KEY_QUEUE 16      /* the original's 16-key buffer */

/* PC scan code set 1 - the ones the game's tables refer to. */
enum {
    SC3_SCAN_ESC        = 0x01,
    SC3_SCAN_1          = 0x02,
    SC3_SCAN_SPACE      = 0x39,
    SC3_SCAN_ENTER      = 0x1C,
    SC3_SCAN_LSHIFT     = 0x2A,
    SC3_SCAN_LCTRL      = 0x1D,
    SC3_SCAN_LALT       = 0x38,
    SC3_SCAN_UP         = 0x48,
    SC3_SCAN_LEFT       = 0x4B,
    SC3_SCAN_RIGHT      = 0x4D,
    SC3_SCAN_DOWN       = 0x50,
    SC3_SCAN_F1         = 0x3B,
    SC3_SCAN_F10        = 0x44,
    SC3_SCAN_P          = 0x19,
    SC3_SCAN_MAX        = 128
};

typedef struct sc3_input {
    uint8_t  key_down[SC3_SCAN_MAX];  /* 1 while the key is held            */
    uint8_t  queue[SC3_KEY_QUEUE];    /* scan codes of the presses, in order */
    int32_t  q_head, q_tail;
    int32_t  mouse_x, mouse_y;        /* in screen pixels                    */
    uint8_t  mouse_buttons;           /* bit 0 left, 1 right, 2 middle       */
    int32_t  quit;                    /* window closed / Esc pressed         */
    uint32_t presses;                 /* total key presses (for the tests)   */
    /* The buttons that went *down* since the game last framed the input
     * (`input_frame` reads and clears it).  `mouse_buttons` is a level, and a
     * click whose press and release both reach the window between two frames
     * (a quick click, a touchpad tap, a frame that waited 70 ms for a clip)
     * would leave no trace in it - the backends set this on every press so that
     * the game sees such a click as down for one frame, as int 33h would have
     * shown it down while the button was held. */
    uint8_t  mouse_pressed;
} sc3_input;

enum {
    SC3_MOUSE_LEFT   = 0x01,
    SC3_MOUSE_RIGHT  = 0x02,
    SC3_MOUSE_MIDDLE = 0x04
};

static inline int sc3_key_down(const sc3_input *in, int scancode)
{
    return scancode >= 0 && scancode < SC3_SCAN_MAX && in->key_down[scancode] != 0;
}

/* Pushes a scan code into the original's 16-key buffer (drops when full, as
 * the original does). */
static inline void sc3_input_push_key(sc3_input *in, uint8_t scancode)
{
    int32_t next = (in->q_tail + 1) % SC3_KEY_QUEUE;

    if (next == in->q_head)
        return;
    in->queue[in->q_tail] = scancode;
    in->q_tail = next;
    in->presses++;
}

/* Returns the next pressed scan code, or -1. */
static inline int sc3_input_pop_key(sc3_input *in)
{
    int key;

    if (in->q_head == in->q_tail)
        return -1;
    key = in->queue[in->q_head];
    in->q_head = (in->q_head + 1) % SC3_KEY_QUEUE;
    return key;
}

#endif /* SC3_INPUT_H */
