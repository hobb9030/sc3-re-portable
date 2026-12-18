/* ../src/wip/plcfgwip.c: load_player_configs (SC3.EXE 0x2EF20) - see the header.
 *
 * The body is the draft's, with the four adaptations the porting tax allows and
 * nothing else:
 *
 *   - the device table's `name` is a virtual address of the image, so every read
 *     of it goes through `world_at` (the rule `game_world.h` states for
 *     `struct star_system.name`);
 *   - the device table's `buttons` is a code address of the original; the port
 *     maps the eleven devices onto its own functions (the keyboard's two, the
 *     stand-ins of the joystick, the mouse's, and NULL for the computer and the
 *     link devices a single-machine port has no peer for);
 *   - `player_input[p].buttons` is the port's field name `button_state`;
 *   - `strcpy(modem_number, v + 1)` is bounded at the image's 0x20 bytes for the
 *     buffer, where the original copies whatever the line held.
 *
 * `sub_06e8bc` is the original's own name for the compare and is kept, so the
 * body can be diffed against the draft line for line.
 */
#include "game_player_cfg.h"

#include "game_input.h"      /* player1_button_state, player2_button_state, ... */
#include "game_ini.h"        /* ini_rewind, ini_find_next, ini_get_next        */
#include "game_menubar.h"    /* player_input, player_category, joy_present,
                              * player_category_from_device                   */
#include "game_world.h"      /* world_at                                       */

#include "sc3/sc3_data.h"

#include <stdlib.h>
#include <string.h>

static const struct sc3_data *pc_image;
static const struct pc_fg_device *pc_devices;      /* 0x0C132C, 11 records     */
static const int *pc_default_keys;                 /* 0x0C13C4, int[2][5]      */
static const uint32_t *pc_key_names;               /* 0x0C13EC, char *[0x80]   */
static int *pc_player_keys;                        /* 0x0C2830, int[2][5]      */
static short *pc_joy_cal;                          /* 0x0C285C, short[2][4]    */
static char *pc_joy_present;                       /* 0x0C15EC, char[2]        */
static char *pc_link_kind;                         /* 0x0C2874                 */
static int *pc_serial_port;                        /* 0x0C2D58                 */
static int *pc_serial_baud;                        /* 0x0C2D5C                 */
static int *pc_modem_mode;                         /* 0x0C2D60                 */
static char *pc_modem_number;                      /* 0x0C2D64, char[0x20]     */
static signed char *pc_mouse_rel_x;                /* 0x0E5E45                 */
static signed char *pc_mouse_rel_y;                /* 0x0E5E44                 */
static short *pc_modem_pick;                       /* 0x0C15F2: dat_0c15f2     */
static signed char *pc_choice;                     /* 0x0C15F4/6/8: 2+2+2      */

int player_cfg_init_world(const struct sc3_data *image)
{
    if (image == NULL)
        return -1;
    pc_image = image;
    pc_devices = (const struct pc_fg_device *)sc3_data_at_n(
        image, SC3_PCFG_DEVICES_VA,
        SC3_PCFG_DEVICE_COUNT * (unsigned)sizeof(struct pc_fg_device));
    pc_default_keys = (const int *)sc3_data_at_n(image, SC3_PCFG_DEFAULT_KEYS_VA, sizeof(int) * 10);
    pc_key_names = (const uint32_t *)sc3_data_at_n(image, SC3_PCFG_KEY_NAMES_VA,
                                                   4u * SC3_PCFG_KEY_COUNT);
    pc_player_keys = (int *)sc3_data_at_n(image, SC3_PCFG_PLAYER_KEYS_VA, sizeof(int) * 10);
    pc_joy_cal = (short *)sc3_data_at_n(image, SC3_PCFG_JOY_CAL_VA, sizeof(short) * 8);
    pc_joy_present = (char *)sc3_data_at_n(image, SC3_PCFG_JOY_PRESENT_VA, 2);
    pc_link_kind = (char *)sc3_data_at_n(image, SC3_PCFG_LINK_KIND_VA, 1);
    pc_serial_port = (int *)sc3_data_at_n(image, SC3_PCFG_SERIAL_PORT_VA, sizeof(int));
    pc_serial_baud = (int *)sc3_data_at_n(image, SC3_PCFG_SERIAL_BAUD_VA, sizeof(int));
    pc_modem_mode = (int *)sc3_data_at_n(image, SC3_PCFG_MODEM_MODE_VA, sizeof(int));
    pc_modem_number = (char *)sc3_data_at_n(image, SC3_PCFG_MODEM_NUMBER_VA, SC3_PCFG_MODEM_MAX);
    pc_mouse_rel_x = (signed char *)sc3_data_at_n(image, SC3_PCFG_MOUSE_REL_X_VA, 1);
    pc_mouse_rel_y = (signed char *)sc3_data_at_n(image, SC3_PCFG_MOUSE_REL_Y_VA, 1);
    pc_modem_pick = (short *)sc3_data_at_n(image, SC3_PCFG_MODEM_PICK_VA, sizeof(short));
    pc_choice = (signed char *)sc3_data_at_n(image, SC3_PCFG_CHOICE_VA, 6);
    if (pc_devices == NULL || pc_default_keys == NULL || pc_key_names == NULL
            || pc_player_keys == NULL || pc_joy_cal == NULL || pc_joy_present == NULL
            || pc_link_kind == NULL || pc_serial_port == NULL || pc_serial_baud == NULL
            || pc_modem_mode == NULL || pc_modem_number == NULL || pc_mouse_rel_x == NULL
            || pc_mouse_rel_y == NULL || pc_modem_pick == NULL || pc_choice == NULL)
        return -1;
    return 0;
}

int player_cfg_world_ready(void)
{
    return pc_image != NULL && pc_devices != NULL && pc_key_names != NULL;
}

/* The port's: a caller that closes its image (a test that opened one) drops the
 * bindings here, so `load_player_configs` cannot write through a freed buffer -
 * the menu calls it on every pass through `main_menu_loop`, long after the test
 * that bound this image has closed it. */
void player_cfg_shutdown(void)
{
    pc_image = NULL;
    pc_devices = NULL;
    pc_default_keys = NULL;
    pc_key_names = NULL;
    pc_player_keys = NULL;
    pc_joy_cal = NULL;
    pc_joy_present = NULL;
    pc_link_kind = NULL;
    pc_serial_port = NULL;
    pc_serial_baud = NULL;
    pc_modem_mode = NULL;
    pc_modem_number = NULL;
    pc_mouse_rel_x = NULL;
    pc_mouse_rel_y = NULL;
    pc_modem_pick = NULL;
    pc_choice = NULL;
}

/* A name of the image: the device table and key_names hold virtual addresses. */
static const char *pc_string(uint32_t va)
{
    return (const char *)world_at(va);
}

/* 0x6E8BC: ASCII, folding A-Z only (`add bl, 0x20` between 0x41 and 0x5A), and
 * stopping on the first difference - or on the first equal pair where the second
 * byte is the terminator.  A faithful `stricmp`, not a locale-aware one. */
static int sub_06e8bc(const char *a, const char *b)
{
    unsigned char ca, cb;

    for (;;) {
        ca = (unsigned char)*a;
        cb = (unsigned char)*b;
        if (ca >= 0x41 && ca <= 0x5A)
            ca = (unsigned char)(ca + 0x20);
        if (cb >= 0x41 && cb <= 0x5A)
            cb = (unsigned char)(cb + 0x20);
        if (ca != cb || cb == 0)
            return (int)ca - (int)cb;
        a++;
        b++;
    }
}

/* The original's `melee_devices[d].buttons` is a code address of the image; the
 * port has its own functions.  The joystick's two are stand-ins (there is no
 * stick on a PC of this port), and the computer players and the three link
 * devices have none at all - a computer is polled by the AI, and netplay is out
 * of the port by design (`SESSION-START.md` S6). */
static void *pc_device_buttons(int d)
{
    switch (d) {
    case 0:
        return (void *)player1_button_state;
    case 1:
        return (void *)player2_button_state;
    case 2:
        return (void *)joy1_button_state;
    case 3:
        return (void *)joy2_button_state;
    case 4:
        return (void *)mouse_button_state;
    default:
        return NULL;
    }
}

int load_player_configs(void)
{
    char v[128];
    const char *label;
    unsigned short p, d, k, i, n;
    int r;

    if (!player_cfg_world_ready())
        return 0;
    for (p = 0; p < 2; p++) {
        player_input[p].button_state = NULL;
        player_input[p].kind = 0xFF;
    }
    p = 0;
    *pc_modem_pick = 0;
    ini_rewind();
    for (;;) {
        label = pc_string(SC3_PCFG_PLAYER1_VA + (uint32_t)p * 8u);   /* dat_0c131c */
        if (ini_find_next((char *)label, 1, v, 0x80) == -1) {
            if (!pc_choice[p])
                pc_choice[p] = 1;                                     /* dat_0c15f4 */
            if (!pc_choice[2 + p])
                pc_choice[2 + p] = 7;                                 /* dat_0c15f6 */
            if (!pc_choice[4 + p])
                pc_choice[4 + p] = (signed char)(p == 0 ? 0 : 2);     /* dat_0c15f8 */
            if (player_input[p].kind == 0xFF) {
                player_input[p].kind = 1;
                player_input[p].button_state = (void *)(p == 0 ? player1_button_state
                                                               : player2_button_state);
                player_category[p] = player_category_from_device(p);
            }
            ini_rewind();
            if (++p == 2)
                return 2;
            continue;
        }
        for (d = 0; d < SC3_PCFG_DEVICE_COUNT; d++)
            if (sub_06e8bc(v, pc_string(pc_devices[d].name)) == 0)
                break;
        if (d == SC3_PCFG_DEVICE_COUNT)
            goto next;                       /* an unknown device: skip the line */
        if (pc_devices[d].link == 2 || pc_devices[d].link == 1) {
            /* a modem or a cable: the port and the speed, then the modem's own
             * field.  The choices are only taken while the menu's byte is 0, so a
             * choice the player made on the screen wins over the file. */
            if (ini_find_next((char *)label, 2, v, 0x80) != -1 && !pc_choice[4 + p]) {
                *pc_serial_port = atoi(v);
                /* unsigned compare as in the original: a negative port
                 * (e.g. "-1") also falls back to 1 */
                if ((unsigned)*pc_serial_port < 1 || (unsigned)*pc_serial_port > 4)
                    *pc_serial_port = 1;
            }
            if (ini_find_next((char *)label, 3, v, 0x80) != -1 && !pc_choice[4 + p]) {
                *pc_serial_baud = atoi(v);
                switch (*pc_serial_baud) {
                case 1200:
                case 2400:
                case 9600:
                case 14400:
                case 19200:
                case 28800:
                    break;
                default:
                    *pc_serial_baud = 9600;
                }
            }
            if (pc_devices[d].link != 2) {
                if (player_input[p].kind == 0xFF)
                    *pc_modem_mode = 3;               /* a cable: neither */
                goto done;
            }
            r = ini_find_next((char *)label, 4, v, 0x80);
            if (r == -1)
                goto done;
            switch (v[0]) {
            case 'A':
            case 'a':
                if (!pc_choice[4 + p])
                    *pc_modem_mode = 2;               /* answer */
                *pc_modem_pick = 2;
                break;
            case 'D':
            case 'd':
                if (!pc_choice[4 + p])
                    *pc_modem_mode = 1;               /* dial */
                *pc_modem_pick = 1;
                n = (unsigned short)strlen(v + 1);
                if (n > SC3_PCFG_MODEM_MAX - 1)
                    n = SC3_PCFG_MODEM_MAX - 1;
                memcpy(pc_modem_number, v + 1, n);
                pc_modem_number[n] = 0;
                break;
            default:
                if (!pc_choice[4 + p])
                    *pc_modem_mode = 2;
                *pc_modem_pick = 2;
                pc_modem_number[0] = 0;
            }
            goto done;
        }
        switch (pc_devices[d].kind) {
        case 1:
            /* the five keys: a name of key_names, '_' for a space, and the
             * default of that position when the table does not know the name */
            for (k = 0; k < 5; k++) {
                if (ini_find_next((char *)label, (int)(k + 2), v, 0x80) == -1)
                    break;
                n = (unsigned short)strlen(v);
                for (i = 0; i < n; i++)
                    if (v[i] == '_')
                        v[i] = ' ';
                for (i = 0; i < SC3_PCFG_KEY_COUNT && sub_06e8bc(v, pc_string(pc_key_names[i])) != 0; i++)
                    ;
                switch (k) {
                case 0:
                    if (i == SC3_PCFG_KEY_COUNT)
                        i = (unsigned short)pc_default_keys[p * 5 + 0];
                    pc_player_keys[p * 5 + 0] = (int)i;
                    break;
                case 1:
                    if (i == SC3_PCFG_KEY_COUNT)
                        i = (unsigned short)pc_default_keys[p * 5 + 1];
                    pc_player_keys[p * 5 + 1] = (int)i;
                    break;
                case 2:
                    if (i == SC3_PCFG_KEY_COUNT)
                        i = (unsigned short)pc_default_keys[p * 5 + 2];
                    pc_player_keys[p * 5 + 2] = (int)i;
                    break;
                case 3:
                    if (i == SC3_PCFG_KEY_COUNT)
                        i = (unsigned short)pc_default_keys[p * 5 + 3];
                    pc_player_keys[p * 5 + 3] = (int)i;
                    break;
                case 4:
                    if (i == SC3_PCFG_KEY_COUNT)
                        i = (unsigned short)pc_default_keys[p * 5 + 4];
                    pc_player_keys[p * 5 + 4] = (int)i;
                    break;
                }
            }
            break;
        case 2:
            /* the calibration: the two minima at least 2, the two maxima at most
             * 400 - each field independent, as the original's four blocks are */
            if (ini_find_next((char *)label, 2, v, 0x80) != -1) {
                if (atoi(v) < 2)
                    pc_joy_cal[p * 4 + 2] = 1;
                else
                    pc_joy_cal[p * 4 + 2] = (short)atoi(v);
            }
            if (ini_find_next((char *)label, 3, v, 0x80) != -1) {
                if (atoi(v) < 2)
                    pc_joy_cal[p * 4 + 3] = 1;
                else
                    pc_joy_cal[p * 4 + 3] = (short)atoi(v);
            }
            if (ini_find_next((char *)label, 4, v, 0x80) != -1) {
                if (atoi(v) < 400)
                    pc_joy_cal[p * 4 + 0] = (short)atoi(v);
                else
                    pc_joy_cal[p * 4 + 0] = 400;
            }
            if (ini_find_next((char *)label, 5, v, 0x80) != -1) {
                if (atoi(v) < 400)
                    pc_joy_cal[p * 4 + 1] = (short)atoi(v);
                else
                    pc_joy_cal[p * 4 + 1] = 400;
            }
            pc_joy_present[p] = 1;
            break;
        case 3:
            /* the mouse's two axes: field 2 is the vertical one ('R' relative,
             * anything else absolute), field 3 the horizontal ('A' absolute,
             * anything else relative - the original's two different defaults) */
            if (ini_find_next((char *)label, 2, v, 0x80) != -1)
                switch (v[0]) {
                case 'R':
                case 'r':
                    *pc_mouse_rel_y = 1;
                    break;
                default:
                    *pc_mouse_rel_y = 0;
                }
            if (ini_find_next((char *)label, 3, v, 0x80) != -1)
                switch (v[0]) {
                case 'A':
                case 'a':
                    *pc_mouse_rel_x = 0;
                    break;
                default:
                    *pc_mouse_rel_x = 1;
                }
            break;
        }
    done:
        if (player_input[p].kind == 0xFF) {
            player_input[p].button_state = pc_device_buttons((int)d);
            player_input[p].kind = pc_devices[d].kind;
            *pc_link_kind = pc_devices[d].link;
            player_category[p] = player_category_from_device(p);
        }
        switch (pc_devices[d].kind) {
        case 1:
        case 2:
        case 3:
            if (!pc_choice[p])
                pc_choice[p] = (signed char)pc_devices[d].kind;
            break;
        case 4:
            if (!pc_choice[4 + p]) {
                *pc_link_kind = pc_devices[d].link;
                pc_choice[4 + p] = *pc_link_kind;
            }
            break;
        case 5:
        case 6:
        case 7:
            if (!pc_choice[2 + p])
                pc_choice[2 + p] = (signed char)pc_devices[d].kind;
            break;
        }
    next:
        ini_get_next((char *)label, 1, v, 0x80);
    }
}

/* --- the state the tests read ------------------------------------------- */

const char *player_cfg_device_name(int d)
{
    if (pc_devices == NULL || d < 0 || d >= SC3_PCFG_DEVICE_COUNT)
        return "";
    return pc_string(pc_devices[d].name);
}

int player_cfg_device_kind(int d)
{
    if (pc_devices == NULL || d < 0 || d >= SC3_PCFG_DEVICE_COUNT)
        return -1;
    return (int)pc_devices[d].kind;
}

int player_cfg_device_link(int d)
{
    if (pc_devices == NULL || d < 0 || d >= SC3_PCFG_DEVICE_COUNT)
        return -1;
    return (int)pc_devices[d].link;
}

uint32_t player_cfg_device_button_va(int d)
{
    if (pc_devices == NULL || d < 0 || d >= SC3_PCFG_DEVICE_COUNT)
        return 0;
    return pc_devices[d].buttons;
}

int player_cfg_default_key(int p, int k)
{
    if (pc_default_keys == NULL || p < 0 || p > 1 || k < 0 || k > 4)
        return -1;
    return pc_default_keys[p * 5 + k];
}

int player_cfg_player_key(int p, int k)
{
    if (pc_player_keys == NULL || p < 0 || p > 1 || k < 0 || k > 4)
        return -1;
    return pc_player_keys[p * 5 + k];
}

int player_cfg_key_index(const char *name)
{
    int i;

    if (pc_key_names == NULL || name == NULL)
        return -1;
    for (i = 0; i < SC3_PCFG_KEY_COUNT; i++)
        if (sub_06e8bc(name, pc_string(pc_key_names[i])) == 0)
            return i;
    return -1;
}
