/* The save and load dialogs - ../src/savedlg.c .. savedlg4.c and the drafts
 * wip/savdlwip.c, SC3.EXE 0x17170-0x17F5F.
 *
 * Sixteen functions: the titled dialog the list sits in, the list of the
 * directory's save files (each with the 0x50-byte name header read out of its
 * file), the picker, the "Overwrite previous saved game?" confirmation, the name
 * editor, and the two entries the interface menu and the start-up menu call.
 *
 * What the original does with DOS is the only hard part, and the port splits it
 * two ways:
 *   - listing the directory (`_dos_findfirst`/`_dos_findnext` over the 44-byte
 *     DTA) becomes `sc3_path_find_first`/`_next` (sc3_path.h), which reports the
 *     same `name` field for every file the wildcard matches;
 *   - opening a save file by number becomes `game_files_open_path`, the same
 *     door `save_game`/`load_game` use, so the file is found in the game's own
 *     directory (and, reading, in the CD's) exactly like `RESTART.DAT`.
 *
 * The directory prefix (`save_dir`, LEGEND.INI's SAVEDIR in the original set by
 * `init_game_paths`, which the port does not have) starts empty: a save then
 * lives next to the game's own `RESTART.DAT`.  `set_save_dir` is the hook that
 * changes that, and the tests use it to point the list at a scratch directory.
 *
 * The strings are literals with the image's own bytes, the way the text
 * contexts' five strings are (PORTING.md rule 3): the self test reads them out of
 * SC3.EXE at the addresses below and compares.
 */
#ifndef SC3_GAME_SAVEDLG_H
#define SC3_GAME_SAVEDLG_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* Where those strings live in the retail image (savedlg.h of ../src names them
 * dat_0a5d04 .. dat_0affb0). */
#define SC3_SD_STR_EMPTY     0x000A5D04u   /* ""                                */
#define SC3_SD_STR_FIND      0x000A5D10u   /* "%s*.SAV"                         */
#define SC3_SD_STR_NAME      0x000A5D18u   /* "%s%03d.SAV"                      */
#define SC3_SD_STR_MODE      0x000A5D24u   /* "r"                               */
#define SC3_SD_STR_NEW       0x000A5D28u   /* "[New Save File]"                 */
#define SC3_SD_STR_SAVE      0x000A5D38u   /* "Save Game"                       */
#define SC3_SD_STR_SPACE     0x000A5D44u   /* " "                               */
#define SC3_SD_STR_OVERWRITE 0x000A5D48u   /* "Overwrite previous saved game?"  */
#define SC3_SD_STR_LOAD      0x000A5D68u   /* "Load Game"                       */
#define SC3_SD_STR_LOAD_ASK  0x000A5D74u   /* "Load game:"                      */
#define SC3_SD_STR_YESNO     0x000AFFB0u   /* "[Y/N]"                           */

/* `struct save_entry` of ../src/savedlg.h: the list is 1001 of these (6 bytes
 * each in the original, where a name is a pointer; the port keeps the same
 * fields and `n == -1` as the end marker). */
SC3_PACK_PUSH
struct save_entry {
    short n;                        /* the file's number, -1 = the end   */
    char *name;                     /* its 0x50-byte header              */
};
SC3_PACK_POP
#define SC3_SD_ENTRIES 1001

/* Binds nothing (the strings are literals) but keeps the same shape as the
 * other modules: the save header buffer and the dialog's sprites must not be
 * carried over from a previous game. */
void save_dialog_reset(void);

/* PORT-ONLY: does a dialog ask on the screen (1), or answer at once the way the
 * port's stand-ins did (0)?  A headless driver has no player to click the list,
 * so it cancels - and the confirmation says "yes", which is what keeps Quit
 * working there.  `main.c` turns asking on for a real window; the self test
 * turns it on inside the dialog checks and posts the events it wants. */
void save_dialog_set_ask(int ask);
int  save_dialog_ask(void);

/* `set_save_dir` (0x173A0): the directory the list is taken from and the prefix
 * of the file names.  "" (the default) means the game's own directory. */
void set_save_dir(char *dir);
const char *save_dir_name(void);
char *save_file_find_first(void);          /* "<dir>*.SAV"                     */
char *save_file_name(int n);               /* "<dir>NNN.SAV"                   */

/* --- the dialog's own pieces (savedlg.c, savedlg3.c, wip/savdlwip.c) ------ */
int  ui_draw_centered_text(int y, unsigned char *s);          /* 0x17170 */
char ui_confirm_yes_no(unsigned char *text, unsigned char *title); /* 0x171B0 */
struct save_entry *enum_save_files(char with_new, int size);  /* 0x17430 */
void ui_draw_titled_dialog(unsigned char *title);             /* 0x175C0 */
void ui_erase_titled_dialog(void);                            /* 0x17680 */
int  ui_select_from_list(struct save_entry *list);            /* 0x176A0 */
char ui_input_name_dialog(char *name, int size);              /* 0x17A40 */
void free_save_file_list(struct save_entry *list);            /* 0x17C30 */

/* --- what the menus call (savedlg4.c) ------------------------------------ */
char any_save_file_exists(void);
void save_game_dialog(void);
char load_game_dialog(void);                           /* 1 when one was loaded */

/* PORT-ONLY: is one of the two dialogs on the screen right now?  A frame pump
 * (main.c's `--script` player) uses it to play the dialog instead of moving the
 * game's mouse. */
int save_dialog_active(void);

#endif /* SC3_GAME_SAVEDLG_H */
