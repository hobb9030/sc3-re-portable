/* The game's dialogue engine, portable: the tree, the data and the loop.
 *
 * Ported from ../src: choice.c (the node/list/item/text tables and the flag
 * bytes: `choice_kind`, `choice_node_get`, `choice_item_get`, `choice_follow`,
 * the flags, the text ids - 23 functions), the data queries of dlgclip.c
 * (`dialog_race_slot`, `dialog_portrait_index`, `dialog_clip_find`,
 * `dialog_voice_id`, the end helpers, the position conversions and the list hit
 * test), dlgtree.c (`dialog_run_tree`, `save_chunk_diag`, `load_chunk_diag`) and
 * dlgeng.c (`dialog_text_mode_get/set`, `race_dialog_start`, `dialog_say_line` -
 * the spoken line is drawn through the ported text contexts of game_tctx.c).
 *
 * Where the dialogue lives in the image (all of it in the data object, none of it
 * copied here - `dialog_init(&data)` binds it):
 *
 *   dialog_node_table     0x0CC204, 3501 records of 8: portrait (u16), text (u16),
 *                          next (u16), callback index (u16)
 *   dialog_choice_table   0x0D4214, 4238 records of 4: text (u16), next (u16)
 *   dialog_list_table     0x0D844C, 1430 records of 5: count (u8), first (u16),
 *                          callback index (u16)     (a list id is 0x8000 + n)
 *   dialog_text_table     0x0C37B8, 7297 u32 values: a text id 0xF0ffffnn, or a
 *                          32-bit address of an ASCIIZ string inside the data
 *   dialog_flags_nodes    0x0CB456, 3501 bytes
 *   dialog_flags_choices  0x0D3336, 3805 bytes (the save chunk's size)
 *   dialog_flags_lists    0x0D7EB6, 1430 bytes
 *   race_dialog_table     0x0DB780, 28 records of 0x11
 *   dialog_portrait_table 0x0DA048, 53 records of 7
 *   dialog_clip_table     0x0DA1BC, 557 records of 10
 *
 * Three things in those tables are *not* data and cannot be ported with them:
 * the callback indexes point into the per-race slots (`../src/dlg00.c` …
 * `dlg27.c`), the transitions at 0xC000+ are the 667 dynamic handlers of
 * `0x0CA9E8`, and the texts at `0x0CA9C0` are computed.  All three go to
 * stand-ins in game_hooks.c that count their calls, so a test can see that the
 * tree reached them - the same recipe as the rest of the port.
 *
 * One more thing that must not be invented: the flag bytes of the retail image
 * are **1**, not 0 (a freshly started game has every line "selected" and nothing
 * "asked").  `dialog_init` copies them from the image; zeroing them would turn
 * every line off.
 */
#ifndef SC3_GAME_DIALOG_H
#define SC3_GAME_DIALOG_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#include "game_input.h"   /* struct sc3_point, the event queue */

/* --- the addresses (retail image, see the comment above) ------------------ */
#define SC3_DIALOG_NODE_TABLE_VA     0x0CC204u
#define SC3_DIALOG_NODE_COUNT        3501
#define SC3_DIALOG_ITEM_TABLE_VA     0x0D4214u
#define SC3_DIALOG_ITEM_COUNT        4238
#define SC3_DIALOG_LIST_TABLE_VA     0x0D844Cu
#define SC3_DIALOG_LIST_COUNT        1430
#define SC3_DIALOG_TEXT_TABLE_VA     0x0C37B8u
#define SC3_DIALOG_TEXT_COUNT        7297
#define SC3_DIALOG_NODE_FLAGS_VA     0x0CB456u
#define SC3_DIALOG_ITEM_FLAGS_VA     0x0D3336u
#define SC3_DIALOG_ITEM_FLAGS_SIZE   0x0EDDu        /* 3805: the save chunk's size  */
#define SC3_DIALOG_LIST_FLAGS_VA     0x0D7EB6u
#define SC3_DIALOG_RACE_TABLE_VA     0x0DB780u
#define SC3_DIALOG_RACE_COUNT        28
#define SC3_DIALOG_RACE_SIZE         0x11
#define SC3_DIALOG_PORTRAIT_TABLE_VA 0x0DA048u
#define SC3_DIALOG_PORTRAIT_COUNT    53
#define SC3_DIALOG_CLIP_TABLE_VA     0x0DA1BCu
#define SC3_DIALOG_CLIP_COUNT        557

#define DIALOG_END                   0xFFFFu        /* "the conversation is over"   */
/* The port's own cap on `dialog_run_tree`: a conversation is a graph, and a
 * driver whose answer screen cannot answer would walk it for ever.  Far above any
 * real conversation (the longest says 141 lines and asks 74 lists). */
#define DIALOG_WALK_STEPS            20000
#define DIALOG_LIST_FIRST            0x8000u        /* list ids are 0x8000 + n      */
#define DIALOG_DYN_FIRST             0xC000u        /* dynamic handlers             */

/* --- ../src/choice.c, ../src/dlgeng.h ------------------------------------ */
SC3_PACK_PUSH
struct dlg_node {                               /* dialog_node_table, 8 bytes   */
    short          portrait;                    /* +0x00                        */
    unsigned short text;                        /* +0x02: a dialog_text_table id */
    unsigned short next;                        /* +0x04                        */
    unsigned short call;                        /* +0x06: callback index        */
};

struct dlg_list {                               /* dialog_list_table, 5 bytes   */
    unsigned char  count;                       /* +0x00                        */
    unsigned short first;                       /* +0x01: in dialog_choice_table */
    unsigned short call;                        /* +0x03: callback index        */
};

struct dlg_choice {                             /* dialog_choice_table, 4 bytes */
    unsigned short text;                        /* +0x00                        */
    unsigned short next;                        /* +0x02                        */
};

struct race_dialog {                            /* race_dialog_table, 0x11      */
    signed char race;                           /* +0x00                        */
    int         music;                          /* +0x01: -1 = none             */
    unsigned short (*topic)(void);              /* +0x05: the slot's entry node */
    void (*run)(unsigned short node);           /* +0x09                        */
    int  (*voice)(unsigned short node, unsigned short n);  /* +0x0D            */
};

struct dialog_portrait {                        /* dialog_portrait_table, 7     */
    signed char race;                           /* +0x00                        */
    short       key;                            /* +0x01                        */
    int         picture;                        /* +0x03: pack << 16 | record   */
};

struct dialog_clip {                            /* dialog_clip_table, 10        */
    signed char    race;                        /* +0x00                        */
    short          from;                        /* +0x01                        */
    short          to;                          /* +0x03                        */
    unsigned char  kind;                        /* +0x05: 0 = idle, 1 = talking */
    unsigned short clip;                        /* +0x06                        */
    short          chance;                      /* +0x08                        */
};

struct choice_row {                             /* dialog_choice_rows, 10: the  */
    unsigned short item;                        /* +0x00  widget layer's rows   */
    short          top;                         /* +0x02                        */
    short          bottom;                      /* +0x04                        */
    unsigned char *text;                        /* +0x06                        */
};

SC3_PACK_POP

/* ../src/dlgeng.h's struct point is the port's struct sc3_point (game_input.h). */
typedef struct sc3_point dlg_point;

/* --- the module state (../src/dlgeng.h) ---------------------------------- */
extern struct race_dialog race_dialog_table[SC3_DIALOG_RACE_COUNT];
extern struct dialog_portrait dialog_portrait_table[SC3_DIALOG_PORTRAIT_COUNT];
extern struct dialog_clip dialog_clip_table[SC3_DIALOG_CLIP_COUNT];
extern struct choice_row dialog_choice_rows[16];

extern char  dialog_fight, dialog_game_over;
extern short dialog_race_char;
extern char  dialog_voice_enabled, dialog_clip_enabled, dialog_text_only;
extern short dialog_portrait_key;
extern char  dialog_nested, dialog_nested_fullscreen;
extern int   dialog_choice_count;
extern unsigned short dialog_choice_scroll, dialog_choice_last_visible;
extern int   dialog_list_rect[4];
extern int   dialog_text_rect_x1, dialog_text_rect_y1, dialog_text_rect_x2, dialog_text_rect_y2;
extern short dialog_viewport_x, dialog_viewport_y;
extern int   dialog_picture;
extern short dialog_text_font;
extern unsigned char dialog_saved_palette[0x90];
extern int   dialog_clip_current;
extern unsigned char *dialog_more_mark;    /* 0x0AAF6C: "more below" */
extern unsigned char *dialog_up_mark;      /* 0x0AAF78: "more above" */

/* The talking-head clips (P3): dialog_clip_play decodes a .Q file over the
 * portrait.  Off by default, because a headless walk should not decode a movie
 * per line; a driver with a window turns them on. */
void dialog_set_clips(int on);

/* Binds the tables and copies the flag bytes out of the image.  Returns 0 on
 * success, -1 with *why unset when a table is not inside the data object. */
int  dialog_init(const sc3_data *data);
int  dialog_ready(void);

/* The per-race slots (../src/dlg00.c … dlg27.c).  `dialog_init` calls
 * `dialog_slots_init`, which attaches the entry points the port has ported to
 * `race_dialog_table`; the rest stay NULL, so their race has no starting node
 * yet.  Ported so far: slot 0 (race 0). */
int  dialog_slots_init(const sc3_data *data);
unsigned short dialog_slot00_topic(void);
int  dialog_slots_init(const sc3_data *data);
unsigned short dialog_slot00_topic(void);
void dialog_slot00_run(unsigned short node);
unsigned short dialog_slot01_topic(void);
void dialog_slot01_run(unsigned short node);
unsigned short dialog_slot12_topic(void);
void dialog_slot12_run(unsigned short node);
unsigned short dialog_slot09_topic(void);
void dialog_slot09_run(unsigned short node);
void dialog_slot09_set_met(void);
unsigned short dialog_slot17_topic(void);
void dialog_slot17_run(unsigned short node);
unsigned short dialog_slot21_topic(void);
void dialog_slot21_run(unsigned short node);
unsigned short dialog_slot23_topic(void);
void dialog_slot23_run(unsigned short node);
int  dialog_slot_dyn_run(int index, unsigned short *node);
int  dialog_slot_text_run(int index, unsigned char **text);
unsigned short dialog_slot20_topic(void);
void dialog_slot20_run(unsigned short node);
unsigned short dialog_slot27_topic(void);
void dialog_slot27_run(unsigned short node);
short dialog_slot27_voice(unsigned short node, unsigned short item);
unsigned short dialog_slot14_topic(void);
void dialog_slot14_run(unsigned short node);
unsigned short dialog_slot07_topic(void);
void dialog_slot07_run(unsigned short node);
short dialog_slot07_voice(unsigned short node, unsigned short item);
unsigned short dialog_slot18_topic(void);
void dialog_slot18_run(unsigned short node);
unsigned short dialog_slot19_topic(void);
void dialog_slot19_run(unsigned short node);
unsigned short dialog_slot04_topic(void);
void dialog_slot04_run(unsigned short node);
short dialog_slot04_voice(unsigned short node, unsigned short item);
unsigned short dialog_slot02_topic(void);
void dialog_slot02_run(unsigned short node);
short dialog_slot02_voice(unsigned short node, unsigned short item);
unsigned short dialog_slot24_topic(void);
void dialog_slot24_run(unsigned short node);
unsigned short dialog_slot26_topic(void);
void dialog_slot26_run(unsigned short node);
unsigned short dialog_slot15_topic(void);
void dialog_slot15_run(unsigned short node);
unsigned short dialog_slot22_topic(void);
void dialog_slot22_run(unsigned short node);
unsigned short dialog_slot25_topic(void);
void dialog_slot25_run(unsigned short node);
unsigned short dialog_slot05_16_topic(void);
void dialog_slot05_16_run(unsigned short node);
unsigned short dialog_slot13_topic(void);
void dialog_slot13_run(unsigned short node);
unsigned short dialog_slot06_topic(void);
void dialog_slot06_run(unsigned short node);
short dialog_slot06_voice(unsigned short node, unsigned short item);
unsigned short dialog_slot08_topic(void);
void dialog_slot08_run(unsigned short node);
short dialog_slot08_voice(unsigned short node, unsigned short item);
unsigned short dialog_slot10_topic(void);
void dialog_slot10_run(unsigned short node);
unsigned short dialog_slot11_topic(void);
void dialog_slot11_run(unsigned short node);

/* The dispatchers game_hooks.c calls: a callback of a ported slot is run and
 * answers 1; anything else answers 0 and stays a counting stand-in. */
int  dialog_slot_node_run(int index, unsigned short node);
int  dialog_slot_list_run(int index, unsigned short list, unsigned short item);
int  dialog_slots_run_count(void);      /* callbacks of ported slots, for the tests */
int  dialog_slots_unbound_count(void);  /* addresses that did not match the image   */

/* 0x0B4856: the reason a dialogue ends the game (bound by dialog_slots_init). */
extern int *dialog_game_over_code;
/* --- ../src/choice.c ----------------------------------------------------- */
short choice_kind(unsigned short n);
struct dlg_node *choice_node_get(unsigned short node);
struct dlg_list *choice_list_get(unsigned short list);
struct dlg_choice *choice_item_get(unsigned short list, unsigned short item);
unsigned char *choice_flags_ptr(unsigned short list, int item);
void choice_flags_or(unsigned short list, unsigned short item, unsigned char bits);
unsigned char *choice_text_lookup(unsigned short text);
void choice_node_run_callback(unsigned short node);
void choice_list_run_callback(unsigned short list, unsigned short item);
char choice_node_exists(unsigned short node);
char choice_list_exists(unsigned short list);
char choice_dyn_exists(unsigned short node);
char choice_text_is_quoted(unsigned short node);
unsigned short choice_follow(unsigned short node, unsigned short item);
short choice_get_portrait(unsigned short node);
unsigned char *choice_get_text_id(unsigned short node);
unsigned char *choice_get_text(unsigned short list, unsigned short item);
short choice_count(unsigned short list);
int  choice_is_valid(int node, int n);
char choice_is_selected(unsigned short list, unsigned short item);
char choice_is_asked(unsigned short list, unsigned short item);
void choice_set_selected(unsigned short list, unsigned short item, char on);

/* --- ../src/dlgclip.c (the data queries, not the clip player) ------------ */
void dialog_screen_to_text_pos(int ctx, dlg_point *p);
void dialog_text_to_screen_pos(int ctx, dlg_point *p);
unsigned short dialog_list_hit_test(dlg_point p);
char dialog_race_has_no_class(void);
void dialog_race_clear_class(void);
short dialog_voice_id(unsigned short node, unsigned short n);
short dialog_race_slot(signed char race);
short dialog_portrait_index(signed char race, short key);
short dialog_clip_find(signed char race, short from, short to, short kind, char random);
unsigned short dialog_end(void);
unsigned short dialog_end_and_fight(void);
unsigned short dialog_end_game_over(void);
char dialog_is_interactive(void);

/* --- ../src/dlgtree.c ---------------------------------------------------- */
void save_chunk_diag(void);
void load_chunk_diag(void);
void dialog_run_tree(unsigned short node);
/* PORT-ONLY: is a *conversation* on the stack right now?  `race_dialog_start` is,
 * and it stays so for the whole call - the walk and the tail alike.  (It used to
 * report "a walk is running", which is 0 in the tail - exactly where a won battle
 * queues ICOM's comment, so the comment was started nested and the deferral never
 * fired.  See `dialog_call_depth` in game_dialog.c.)  A frame pump (the scripted
 * `--play --script` player) presses keys only while it is, so a line's wait does
 * not hold the run for its timer. */
int  dialog_is_running(void);
/* PORT-ONLY: the same number, for a test that wants to see the nesting (0 outside
 * every conversation, 1 for the outermost one, more when one started another). */
int  dialog_call_depth_get(void);
/* PORT-ONLY: the post-battle comment of a won fight (`event_battle_challenge`) is
 * *queued* when a conversation asked for it and started after that conversation has
 * ended - the original nests it (`../src/dlgeng.c:162-171`), the port may not
 * re-enter its engine that way (it crashed a won campaign fight).  See
 * `dialog_challenge_defer` in game_dialog.c. */
void dialog_challenge_defer(signed char race);
int  dialog_challenge_take(signed char *race);
int  dialog_challenge_pending(void);

/* --- ../src/dlgeng.c ----------------------------------------------------- */
char dialog_text_mode_get(void);
void dialog_text_mode_set(char mode);
void race_dialog_start(signed char race, unsigned short node);
void dialog_run_nested(signed char race, unsigned short node);
void dialog_say_line(unsigned short node);
void dialog_palette_save(void);
void dialog_palette_restore(void);
void dialog_palette_commit(void);
void dialog_draw_portrait(short portrait);
void dialog_redraw(void);
/* PORT-ONLY: how many times the screen has been drawn - `--dump-mode 7` takes
 * the frame of the dialogue, which is not an interface mode (a conversation is
 * a screen the interface pushes nothing for, so the driver had no way to reach
 * it and the screen with the faces had no acceptance frame at all). */
int  dialog_screen_draws(void);

/* --- the answer list (../src/wip/dlglist.c, 0x56DF0) --------------------
 * `ui_choice_list_screen` is the ported screen: it draws the answers in a text
 * context, scrolls them, highlights the row under the mouse and returns the
 * answer that was clicked.  `dialog_set_chooser` replaces it with a scripted
 * chooser - that is what a headless walk uses. */
typedef unsigned short (*dialog_chooser_fn)(unsigned short list, int count);
void dialog_set_chooser(dialog_chooser_fn fn);
unsigned short ui_choice_list_screen(unsigned short list);

/* An optional trace of every line the engine says (this one is the port's, not
 * the original's): --dialog prints through it, and a test can follow the walk. */
typedef void (*dialog_trace_fn)(unsigned short node, const char *text);
void dialog_set_trace(dialog_trace_fn fn);

/* The text of a node / of an answer, resolved through SC3STR.DAT (NULL when the
 * text is computed, which needs the slots). */
const char *dialog_node_text(unsigned short node);
const char *dialog_answer_text(unsigned short list, unsigned short item);

#endif /* SC3_GAME_DIALOG_H */
