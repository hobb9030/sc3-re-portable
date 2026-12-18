/* The players of HyperMelee and their configuration file: ../src/wip/plcfgwip.c's
 * `load_player_configs` (SC3.EXE 0x2EF20).  LEGEND.INI holds two lines,
 * `PLAYER1=` and `PLAYER2=`, whose comma-separated fields are the device and its
 * settings:
 *
 *   field 1            a device of `melee_devices` (0x0C132C): KEYBOARD1/2,
 *                      JOYSTICK1/2, MOUSE, STANDARD/GOOD/AWESOME (a computer),
 *                      NETWORK/MODEM/CABLE (a link).  An unknown name skips the
 *                      line's next value; a player with no line at all gets
 *                      keyboard 1 or 2 and the menu's default choices.
 *   keyboard           5 fields: the five keys, a key's *name* of `key_names`
 *                      (0x0C13EC) with '_' for a space; a name the table does not
 *                      know keeps `default_keys` (0x0C13C4).
 *   joystick           fields 2..5: the calibration, min 2 on the two minima
 *                      (2, 3) and max 400 on the two maxima (4, 5).
 *   mouse              fields 2, 3: the axes, 'A' absolute or else relative.
 *   modem / cable      fields 2, 3: the serial port (1-4) and the speed (1200,
 *                      2400, 9600, 14400, 19200, 28800, else 9600); a modem adds
 *                      field 4 = 'A' (answer) or 'D<number>' (dial it).
 *
 * The comparison of a name is the original's own `sub_06e8bc` (0x6E8BC): ASCII,
 * folding A-Z to lower case and nothing else (see `sub_06e8bc` below).
 *
 * Everything the body reads and writes is the image's own memory - the device
 * table, the key names, the two players' keys, the joystick's calibration, the
 * serial and modem settings, the menu's three choice bytes - except the two
 * arrays the menu keeps as host memory (`player_input`, `player_category`, both
 * in game_menubar.c), because their first field is a *function pointer*.
 */
#ifndef SC3_GAME_PLAYER_CFG_H
#define SC3_GAME_PLAYER_CFG_H

#include "sc3/sc3_types.h"

struct sc3_data;

/* the tables and the variables of the image this module reads (../src/names.csv
 * and wip/plcfgwip.c) */
#define SC3_PCFG_DEVICES_VA      0x000C132Cu  /* struct [11] of 10 bytes        */
#define SC3_PCFG_DEFAULT_KEYS_VA 0x000C13C4u  /* int[2][5]                      */
#define SC3_PCFG_KEY_NAMES_VA    0x000C13ECu  /* char *[0x80]                   */
#define SC3_PCFG_PLAYER_KEYS_VA  0x000C2830u  /* int[2][5]                      */
#define SC3_PCFG_JOY_CAL_VA      0x000C285Cu  /* short[2][4]                    */
#define SC3_PCFG_JOY_PRESENT_VA  0x000C15ECu  /* char[2]                        */
#define SC3_PCFG_LINK_KIND_VA    0x000C2874u  /* char: 1 cable, 2 modem, 3 net  */
#define SC3_PCFG_SERIAL_PORT_VA  0x000C2D58u  /* int                            */
#define SC3_PCFG_SERIAL_BAUD_VA  0x000C2D5Cu  /* int                            */
#define SC3_PCFG_MODEM_MODE_VA   0x000C2D60u  /* int: 1 = dial                  */
#define SC3_PCFG_MODEM_NUMBER_VA 0x000C2D64u  /* char[0x20]                     */
#define SC3_PCFG_MOUSE_REL_X_VA  0x000E5E45u  /* signed char                    */
#define SC3_PCFG_MOUSE_REL_Y_VA  0x000E5E44u  /* signed char                    */
#define SC3_PCFG_MODEM_PICK_VA   0x000C15F2u  /* short: dat_0c15f2, the link    */
#define SC3_PCFG_CHOICE_VA       0x000C15F4u  /* dat_0c15f4/6/8: char[2] each   */
#define SC3_PCFG_PLAYER1_VA      0x000C131Cu  /* "PLAYER1", "PLAYER2" 8 bytes on */

#define SC3_PCFG_DEVICE_COUNT    11
#define SC3_PCFG_KEY_COUNT       0x80
#define SC3_PCFG_MODEM_MAX       0x20

/* The device record, `../src/wip/plcfgwip.c`: name (a VA into the image), the
 * button function (a VA in the original, a host pointer in the port), the kind
 * (1 keyboard, 2 joystick, 3 mouse, 4 link, 5-7 computer) and the link. */
SC3_PACK_PUSH
struct pc_fg_device {
    uint32_t name;
    uint32_t buttons;
    unsigned char kind;
    signed char link;
};
SC3_PACK_POP

int  player_cfg_init_world(const struct sc3_data *image);
int  player_cfg_world_ready(void);
void player_cfg_shutdown(void);        /* drop the bindings with the image */

/* ../src/wip/plcfgwip.c: load_player_configs (0x2EF20).  Returns 2, as the
 * original does; the menu only calls it. */
int  load_player_configs(void);

/* the state the tests read */
const char *player_cfg_device_name(int d);     /* "KEYBOARD1" ... "CABLE"     */
int  player_cfg_device_kind(int d);            /* 1..7                        */
int  player_cfg_device_link(int d);            /* 0, 1, 2 or 3                */
int  player_cfg_default_key(int p, int k);     /* default_keys[p][k]          */
int  player_cfg_player_key(int p, int k);      /* player_keys[p][k]           */
int  player_cfg_key_index(const char *name);   /* key_names lookup, -1 = none */
uint32_t player_cfg_device_button_va(int d);   /* the image's button function */

#endif /* SC3_GAME_PLAYER_CFG_H */
