/* The game's keyboard, mouse and UI events, portable.  See game_input.h. */

#include "game_draw.h"
#include "game_hooks.h"

#include <string.h>

static const sc3_data *input_data;
static const short *key_table;
static const short *key_table_shift;
static const short *key_table_ctrl;
static const short *key_table_alt;
static int input_ok;

/* A player's device (../src/keybtn.c, ../src/joybtn.c, ../src/wip/inputwip.c):
 * the image's own key bindings and the mouse's settings. */
static const int (*player_keys)[5];          /* 0x0C2830: int[2][5] */
static signed char *mouse_rel_x_ptr;         /* 0x0E5E45: turn by mouse motion */
static signed char *mouse_rel_y_ptr;         /* 0x0E5E44: thrust by mouse motion */
static short *mouse_left_ptr;                /* 0x0F8460 */
static short *mouse_right_ptr;               /* 0x0F8462 */

static sc3_input_pump input_pump_fn;

/* --- ../src/kbd.c: the state machine of the int 9 handler ---------------- */
static unsigned char key_state[SC3_SCAN_MAX];
static unsigned char key_scan, key_ext;
static short key_last, key_ungot;
static short key_last_scan_code;
static int key_down_time, key_repeat_time;
static unsigned char key_repeat_scan;
static char key_caps, key_num, key_scroll, key_shift, key_ctrl, key_alt;
static short kbuf[SC3_KEY_KBUF_SIZE];
static int kbuf_head, kbuf_tail;

/* --- the mouse (../src/mousedrw.c over sc3_input) ------------------------ */
static int mouse_on, mouse_track;
static short mouse_x, mouse_y;
static short mouse_dx, mouse_dy;
static int mouse_moved_flag;
static int mouse_buttons_state;
static int button_deadline;

/* --- ../src/uievent.c ---------------------------------------------------- */
#define UI_EVENT_QUEUE 128
static int event_count;
static struct ui_event event_queue[UI_EVENT_QUEUE];
static int (*event_source)(void);
static int (*event_filter)(int mask, struct ui_event *e);
static int event_a, event_b;
static int mouse_buttons_last;

static void pump(void)
{
    if (input_pump_fn != NULL)
        input_pump_fn();
}

int input_init(const sc3_data *data)
{
    input_ok = 0;
    input_data = data;
    key_table = (const short *)sc3_data_at_n(data, SC3_KEY_TABLE_VA,
                                             SC3_KEY_TABLE_LEN * sizeof(short));
    key_table_shift = (const short *)sc3_data_at_n(data, SC3_KEY_TABLE_SHIFT_VA,
                                                   SC3_KEY_TABLE_LEN * sizeof(short));
    key_table_ctrl = (const short *)sc3_data_at_n(data, SC3_KEY_TABLE_CTRL_VA,
                                                  SC3_KEY_TABLE_LEN * sizeof(short));
    key_table_alt = (const short *)sc3_data_at_n(data, SC3_KEY_TABLE_ALT_VA,
                                                 SC3_KEY_TABLE_LEN * sizeof(short));
    if (key_table == NULL || key_table_shift == NULL || key_table_ctrl == NULL
            || key_table_alt == NULL)
        return -1;
    player_keys = (const int (*)[5])sc3_data_at_n(data, SC3_PLAYER_KEYS_VA, 2 * 5 * sizeof(int));
    mouse_rel_x_ptr = (signed char *)sc3_data_at_n(data, SC3_MOUSE_REL_X_VA, 1);
    mouse_rel_y_ptr = (signed char *)sc3_data_at_n(data, SC3_MOUSE_REL_Y_VA, 1);
    mouse_left_ptr = (short *)sc3_data_at_n(data, SC3_MOUSE_LEFT_VA, sizeof(short));
    mouse_right_ptr = (short *)sc3_data_at_n(data, SC3_MOUSE_RIGHT_VA, sizeof(short));
    if (player_keys == NULL || mouse_rel_x_ptr == NULL || mouse_rel_y_ptr == NULL
            || mouse_left_ptr == NULL || mouse_right_ptr == NULL)
        return -1;
    input_ok = 1;
    input_reset();
    return 0;
}

int input_ready(void)
{
    return input_ok;
}

void input_set_pump(sc3_input_pump pump_fn)
{
    input_pump_fn = pump_fn;
}

void input_reset(void)
{
    memset(key_state, 0, sizeof(key_state));
    key_scan = 0;
    key_ext = 0;
    key_last = 0;
    key_ungot = 0;
    key_last_scan_code = 0;
    key_down_time = 0;
    key_repeat_time = 0;
    key_repeat_scan = 0;
    key_caps = key_num = key_scroll = 0;
    key_shift = key_ctrl = key_alt = 0;
    kbuf_head = kbuf_tail = 0;
    mouse_x = mouse_y = 0;
    mouse_dx = mouse_dy = 0;
    mouse_moved_flag = 0;
    mouse_buttons_state = 0;
    mouse_buttons_last = 0;
    event_count = 0;
    event_source = NULL;
    event_filter = NULL;
    event_a = event_b = 0;
}

/* The body of the original's int 9 handler, without the port I/O and the EOI. */
void input_scan_code(int scan_code)
{
    unsigned char scan = (unsigned char)scan_code;
    unsigned c;
    short key = 0;

    c = scan;
    if (c == 0xE0 || c == 0xE1) {
        key_ext = 1;
        return;
    }
    if (scan == key_scan)
        return;
    key_scan = scan;
    if (scan & 0x80) {
        key_down_time = 0;
        c &= ~0x80;
        key_state[c] = 0;
        switch (c) {
        case 0x2A:
        case 0x36:
            key_shift = (char)(key_state[0x2A] || key_state[0x36]);
            break;
        case 0x1D:
            key_ctrl = 0;
            break;
        case 0x38:
            key_alt = 0;
            break;
        }
    } else {
        key_last = 0;
        key_last_scan_code = scan;
        if (key_down_time == 0)
            key_down_time = get_ticks();
        key_state[key_scan] = 1;
        switch (key_scan) {
        case 0x3A:
            key_caps = (char)!key_caps;
            break;
        case 0x46:
            key_scroll = (char)!key_scroll;
            break;
        case 0x45:
            if (key_ctrl) {
                key_last_scan_code = 0x7E;
                key_last = SC3_KEY_SCREENSHOT;
                key = SC3_KEY_SCREENSHOT;
            } else {
                key_num = (char)!key_num;
            }
            break;
        case 0x2A:
        case 0x36:
            key_shift = 1;
            break;
        case 0x1D:
            key_ctrl = 1;
            break;
        case 0x38:
            key_alt = 1;
            break;
        default:
            if (key_scan >= SC3_KEY_TABLE_LEN)
                break;
            key = key_table[key_scan];
            if (key_ext && key_state[0x2A] && key_scan == 0x37) {
                key_last_scan_code = 0x7F;
                key_last = 0x1FF;
                key = 0x1FF;
            } else if (key_ctrl) {
                key = key_table_ctrl[key_scan];
            } else if (key_alt) {
                key = key_table_alt[key_scan];
            } else if (key >= 'a' && key <= 'z') {
                if ((key_caps && !key_shift) || (!key_caps && key_shift))
                    key = key_table_shift[key_scan];
            } else if (key_scan >= 0x47 && key_scan <= 0x53) {
                if (!key_ext && ((key_num && !key_shift) || (!key_num && key_shift)))
                    key = key_table_shift[key_scan];
            } else if (!key_ext && key_shift) {
                key = key_table_shift[key_scan];
            }
            key_last = key;
            break;
        }
    }
    if (key) {
        kbuf[kbuf_head] = key;
        if (++kbuf_head >= (int)(sizeof(kbuf) / sizeof(kbuf[0])))
            kbuf_head = 0;
    }
    key_ext = 0;
}

int kbuf_pending(void)
{
    return kbuf_head != kbuf_tail;
}

int kbuf_get(void)
{
    short c;
    int before;

    for (;;) {
        /* The original spins: its interrupt handler always delivers a key.  The
         * port has no interrupt, so an empty buffer is served by the pump - and
         * when there is no pump at all (a headless test), it answers "no key"
         * instead of waiting forever. */
        while (!kbuf_pending()) {
            if (input_pump_fn == NULL)
                return 0;
            pump();
        }
        /* The original also waits out an auto repeat of the same scan code.  That
         * wait is on the clock, so it can only be honoured while the clock moves:
         * the pump is what advances it, and if a pump call does not, there is no
         * auto repeat to wait for and the key is taken. */
        if (!(key_scan == key_repeat_scan && get_ticks() < key_repeat_time))
            break;
        before = get_ticks();
        pump();
        if (get_ticks() == before)
            break;
    }
    c = kbuf[kbuf_tail];
    if (++kbuf_tail >= (int)(sizeof(kbuf) / sizeof(kbuf[0])))
        kbuf_tail = 0;
    key_repeat_scan = key_scan;
    if (get_ticks() - key_down_time < 250)
        key_repeat_time = key_down_time + 250;
    else
        key_repeat_time = get_ticks() + 31;
    key_scan = 0;
    return c;
}

int key_pressed(void)
{
    if (kbuf_pending() || key_ungot)
        return 1;
    return 0;
}

int key_get(void)
{
    int c;

    if (key_ungot) {
        c = key_ungot;
        key_ungot = 0;
    } else {
        c = kbuf_get();
    }
    return c;
}

int key_unget(int c)
{
    if (c > 0)
        key_ungot = (short)c;
    return c;
}

void key_flush(void)
{
    key_ungot = 0;
    kbuf_head = 0;
    kbuf_tail = 0;
    key_last = 0;
    key_last_scan_code = 0;
    key_scan = 0;
    key_repeat_scan = 0;
}

int key_shift_state(void)
{
    return key_shift;
}

int key_last_scan(void)
{
    return key_last_scan_code;
}

int key_last_code(void)
{
    return key_last;
}

int key_down(int scan)
{
    if (scan > 0 && scan < (int)sizeof(key_state))
        return key_state[scan];
    return 0;
}

int poll_key(void)
{
    int c;

    if (key_pressed()) {
        c = key_get();
        if (c != ' ' && c != '\r')
            key_unget(c);
    } else {
        c = 0;
    }
    return c;
}

int poll_input_event(void)
{
    if (key_pressed())
        return key_get();
    return 0;
}

/* --- the mouse over sc3_input ------------------------------------------- */
void input_frame(sc3_input *in)
{
    int scan;
    int i;

    while ((scan = sc3_input_pop_key(in)) >= 0)
        input_scan_code(scan);
    /* PORT-ONLY, and it is what "the controls stick, the ship flies itself in a
     * spiral" was: a *release* has to reach the key machine.  The original's int 9
     * handler is an interrupt, so every key-up arrives there by itself; a backend
     * can only hand the port a queue of presses (`sc3_input_pop_key`) and the held
     * mask beside it (`in->key_down`) - and the backends queued the presses alone.
     * `input_scan_code` therefore never saw a key-up: `key_state[scan]` stayed 1
     * for the rest of the session, and the battle's device functions read exactly
     * that (`player1_button_state`'s `key_down`) - a key touched once held turn or
     * thrust for ever.  The held mask is the authority, so every key the backend
     * reports up is released here, once, the way int 9 would have. */
    for (i = 1; i < (int)SC3_SCAN_MAX; i++)
        if (in->key_down[i] == 0 && key_state[i] != 0)
            input_scan_code(i | 0x80);
    mouse_on = 1;
    mouse_track = 1;
    if (in->mouse_x != mouse_x || in->mouse_y != mouse_y) {
        mouse_dx = (short)(in->mouse_x - mouse_x);
        mouse_dy = (short)(in->mouse_y - mouse_y);
        mouse_x = (short)in->mouse_x;
        mouse_y = (short)in->mouse_y;
        mouse_moved_flag = 1;
    }
    /* PORT-ONLY: int 33h AX=3 shows a button down for as long as it is held,
     * and the original reads it between frames (`poll_event`, ../src/pcxshot.c:
     * 56-63, once per movie frame - ../src/msgshow.c:97 - and once per frame of
     * a talking head - ../src/dlgeng.c:271).  The port learns of a click from
     * the window's messages, and a press and release that both arrive between
     * two frames left `mouse_buttons` at 0: the click that should skip a movie
     * or a line vanished (round 4, bug 1).  A button pressed since the last
     * frame is reported down for this one frame; its release shows on the
     * next. */
    mouse_buttons_state = (in->mouse_buttons | in->mouse_pressed) & 7;
    in->mouse_pressed = 0;
}

int mouse_get_state(short *px, short *py)
{
    short x, y;

    if (!mouse_on) {
        /* PORT-ONLY: the mouse has not been framed yet (`input_frame` is what
         * turns it on, and a headless test may never call it).  The callers that
         * pass pointers - `ui_post_event` among them - use them unconditionally,
         * so leaving them unwritten handed them a stack value: a posted click
         * carried a position of (-29812, 0) and missed every slot, which is what
         * made `test_melee_fleet`'s click spin for ever (STATUS.md, "Next" item 2).
         * A pointer that was never framed is at the origin. */
        if (px != NULL)
            *px = 0;
        if (py != NULL)
            *py = 0;
        return 0;
    }
    x = mouse_x;
    y = mouse_y;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x > 639)
        x = 639;
    if (y > 479)
        y = 479;
    if (px != NULL)
        *px = x;
    if (py != NULL)
        *py = y;
    return mouse_buttons_state;
}

int mouse_buttons(void)
{
    return mouse_get_state(NULL, NULL);
}

/* 0x6???, ../src/mousedrw.c: the pointer jumps to (x, y), clamped to the
 * screen.  The original does it with int 33h AX=4; the port can only move its own
 * idea of where the pointer is - the backend reports the real one again on the
 * next frame. */
void mouse_warp(short x, short y)
{
    if (!mouse_on)
        return;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x > 639)
        x = 639;
    if (y > 479)
        y = 479;
    mouse_dx = (short)(x - mouse_x);
    mouse_dy = (short)(y - mouse_y);
    mouse_x = x;
    mouse_y = y;
}

void mouse_set_moved(int on)
{
    mouse_moved_flag = on;
}

int mouse_moved(void)
{
    /* int 33h AX=0Bh reports and clears: the port keeps the flag the frame set */
    if (mouse_on && mouse_track) {
        if (mouse_moved_flag) {
            mouse_moved_flag = 0;
            return 1;
        }
    }
    return 0;
}

void mouse_motion_delta(short *dx, short *dy)
{
    if (dx != NULL)
        *dx = mouse_dx;
    if (dy != NULL)
        *dy = mouse_dy;
    mouse_dx = 0;
    mouse_dy = 0;
}

void mouse_wait_release(void)
{
    while (mouse_buttons())
        pump();
}

void mouse_arm_button_wait(short b)
{
    (void)b;
    if (!mouse_on)
        return;
    button_deadline = get_ticks() + 300;
}

int mouse_poll_button_press(short b)
{
    int n;

    (void)b;
    if (!mouse_on)
        return 0;
    n = 0;
    do {
        pump();
        if (mouse_buttons_state)
            n++;
    } while (get_ticks() < button_deadline && n == 0);
    return n;
}

/* --- a player's device: the button bits of a battle ----------------------
 * ../src/keybtn.c (the two keyboard players, matched), ../src/joybtn.c (the
 * joystick - `inp(0x201)`, a port the core never touches; the port has no
 * stick and answers 0, as `joy_buttons` does) and ../src/wip/inputwip.c
 * (mouse_button_state, verified with equiv.py: 71 % of the instructions).
 * 1 left, 2 right, 4 thrust, 8 fire, 0x10 special. */
int player1_button_state(void)
{
    int b;

    b = 0;
    if (key_down(player_keys[0][0]))
        b = 1;
    if (key_down(player_keys[0][1]))
        b |= 2;
    if (key_down(player_keys[0][2]))
        b |= 4;
    if (key_down(player_keys[0][3]))
        b |= 8;
    if (key_down(player_keys[0][4]))
        b |= 0x10;
    return b;
}

int player2_button_state(void)
{
    int b;

    b = 0;
    if (key_down(player_keys[1][0]))
        b = 1;
    if (key_down(player_keys[1][1]))
        b |= 2;
    if (key_down(player_keys[1][2]))
        b |= 4;
    if (key_down(player_keys[1][3]))
        b |= 8;
    if (key_down(player_keys[1][4]))
        b |= 0x10;
    return b;
}

unsigned char joy1_button_state(void)
{
    /* ../src/joybtn.c's `joy1_button_state` reads the stick through port
     * 0x201; the core has no port I/O and the game reports no joystick
     * (`joy_present` is 0), so a stick player's ship gets no keys. */
    return 0;
}

unsigned char joy2_button_state(void)
{
    return 0;                   /* the second stick: the same answer */
}

const int *player_key_bindings(int p)
{
    return player_keys[(unsigned)p & 1];
}

int mouse_button_state(void)
{
    /* the draft leaves dx/dy to the relative branch; the port starts them at 0
     * so a /W4 build stays clean (they are read only when set) */
    short dy = 0, y = 0, x = 0, dx = 0;
    int b;

    *mouse_left_ptr = (short)((unsigned short)(unsigned char)mouse_buttons() & 1);
    *mouse_right_ptr = (short)((unsigned short)(unsigned char)mouse_buttons() & 2);
    mouse_get_state(&x, &y);
    b = 0;
    if (*mouse_rel_y_ptr || *mouse_rel_x_ptr)
        mouse_motion_delta(&dx, &dy);
    if (*mouse_rel_y_ptr) {
        if (dy < -4)
            b |= 4;
    } else if (y < 0xA0)
        b |= 4;
    if (*mouse_rel_x_ptr) {
        if (dx < -6)
            b |= 1;
        else if (dx > 6)
            b |= 2;
    } else {
        if (x < 0x50)
            b |= 1;
        else if (x > 0x230)
            b |= 2;
    }
    if (*mouse_left_ptr)
        b |= 8;
    if (*mouse_right_ptr)
        b |= 0x10;
    return b;
}

/* --- ../src/uievent.c ---------------------------------------------------- */
static void event_insert(struct ui_event *e)
{
    int i, k;

    for (i = 0; i < event_count; i++) {
        if (e->time < event_queue[i].time)
            break;
    }
    k = i;
    i = event_count;
    if ((unsigned)i < (unsigned)UI_EVENT_QUEUE) {
        event_count = i + 1;
        for (; i > k; i--)
            event_queue[i] = event_queue[i - 1];
        event_queue[k] = *e;
    }
}

static void event_insert_sorted(struct ui_event *e)
{
    event_insert(e);
}

/* ../src/uievent.c:81 - an event posted with a time; the widgets and the group
 * stack post theirs through this (`sub_015ca0` in the original's own code). */
void sub_015ca0(int type, int key, int f8, struct sc3_point pos, int t)
{
    struct ui_event e;

    e.type = type;
    e.key = key;
    e.f8 = f8;
    e.pos = pos;
    e.time = get_ticks() < t ? t : get_ticks();
    event_insert_sorted(&e);
}

char ui_queue_is_empty(void)
{
    return (char)(event_count == 0);
}

static char event_duplicate(struct ui_event *e)
{
    int i;

    for (i = 0; i < event_count; i++) {
        if (e->type == event_queue[i].type && e->key == event_queue[i].key)
            return 1;
    }
    return 0;
}

void ui_post_event(int type, int key)
{
    struct ui_event e;
    short x, y;

    mouse_get_state(&x, &y);
    e.type = type;
    e.key = key;
    e.pos.x = x;
    e.f8 = 0;
    e.pos.y = y;
    e.time = get_ticks();
    if (e.type == UI_EVENT_POSTED && event_duplicate(&e))
        return;
    event_insert_sorted(&e);
}

void ui_wait_event(void)
{
    struct ui_event e;

    while (!ui_get_event(UI_EVENT_BUTTON_UP, &e))
        ;
}

int ui_get_event(int mask, struct ui_event *e)
{
    int r, i;
    int m[3];                       /* the buttons, y, x */
    short mx, my;


    if (event_count == 0 && (mask & 1) && !key_pressed())
        ;                           /* nothing to report yet: the pump runs below */
    r = 1;
    m[0] = mouse_get_state(&mx, &my);
    m[2] = mx;
    m[1] = my;
    if ((mask & 0x7FF0) && event_count && get_ticks() >= event_queue[0].time) {
        *e = event_queue[0];
        for (i = 0; i < event_count - 1; i++)
            event_queue[i] = event_queue[i + 1];
        event_count--;
    } else if (event_source && event_source()) {
        r = event_filter(mask, e);
    } else if ((mask & UI_EVENT_BUTTON_DOWN) && m[0] && !mouse_buttons_last) {
        mouse_arm_button_wait((short)m[0]);
        e->type = UI_EVENT_BUTTON_DOWN;
        e->pos.x = (short)m[2];
        e->pos.y = (short)m[1];
        e->key = m[0];
    } else if ((mask & UI_EVENT_BUTTON_UP) && !m[0] && mouse_buttons_last) {
        e->type = UI_EVENT_BUTTON_UP;
        e->pos.x = (short)m[2];
        e->pos.y = (short)m[1];
        e->key = mouse_buttons_last;
    } else if ((mask & UI_EVENT_KEY) && key_pressed()) {
        e->type = UI_EVENT_KEY;
        e->key = key_get();
    } else if ((mask & UI_EVENT_MOVED) && mouse_moved()) {
        e->type = UI_EVENT_MOVED;
        e->pos.x = (short)m[2];
        e->pos.y = (short)m[1];
        e->key = m[0];
    } else if ((mask & UI_EVENT_BUTTON_UP) && !m[0] && mouse_buttons_last) {
        e->type = UI_EVENT_BUTTON_UP;
        e->pos.x = (short)m[2];
        e->pos.y = (short)m[1];
        e->key = m[0];
    } else {
        r = 0;
        e->type = 0;
    }
    if (mask & 0xE)
        mouse_buttons_last = m[0];
    /* The original's callers loop on this function; the port's loop is also the
     * only place that can service the window, so a call that found nothing
     * reports the next frame from the pump. */
    if (r == 0)
        pump();
    return r;
}

void ui_flush_events(void)
{
    event_count = 0;
}

/* --- ../src/pcxshot.c: poll_event --------------------------------------- */
int poll_event(void)
{
    int c;

    /* "Can a key ever arrive?"  Whether the keyboard tables are bound is not that
     * question - a test binds them to type into a dialog.  It is whether a pump
     * exists that could deliver a key: with no pump there is nobody to press one,
     * so the callers must not wait (a conversation's per-line pause would spin on
     * the clock, seconds per line, in every headless run). */
    if (input_pump_fn == NULL)
        return 1;               /* no pump: nothing can ever deliver a key */
    pump();
    if (key_pressed()) {
        c = key_get();
        if (c != SC3_KEY_SCREENSHOT) {
            key_unget(c);
            return 1;
        }
        save_screenshot_pcx();
        return 0;
    }
    switch ((unsigned)mouse_buttons()) {
    case 1:
        key_unget(' ');
        return 1;
    case 2:
        key_unget(0x1B);
        return 1;
    }
    return 0;
}
