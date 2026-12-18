/* HyperMelee's input-device setup - see game_melee_dev.h.
 *
 * The body of `melee_device_setup_dialogs` is ../src/wip/mdevswip.c's, an
 * `equiv.py`-EQUIVALENT draft (60 runs); the drawing pieces around it are the
 * reconstruction's own files (setupdrw.c, radio.c, joycal.c, modemnum.c) and
 * the two drafts wip/setupwip.c and wip/mmodmwip.c (each `equiv.py`-verified:
 * 80 runs).  The port changes only what a portable build must change:
 *
 *  - the image's variables and strings are read through MELEE_AT (the battle
 *    binds the image); the arrays of `char *` the image keeps are converted
 *    with `dev_ptr_array`;
 *  - the drafts' `struct ev` is `struct ui_event` (`.pos.x`/`.y`);
 *  - the BIOS joystick probe and the stick readout answer "no stick" (the core
 *    never touches a port): the calibration code is ported but unreachable, and
 *    a joystick player sees "No Joystick Detected";
 *  - `joy_buttons` is the loop's stand-in, `ini_set`/`save_screenshot_pcx` are
 *    the game_hooks.c stand-ins, `key_name()` resolves key_names;
 *  - the original's `melee_draw_circle` is the port's `draw_circle` (the same
 *    Bresenham circle with the chords: its first colour is the fill, its second
 *    the outline - the image's call sites pass (fill, colour) in that order);
 *  - `itoa` is only used for decimal/hex text: `dev_itoa` is sprintf.
 *
 * Registers, stack slots and the unreachable calibration branches are the
 * draft's; the visible behaviour is what the verdict pins.
 */
#include "game_melee_dev.h"

#include "game_draw.h"
#include "game_font.h"
#include "game_hooks.h"
#include "game_input.h"
#include "game_melee.h"
#include "game_melee_battle.h"
#include "game_melee_hm.h"
#include "game_menubar.h"
#include "game_sprite.h"
#include "game_video.h"

#include <stdio.h>
#include <string.h>

#define LINK_KIND() (*melee_link_kind_ptr())

/* The image's own records, in place. */
struct player_keys {                    /* 0x0C2830: int[2][5] */
    int rot_left, rot_right, thrust, fire, special;
};

static struct player_keys *dev_player_keys(void)
{
    return (struct player_keys *)MELEE_AT(0x000C2830u);
}

static short (*dev_joy_cal(void))[4]
{
    return (short (*)[4])MELEE_AT(0x000C285Cu);
}

static short *dev_reserved_keys(void)     /* 0x0C1608: short[7] */
{
    return (short *)MELEE_AT(0x000C1608u);
}

static int *dev_default_keys(void)        /* 0x0C13C4: int[2][5] */
{
    return (int *)MELEE_AT(0x000C13C4u);
}

static const unsigned short *dev_bauds(void)   /* 0x0C13BC: 9600..28800 */
{
    return (const unsigned short *)MELEE_AT(0x000C13BCu);
}

static signed char *dev_mouse_rel_x(void)  /* 0x0E5E45 */
{
    return (signed char *)MELEE_AT(0x000E5E45u);
}

static signed char *dev_mouse_rel_y(void)  /* 0x0E5E44 */
{
    return (signed char *)MELEE_AT(0x000E5E44u);
}

static int *dev_modem_mode(void)           /* 0x0C2D60 */
{
    return (int *)MELEE_AT(0x000C2D60u);
}

static int *dev_serial_port(void)          /* 0x0C2D58 */
{
    return (int *)MELEE_AT(0x000C2D58u);
}

static int *dev_serial_baud(void)          /* 0x0C2D5C */
{
    return (int *)MELEE_AT(0x000C2D5Cu);
}

static char *dev_modem_number_str(void)    /* 0x0C2D64 */
{
    return (char *)MELEE_AT(0x000C2D64u);
}

/* A string of the image. */
static char *dev_str(uint32_t va)
{
    return (char *)MELEE_AT(va);
}

/* An entry of an array of image pointers (key_names and friends hold *image
 * addresses*, so the entry itself has to be converted). */
static char *dev_ptr_array(uint32_t va, int i)
{
    const uint32_t *cell = (const uint32_t *)((const unsigned char *)MELEE_AT(va) + 4 * (uint32_t)i);

    return (char *)MELEE_AT(*cell);
}

/* The original's io.h `int386` and joybtn.c: no game port in the core. */
static char dev_joystick_found(int j)
{
    (void)j;
    return 0;
}

static void dev_joy_position_read(unsigned char j, unsigned short *x, unsigned short *y)
{
    (void)j;
    *x = 0;
    *y = 0;
}

/* The CRT's itoa, for the decimal and hex titles of the modem dialog. */
static char *dev_itoa(int value, char *buf, int base)
{
    if (base == 10)
        sprintf(buf, "%d", value);
    else
        sprintf(buf, "%x", value);
    return buf;
}

/* *(struct str7/str9/text10/text17 *)buf = string: a fixed-size copy, exactly
 * as the packed structs of ../src would have written it. */
static void dev_copy_fixed(char *dst, uint32_t va, int n)
{
    memcpy(dst, MELEE_AT(va), (size_t)n);
}

/* --- ../src/wip/radiowip.c: melee_draw_circle (0x31B10) ------------------ */
/* The port's game_draw.c circle is the same Bresenham circle with the chords;
 * its first colour is the fill (set_color) and the second the outline
 * (put_pixel), which is the image's (fill, colour) order. */
static void melee_draw_circle(int mode, int cx, int cy, int r, short fill, short color)
{
    draw_circle(mode, cx, cy, r, fill, color);
}

/* --- ../src/radio.c: the radio buttons ----------------------------------- */
static void melee_radio_option_draw(char *s, unsigned short x, unsigned short y, short on, short sel)
{
    melee_draw_circle(2, x, y, 4, 0, 8);
    set_text_colors(0xD5, -1);
    set_text_pos(x + 12, y - 2);
    draw_text((unsigned char *)s);
    set_text_pos(x + 11, y - 3);
    if (on) {
        set_text_colors(sel ? 0xC : 0x1E, -1);
        melee_draw_circle(2, x, y, 2, 15, 15);
    } else {
        set_text_colors(0x1E, -1);
    }
    draw_text((unsigned char *)s);
}

static void melee_radio_pair_redraw(char *a, char *b, unsigned short x1, unsigned short y1,
                                    unsigned short x2, unsigned short y2)
{
    draw_begin();
    melee_radio_option_draw(a, x1, y1, 1, 1);
    melee_radio_option_draw(b, x2, y2, 0, 1);
    draw_end();
}

static void joystick_reset_calibration(unsigned char j)
{
    short (*cal)[4] = dev_joy_cal();

    joy_present[j] = 0;
    if (j) {
        cal[1][0] = 0;
        cal[1][1] = 0;
        cal[1][2] = 10000;
        cal[1][3] = 10000;
    } else {
        cal[0][0] = 0;
        cal[0][1] = 0;
        cal[0][2] = 10000;
        cal[0][3] = 10000;
    }
}

/* --- ../src/joycal.c: the calibration prompt and the readout ------------- */
static void joystick_draw_calibration_prompt(unsigned short msg, unsigned short x1, unsigned short y1,
                                             unsigned short x2, unsigned short y2)
{
    int yb, y;
    char *prompt = dev_ptr_array(0x000C13A0u, (int)msg);

    (void)y1;
    draw_begin();
    set_color(7);
    yb = y2;
    y = yb - 20;
    fill_rect(2, x1 + 1, y - cursor_h, x2 - 1, y);
    set_text_colors(0xD5, -1);
    set_text_pos((x1 + 1) + (x2 - x1 - text_width((unsigned char *)prompt)) / 2, yb - 19 - cursor_h);
    draw_text((unsigned char *)prompt);
    set_text_colors(0xC, -1);
    set_text_pos((x2 - x1 - text_width((unsigned char *)prompt)) / 2 + x1, y - cursor_h);
    draw_text((unsigned char *)prompt);
    draw_end();
}

static void joystick_draw_readout_and_calibrate(unsigned char j, unsigned short x1, unsigned short y1,
                                                unsigned short x2, unsigned short y2,
                                                unsigned short *minx, unsigned short *miny,
                                                unsigned short *maxx, unsigned short *maxy,
                                                unsigned short *px, unsigned short *py)
{
    char buf[60];
    unsigned short ax, ay;

    dev_joy_position_read(j, &ax, &ay);
    sprintf(buf, dev_str(0x000A8DD8u), ax, ay);
    set_text_colors(0xD5, 7);
    set_text_pos((x1 + x2) / 2 - cursor_w * 3, y1 + cursor_h);
    draw_text((unsigned char *)buf);
    if (!joy_present[j]) {
        if (ax <= *minx)
            *minx = ax;
        if (ax >= *maxx)
            *maxx = ax;
        if (ay <= *miny)
            *miny = ay;
        if (ay >= *maxy)
            *maxy = ay;
    }
    if (*maxx <= *minx)
        *px = (unsigned short)((x1 + x2) / 2);
    else
        *px = (unsigned short)(x1 + (x2 - x1) * (ax - *minx) / (*maxx - *minx));
    if (*maxy <= *miny)
        *py = (unsigned short)((y1 + y2) / 2);
    else
        *py = (unsigned short)(y1 + (y2 - y1) * (ay - *miny) / (*maxy - *miny));
}

/* --- ../src/wip/setupwip.c: the axis labels of the mouse dialog ---------- */
static void joystick_axis_setup(unsigned short mode2, unsigned short mode1, unsigned short x,
                                unsigned short y)
{
    unsigned short tx, ty, ny;
    char buf[60];

    draw_begin();
    ty = (unsigned short)(y + 26);
    tx = (unsigned short)(x + 13);
    if (mode1 == 0) {
        dev_copy_fixed(buf, 0x000A8C40u, 7);     /* "Thrust" */
        set_text_colors(0xD5, -1);
        set_text_pos(tx + 1, ty + 1);
        draw_text((unsigned char *)buf);
        set_text_colors(0x1E, -1);
        set_text_pos(tx, ty);
        draw_text((unsigned char *)buf);
    } else if (mode1 == 1) {
        dev_copy_fixed(buf, 0x000A8DF0u, 9);     /* "Rotation" */
        ny = (unsigned short)(ty + (cursor_h + cursor_half_h));
        set_text_colors(0xD5, -1);
        set_text_pos(tx + 1, ny + 1);
        draw_text((unsigned char *)buf);
        set_text_colors(0x1E, -1);
        set_text_pos(tx, ny);
        draw_text((unsigned char *)buf);
    }
    y = (unsigned short)(y + 26);
    x = (unsigned short)(x + 13);
    if (mode2 == 0) {
        dev_copy_fixed(buf, 0x000A8C40u, 7);
        set_text_colors(0xD5, -1);
        set_text_pos(x + 1, y + 1);
        draw_text((unsigned char *)buf);
        set_text_colors(0xC, -1);
        set_text_pos(x, y);
        draw_text((unsigned char *)buf);
    } else if (mode2 == 1) {
        dev_copy_fixed(buf, 0x000A8DF0u, 9);
        y = (unsigned short)(y + (cursor_h + cursor_half_h));
        set_text_colors(0xD5, -1);
        set_text_pos(x + 1, y + 1);
        draw_text((unsigned char *)buf);
        set_text_colors(0xC, -1);
        set_text_pos(x, y);
        draw_text((unsigned char *)buf);
    }
    draw_end();
}

/* --- ../src/setupdrw.c: the keys of a player ----------------------------- */
static int player_key_binding_get(int k)
{
    struct player_keys *keys = dev_player_keys();

    switch (k) {
    case 0:
    case 5:
        return keys[k / 5].rot_left;
    case 1:
    case 6:
        return keys[k / 5].rot_right;
    case 2:
    case 7:
        return keys[k / 5].thrust;
    case 3:
    case 8:
        return keys[k / 5].fire;
    case 4:
    case 9:
        return keys[k / 5].special;
    }
    return -1;
}

static char player_key_binding_set(unsigned short p, int key, int which)
{
    struct player_keys *keys = dev_player_keys();
    short *reserved = dev_reserved_keys();
    int i;

    for (i = 0; i < 7; i++)
        if (key == reserved[i])
            return 0;
    switch (which) {
    case 0:
        keys[p].rot_left = key;
        return 1;
    case 1:
        keys[p].rot_right = key;
        return 1;
    case 2:
        keys[p].thrust = key;
        return 1;
    case 3:
        keys[p].fire = key;
        return 1;
    case 4:
        keys[p].special = key;
        return 1;
    }
    return 1;
}

static void player_key_bindings_draw(unsigned short player, unsigned short sel, unsigned short x1,
                                     unsigned short y1, unsigned short x2, unsigned short y2)
{
    char buf[80];
    int i;

    (void)y2;
    draw_begin();
    for (i = 0; i < 5; i++) {
        set_color(7);
        fill_rect(2, (x2 - x1) / 2 + x1, y1 + 14 + (i + 1) * (cursor_h + cursor_half_h), x2 - 14,
                  cursor_h + (y1 + 14 + (i + 1) * (cursor_h + cursor_half_h)));
        set_text_colors(0xD5, -1);
        set_text_pos(x1 + 15, 15 + y1 + (cursor_h + cursor_half_h) * (i + 1));
        draw_text((unsigned char *)dev_ptr_array(0x000C1618u, i));
        set_text_colors(sel == i ? 0xC : 0x1E, -1);
        set_text_pos(x1 + 14, 14 + y1 + (cursor_h + cursor_half_h) * (i + 1));
        draw_text((unsigned char *)dev_ptr_array(0x000C1618u, i));
        sprintf(buf, dev_str(0x000A8DECu), key_name(player_key_binding_get(player * 5 + i)));
        set_text_colors(0xD5, -1);
        set_text_pos(x2 - 13 - text_width((unsigned char *)buf),
                     y1 + 15 + (i + 1) * (cursor_h + cursor_half_h));
        draw_text((unsigned char *)buf);
        set_text_colors(sel == i ? 0xC : 0x1E, -1);
        set_text_pos(x2 - 14 - text_width((unsigned char *)buf),
                     14 + y1 + (cursor_h + cursor_half_h) * (i + 1));
        draw_text((unsigned char *)buf);
    }
    draw_end();
}

/* --- ../src/setupdrw.c and ../src/modemnum.c: the modem number ---------- */
static void modem_draw_number_text(unsigned short x1, unsigned short y1, unsigned short x2,
                                   unsigned short y2);

static void modem_draw_number_box(unsigned short x1, unsigned short y1, unsigned short x2,
                                  unsigned short y2)
{
    char buf[60];

    draw_begin();
    set_color(*dev_modem_mode() != 1 ? 7 : 0);
    fill_rect(2, x1 + 1, y1 + 1, x2 - 1, y2 - 1);
    set_color(15);
    move_to(x1, y2);
    line_to(x2, y2);
    line_to(x2, y1);
    set_color(8);
    line_to(x1, y1);
    line_to(x1, y2);
    dev_copy_fixed(buf, 0x000A8DE4u, 7);         /* "Number" */
    set_text_colors(0xD5, -1);
    set_text_pos(x2 + 9, y1 + 4);
    draw_text((unsigned char *)buf);
    set_text_colors(*dev_modem_mode() != 1 ? 0x4C : 0x1E, -1);
    set_text_pos(x2 + 8, y1 + 3);
    draw_text((unsigned char *)buf);
    modem_draw_number_text(x1, y1, x2, y2);
    draw_end();
}

static void modem_draw_number_text(unsigned short x1, unsigned short y1, unsigned short x2,
                                   unsigned short y2)
{
    char buf[32];
    unsigned short n;
    char *number = dev_modem_number_str();

    draw_begin();
    for (n = 1; n <= 31; n++) {
        strncpy(buf, number, n);
        buf[n] = 0;
        if (text_width((unsigned char *)buf) > x2 - x1 - 6) {
            strncpy(buf, number, (size_t)(n - 1));
            buf[n - 1] = 0;
            break;
        }
    }
    set_color(*dev_modem_mode() != 1 ? 7 : 0);
    fill_rect(2, x1 + 1, y1 + 1, x2 - 1, y2 - 1);
    if (*dev_modem_mode() != 1) {
        set_text_colors(0xD5, -1);
        set_text_pos(x1 + 5, y1 + 4);
        draw_text((unsigned char *)buf);
    }
    set_text_colors(*dev_modem_mode() != 1 ? 0x4C : 0xF, -1);
    set_text_pos(x1 + 4, y1 + 3);
    draw_text((unsigned char *)buf);
    reset_clip_rect();
    draw_end();
}

/* --- ../src/wip/mmodmwip.c: the three fields of the modem dialog --------- */
static void modem_serial_settings_dialog(unsigned short cur, short old, unsigned short x,
                                         unsigned short y, unsigned short x2)
{
    char buf[56];

    draw_begin();
    if (old == 0) {
        set_color(0xD5);
        fill_rect(1, x + 6, y + 0x2A - cursor_h, x2 - 4, y + 0x2D + cursor_h + cursor_half_h + 0xB);
        set_color(0x1E);
        fill_rect(1, x + 5, y + 0x29 - cursor_h, x2 - 5, y + 0x2D + cursor_h + cursor_half_h + 0xA);
        dev_copy_fixed(buf, 0x000A8DFCu, 10);    /* "Baud rate" */
        set_color(7);
        fill_rect(2, x + 0xB, y + 0x2C - cursor_h * 2, text_width((unsigned char *)buf) + x + 0x15,
                  y + 0x2C - cursor_h);
        set_text_colors(0xD5, -1);
        set_text_pos(x + 0x11, y + 0x2D - cursor_h - cursor_half_h);
        draw_text((unsigned char *)buf);
        set_text_colors(0x1E, -1);
        set_text_pos(x + 0x10, y + 0x2C - cursor_h - cursor_half_h);
        draw_text((unsigned char *)buf);
    } else if (old == 1) {
        set_color(0xD5);
        fill_rect(1, x + 6, y - cursor_h + 0x66, x2 - 4, y + 0x74);
        set_color(0x1E);
        fill_rect(1, x + 5, y - cursor_h + 0x65, x2 - 5, y + 0x73);
        set_color(7);
        dev_copy_fixed(buf, 0x000A8E08u, 17);    /* "Comm Port number" */
        fill_rect(2, x + 0xB, y + 0x2C - cursor_h * 2 + 0x3C, text_width((unsigned char *)buf) + x + 0x15,
                  y + 0x2C - cursor_h + 0x3C);
        set_text_colors(0xD5, -1);
        set_text_pos(x + 0x11, y - cursor_h - cursor_half_h + 0x69);
        draw_text((unsigned char *)buf);
        set_text_colors(0x1E, -1);
        set_text_pos(x + 0x10, y + 0x2C - cursor_h - cursor_half_h + 0x3C);
        draw_text((unsigned char *)buf);
    } else if (old == 2) {
        set_color(0xD5);
        fill_rect(1, x + 6, y - cursor_h + 0x90, x2 - 4, y + 0x9E + cursor_h + cursor_half_h);
        set_color(0x1E);
        fill_rect(1, x + 5, y - cursor_h + 0x8F, x2 - 5, cursor_h + cursor_half_h + y + 0x9D);
    }
    if (cur == 0) {
        set_color(0xD5);
        fill_rect(1, x + 6, y + 0x2A - cursor_h, x2 - 4, y + 0x2D + cursor_h + cursor_half_h + 0xB);
        set_color(0xC);
        fill_rect(1, x + 5, y + 0x29 - cursor_h, x2 - 5, y + 0x2D + cursor_h + cursor_half_h + 0xA);
        dev_copy_fixed(buf, 0x000A8DFCu, 10);
        set_color(7);
        fill_rect(2, x + 0xB, y + 0x2C - cursor_h * 2, text_width((unsigned char *)buf) + x + 0x15,
                  y + 0x2C - cursor_h);
        set_text_colors(0xD5, -1);
        set_text_pos(x + 0x11, y + 0x2D - cursor_h - cursor_half_h);
        draw_text((unsigned char *)buf);
        set_text_colors(0xC, -1);
        set_text_pos(x + 0x10, y + 0x2C - cursor_h - cursor_half_h);
        draw_text((unsigned char *)buf);
    } else if (cur == 1) {
        set_color(0xD5);
        fill_rect(1, x + 6, y - cursor_h + 0x66, x2 - 4, y + 0x74);
        set_color(0xC);
        fill_rect(1, x + 5, y - cursor_h + 0x65, x2 - 5, y + 0x73);
        set_color(7);
        dev_copy_fixed(buf, 0x000A8E08u, 17);
        fill_rect(2, x + 0xB, y + 0x2C - cursor_h * 2 + 0x3C, text_width((unsigned char *)buf) + x + 0x15,
                  y + 0x2C - cursor_h + 0x3C);
        set_text_colors(0xD5, -1);
        set_text_pos(x + 0x11, y - cursor_h - cursor_half_h + 0x69);
        draw_text((unsigned char *)buf);
        set_text_colors(0xC, -1);
        set_text_pos(x + 0x10, y + 0x2C - cursor_h - cursor_half_h + 0x3C);
        draw_text((unsigned char *)buf);
    } else if (cur == 2) {
        set_color(0xD5);
        fill_rect(1, x + 6, y - cursor_h + 0x90, x2 - 4, y + 0x9E + cursor_h + cursor_half_h);
        set_color(0xC);
        fill_rect(1, x + 5, y - cursor_h + 0x8F, x2 - 5, y + 0x9D + cursor_h + cursor_half_h);
    }
    draw_end();
}

/* --- ../src/wip/mdevswip.c: the dialog (0x335B0) ------------------------- */
/* A click spot: the (x, y) of the last click inside button i. */
#define HIT(i, X, Y) ((X) >= ui_button_bar[i].x && (X) <= ui_button_bar[i].x + ui_button_bar[i].w && \
                      (Y) >= ui_button_bar[i].y && (Y) <= ui_button_bar[i].y + ui_button_bar[i].h)
/* A 0x66 x 0x10 button at the bottom of the box. */
#define BUTTON(i, bx, text) { \
    ui_button_bar[i].x = (short)(bx); \
    ui_button_bar[i].y = y2 - 0x12; \
    ui_button_bar[i].w = 0x66; \
    ui_button_bar[i].h = 0x10; \
    ui_button_bar[i].color = 7; \
    ui_button_bar[i].hi = 0xF; \
    ui_button_bar[i].lo = 8; \
    ui_button_bar[i].enabled = 1; \
    ui_button_bar[i].label = (text); }
/* The title, centred, with its shadow. */
#define TITLE_POS_FIRST() { \
    set_text_pos(x + 1, y1 + 8); \
    set_text_colors(0xD5, -1); \
    draw_text((unsigned char *)title); \
    set_text_pos(x, y1 + 7); \
    set_text_colors(0x1E, -1); \
    draw_text((unsigned char *)title); }
#define TITLE_COLORS_FIRST() { \
    set_text_colors(0xD5, -1); \
    set_text_pos(x + 1, y1 + 8); \
    draw_text((unsigned char *)title); \
    set_text_colors(0x1E, -1); \
    set_text_pos(x, y1 + 7); \
    draw_text((unsigned char *)title); }
/* The modem number box: the button before the comm-port radios. */
#define NUMBER_BOX(f) f((unsigned short)ui_button_bar[ui_button_count - 5].x, \
                        (unsigned short)ui_button_bar[ui_button_count - 5].y, \
                        (unsigned short)(ui_button_bar[ui_button_count - 5].x + \
                                         ui_button_bar[ui_button_count - 5].w), \
                        (unsigned short)(ui_button_bar[ui_button_count - 5].y + \
                                         ui_button_bar[ui_button_count - 5].h))
/* The radios of the modem dialog. */
#define BAUD_X(n) ((unsigned short)((((n) % 2) * 2 + 1) * q + x1 - 8))
#define BAUD_Y(n) ((unsigned short)((n) / 2 * (cursor_h + cursor_half_h) + y1 + 0x2D))
#define BAUD_YG(n) ((unsigned short)((n) / 2 * (cursor_h + cursor_half_h) + (y1 + 0x2D)))
#define MODE_X(m) ((unsigned short)(((2 - (m) + 1) * 2 - 1) * q2 + x1 - 8))
#define PORT_X(n) ((unsigned short)(((n) * 2 - 1) * q3 + x1 - 4))
/* The radios of the mouse dialog: r = row * 2 + (0 Relative, 1 Absolute). */
#define MOUSE_X(r) ((unsigned short)(col * ((r) % 2 * 2 + 1) + x1 + 0x2D))

void melee_device_setup_dialogs(unsigned short p)
{
    unsigned short by = 0, by2 = 0, bxl = 0, bxr = 0;
    unsigned state;
    char line[80], keys[5][13], title[60], title2[60], num[20];
    struct ui_event kev, jev, mev, dev, cev;
    struct sprite spr;
    unsigned short x = 0, y = 0;    /* the title x, the mouse position, the joystick cursor */
    unsigned short sel, k, i, n, m, col, q, q2, q3, field, oldf;
    unsigned short newr = 0, oldr = 0, prevr = 0, old_sel = 0, ya = 0, yb = 0, ty_mode = 0,
                   ty_port = 0, ty = 0;
    int old = 0, hit, cur = 0, prev = 0, baudsel = 0;
    int w, bw, half, mid = 0, sx = 0, sy = 0, tick, last, mm;
    unsigned char j;
    unsigned short x2 = 0, y2 = 0, x1 = 0, y1 = 0;
    char found = 0, first = 0;
    short (*cal)[4] = dev_joy_cal();
    int *modem_mode = dev_modem_mode();
    int *serial_port = dev_serial_port();
    int *serial_baud = dev_serial_baud();
    char *modem_number = dev_modem_number_str();

    (void)half;

    state = 0;
    j = 0;
    switch (player_input[p].kind) {
    case 1:
        x1 = 0xC0;
        y1 = 0xA6;
        x2 = 0x196;
        y2 = 0x13A;
        break;
    case 2:
        x1 = 0xC0;
        y1 = 0x9A;
        x2 = 0x196;
        y2 = 0x14C;
        j = (unsigned char)(player_input[p].button_state == (void *)joy2_button_state);
        state = (unsigned)(joy_present[j] ? 2 : 0);
        break;
    case 4:
        switch (LINK_KIND()) {
        case 1:
            x1 = 0xD1;
            y1 = 0xC6;
            x2 = 0x185;
            y2 = 0x104;
            break;
        case 2:
            x1 = 0xD1;
            y1 = 0x97;
            x2 = 0x185;
            y2 = 0x163;
            break;
        default:
            return;
        }
        break;
    case 3:
        x1 = 0xC0;
        y1 = 0xBA;
        x2 = 0x196;
        y2 = 0x112;
        break;
    default:
        return;
    }
    draw_begin();
    set_color(7);
    fill_rect(2, x1 + 1, y1 + 1, x2 - 1, y2 - 1);
    move_to(x1, y2);
    set_color(8);
    line_to(x2, y2);
    line_to(x2, y1);
    set_color(0xF);
    line_to(x1, y1);
    line_to(x1, y2);
    load_font(1);
    tick = get_ticks();
    w = x2 - x1;
    switch (player_input[p].kind) {

    case 1:                                         /* keyboard */
        sprintf(title, dev_str(0x000A8E38u), p + 1);
        x = (unsigned short)((w - text_width((unsigned char *)title)) / 2 + x1);
        TITLE_POS_FIRST();
        bw = w - 0xCC;
        BUTTON(ui_button_count, x1 + bw / 4, dev_str(0x000A8E54u));
        ui_widget_draw((short)ui_button_count++, 0x1E);
        BUTTON(ui_button_count, x1 + 0x66 + bw * 3 / 4, dev_str(0x000A8E34u));
        sel = 0;
        ui_widget_draw((short)ui_button_count, 0xC);
        player_key_bindings_draw(p, 0, x1, y1, x2, y2);
        draw_end();
        while (key_down(0x1C)) {
            draw_begin();
            draw_end();
        }
        key_flush();
        last = key_last_scan();
        cur = prev = ui_button_count;
        do {
            hit = -1;
            ui_get_event(0x7FFF, &kev);
            switch (kev.type) {
            case 1:
                switch (kev.key) {
                case 0x1B:
                    hit = ui_button_count;
                    break;
                case 0xD:
                    if (sel == 5) {
                        hit = cur;
                        last = key_last_scan();
                        while (key_down(kev.key))
                            ;
                    }
                    break;
                case 'R':
                case 'r':
                    if (sel == 5) {
                        hit = ui_button_count - 1;
                        last = key_last_scan();
                        while (key_down(kev.key))
                            ;
                    }
                    break;
                case 0x14B:
                    if (sel == 5) {
                        if (ui_button_count - 1 > --cur)
                            cur = ui_button_count;
                    }
                    break;
                case 0x14D:
                    if (sel == 5) {
                        cur++;
                        if (cur > ui_button_count)
                            cur = ui_button_count - 1;
                    }
                    break;
                }
                break;
            case 4:
                x = (unsigned short)kev.pos.x;
                y = (unsigned short)kev.pos.y;
                for (i = (unsigned short)(ui_button_count - 1); i <= (unsigned short)ui_button_count; i++)
                    if (HIT(i, x, y)) {
                        hit = i;
                        break;
                    }
                break;
            }
            if (hit >= 0) {
                ui_widget_highlight((short)hit, (short)prev);
                cur = prev = hit;
                if (ui_widget_run_button((short)hit, NULL, (char)(kev.type == 4))) {
                    if (hit == ui_button_count - 1) {
                        player_key_binding_set(p, *dev_default_keys(), 0);
                        player_key_binding_set(p, dev_default_keys()[1], 1);
                        player_key_binding_set(p, dev_default_keys()[2], 2);
                        player_key_binding_set(p, dev_default_keys()[3], 3);
                        player_key_binding_set(p, dev_default_keys()[4], 4);
                        sel = 0;
                        player_key_bindings_draw(p, 0, x1, y1, x2, y2);
                    }
                } else
                    hit = -1;
            } else if (key_last_scan() != 1 && key_last_scan() != last && sel < 5) {
                last = key_last_scan();
                if (player_key_binding_set(p, last, sel)) {
                    sel++;
                    player_key_bindings_draw(p, sel, x1, y1, x2, y2);
                }
            } else if (cur != prev) {
                ui_widget_highlight((short)cur, (short)prev);
                prev = cur;
            } else if (kev.type == 4 && x >= x1 + 0xE && y >= cursor_half_h + (cursor_h + (y1 + 0xE)) &&
                       x <= x2 - 0xE &&
                       y <= y1 + 0xE + cursor_h + (cursor_h + cursor_half_h) * 5) {
                sel = (unsigned short)((y - (y1 + 0xE + cursor_h + cursor_half_h)) /
                                       (cursor_h + cursor_half_h));
                player_key_bindings_draw(p, sel, x1, y1, x2, y2);
            }
        } while (hit != ui_button_count);
        ui_button_count--;
        for (k = 0; k < 5; k++) {
            switch (k) {
            case 0:
                strcpy(keys[k], key_name(dev_player_keys()[p].rot_left));
                break;
            case 1:
                strcpy(keys[k], key_name(dev_player_keys()[p].rot_right));
                break;
            case 2:
                strcpy(keys[k], key_name(dev_player_keys()[p].thrust));
                break;
            case 3:
                strcpy(keys[k], key_name(dev_player_keys()[p].fire));
                break;
            case 4:
                strcpy(keys[k], key_name(dev_player_keys()[p].special));
                break;
            }
            n = (unsigned short)strlen(keys[k]);
            for (i = 0; i < n; i++)
                if (keys[k][i] == ' ')
                    keys[k][i] = '_';
        }
        sprintf(line, dev_str(0x000A8E5Cu), p + 1, p + 1, keys[0], keys[1], keys[2], keys[3], keys[4]);
        ini_set(0, line);
        break;

    case 2:                                         /* joystick */
        sprintf(title, dev_str(0x000A8E84u), (j != 0) + 1);
        x = (unsigned short)((w - text_width((unsigned char *)title)) / 2 + x1);
        TITLE_POS_FIRST();
        found = dev_joystick_found(j);
        if (found) {
            by = (unsigned short)(y1 + cursor_h + 0xC);
            by2 = (unsigned short)(y2 - cursor_h - 0x1C);
            bxl = (unsigned short)((x1 + x2) / 2 - (by2 - by) / 2);
            bxr = (unsigned short)(bxl + (by2 - by));
            set_color(0xD5);
            fill_rect(1, bxl + 1, by + 1, bxr + 1, by2 + 1);
            set_color(0x1E);
            fill_rect(1, bxl, by, bxr, by2);
            set_color(0xD5);
            mid = (bxr - bxl) / 2;
            sy = by + 1 + (by2 - by) / 2;
            sx = bxl + 1 + mid;
            move_to((short)(sx - 4), (short)sy);
            line_to((short)(sx + 4), (short)sy);
            move_to((short)sx, (short)(sy - 4));
            line_to((short)sx, (short)(sy + 4));
            set_color(0x1E);
            sy = by + (by2 - by) / 2;
            sx = bxl + mid;
            move_to((short)(sx - 4), (short)sy);
            line_to((short)(sx + 4), (short)sy);
            move_to((short)sx, (short)(sy - 4));
            line_to((short)sx, (short)(sy + 4));
            joystick_draw_calibration_prompt((unsigned short)state, x1, y1, x2, y2);
        } else {
            sprintf(title, dev_str(0x000A8E9Cu));
            x = (unsigned short)((x2 - x1 - text_width((unsigned char *)title)) / 2 + x1);
            set_text_colors(0xD5, -1);
            set_text_pos(x + 1, y1 + 1 + (y2 - y1) / 2 - cursor_h);
            draw_text((unsigned char *)title);
            set_text_colors(0x1E, -1);
            set_text_pos(x, y1 + (y2 - y1) / 2 - cursor_h);
            draw_text((unsigned char *)title);
        }
        if (found) {
            bw = x2 - x1 - 0xCC;
            ui_button_bar[ui_button_count].label = dev_str(0x000A8E54u);
            ui_button_bar[ui_button_count].x = (short)(bw / 4 + x1);
            ui_button_bar[ui_button_count].y = y2 - 0x12;
            ui_button_bar[ui_button_count].w = 0x66;
            ui_button_bar[ui_button_count].h = 0x10;
            ui_button_bar[ui_button_count].hi = 0xF;
            ui_button_bar[ui_button_count].lo = 8;
            ui_button_bar[ui_button_count].enabled = 1;
            ui_button_bar[ui_button_count].color = 7;
            ui_widget_draw((short)ui_button_count++, 0x1E);
            ui_button_bar[ui_button_count].x = (short)(x1 + 0x66 + bw * 3 / 4);
        } else
            ui_button_bar[ui_button_count].x = (short)((x2 - x1 - 0x66) / 2 + x1);
        ui_button_bar[ui_button_count].y = y2 - 0x12;
        ui_button_bar[ui_button_count].w = 0x66;
        ui_button_bar[ui_button_count].h = 0x10;
        ui_button_bar[ui_button_count].color = 7;
        ui_button_bar[ui_button_count].hi = 0xF;
        ui_button_bar[ui_button_count].lo = 8;
        ui_button_bar[ui_button_count].enabled = 1;
        ui_button_bar[ui_button_count].label = dev_str(0x000A8E34u);
        ui_widget_draw((short)ui_button_count, 0xC);
        draw_end();
        spr = sprite_init();
        cur = prev = ui_button_count;
        first = (char)(found != 0);
        do {
            if (found && get_ticks() >= tick + 100) {
                tick = get_ticks();
                if (j)
                    joystick_draw_readout_and_calibrate(j, bxl, by, bxr, by2, (unsigned short *)&cal[1][2],
                                                        (unsigned short *)&cal[1][3],
                                                        (unsigned short *)&cal[1][0],
                                                        (unsigned short *)&cal[1][1], &x, &y);
                else
                    joystick_draw_readout_and_calibrate(j, bxl, by, bxr, by2, (unsigned short *)&cal[0][2],
                                                        (unsigned short *)&cal[0][3],
                                                        (unsigned short *)&cal[0][0],
                                                        (unsigned short *)&cal[0][1], &x, &y);
                draw_begin();
                if (spr.used) {
                    draw_sprite(&spr);
                    sprite_free(&spr);
                }
                capture_rect(&spr, x - 2, y - 2, x + 2, y + 2);
                set_color(0xC);
                melee_draw_circle(1, x, y, 2, 0, 0xC);
                draw_end();
            }
            if (state < 2 && joy_buttons(j != 0 ? 0xC0 : 0x30)) {
                state++;
                joystick_draw_calibration_prompt((unsigned short)state, x1, y1, x2, y2);
                while (joy_buttons(j == 0 ? 0x30 : 0xC0)) {
                    draw_begin();
                    draw_end();
                }
                if (state == 2)
                    joy_present[j] = 1;
            }
            ui_get_event(0x7FFF, &jev);
            hit = -1;
            switch (jev.type) {
            case 1:
                switch (jev.key) {
                case 0x1FF:
                    save_screenshot_pcx();
                    break;
                case 0xD:
                    hit = ui_button_count;
                    break;
                case 0x1B:
                    if (found && joy_present[j])
                        hit = ui_button_count - 1;
                    else
                        hit = ui_button_count;
                    break;
                case 'R':
                case 'r':
                    if (found)
                        hit = ui_button_count - 1;
                    break;
                case 0x14D:
                    if (cur++ > ui_button_count)
                        cur = ui_button_count - 1;
                    break;
                case 0x14B:
                    if (ui_button_count - 1 > cur--)
                        cur = ui_button_count;
                    break;
                }
                break;
            case 4:
                x = (unsigned short)jev.pos.x;
                y = (unsigned short)jev.pos.y;
                for (i = (unsigned short)(ui_button_count - first); i <= (unsigned short)ui_button_count; i++)
                    if (HIT(i, x, y)) {
                        hit = i;
                        break;
                    }
                break;
            }
            if (hit >= 0) {
                ui_widget_highlight((short)hit, (short)prev);
                cur = prev = hit;
                if (ui_widget_run_button((short)hit, NULL, (char)(jev.type == 4))) {
                    if (hit == ui_button_count - 1) {
                        joystick_reset_calibration(j);
                        state = 0;
                        joystick_draw_calibration_prompt((unsigned short)state, x1, y1, x2, y2);
                    }
                } else
                    hit = -1;
            } else if (cur != prev) {
                ui_widget_highlight((short)cur, (short)prev);
                prev = cur;
            }
        } while (hit != ui_button_count);
        if (found)
            ui_button_count--;
        if (spr.used)
            sprite_free(&spr);
        if (joy_present[j]) {
            sprintf(line, dev_str(0x000A8EB4u), p + 1, (j != 0) + 1, cal[j][2], cal[j][3], cal[j][0],
                    cal[j][1]);
            ini_set(0, line);
        }
        break;

    case 3:                                         /* mouse */
        sel = 0;
        dev_copy_fixed(title, 0x000A8EDCu, 12);      /* "Setup Mouse" */
        x = (unsigned short)((w - text_width((unsigned char *)title)) / 2 + x1);
        TITLE_COLORS_FIRST();
        col = (unsigned short)((w - 0x10) / 6);
        for (k = 1; k <= 4; k++) {
            if (k == 1)
                n = (unsigned short)*dev_mouse_rel_y();
            else if (k == 2)
                n = (unsigned short)(*dev_mouse_rel_y() == 0);
            else if (k == 3)
                n = (unsigned short)*dev_mouse_rel_x();
            else
                n = (unsigned short)(*dev_mouse_rel_x() == 0);
            melee_radio_option_draw(dev_ptr_array(0x000C13B4u, (k - 1) % 2), MOUSE_X(k - 1),
                                    (unsigned short)((cursor_h + cursor_half_h) * ((k - 1) / 2) + (y1 + 0x1A) + 3),
                                    (short)n, (short)(k <= 2));
            ui_button_bar[ui_button_count + k - 1].x = (short)(MOUSE_X(k - 1) - 4);
            ui_button_bar[ui_button_count + k - 1].y =
                (short)((cursor_h + cursor_half_h) * ((k - 1) / 2) + (y1 + 0x16) + 3);
            ui_button_bar[ui_button_count + k - 1].w =
                (short)(text_width((unsigned char *)dev_ptr_array(0x000C13B4u, (k - 1) % 2)) + 0xF);
            ui_button_bar[ui_button_count + k - 1].h = 9;
        }
        joystick_axis_setup(sel, 0, x1, y1);
        joystick_axis_setup(sel, 1, x1, y1);
        cur = (*dev_mouse_rel_y() == 0) + ui_button_count;
        ui_button_count += 4;
        BUTTON(ui_button_count, x1 + (x2 - x1 - 0x66) / 2, dev_str(0x000A8E34u));
        ui_widget_draw((short)ui_button_count, 0xC);
        draw_end();
        ya = (unsigned short)(y1 + 0x1D);
        yb = (unsigned short)(y1 + 0x1A);
        do {
            ui_get_event(0x7FFF, &mev);
            hit = -1;
            switch (mev.type) {
            case 1:
                switch (mev.key) {
                case 0xD:
                case 0x1B:
                    hit = ui_button_count;
                    break;
                case 0x14B:
                case 0x14D:
                    if (sel == 0) {
                        melee_radio_pair_redraw(*dev_mouse_rel_y() ? dev_ptr_array(0x000C13B4u, 1)
                                                                  : dev_ptr_array(0x000C13B4u, 0),
                                                *dev_mouse_rel_y() ? dev_ptr_array(0x000C13B4u, 0)
                                                                   : dev_ptr_array(0x000C13B4u, 1),
                                                (*dev_mouse_rel_y() * 2 + 1) * col + x1 + 0x2D, ya,
                                                ((1 - *dev_mouse_rel_y()) * 2 + 1) * col + x1 + 0x2D, ya);
                        *dev_mouse_rel_y() = (signed char)!*dev_mouse_rel_y();
                    } else if (sel == 1) {
                        y = (unsigned short)(cursor_h + cursor_half_h + yb + 3);
                        melee_radio_pair_redraw(*dev_mouse_rel_x() ? dev_ptr_array(0x000C13B4u, 1)
                                                                  : dev_ptr_array(0x000C13B4u, 0),
                                                *dev_mouse_rel_x() ? dev_ptr_array(0x000C13B4u, 0)
                                                                   : dev_ptr_array(0x000C13B4u, 1),
                                                (*dev_mouse_rel_x() * 2 + 1) * col + x1 + 0x2D, y,
                                                ((1 - *dev_mouse_rel_x()) * 2 + 1) * col + x1 + 0x2D, y);
                        *dev_mouse_rel_x() = (signed char)!*dev_mouse_rel_x();
                    }
                    break;
                case 0x148:
                case 0x150:
                case 9:
                    old_sel = sel;
                    if (sel == 0) {
                        sel = 1;
                        oldr = (unsigned short)(*dev_mouse_rel_y() == 0);
                        newr = (unsigned short)((*dev_mouse_rel_x() == 0) + 2);
                    } else if (sel == 1) {
                        sel = 0;
                        oldr = (unsigned short)((*dev_mouse_rel_x() == 0) + 2);
                        newr = (unsigned short)(*dev_mouse_rel_y() == 0);
                    }
                    draw_begin();
                    joystick_axis_setup(sel, old_sel, x1, y1);
                    melee_radio_option_draw(dev_ptr_array(0x000C13B4u, newr % 2), MOUSE_X(newr),
                                            (unsigned short)((cursor_h + cursor_half_h) * sel + ya), 1, 1);
                    melee_radio_option_draw(dev_ptr_array(0x000C13B4u, oldr % 2), MOUSE_X(oldr),
                                            (unsigned short)((cursor_h + cursor_half_h) * old_sel + ya),
                                            1, 0);
                    draw_end();
                    break;
                }
                break;
            case 4:
                x = (unsigned short)mev.pos.x;
                y = (unsigned short)mev.pos.y;
                for (i = (unsigned short)(ui_button_count - 4); i <= (unsigned short)ui_button_count; i++)
                    if (HIT(i, x, y)) {
                        hit = i;
                        break;
                    }
                break;
            }
            if (hit == ui_button_count) {
                if (!ui_widget_run_button((short)hit, NULL, (char)(mev.type == 4))) {
                    cur = hit;
                    hit = -1;
                }
            } else if (hit >= 0 && hit != cur) {
                draw_begin();
                newr = (unsigned short)(4 - (ui_button_count - hit));
                oldr = (unsigned short)(4 - (ui_button_count - cur));
                old_sel = sel;
                sel = (unsigned short)(newr / 2);
                joystick_axis_setup(sel, old_sel, x1, y1);
                if (sel == 0) {
                    prevr = (unsigned short)(*dev_mouse_rel_y() == 0);
                    *dev_mouse_rel_y() = (signed char)(1 - newr);
                } else {
                    prevr = (unsigned short)((*dev_mouse_rel_x() == 0) + 2);
                    *dev_mouse_rel_x() = (signed char)(3 - newr);
                }
                melee_radio_option_draw(dev_ptr_array(0x000C13B4u, newr % 2), MOUSE_X(newr),
                                        (unsigned short)((cursor_h + cursor_half_h) * sel + ya), 1, 1);
                melee_radio_option_draw(dev_ptr_array(0x000C13B4u, oldr % 2), MOUSE_X(oldr),
                                        (unsigned short)((cursor_h + cursor_half_h) * old_sel + ya),
                                        (short)(sel != old_sel), 0);
                if (sel != old_sel && newr != prevr)
                    melee_radio_option_draw(dev_ptr_array(0x000C13B4u, prevr % 2), MOUSE_X(prevr),
                                            (unsigned short)(y1 + 0x1D + prevr / 2 *
                                                             (cursor_h + cursor_half_h)), 0, 0);
                draw_end();
                cur = hit;
            }
        } while (hit != ui_button_count);
        ui_button_count -= 4;
        sprintf(line, dev_str(0x000A8EE8u), p + 1, *dev_mouse_rel_x() ? 'R' : 'A',
                *dev_mouse_rel_y() ? 'R' : 'A');
        ini_set(0, line);
        break;

    case 4:                                         /* remote: modem or cable */
        field = 1;
        switch (LINK_KIND()) {
        case 2:                                     /* modem */
            if (*modem_mode != 1 && *modem_mode != 2) {
                if (modem_number[0])
                    *modem_mode = 1;
                else
                    *modem_mode = 2;
            }
            dev_copy_fixed(title, 0x000A8F00u, 12);  /* "Setup Modem" */
            x = (unsigned short)((x2 - x1 - text_width((unsigned char *)title)) / 2 + x1);
            TITLE_COLORS_FIRST();
            q = (unsigned short)((x2 - x1 - 0x10) / 4);
            modem_serial_settings_dialog(field, 0, x1, y1, x2);
            for (n = 0, k = 1; k <= 4; k++, n++) {
                dev_itoa(dev_bauds()[k - 1], title, 10);
                melee_radio_option_draw(title, BAUD_X(k - 1), BAUD_YG(k - 1),
                                        (short)(dev_bauds()[k - 1] == (unsigned short)*serial_baud), 1);
                if (dev_bauds()[k - 1] == (unsigned short)*serial_baud)
                    baudsel = n;
                ui_button_bar[ui_button_count + k - 1].x = (short)(((k - 1) % 2 * 2 + 1) * q + x1 - 0xC);
                ui_button_bar[ui_button_count + k - 1].y = (short)((k - 1) / 2 * (cursor_h + cursor_half_h) +
                                                                   y1 + 0x29);
                ui_button_bar[ui_button_count + k - 1].w =
                    (short)(text_width((unsigned char *)title) + 0xF);
                ui_button_bar[ui_button_count + k - 1].h = 9;
            }
            q2 = (unsigned short)((x2 - x1 - 0x10) / 4);
            ui_button_count += 4;
            modem_serial_settings_dialog(field, 2, x1, y1, x2);
            ty_mode = (unsigned short)(y1 + 0x8F);
            for (m = 1; m <= 2; m++) {
                melee_radio_option_draw(dev_ptr_array(0x000C13ACu, m - 1), MODE_X(m), ty_mode,
                                        (short)(2 - m + 1 == *modem_mode), 1);
                ui_button_bar[ui_button_count + m - 1].x = (short)((m * 2 - 1) * q2 + x1 - 0xC);
                ui_button_bar[ui_button_count + m - 1].y = (short)(y1 + 0x8B);
                ui_button_bar[ui_button_count + m - 1].w =
                    (short)(text_width((unsigned char *)dev_ptr_array(0x000C13ACu, m - 1)) + 0xF);
                ui_button_bar[ui_button_count + m - 1].h = 9;
            }
            ui_button_count += 2;
            ui_button_bar[ui_button_count].x = (short)(q2 + x1 - 0x18);
            ui_button_bar[ui_button_count].y = (short)(y1 + 0x89 + cursor_h + cursor_half_h);
            ui_button_bar[ui_button_count].w = (short)(x2 - x1 - q2 * 2);
            ui_button_bar[ui_button_count].h = (short)(cursor_h + 2);
            ui_button_count++;
            q3 = (unsigned short)((x2 - x1) / 8);
            modem_serial_settings_dialog(field, 1, x1, y1, x2);
            ty_port = (unsigned short)(y1 + 0x69);
            for (k = 1; k <= 4; k++) {
                strcpy(title, dev_itoa(k, num, 10));
                melee_radio_option_draw(title, PORT_X(k), ty_port,
                                        (short)(k == (unsigned short)*serial_port), 1);
                ui_button_bar[ui_button_count + k - 1].x = (short)((k * 2 - 1) * q3 + x1 - 8);
                ui_button_bar[ui_button_count + k - 1].y = (short)(y1 + 0x65);
                ui_button_bar[ui_button_count + k - 1].w =
                    (short)(text_width((unsigned char *)title) + 0xF);
                ui_button_bar[ui_button_count + k - 1].h = 9;
            }
            ui_button_count += 4;
            BUTTON(ui_button_count, x1 + (x2 - x1 - 0x66) / 2, dev_str(0x000A8E34u));
            ui_widget_draw((short)ui_button_count, 0xC);
            NUMBER_BOX(modem_draw_number_box);
            draw_end();
            ty_port = (unsigned short)(y1 + 0x69);
            ty_mode = (unsigned short)(y1 + 0x8F);
            do {
                ui_get_event(0x7FFF, &dev);
                hit = -1;
                switch (dev.type) {
                case 1:
                    switch (dev.key) {
                    case 0xD:
                    case 0x1B:
                        hit = ui_button_count;
                        break;
                    case ',':
                    case '0':
                    case '1':
                    case '2':
                    case '3':
                    case '4':
                    case '5':
                    case '6':
                    case '7':
                    case '8':
                    case '9':
                        if (*modem_mode == 1 && field == 2 &&
                            strlen((char *)modem_number) < 0x1F) {
                            modem_number[strlen((char *)modem_number)] = (char)dev.key;
                            modem_number[strlen((char *)modem_number) + 1] = 0;
                            NUMBER_BOX(modem_draw_number_text);
                        } else if (dev.key >= '1' && dev.key <= '4' && field != 2)
                            hit = ui_button_count - 4 + dev.key - '1';
                        break;
                    case 8:
                        if (*modem_mode == 1 || strlen((char *)modem_number) != 0) {
                            modem_number[strlen((char *)modem_number) - 1] = 0;
                            NUMBER_BOX(modem_draw_number_text);
                        }
                        break;
                    case 'A':
                    case 'a':
                        hit = ui_button_count - 7;
                        oldf = field;
                        field = 2;
                        modem_serial_settings_dialog(2, (short)oldf, x1, y1, x2);
                        break;
                    case 'D':
                    case 'd':
                        hit = ui_button_count - 6;
                        oldf = field;
                        field = 2;
                        modem_serial_settings_dialog(2, (short)oldf, x1, y1, x2);
                        break;
                    case 0x150:
                    case 9:
                        oldf = field;
                        field = (unsigned short)((field + 1) % 3);
                        modem_serial_settings_dialog(field, (short)oldf, x1, y1, x2);
                        break;
                    case 0x148:
                        oldf = field;
                        field = (unsigned short)((field + 2) % 3);
                        modem_serial_settings_dialog(field, (short)oldf, x1, y1, x2);
                        break;
                    case 0x14D:
                        switch (field) {
                        case 0:
                            old = baudsel;
                            baudsel = (baudsel + 1) % 4;
                            *serial_baud = dev_bauds()[baudsel];
                            dev_itoa(dev_bauds()[baudsel], title, 10);
                            dev_itoa(dev_bauds()[old], title2, 10);
                            melee_radio_pair_redraw(title, title2, BAUD_X(baudsel), BAUD_Y(baudsel),
                                                    BAUD_X(old), BAUD_Y(old));
                            break;
                        case 1:
                            old = *serial_port;
                            if (++*serial_port > 4)
                                *serial_port = 1;
                            dev_itoa(*serial_port, title, 10);
                            dev_itoa(old, title2, 10);
                            melee_radio_pair_redraw(title, title2, PORT_X(*serial_port), ty_port,
                                                    PORT_X(old), ty_port);
                            break;
                        case 2:
                            old = *modem_mode;
                            if (++*modem_mode > 2)
                                *modem_mode = 1;
                            melee_radio_pair_redraw(dev_ptr_array(0x000C13ACu, 2 - *modem_mode),
                                                    dev_ptr_array(0x000C13ACu, 2 - old),
                                                    MODE_X(*modem_mode), ty_mode, MODE_X(old), ty_mode);
                            NUMBER_BOX(modem_draw_number_box);
                            break;
                        }
                        break;
                    case 0x14B:
                        switch (field) {
                        case 0:
                            old = baudsel;
                            baudsel = (baudsel + 3) % 4;
                            *serial_baud = dev_bauds()[baudsel];
                            dev_itoa(dev_bauds()[baudsel], title, 10);
                            dev_itoa(dev_bauds()[old], title2, 10);
                            melee_radio_pair_redraw(title, title2, BAUD_X(baudsel), BAUD_Y(baudsel),
                                                    BAUD_X(old), BAUD_Y(old));
                            break;
                        case 1:
                            old = *serial_port;
                            if (--*serial_port == 0)
                                *serial_port = 4;
                            dev_itoa(*serial_port, title, 10);
                            dev_itoa(old, title2, 10);
                            melee_radio_pair_redraw(title, title2, PORT_X(*serial_port), ty_port,
                                                    PORT_X(old), ty_port);
                            break;
                        case 2:
                            old = *modem_mode;
                            if (--*modem_mode == 0)
                                *modem_mode = 2;
                            melee_radio_pair_redraw(dev_ptr_array(0x000C13ACu, 2 - *modem_mode),
                                                    dev_ptr_array(0x000C13ACu, 2 - old),
                                                    MODE_X(*modem_mode), ty_mode, MODE_X(old), ty_mode);
                            NUMBER_BOX(modem_draw_number_box);
                            break;
                        }
                        break;
                    }
                    break;
                case 4:
                    x = (unsigned short)dev.pos.x;
                    y = (unsigned short)dev.pos.y;
                    for (i = (unsigned short)(ui_button_count - 11); i <= (unsigned short)ui_button_count; i++)
                        if (HIT(i, x, y)) {
                            hit = i;
                            break;
                        }
                    break;
                }
                if (hit == ui_button_count) {
                    if (!ui_widget_run_button((short)hit, NULL, (char)(dev.type == 4)))
                        hit = -1;
                } else if (hit < 0) {
                    ;
                } else if (hit >= ui_button_count - 4 && hit <= ui_button_count - 1) {
                    /* a comm port */
                    if (hit != ui_button_count - 4 + *serial_port - 1) {
                        oldf = field;
                        field = 1;
                        old = *serial_port;
                        *serial_port = hit + 1 - ui_button_count + 4;
                        dev_itoa(*serial_port, title, 10);
                        dev_itoa(old, title2, 10);
                        melee_radio_pair_redraw(title, title2, PORT_X(*serial_port), ty_port,
                                                PORT_X(old), ty_port);
                        modem_serial_settings_dialog(1, (short)oldf, x1, y1, x2);
                    }
                } else if (hit >= ui_button_count - 11 && hit <= ui_button_count - 8) {
                    /* a baud rate */
                    if (hit != ui_button_count - 11 + baudsel) {
                        oldf = field;
                        field = 0;
                        old = baudsel;
                        baudsel = hit - ui_button_count + 11;
                        *serial_baud = dev_bauds()[baudsel];
                        dev_itoa(dev_bauds()[baudsel], title, 10);
                        dev_itoa(dev_bauds()[old], title2, 10);
                        melee_radio_pair_redraw(title, title2, BAUD_X(baudsel), BAUD_Y(baudsel),
                                                BAUD_X(old), BAUD_Y(old));
                        modem_serial_settings_dialog(0, (short)oldf, x1, y1, x2);
                    }
                } else if (hit >= ui_button_count - 7 && hit <= ui_button_count - 4) {
                    /* Answer, Dial or the number box (= Dial) */
                    if (hit != ui_button_count - 7 + *modem_mode - 2) {
                        oldf = field;
                        field = 2;
                        mm = 2 - hit + ui_button_count;
                        mm = hit == ui_button_count - 5 ? mm - 6 : mm - 7;
                        if (mm != *modem_mode) {
                            old = *modem_mode == 3 ? 2 : *modem_mode;
                            *modem_mode = mm;
                            melee_radio_pair_redraw(dev_ptr_array(0x000C13ACu, 2 - *modem_mode),
                                                    dev_ptr_array(0x000C13ACu, 2 - old),
                                                    MODE_X(*modem_mode), ty_mode, MODE_X(old), ty_mode);
                            NUMBER_BOX(modem_draw_number_box);
                            modem_serial_settings_dialog(field, (short)oldf, x1, y1, x2);
                        }
                    }
                }
            } while (hit != ui_button_count);
            ui_button_count -= 11;
            if (*modem_mode == 2) {
                sprintf(line, dev_str(0x000A8F0Cu), p + 1, *serial_port, *serial_baud);
                ini_set(0, line);
            } else if (*modem_mode == 1) {
                sprintf(line, dev_str(0x000A8F28u), p + *modem_mode, *serial_port, *serial_baud,
                        modem_number);
                ini_set(0, line);
            }
            break;

        case 1:                                     /* cable */
            dev_copy_fixed(title, 0x000A8E08u, 17);  /* "Comm Port number" */
            x = (unsigned short)((w - text_width((unsigned char *)title)) / 2 + x1);
            TITLE_COLORS_FIRST();
            q3 = (unsigned short)(w / 8);
            ty = (unsigned short)(y1 + 0x1E);
            for (k = 1; k <= 4; k++) {
                strcpy(title, dev_itoa(k, num, 10));
                melee_radio_option_draw(title, PORT_X(k), ty, (short)(k == (unsigned short)*serial_port), 1);
                ui_button_bar[k + ui_button_count - 1].x = (short)(x1 + (k * 2 - 1) * q3 - 8);
                ui_button_bar[k + ui_button_count - 1].y = (short)(y1 + 0x1A);
                ui_button_bar[k + ui_button_count - 1].w = (short)(text_width((unsigned char *)title) + 0xF);
                ui_button_bar[k + ui_button_count - 1].h = 9;
            }
            ui_button_count += 4;
            BUTTON(ui_button_count, x1 + (x2 - x1 - 0x66) / 2, dev_str(0x000A8E34u));
            ty = (unsigned short)(y1 + 0x1E);
            ui_widget_draw((short)ui_button_count, 0xC);
            draw_end();
            do {
                ui_get_event(0x7FFF, &cev);
                hit = -1;
                switch (cev.type) {
                case 1:
                    switch (cev.key) {
                    case 0xD:
                    case 0x1B:
                        hit = ui_button_count;
                        break;
                    case '1':
                        hit = ui_button_count - 4;
                        break;
                    case '2':
                        hit = ui_button_count - 3;
                        break;
                    case '3':
                        hit = ui_button_count - 2;
                        break;
                    case '4':
                        hit = ui_button_count - 1;
                        break;
                    case 0x14D:
                        old = *serial_port;
                        if (++*serial_port > 4)
                            *serial_port = 1;
                        dev_itoa(*serial_port, title, 10);
                        dev_itoa(old, title2, 10);
                        melee_radio_pair_redraw(title, title2, PORT_X(*serial_port), ty, PORT_X(old), ty);
                        break;
                    case 0x14B:
                        old = *serial_port;
                        if (--*serial_port == 0)
                            *serial_port = 4;
                        dev_itoa(*serial_port, title, 10);
                        dev_itoa(old, title2, 10);
                        melee_radio_pair_redraw(title, title2, PORT_X(*serial_port), ty, PORT_X(old), ty);
                        break;
                    }
                    break;
                case 4:
                    x = (unsigned short)cev.pos.x;
                    y = (unsigned short)cev.pos.y;
                    for (i = (unsigned short)(ui_button_count - 4); i <= (unsigned short)ui_button_count; i++)
                        if (HIT(i, x, y)) {
                            hit = i;
                            break;
                        }
                    break;
                }
                if (hit == ui_button_count) {
                    if (!ui_widget_run_button((short)hit, NULL, (char)(cev.type == 4)))
                        hit = -1;
                } else if (hit >= 0 && hit != ui_button_count - 4 + *serial_port - 1) {
                    old = *serial_port;
                    *serial_port = hit + 1 - ui_button_count + 4;
                    dev_itoa(*serial_port, title, 10);
                    dev_itoa(old, title2, 10);
                    melee_radio_pair_redraw(title, title2, PORT_X(*serial_port), ty, PORT_X(old), ty);
                }
            } while (hit != ui_button_count);
            ui_button_count -= 4;
            sprintf(line, dev_str(0x000A8F44u), p + 1, *serial_port, *serial_baud);
            ini_set(0, line);
            break;
        }
        break;
    }
    draw_begin();
    set_color(0);
    fill_rect(2, x1, y1, x2, y2);
    set_clip_rect(0, 0, 0x255, 0x1DF);
    game_melee_draw_starfield(0x19);
    reset_clip_rect();
    draw_end();
}
