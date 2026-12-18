/* wcc386: -otxn -s -4r -zq -zc */
/* The oracle's harness for the DOS build - see `portable_docs/ORACLE.md` and
 * `tools/oracle/patch_image.py`, which places this code inside the image and hooks
 * it into `main`.
 *
 * It does exactly what the port's `--state-save` does (portable_docs/ORACLE.md):
 * the main menu's New Game up to the prologue, then the game's *own* `save_game`.
 * The two files are the state of the same moment on both sides, so they can be
 * compared chunk by chunk - no trace writer, no file layer of the harness's own.
 *
 * Two things were learned the hard way and shape this file:
 *
 *  - **No writable state of its own.**  The harness lives in the code object, and
 *    that object stays read-only at run time (the loader's writable bit in the
 *    object table does not survive into the protected-mode pages - a store there
 *    faults and the game dies silently, ~3 s in).  The scenario needs no state:
 *    its arguments are string literals.
 *  - **The entry is found by a call, not by an offset.**  Watcom's OMF public
 *    offsets are not the real starts (one attempt put the entry 9 bytes late, on
 *    an `add [ecx+0x52],dl` that faulted), so the patcher looks for the
 *    `call ui_tooltip_free` that opens the function and walks back over the
 *    compiler's prologue.
 */

/* the image's own data (src/names.csv) */
extern char dat_0a8c94[];               /* a8c94: "RESTART.DAT"                    */

/* the image's own functions (all __watcall, as data/rebuild/functions.csv says) */
void ui_tooltip_free(void);
void init_game_subsystems(void);
int  read_picture_header(int id);
char load_game(char *name);
void sub_010320(void);
void shutdown_game_subsystems(void);
void exit_game(int code);
int  save_game(char *name);             /* ../src/savegame.c: the game's own save */

void oracle_new_game(void)
{
    save_game("ORACLE.OK");             /* reachability probe: the game's own writer */
    exit_game(0);
}





