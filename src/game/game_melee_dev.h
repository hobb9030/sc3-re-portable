/* HyperMelee's input-device setup - the dialog of one player's device.
 *
 * Ported from ../src/wip/mdevswip.c (`melee_device_setup_dialogs`, SC3.EXE
 * 0x335B0-0x36DCF; `equiv.py`-verified: EQUIVALENT on 60 runs) and the drawing
 * pieces it calls, each from its own file of the reconstruction:
 *
 *   - ../src/setupdrw.c: `player_key_binding_get`, `player_key_binding_set`,
 *     `player_key_bindings_draw`, `modem_draw_number_box`;
 *   - ../src/modemnum.c: `modem_draw_number_text`;
 *   - ../src/radio.c: `melee_radio_option_draw`, `melee_radio_pair_redraw`,
 *     `joystick_reset_calibration` (its circle is wip/radiowip.c's draft,
 *     `melee_draw_circle`);
 *   - ../src/joycal.c: `joystick_draw_calibration_prompt`,
 *     `joystick_draw_readout_and_calibrate`;
 *   - ../src/wip/setupwip.c: `joystick_axis_setup`;
 *   - ../src/wip/mmodmwip.c: `modem_serial_settings_dialog`.
 *
 * The dialog is opened by hyper_melee_screen when the device item that is
 * already chosen is pressed again; it is drawn over the menu, runs on the
 * image's widget and event layers, and writes the new setting as a LEGEND.INI
 * line (`ini_set`, the port's stand-in).
 *
 * What changes in the port, and why:
 *
 *  - the image's variables and strings are reached through MELEE_AT (the battle
 *    binds the image, `melee_battle_bind`), and the arrays of `char *` the
 *    image keeps (key_names, key_action_names, joy_prompts, dat_0c13ac/b4) hold
 *    *image addresses* - the port converts an entry with MELEE_AT;
 *  - the drafts' `struct ev` is `struct ui_event` (`ev.pos.x`/`.y`);
 *  - the BIOS joystick probe (int 15h, AH=84h) and the stick readout (0x41A60)
 *    answer "no stick": the core never touches a port, so a machine without a
 *    game port is what the port is.  The calibration code stays ported (it is
 *    unreachable without a stick), the "No Joystick Detected" branch is what a
 *    player sees;
 *  - `joy_buttons` is the loop's stand-in, `ini_set` the LEGEND.INI stand-in.
 */
#ifndef SC3_GAME_MELEE_DEV_H
#define SC3_GAME_MELEE_DEV_H

#include "sc3/sc3_types.h"

/* 0x335B0: the setup dialog of player p's input device (`player_input[p].kind`:
 * 1 keyboard, 2 joystick, 3 mouse, 4 remote - the modem and the cable).  A
 * kind outside 1-4, or a remote player with no serial link (`link_kind` not 1
 * or 2), returns at once without drawing. */
void melee_device_setup_dialogs(unsigned short p);

#endif /* SC3_GAME_MELEE_DEV_H */
