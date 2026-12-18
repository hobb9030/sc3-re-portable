/* The game's dialogue engine, portable.  See game_dialog.h for what is where.
 *
 * The porting tax of PORTING.md applies in full here: the tables are data of the
 * image and are bound, not copied; the three kinds of code pointers the tables
 * carry (the per-race slots, the 667 dynamic handlers, the computed texts) have
 * no portable body yet and go to the counting stand-ins of game_hooks.c; the
 * flag arrays are copied out of the image because their *initial value* is part
 * of the behaviour (every node starts "selected"); and the two bounds the
 * original does not check (`choice_flags_ptr` on an item index past its 3805
 * bytes, `choice_text_is_quoted` on a text that does not resolve) return NULL
 * here instead of reading past the array.
 */
#include "game_dialog.h"
#include "game_log.h"

#include "game_audio_ail.h"  /* AIL_sample_status: the line's voice loop */
#include "game_font.h"
#include "game_iface.h"      /* interface_push/interface_pop: the conversation's view */
#include "game_input.h"
#include "game_piccache.h"
#include "game_queue.h"
#include "game_saveload.h"
#include "game_encounter.h"
#include "game_hooks.h"
#include "game_sprite.h"
#include "game_story.h"     /* event_battle_challenge */
#include "game_tctx.h"
#include "game_text.h"
#include "game_video.h"
#include "game_world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the tables, bound from the player's own SC3.EXE --------------------- */
static const sc3_data *dialog_data;
static const struct dlg_node *node_table;
static const struct dlg_choice *item_table;
static const struct dlg_list *list_table;
static const uint32_t *text_table;
static unsigned char node_flags[SC3_DIALOG_NODE_COUNT];
static unsigned char item_flags[SC3_DIALOG_ITEM_FLAGS_SIZE];
static unsigned char list_flags[SC3_DIALOG_LIST_COUNT];
static int node_count;          /* the u16 at 0x0D2F6C, 3501 */
static int list_count;          /* the u16 at 0x0DA03A, 1430 */
static int dyn_count;           /* the u16 at 0x0CB454, 667  */
static int ready;

/* The dialog state the original keeps in the data object; bound in dialog_init. */
static unsigned short *dialog_current_node;     /* 0x0B4854 */
static unsigned short *dialog_race_node;        /* 0x0B4860 */
static short *dialog_game_over_reason;          /* 0x0B4856 */
int *dialog_game_over_code;
static char *dialog_challenge_flag;             /* 0x0B4881 */

/* --- ../src/dlgeng.h: the module state ----------------------------------- */
struct race_dialog race_dialog_table[SC3_DIALOG_RACE_COUNT];
struct dialog_portrait dialog_portrait_table[SC3_DIALOG_PORTRAIT_COUNT];
struct dialog_clip dialog_clip_table[SC3_DIALOG_CLIP_COUNT];
struct choice_row dialog_choice_rows[16];

char dialog_fight, dialog_game_over;
short dialog_race_char;
char dialog_voice_enabled, dialog_clip_enabled, dialog_text_only;
short dialog_portrait_key;
char dialog_nested, dialog_nested_fullscreen;
/* PORT-ONLY: did `race_dialog_start` push a view on the interface?  The pair is
 * skipped when no interface is running (see the call site). */
static char dialog_pushed;
int dialog_choice_count;
unsigned short dialog_choice_scroll, dialog_choice_last_visible;
int dialog_list_rect[4];
int dialog_text_rect_x1, dialog_text_rect_y1, dialog_text_rect_x2, dialog_text_rect_y2;
short dialog_viewport_x, dialog_viewport_y;
int dialog_picture;
short dialog_text_font;
unsigned char dialog_saved_palette[0x90];
int dialog_clip_current;
unsigned char *dialog_more_mark;        /* 0x0AAF6C: the "more below" marker */
unsigned char *dialog_up_mark;          /* 0x0AAF78: the "more above" marker  */

/* --- binding ------------------------------------------------------------ */
int dialog_init(const sc3_data *data)
{
    const unsigned char *p;
    const uint16_t *u16p;
    int i;

    ready = 0;
    dialog_data = data;
    node_table = (const struct dlg_node *)sc3_data_at_n(
        data, SC3_DIALOG_NODE_TABLE_VA, sizeof(struct dlg_node) * SC3_DIALOG_NODE_COUNT);
    item_table = (const struct dlg_choice *)sc3_data_at_n(
        data, SC3_DIALOG_ITEM_TABLE_VA, sizeof(struct dlg_choice) * SC3_DIALOG_ITEM_COUNT);
    list_table = (const struct dlg_list *)sc3_data_at_n(
        data, SC3_DIALOG_LIST_TABLE_VA, sizeof(struct dlg_list) * SC3_DIALOG_LIST_COUNT);
    text_table = (const uint32_t *)sc3_data_at_n(
        data, SC3_DIALOG_TEXT_TABLE_VA, sizeof(uint32_t) * SC3_DIALOG_TEXT_COUNT);
    if (node_table == NULL || item_table == NULL || list_table == NULL || text_table == NULL) {
        fprintf(stderr, "dialog: a table is outside the data object\n");
        return -1;
    }

    /* the three counters of the original (0x0D2F6C, 0x0DA03A, 0x0CB454) */
    u16p = (const uint16_t *)sc3_data_at_n(data, 0x0D2F6Cu, 2);
    if (u16p == NULL)
        return -1;
    node_count = *u16p;
    u16p = (const uint16_t *)sc3_data_at_n(data, 0x0DA03Au, 2);
    if (u16p == NULL)
        return -1;
    list_count = *u16p;
    u16p = (const uint16_t *)sc3_data_at_n(data, 0x0CB454u, 2);
    if (u16p == NULL)
        return -1;
    dyn_count = *u16p;

    /* The flags start at 1 in the retail image: a new game says every line. */
    p = (const unsigned char *)sc3_data_at_n(data, SC3_DIALOG_NODE_FLAGS_VA,
                                             SC3_DIALOG_NODE_COUNT);
    if (p == NULL)
        return -1;
    memcpy(node_flags, p, SC3_DIALOG_NODE_COUNT);
    p = (const unsigned char *)sc3_data_at_n(data, SC3_DIALOG_ITEM_FLAGS_VA,
                                             SC3_DIALOG_ITEM_FLAGS_SIZE);
    if (p == NULL)
        return -1;
    memcpy(item_flags, p, SC3_DIALOG_ITEM_FLAGS_SIZE);
    p = (const unsigned char *)sc3_data_at_n(data, SC3_DIALOG_LIST_FLAGS_VA, SC3_DIALOG_LIST_COUNT);
    if (p == NULL)
        return -1;
    memcpy(list_flags, p, SC3_DIALOG_LIST_COUNT);

    /* the portrait and clip tables are pure data: copy them */
    p = (const unsigned char *)sc3_data_at_n(data, SC3_DIALOG_PORTRAIT_TABLE_VA,
                                             sizeof(struct dialog_portrait) * SC3_DIALOG_PORTRAIT_COUNT);
    if (p == NULL)
        return -1;
    memcpy(dialog_portrait_table, p, sizeof(dialog_portrait_table));
    p = (const unsigned char *)sc3_data_at_n(data, SC3_DIALOG_CLIP_TABLE_VA,
                                             sizeof(struct dialog_clip) * SC3_DIALOG_CLIP_COUNT);
    if (p == NULL)
        return -1;
    memcpy(dialog_clip_table, p, sizeof(dialog_clip_table));

    /* race_dialog_table: race and music are data, the three entry points are
     * code of the per-race slots (../src/dlg00.c .. dlg27.c, not ported). */
    for (i = 0; i < SC3_DIALOG_RACE_COUNT; i++) {
        p = (const unsigned char *)sc3_data_at_n(data,
                                                 SC3_DIALOG_RACE_TABLE_VA + (uint32_t)i * SC3_DIALOG_RACE_SIZE,
                                                 SC3_DIALOG_RACE_SIZE);
        if (p == NULL)
            return -1;
        race_dialog_table[i].race = (signed char)p[0];
        memcpy(&race_dialog_table[i].music, p + 1, 4);
        race_dialog_table[i].topic = NULL;
        race_dialog_table[i].run = NULL;
        race_dialog_table[i].voice = NULL;
    }

    dialog_current_node = (unsigned short *)sc3_data_at(data, 0x0B4854u);
    dialog_race_node = (unsigned short *)sc3_data_at(data, 0x0B4860u);
    dialog_game_over_reason = (short *)sc3_data_at(data, 0x0B4856u);
    dialog_challenge_flag = (char *)sc3_data_at(data, 0x0B4881u);
    dialog_more_mark = (unsigned char *)sc3_data_at_n(data, 0x0AAF6Cu, 8);
    dialog_up_mark = (unsigned char *)sc3_data_at_n(data, 0x0AAF78u, 8);
    dialog_clip_current = 0;

    dialog_race_char = 0;
    dialog_text_font = 1;
    dialog_text_only = 1;
    dialog_clip_enabled = 0;        /* the dialogue's clips: dialog_set_clips turns them on */
    /* The image's own initial value at 0x0DA042 is **1**: the dialogue's voice
     * is on from the start (voice_enabled() from LEGEND.INI's CONFIG is the
     * second gate).  The port hardcoded 0 back when the AIL voice was a
     * stand-in and never revisited it, so no line ever spoke. */
    p = (const unsigned char *)sc3_data_at_n(data, 0x0DA042u, 1);
    dialog_voice_enabled = (p != NULL && p[0] != 0) ? 1 : 0;
    dialog_nested = 0;
    dialog_text_rect_x1 = 10;
    dialog_text_rect_y1 = 0x172;
    dialog_text_rect_x2 = 0x276;
    dialog_text_rect_y2 = 0x1D6;
    dialog_list_rect[0] = 10;
    dialog_list_rect[1] = 0x172;
    dialog_list_rect[2] = 0x276;
    dialog_list_rect[3] = 0x1D6;
    dialog_viewport_x = 0x64;
    dialog_viewport_y = 0x2F;
    dialog_picture = 0x3200000;
    dialog_portrait_key = 2;
    dialog_choice_count = 0;
    queue_init(data);          /* the event queue the slots schedule on */
    dialog_slots_init(data);   /* the slots that are ported attach their entry points */
    dialog_choice_scroll = 0;
    dialog_choice_last_visible = 0;
    ready = 1;
    return 0;
}

int dialog_ready(void)
{
    return ready;
}

/* --- texts -------------------------------------------------------------- */
/* A dialog_text_table value: a text id (0xF0ffffnn, resolved by text_get) or a
 * 32-bit address of a string inside the data object.  The address is never cast:
 * it goes through sc3_data_at, like every other pointer stored in the data. */
static unsigned char *dialog_text_value(uint32_t v)
{
    if ((v & 0xFF000000u) == 0xF0000000u)
        return (unsigned char *)(size_t)v;
    if (dialog_data != NULL && v >= dialog_data->blob_base
            && v < dialog_data->blob_base + dialog_data->blob_size)
        return (unsigned char *)sc3_data_at(dialog_data, v);
    return NULL;
}

const char *dialog_node_text(unsigned short node)
{
    struct dlg_node *p = choice_node_get(node);

    if (p == NULL)
        return NULL;
    return (const char *)text_get(choice_text_lookup(p->text));
}

const char *dialog_answer_text(unsigned short list, unsigned short item)
{
    return (const char *)text_get(choice_get_text(list, item));
}

/* --- ../src/choice.c ---------------------------------------------------- */
short choice_kind(unsigned short n)
{
    if (n < 0x8000)
        return 0;
    if (n < 0xC000)
        return 1;
    return 2;
}

char choice_node_exists(unsigned short node)
{
    if (choice_kind(node) == 0 && node < (unsigned)node_count)
        return 1;
    return 0;
}

char choice_list_exists(unsigned short list)
{
    if (choice_kind(list) == 1 && (int)(list - DIALOG_LIST_FIRST) < list_count)
        return 1;
    return 0;
}

char choice_dyn_exists(unsigned short node)
{
    if (choice_kind(node) == 2 && (int)(node - DIALOG_DYN_FIRST) < dyn_count)
        return 1;
    return 0;
}

struct dlg_node *choice_node_get(unsigned short node)
{
    if (choice_node_exists(node))
        return (struct dlg_node *)(size_t)&node_table[node];
    return NULL;
}

struct dlg_list *choice_list_get(unsigned short list)
{
    if (choice_list_exists(list))
        return (struct dlg_list *)(size_t)&list_table[list - DIALOG_LIST_FIRST];
    return NULL;
}

struct dlg_choice *choice_item_get(unsigned short list, unsigned short item)
{
    struct dlg_list *l;

    if (choice_list_exists(list)) {
        l = choice_list_get(list);
        if (l && item < l->count)
            return (struct dlg_choice *)(size_t)&item_table[l->first + item];
    }
    return NULL;
}

unsigned char *choice_flags_ptr(unsigned short list, int item)
{
    struct dlg_list *l;
    unsigned index;

    if (choice_node_exists(list))
        return &node_flags[list];
    if (choice_list_exists(list)) {
        l = choice_list_get(list);
        if (l == NULL)
            return NULL;
        if ((unsigned short)item >= l->count)
            return &list_flags[list - DIALOG_LIST_FIRST];
        /* The original indexes dialog_flags_choices without a bound: the array
         * has 3805 bytes for 4238 choice records.  The port returns NULL past
         * the end and the callers below treat that as "no flag". */
        index = (unsigned)l->first + (unsigned short)item;
        if (index >= SC3_DIALOG_ITEM_FLAGS_SIZE)
            return NULL;
        return &item_flags[index];
    }
    if (choice_dyn_exists(list))
        return NULL;
    return NULL;
}

void choice_flags_or(unsigned short list, unsigned short item, unsigned char bits)
{
    unsigned char *p;

    p = choice_flags_ptr(list, item);
    if (p)
        *p |= bits;
}

/* 0x56120: a computed text (>= 0x8000) is a call into the slots. */
unsigned char *choice_text_lookup(unsigned short text)
{
    if (text >= 0x8000)
        return dialog_dyn_text(text - 0x8000);
    if (text >= SC3_DIALOG_TEXT_COUNT)
        return NULL;
    return dialog_text_value(text_table[text]);
}

void choice_node_run_callback(unsigned short node)
{
    struct dlg_node *p;

    p = choice_node_get(node);
    if (p && p->call)
        dialog_node_slot(p->call, node);
}

void choice_list_run_callback(unsigned short list, unsigned short item)
{
    struct dlg_list *l;

    l = choice_list_get(list);
    if (l && l->call)
        dialog_list_slot(l->call, list, item);
}

unsigned short choice_follow(unsigned short node, unsigned short item)
{
    struct dlg_node *p;
    struct dlg_choice *c;
    unsigned short next;

    next = DIALOG_END;
    if (choice_node_exists(node)) {
        p = choice_node_get(node);
        if (p)
            next = p->next;
    }
    if (choice_list_exists(node)) {
        c = choice_item_get(node, item);
        if (c)
            next = c->next;
    }
    if (!choice_node_exists(next) && !choice_list_exists(next)) {
        if (choice_dyn_exists(next))
            next = dialog_dyn_node(next - DIALOG_DYN_FIRST, next);
        else
            next = DIALOG_END;
    }
    return next;
}

short choice_get_portrait(unsigned short node)
{
    struct dlg_node *p;

    p = choice_node_get(node);
    if (p)
        return p->portrait;
    return 2;
}

unsigned char *choice_get_text_id(unsigned short node)
{
    struct dlg_node *p;

    p = choice_node_get(node);
    if (p)
        return choice_text_lookup(p->text);
    return NULL;
}

unsigned char *choice_get_text(unsigned short list, unsigned short item)
{
    struct dlg_choice *c;

    c = choice_item_get(list, item);
    if (c)
        return choice_text_lookup(c->text);
    return NULL;
}

short choice_count(unsigned short list)
{
    struct dlg_list *l;

    l = choice_list_get(list);
    if (l)
        return l->count;
    return 0;
}

int choice_is_valid(int node, int n)
{
    if (choice_node_exists((unsigned short)node)) {
        if (choice_node_get((unsigned short)node))
            return node;
    }
    if (choice_list_exists((unsigned short)node)) {
        if (choice_item_get((unsigned short)node, (unsigned short)n))
            return node;
    }
    return -1;
}

char choice_is_selected(unsigned short list, unsigned short item)
{
    const signed char *p = (const signed char *)choice_flags_ptr(list, item);

    if (p == NULL)
        return 0;
    return (p[0] & 1) ? 1 : 0;
}

char choice_is_asked(unsigned short list, unsigned short item)
{
    const signed char *p = (const signed char *)choice_flags_ptr(list, item);

    if (p == NULL)
        return 0;
    return (p[0] & 2) ? 1 : 0;
}

void choice_set_selected(unsigned short list, unsigned short item, char on)
{
    unsigned char *p;

    p = choice_flags_ptr(list, item);
    if (p) {
        if (on)
            *p |= 1;
        else
            *p &= (unsigned char)~1;
    }
}

char choice_text_is_quoted(unsigned short node)
{
    unsigned char *t;
    const char *s;

    t = choice_get_text_id(node);
    if (t == NULL)
        return 0;
    s = (const char *)text_get(t);
    if (s != NULL && *s == '"')
        return 1;
    return 0;
}

/* --- ../src/dlgclip.c: the data queries ---------------------------------- */
void dialog_screen_to_text_pos(int ctx, dlg_point *p)
{
    int x, y;

    text_context_get_origin(ctx, &x, &y);
    p->x = (short)(p->x - x);
    p->y = (short)(p->y - y);
}

void dialog_text_to_screen_pos(int ctx, dlg_point *p)
{
    int x, y;

    text_context_get_origin(ctx, &x, &y);
    p->x = (short)(p->x + x);
    p->y = (short)(p->y + y);
}

unsigned short dialog_list_hit_test(dlg_point p)
{
    unsigned short hit = 0xFFFF;
    int i;

    if (p.y < dialog_choice_rows[dialog_choice_scroll].top || dialog_choice_count == 0) {
        hit = 0xFFFF;
    } else if (p.y >= dialog_choice_rows[dialog_choice_last_visible].bottom) {
        hit = (unsigned short)dialog_choice_count;
    } else {
        for (i = 0; i < dialog_choice_count; i++) {
            if ((int)p.y >= (int)dialog_choice_rows[i].top
                    && (int)p.y < (int)dialog_choice_rows[i].bottom) {
                hit = (unsigned short)i;
                break;
            }
        }
    }
    return hit;
}

char dialog_race_has_no_class(void)
{
    return race_get_class((signed char)dialog_race_char) == 0;
}

void dialog_race_clear_class(void)
{
    race_set_class((signed char)dialog_race_char, 0);
}

short dialog_race_slot(signed char race)
{
    short i;

    for (i = 0; i < SC3_DIALOG_RACE_COUNT; i++)
        if (race == race_dialog_table[i].race)
            return i;
    return -1;
}

short dialog_portrait_index(signed char race, short key)
{
    short i;

    for (i = 0; i < SC3_DIALOG_PORTRAIT_COUNT; i++)
        if (race == dialog_portrait_table[i].race && key == dialog_portrait_table[i].key)
            return i;
    return -1;
}

short dialog_clip_find(signed char race, short from, short to, short kind, char random)
{
    short i;
    short sum = 0;

    for (i = 0; i < SC3_DIALOG_CLIP_COUNT; i++) {
        if (dialog_clip_table[i].race == race && dialog_clip_table[i].from == from
                && dialog_clip_table[i].to == to && dialog_clip_table[i].kind == kind
                && (random || i != (short)-1)) {
            sum = (short)(sum + dialog_clip_table[i].chance);
            if (sum >= sub_06171c() % 100)
                return i;
        }
    }
    return -1;
}

short dialog_voice_id(unsigned short node, unsigned short n)
{
    short slot;

    slot = dialog_race_slot((signed char)dialog_race_char);
    if (slot != -1 && race_dialog_table[slot].voice)
        return (short)race_dialog_table[slot].voice(node, n);
    if (choice_node_exists(node))
        return (short)choice_is_valid(node, n);
    return -1;
}

unsigned short dialog_end(void)
{
    return DIALOG_END;
}

unsigned short dialog_end_and_fight(void)
{
    dialog_fight = 1;
    race_set_flag((signed char)dialog_race_char, 4, 1);
    return DIALOG_END;
}

unsigned short dialog_end_game_over(void)
{
    dialog_game_over = 1;
    return DIALOG_END;
}

char dialog_is_interactive(void)
{
    return dialog_nested == 0;
}

char dialog_text_mode_get(void)
{
    return dialog_text_only;
}

void dialog_text_mode_set(char mode)
{
    dialog_text_only = mode;
}

void dialog_set_clips(int on)
{
    dialog_clip_enabled = (char)(on ? 1 : 0);
}

/* --- ../src/dlgeng.c: the screen's palette, portrait and redraw ---------- */
/* The picture that owns the dialogue screen, and therefore the low 0x30 palette
 * entries: `read_picture_header` on it is what `dialog_palette_save` copies
 * (`../src/dlgeng.c:15-19`), and `../src/iface.c:279` is the one caller - the
 * game's `init_game_subsystems`.  The frame of the screen is drawn with exactly
 * those entries, which is why a clip must never be allowed to keep them. */
#define DIALOG_SCREEN_PICTURE 0x03200000u

/* The copy `dialog_palette_restore` puts back.  In the original the save always
 * works (the CD has the dialogue's background picture); in the port it is taken
 * once, in `init_game_subsystems`, and `read_picture_header` can *fail* there -
 * the pack may not be found yet - which left the copy all zeros and made
 * `dialog_palette_commit` (the pose change's, `../src/dlgeng.c:233-235`) paint
 * entries 0x00..0x2F black over the frame and the panel.  A save that did not
 * read the picture is therefore marked invalid, and `restore` tries the save
 * again before it gives up (the pack is reachable by the time a screen is up). */
static char dialog_palette_valid;

void dialog_palette_save(void)
{
    dialog_palette_valid = (char)(read_picture_header(DIALOG_SCREEN_PICTURE) != 0);
    if (!dialog_palette_valid)
        return;                     /* the copy would be whatever the LUT held */
    memcpy(dialog_saved_palette, palette_lut, 0x90);
}

void dialog_palette_restore(void)
{
    /* the LUT *has* changed: this marks the frame dirty (so the commit presents
     * it) and clears `palette_black`, which otherwise makes `commit_palette` run
     * `fade_in_palette` over the very entries being restored */
    palette_lut_changed();
    /* A save that could not read the picture at start-up is retried here, where
     * the asset layer is certainly up - and it is retried *before* the copy is
     * used, so the entries below are the picture's own, never the live ones. */
    if (!dialog_palette_valid)
        dialog_palette_save();
    /* The low range 0..0x2F belongs to the picture the copy was taken from, and
     * the original restores it for **that picture only**: `../src/dlgeng.c:23` is
     * `if (dialog_picture == 0x3200000)`, and its machine code is the same
     * compare (`056384 cmp dword ptr [dialog_picture], 0x3200000` / `05638e
     * jne`).  Which cases that leaves out, and why it is right to leave them out:
     *
     * - a *nested* conversation (`dialog_run_nested`, how a ship's unit talks,
     *   `../src/artverb1.c:90`) has `dialog_picture` 0: it owns no screen, what
     *   is under it is the orbit view, and copying the dialogue frame's low bytes
     *   over it recolours that view;
     * - **ICOM** draws STAR800**#1** (`dialog_picture` 0x3200001, `../src/dlgeng.c:
     *   126`), a picture with a *full* 768-byte palette whose 0..0x2F differ from
     *   #0's in 47 of 48 entries (and whose head, STAR800#22, carries the same
     *   0..0xF7).  Restoring #0's 48 entries over it paints the whole ICOM screen
     *   with the wrong colours - the player's "the ICOM screen's palette is
     *   wrong".  The original needs no fix-up there because the head does not
     *   disturb the low range in the first place.
     *
     * The port used to ask `dialog_picture != 0`, which is true for ICOM as well;
     * that also happened to be right for the *nested* case, but only because that
     * one is 0 anyway.  `test_dialog` pins all three (the frame's own copy for
     * #0, the nested "leave it alone", and ICOM's own 0..0x2F surviving).
     *
     * The twelve UI entries (0xFC..0xFF, the line's four shades) are set in every
     * case - they belong to the dialogue, not to a picture (`../src/dlgeng.c:25-36`
     * is outside the `if`). */
    if (dialog_picture == 0x3200000 && dialog_palette_valid)
        memcpy(palette_lut, dialog_saved_palette, 0x90);
    palette_lut[0x2F4] = 0x32;
    palette_lut[0x2F5] = 0x32;
    palette_lut[0x2F6] = 0x32;
    palette_lut[0x2F7] = 0x3F;
    palette_lut[0x2F8] = 0x3F;
    palette_lut[0x2F9] = 0;
    palette_lut[0x2FA] = 0x3F;
    palette_lut[0x2FB] = 0x3F;
    palette_lut[0x2FC] = 0x3F;
    palette_lut[0x2FD] = 0x3F;
    palette_lut[0x2FE] = 0x3F;
    palette_lut[0x2FF] = 0x3F;
}

void dialog_palette_commit(void)
{
    dialog_palette_restore();
    commit_palette();
}

void dialog_draw_portrait(short portrait)
{
    int picture;

    if (!dialog_nested && portrait != -1 && portrait >= 0
            && portrait < SC3_DIALOG_PORTRAIT_COUNT) {
        picture = dialog_portrait_table[portrait].picture;
        if (picture != -1) {
            if (dialog_portrait_table[portrait].race == (signed char)11)
                set_draw_origin(0, 0);
            else
                set_draw_origin(dialog_viewport_x, dialog_viewport_y);
            read_picture_header(picture);
            draw_sprite(get_cached_picture((unsigned)picture, 1));
            /* PORT-ONLY, and this is the ICOM "the second reply's text is black".
             *
             * A portrait's picture carries its own palette chunk, and for the ICOM
             * unit the two records involved are **full 768-byte palettes whose
             * 0xFC..0xFF are (0,0,0)**: `STAR800#1` (the screen) and `STAR800#22`
             * (the head) both have `entry 0xFC..0xFE = (0,0,0)`.  The line's text is
             * drawn with index 0xFE, so any portrait draw *after* it repaints the
             * text's palette entry black - and the voice/idle clip path draws the
             * head at the end of every line (`../src/dlgeng.c:272`, `:302`), which
             * is why the *next* reply and the answer list read black.
             *
             * The original only programs the DAC when something asks it to; here
             * the LUT is what is presented, so the screen's palette has to be put
             * back right after the head's picture replaces it.  `restore` is the
             * dialogue's own call for that (0..0x2F from the picture, 0xFC..0xFF =
             * the four text shades). */
            dialog_palette_restore();
        }
    }
}

/* PORT-ONLY (see game_dialog.h): the driver's `--dump-mode 7`. */
static int dialog_screen_draw_count;

int dialog_screen_draws(void)
{
    return dialog_screen_draw_count;
}

void dialog_redraw(void)
{
    if (!dialog_nested) {
        draw_begin();
        set_draw_origin(0, 0);
        draw_sprite(get_cached_picture((unsigned)dialog_picture, 1));
        /* ../src/dlgeng.c:177-189 has no palette save here: the copy is taken
         * once, from the picture, in `init_game_subsystems`.  The port used to
         * copy the *live* LUT at every redraw, and that is how a clip's palette
         * (its 0..47 are black) became the screen's palette for the rest of the
         * conversation - the frame around the head went black, or blue for the
         * races whose clips are blue, exactly as `dialog_palette_restore` keeps
         * putting that copy back. */
        dialog_draw_portrait(dialog_portrait_index((signed char)dialog_race_char,
                                                   dialog_portrait_key));
        clear_palette();
        draw_end();
        dialog_palette_restore();
        commit_palette();
        dialog_screen_draw_count++;
    }
}

/* --- ../src/dlgtree.c ---------------------------------------------------- */
void save_chunk_diag(void)
{
    save_write_raw(node_flags, 0x0DADu);
    save_write_raw(item_flags, 0x0EDDu);
    save_write_raw(list_flags, 0x596u);
}

void load_chunk_diag(void)
{
    load_read_raw(node_flags, 0x0DADu);
    load_read_raw(item_flags, 0x0EDDu);
    load_read_raw(list_flags, 0x596u);
}

/* --- the answer list (../src/wip/dlglist.c, the widget layer) ------------ */
static dialog_chooser_fn chooser;
static dialog_trace_fn trace;

void dialog_set_chooser(dialog_chooser_fn fn)
{
    chooser = fn;
}

void dialog_set_trace(dialog_trace_fn fn)
{
    trace = fn;
}

/* --- the answer list screen (../src/wip/dlglist.c, 0x56DF0) --------------
 * The list of answers: one text context for the whole list, a row per selected
 * answer (`dialog_choice_rows`), scrolling when there are more answers than the
 * rect holds, the mouse hover highlighting and the idle clips.  The ported
 * version is the reconstruction's draft, which differs from the original in 9 of
 * 848 instructions (regions.py) - behaviourally the same.
 *
 * With no chooser installed this screen runs; `dialog_set_chooser` installs a
 * scripted one instead, which is what the headless --dialog walk uses. */
unsigned short ui_choice_list_screen(unsigned short list)
{
    struct sprite save;
    struct ui_event ev;
    int y2;
    int ctx;
    int x1;
    unsigned short over;
    struct sc3_point r;
    int i;
    int h;
    int x2;
    int y1;
    struct sc3_point q;
    int start;
    struct sc3_point p;
    short clip;
    short clicked;
    unsigned short hit;
    unsigned char *mark;
    int dy;

    hook_dialog_choices++;
    if (chooser != NULL)
        return chooser(list, choice_count(list));
    save = sprite_init();
    ctx = push_text_context(dialog_list_rect[0], dialog_list_rect[1], dialog_list_rect[2],
                            dialog_list_rect[3]);
    x1 = dialog_list_rect[0];
    y1 = dialog_list_rect[1] - cursor_h - cursor_h / 2;
    x2 = dialog_list_rect[2];
    y2 = dialog_list_rect[3];
    y2 += cursor_h;
    text_context_select(ctx);
    set_text_context(ctx, dialog_text_font, 0xFE, -1);
    set_draw_origin(0, 0);
    capture_rect(&save, x1, y1, x2, y2);
    dialog_choice_count = 0;
    p.x = 0;
    p.y = 0;
    dialog_choice_scroll = 0;
    dialog_choice_last_visible = 0;
    for (i = 0; i < choice_count(list); i++) {
        if (choice_is_selected(list, (unsigned short)i)) {
            dialog_choice_rows[dialog_choice_count].item = (unsigned short)i;
            dialog_choice_rows[dialog_choice_count].top = p.y;
            dialog_choice_rows[dialog_choice_count].text = choice_get_text(list, (unsigned short)i);
            p.x = 0;
            p.y = dialog_choice_rows[dialog_choice_count].bottom =
                (short)text_wrap_height((char *)dialog_choice_rows[dialog_choice_count].text,
                                        dialog_list_rect[0], p.y, dialog_list_rect[2]);
            q = p;
            dialog_text_to_screen_pos(ctx, &q);
            if (q.y < dialog_list_rect[3])
                dialog_choice_last_visible = (unsigned short)dialog_choice_count;
            if (++dialog_choice_count == 16)
                break;
        }
    }
    if (dialog_choice_count == 0)
        goto none;
    mouse_get_state(&q.x, &q.y);
    p = q;
    dialog_screen_to_text_pos(ctx, &p);
    hit = dialog_list_hit_test(p);
    if (hit == 0xFFFF && dialog_choice_scroll == 0)
        hit = 0;
    else if (hit == dialog_choice_count && dialog_choice_last_visible == dialog_choice_count - 1)
        hit = (unsigned short)(dialog_choice_count - 1);
    over = hit;
    for (i = 0; i < dialog_choice_count; i++) {
        if (i == hit)
            set_text_context(ctx, dialog_text_font, 0xFD, -1);
        else if (choice_is_asked(list, dialog_choice_rows[i].item) && list != 0x8595u)
            set_text_context(ctx, dialog_text_font, 0xFC, -1);
        else
            set_text_context(ctx, dialog_text_font, 0xFE, -1);
        p.x = 0;
        p.y = dialog_choice_rows[i].bottom;
        q = p;
        dialog_text_to_screen_pos(ctx, &q);
        if (q.y < dialog_list_rect[3]) {
            p.x = 0;
            p.y = dialog_choice_rows[i].top;
            text_context_set_indent(ctx, cursor_half_w, p.y);
            if (dialog_choice_rows[i].text != NULL)
                text_printf((char *)dialog_choice_rows[i].text);
        }
    }
    if (dialog_choice_last_visible != dialog_choice_count - 1) {
        p.x = (short)cursor_half_w;
        p.y = dialog_choice_rows[dialog_choice_last_visible].bottom;
        q = p;
        dialog_text_to_screen_pos(ctx, &q);
        set_text_pos(q.x, q.y);
        if (hit == dialog_choice_count)
            set_text_colors(0xFD, -1);
        else
            set_text_colors(0xFE, -1);
        draw_begin();
        if (dialog_more_mark != NULL)
            draw_text(dialog_more_mark);
        draw_end();
    }
    set_viewport(dialog_viewport_x, dialog_viewport_y);
    clip = -1;
    start = get_ticks();
    do {
        if (clip == -1) {
            if (get_ticks() - start > 2500) {
                clip = dialog_clip_find((signed char)dialog_race_char, dialog_portrait_key,
                                        dialog_portrait_key, 0, 0);
                if (clip != -1) {
                    dialog_clip_open(dialog_clip_table[clip].clip);
                    dialog_clip_frame();
                }
            }
        } else if (!dialog_clip_frame()) {
            dialog_draw_portrait(dialog_portrait_index((signed char)dialog_race_char,
                                                       dialog_portrait_key));
            clip = -1;
            start = get_ticks();
        }
        ui_get_event(0xF, &ev);
        clicked = 0;
        switch (ev.type) {
        case UI_EVENT_KEY:
            if (ev.key == SC3_KEY_SCREENSHOT)
                save_screenshot_pcx();
            break;
        case UI_EVENT_BUTTON_DOWN:
            if ((hit == 0xFFFF && dialog_choice_scroll != 0)
                    || (hit == dialog_choice_count
                        && dialog_choice_last_visible != dialog_choice_count - 1)) {
                dy = 0;
                if (hit == 0xFFFF) {
                    for (i = dialog_choice_scroll - 1; i >= 0; i--) {
                        h = dialog_list_rect[3] - dialog_list_rect[1];
                        if (dy + dialog_choice_rows[i].bottom - dialog_choice_rows[i].top >= h)
                            break;
                        dy += dialog_choice_rows[i].bottom - dialog_choice_rows[i].top;
                    }
                    i++;
                    dialog_choice_scroll = (unsigned short)i;
                    dialog_choice_last_visible = (unsigned short)i;
                } else {
                    dy = dialog_choice_rows[dialog_choice_scroll].top
                        - dialog_choice_rows[dialog_choice_last_visible].bottom;
                    dialog_choice_last_visible = dialog_choice_scroll =
                        (unsigned short)(dialog_choice_last_visible + 1);
                }
                for (i = 0; i < dialog_choice_count; i++) {
                    dialog_choice_rows[i].top = (short)(dialog_choice_rows[i].top + dy);
                    dialog_choice_rows[i].bottom = (short)(dialog_choice_rows[i].bottom + dy);
                    if (dialog_choice_rows[i].top >= 0
                            && dialog_choice_rows[i].bottom
                                < dialog_list_rect[3] - dialog_list_rect[1])
                        dialog_choice_last_visible = (unsigned short)i;
                }
                set_draw_origin(0, 0);
                draw_sprite(&save);
                q.x = ev.pos.x;
                q.y = ev.pos.y;
                p = q;
                dialog_screen_to_text_pos(ctx, &p);
                hit = dialog_list_hit_test(p);
                if (hit == 0xFFFF && dialog_choice_scroll == 0)
                    hit = 0;
                else if (over == dialog_choice_count
                         && dialog_choice_last_visible == dialog_choice_count - 1)
                    hit = (unsigned short)(dialog_choice_count - 1);
                over = hit;
                for (i = 0; i < dialog_choice_count; i++) {
                    if (i == hit)
                        set_text_context(ctx, dialog_text_font, 0xFD, -1);
                    else if (choice_is_asked(list, dialog_choice_rows[i].item) && list != 0x8595u)
                        set_text_context(ctx, dialog_text_font, 0xFC, -1);
                    else
                        set_text_context(ctx, dialog_text_font, 0xFE, -1);
                    if (dialog_choice_rows[i].top >= 0
                            && dialog_choice_rows[i].bottom
                                < dialog_list_rect[3] - dialog_list_rect[1]) {
                        p.x = 0;
                        p.y = dialog_choice_rows[i].top;
                        text_context_set_indent(ctx, cursor_half_w, p.y);
                        if (dialog_choice_rows[i].text != NULL)
                            text_printf((char *)dialog_choice_rows[i].text);
                    }
                }
                if (dialog_choice_scroll != 0) {
                    p.x = (short)cursor_half_w;
                    p.y = (short)(dialog_choice_rows[dialog_choice_scroll].top - (cursor_h + cursor_h / 2));
                    q = p;
                    dialog_text_to_screen_pos(ctx, &q);
                    set_text_pos(q.x, q.y);
                    if (hit == 0xFFFF)
                        set_text_colors(0xFD, -1);
                    else
                        set_text_colors(0xFE, -1);
                    draw_begin();
                    if (dialog_up_mark != NULL)
                        draw_text(dialog_up_mark);
                    draw_end();
                }
                if (dialog_choice_last_visible != dialog_choice_count - 1) {
                    p.x = (short)cursor_half_w;
                    p.y = dialog_choice_rows[dialog_choice_last_visible].bottom;
                    q = p;
                    dialog_text_to_screen_pos(ctx, &q);
                    set_text_pos(q.x, q.y);
                    if (hit == dialog_choice_count)
                        set_text_colors(0xFD, -1);
                    else
                        set_text_colors(0xFE, -1);
                    draw_begin();
                    if (dialog_more_mark != NULL)
                        draw_text(dialog_more_mark);
                    draw_end();
                }
            } else {
                clicked = (short)ev.key;
            }
            break;
        case UI_EVENT_MOVED:
            q.x = ev.pos.x;
            q.y = ev.pos.y;
            p = q;
            dialog_screen_to_text_pos(ctx, &p);
            over = dialog_list_hit_test(p);
            if (over == 0xFFFF && dialog_choice_scroll == 0)
                over = 0;
            else if (over == dialog_choice_count && dialog_choice_last_visible == over - 1)
                over = (unsigned short)(dialog_choice_count - 1);
            break;
        }
        if (clicked != 0)
            break;
        if (hit != over) {
            if (hit == 0xFFFF || hit == dialog_choice_count) {
                if (hit == 0xFFFF && dialog_choice_scroll != 0) {
                    r.x = (short)cursor_half_w;
                    r.y = (short)(dialog_choice_rows[dialog_choice_scroll].top - cursor_h - cursor_h / 2);
                    dialog_text_to_screen_pos(ctx, &r);
                    set_text_pos(r.x, r.y);
                    set_text_colors(0xFE, -1);
                    draw_begin();
                    if (dialog_up_mark != NULL)
                        draw_text(dialog_up_mark);
                    draw_end();
                } else {
                    r.x = (short)cursor_half_w;
                    r.y = dialog_choice_rows[dialog_choice_last_visible].bottom;
                    dialog_text_to_screen_pos(ctx, &r);
                    set_text_pos(r.x, r.y);
                    set_text_colors(0xFE, -1);
                    draw_begin();
                    if (dialog_more_mark != NULL)
                        draw_text(dialog_more_mark);
                    draw_end();
                }
            } else {
                r.x = 0;
                r.y = dialog_choice_rows[hit].top;
                q = r;
                dialog_text_to_screen_pos(ctx, &q);
                if (dialog_choice_rows[hit].top >= 0
                        && dialog_choice_rows[hit].bottom
                            < dialog_list_rect[3] - dialog_list_rect[1]) {
                    if (choice_is_asked(list, dialog_choice_rows[hit].item) && list != 0x8595u)
                        set_text_context(ctx, dialog_text_font, 0xFC, -1);
                    else
                        set_text_context(ctx, dialog_text_font, 0xFE, -1);
                    text_context_set_indent(ctx, cursor_half_w, r.y);
                    if (dialog_choice_rows[hit].text != NULL)
                        text_printf((char *)dialog_choice_rows[hit].text);
                }
            }
            hit = over;
            if (hit == 0xFFFF || hit == dialog_choice_count) {
                r.x = (short)cursor_half_w;
                if (hit == 0xFFFF) {
                    mark = dialog_up_mark;
                    r.y = (short)(dialog_choice_rows[dialog_choice_scroll].top - cursor_h - cursor_h / 2);
                } else {
                    r.y = dialog_choice_rows[dialog_choice_last_visible].bottom;
                    mark = dialog_more_mark;
                }
                dialog_text_to_screen_pos(ctx, &r);
                set_text_pos(r.x, r.y);
                set_text_colors(0xFD, -1);
                draw_begin();
                if (mark != NULL)
                    draw_text(mark);
                draw_end();
            } else {
                r.x = 0;
                r.y = dialog_choice_rows[hit].top;
                q = r;
                dialog_text_to_screen_pos(ctx, &q);
                if (dialog_choice_rows[hit].top >= 0
                        && dialog_choice_rows[hit].bottom
                            < dialog_list_rect[3] - dialog_list_rect[1]) {
                    choice_get_text(list, dialog_choice_rows[hit].item);
                    set_text_context(ctx, dialog_text_font, 0xFD, -1);
                    text_context_set_indent(ctx, cursor_half_w, r.y);
                    if (dialog_choice_rows[hit].text != NULL)
                        text_printf((char *)dialog_choice_rows[hit].text);
                }
            }
        }
    } while (clicked == 0);
    dialog_draw_portrait(dialog_portrait_index((signed char)dialog_race_char, dialog_portrait_key));
    dialog_clip_close();
    poll_input_event();
    mouse_wait_release();
    set_draw_origin(0, 0);
    draw_sprite(&save);
    sprite_free(&save);
    pop_text_context(ctx);
    /* the original reads dialog_choice_rows[hit] without a bound; the port
     * answers "no answer" when hit is the scroll marker instead of the row */
    if (hit >= dialog_choice_count)
        return DIALOG_END;
    return dialog_choice_rows[hit].item;
none:
    set_draw_origin(0, 0);
    draw_sprite(&save);
    sprite_free(&save);
    pop_text_context(ctx);
    return DIALOG_END;
}

/* --- ../src/dlgtree.c: the loop ------------------------------------------ */
static int tree_depth;              /* a conversation is being walked (port-only) */
/* PORT-ONLY: how many `race_dialog_start` calls are on the stack.
 *
 * `dialog_is_running` is what decides whether a conversation may nest inside
 * another, and `tree_depth` was the wrong counter for it: a *walk* is over by the
 * time the tail of `race_dialog_start` runs (the slot's `run` returns first), so
 * `tree_depth` is **0** exactly where a won battle queues ICOM's comment - which
 * is why the third fix of the campaign crash never fired: `event_battle_challenge`
 * asked `dialog_is_running()`, was told 0, and nested ICOM's conversation inside
 * the conversation's own tail anyway.  Counting the *calls* instead makes the
 * question answerable: this is `> 0` for the whole of a conversation, its walk and
 * its tail. */
static int dialog_call_depth;

int dialog_is_running(void)
{
    return dialog_call_depth;
}

int dialog_call_depth_get(void)
{
    return dialog_call_depth;
}

/* PORT-ONLY: the post-battle comment is *deferred*, never nested.
 *
 * `../src/dlgeng.c:162-171` starts ICOM's comment on a won battle
 * (`event_battle_challenge`) from *inside* the conversation that fought, and the
 * original's engine survives that.  The port's does not: one slot of it runs the
 * whole nested conversation - its own walk, its text contexts, its picture and
 * palette - while the outer walk sits in the middle of `dialog_handle_slot`, and
 * the outer one then continues with the geometry, picture, text context and choice
 * buffering the inner conversation left behind.  A player who won a campaign fight
 * against the Daktaklakpak got a crash out of that.  (The push/pop bookkeeping was
 * one piece of it and is fixed, but a nested *walk* is the risk that remains.)
 *
 * So the comment is queued here and started when the conversation that asked for it
 * has ended and the interface stack is back to where it was: the player sees the
 * same thing - ICOM speaks right after the fight - one conversation later. */
static signed char challenge_race;
static int challenge_pending;

void dialog_challenge_defer(signed char race)
{
    challenge_race = race;
    challenge_pending = 1;
}

int dialog_challenge_take(signed char *race)
{
    if (!challenge_pending)
        return 0;
    challenge_pending = 0;
    if (race != NULL)
        *race = challenge_race;
    return 1;
}

int dialog_challenge_pending(void)
{
    return challenge_pending;
}

void dialog_run_tree(unsigned short node)
{
    unsigned short item;
    /* The port's own guard, not the original's: a conversation is a graph, and a
     * driver whose chooser cannot answer (a headless run before the chooser was
     * fixed) could walk it for ever.  The cap is far above any real conversation -
     * the longest in the game says 141 lines and asks 74 lists. */
    int steps = 0;

    tree_depth++;
    while (node != DIALOG_END) {
            if (choice_node_exists(node)) {
            if (choice_is_selected(node, 0))
                dialog_say_line(node);
            choice_flags_or(node, 0, 2);
            choice_node_run_callback(node);
            node = choice_follow(node, 0);
        } else {
            item = ui_choice_list_screen(node);
            if (item == DIALOG_END)
                break;
            choice_flags_or(node, item, 2);
            choice_list_run_callback(node, item);
            node = choice_follow(node, item);
        }
        if (++steps > DIALOG_WALK_STEPS) {
            fprintf(stderr, "dialogue: the walk left %d node(s) behind after %d step(s)\n",
                    (int)node, steps);
            break;
        }
    }
    tree_depth--;
}

/* --- ../src/dlgeng.c: dialog_run_nested (0x5B..) -------------------------
 * A dialogue opened *from inside* another one (an artifact verb that talks to
 * the player while the orbit view is up): the nested flag makes the engine keep
 * the outer text rectangle and skip the fullscreen set-up, and the fullscreen
 * depth is given back if the mode it interrupted was not the orbit view. */
void dialog_run_nested(signed char race, unsigned short node)
{
    dialog_nested = 1;
    dialog_nested_fullscreen = (char)interface_is_mode(3);
    race_dialog_start(race, node);
    if (!dialog_nested_fullscreen)
        interface_leave_fullscreen();
    dialog_nested = 0;
}

/* --- ../src/dlgeng.c: the line ------------------------------------------- */
void dialog_say_line(unsigned short node)
{
    struct sprite save;
    int ctx;
    unsigned char *text;
    const char *line;
    short portrait;
    short clip;
    short voice;

    save = sprite_init();
    if (!choice_is_selected(node, 0))
        return;
    set_cursor_shape3();
    if (dialog_is_interactive() && dialog_clip_enabled) {
        portrait = choice_get_portrait(node);
        if (portrait != 0 && portrait != dialog_portrait_key) {
            clip = dialog_clip_find((signed char)dialog_race_char, dialog_portrait_key, portrait,
                                    0, 1);
            if (clip != -1) {
                set_viewport(dialog_viewport_x, dialog_viewport_y);
                dialog_clip_play(dialog_clip_table[clip].clip);
            }
            dialog_draw_portrait(dialog_portrait_index((signed char)dialog_race_char, portrait));
            /* ../src/dlgeng.c:233-235: the clip is a .Q and its palette chunk
             * pushes 0xF8 DAC entries (`qmovie.c:563-575`), four of which are the
             * dialogue's own UI colours at 0xF4..0xF7; the commit puts the panel's
             * greys back before the line is drawn into them. */
            dialog_palette_commit();
            dialog_portrait_key = portrait;
        }
    }
    text = choice_get_text_id(node);
    /* `text` is a text-database id (0xF0......) or a plain string; the line that
     * is drawn and timed has to be the *resolved* string.  Feeding the id to
     * text_printf walked a bogus pointer whenever the database could not answer
     * (a dynamic text whose handler is not ported, or no SC3STR.DAT bound). */
    line = text != NULL ? (const char *)text_get(text) : NULL;
    if (trace != NULL)
        trace(node, line);
    if (!voice_enabled() || dialog_text_only) {
        ctx = push_text_context(dialog_text_rect_x1, dialog_text_rect_y1, dialog_text_rect_x2,
                                dialog_text_rect_y2);
        draw_begin();
        set_draw_origin(0, 0);
        capture_rect(&save, dialog_text_rect_x1, dialog_text_rect_y1, dialog_text_rect_x2,
                     dialog_text_rect_y2);
        text_context_select(ctx);
        if (choice_text_is_quoted(node))
            set_text_context(ctx, dialog_text_font, 0xFF, -1);
        else
            set_text_context(ctx, dialog_text_font, 0xFE, -1);
        text_context_set_indent(ctx, cursor_half_w, cursor_half_h);
        if (line != NULL)
            text_printf((char *)line);
        pop_text_context(ctx);
        draw_end();
        /* SC3_DLINE_DIR: the line *as the player reads it* - taken here, because
         * the band is restored at the end of the line (`save`), so a dump there
         * has no text in it at all.  This is the frame the "the second ICOM reply
         * is black" report is about. */
        {
            const char *dl_dir = getenv("SC3_DLINE_DIR");

            if (dl_dir != NULL && *dl_dir != '\0' && screen_surface.pixels != NULL) {
                static int text_no;
                char tpath[512];
                FILE *tf;

                snprintf(tpath, sizeof(tpath), "%s\\text%03d.ppm", dl_dir, text_no++);
                tf = fopen(tpath, "wb");
                if (tf != NULL) {
                    int ty;

                    fprintf(tf, "P6\n640 480\n255\n");
                    for (ty = 0; ty < 480; ty++) {
                        const unsigned char *trow = get_pixel_addr(0, (short)ty);
                        int tx;

                        for (tx = 0; tx < 640 && trow != NULL; tx++) {
                            int ti = trow[tx];
                            unsigned char trgb[3];

                            trgb[0] = sc3_pal_to8(palette_lut[ti * 3]);
                            trgb[1] = sc3_pal_to8(palette_lut[ti * 3 + 1]);
                            trgb[2] = sc3_pal_to8(palette_lut[ti * 3 + 2]);
                            fwrite(trgb, 1, 3, tf);
                        }
                    }
                    fclose(tf);
                }
                /* the same frame as indices (PGM), because "the text is black"
                 * may be the *index* (0x00 instead of 0xFE) or the palette entry
                 */
                snprintf(tpath, sizeof(tpath), "%s\\textidx%03d.pgm", dl_dir, text_no - 1);
                tf = fopen(tpath, "wb");
                if (tf != NULL) {
                    int ty;

                    fprintf(tf, "P5\n640 480\n255\n");
                    for (ty = 0; ty < 480; ty++) {
                        const unsigned char *trow = get_pixel_addr(0, (short)ty);

                        if (trow != NULL)
                            fwrite(trow, 1, 640, tf);
                    }
                    fclose(tf);
                }
            }
        }
    }
    voice = dialog_voice_id(node, 0);
    if (voice_enabled() && dialog_voice_enabled && voice > -1 && voice_record_field(voice) > 0) {
        /* ../src/dlgeng.c:255-278: the line is *spoken* - the voice stream is
         * refilled by hand, one refill per frame of the head's **speech**
         * clips (variant 1), so the mouth runs with the line; a key skips the
         * rest of it.  The port used to have `voice_play_blocking` here alone:
         * the voice branch had never run (dialog_voice_enabled was 0), so the
         * head stood still while the line played. */
        if (!poll_event()) {
            if (dialog_is_interactive() && dialog_clip_enabled) {
                int h;

                h = voice_play(voice);
                clip = dialog_clip_find((signed char)dialog_race_char, dialog_portrait_key,
                                        dialog_portrait_key, 1, 0);
                set_viewport(dialog_viewport_x, dialog_viewport_y);
                if (clip != -1)
                    dialog_clip_open(dialog_clip_table[clip].clip);
                /* The port's own cap, not the original's: the original's loop ends
                 * on the sample's status, but a headless run has no card to clear
                 * it, and `voice_stream_refill` now keeps saying "fine" while what
                 * is queued plays (as `../src/vstream.c` does) - so without a cap
                 * a line would never end.  4000 refills is 4000 x 200 ms. */
                {
                    int refills = 0;

                    do {
                        if (clip == -1 || !dialog_clip_frame()) {
                            clip = dialog_clip_find((signed char)dialog_race_char,
                                                    dialog_portrait_key, dialog_portrait_key, 1, 0);
                            if (clip != -1) {
                                dialog_clip_open(dialog_clip_table[clip].clip);
                                dialog_clip_frame();
                            }
                        }
                    } while (h != 0 && ++refills < 4000 && voice_stream_refill(h)
                             && (AIL_sample_status(h) & 4) && !poll_event());
                }
                dialog_draw_portrait(dialog_portrait_index((signed char)dialog_race_char,
                                                           dialog_portrait_key));
                voice_stop(h);
                dialog_clip_close();
            } else {
                voice_play_blocking(voice, 0);
            }
        }
    } else {
        set_timer(line != NULL ? (int)strlen(line) * 45 + 2500 : 2500);
        if (dialog_is_interactive() && dialog_clip_enabled) {
            /* the idle clips need the VQA player; dialog_clip_play stands in */
            int waiting = 1;
            int start = get_ticks();

            do {
                if (get_ticks() - start > 2500) {
                    clip = dialog_clip_find((signed char)dialog_race_char, dialog_portrait_key,
                                            dialog_portrait_key, 0, 0);
                    if (clip == -1) {
                        waiting = 0;
                    } else {
                        set_viewport(dialog_viewport_x, dialog_viewport_y);
                        if (!dialog_clip_play(dialog_clip_table[clip].clip))
                            waiting = 0;
                        else if (line != NULL && line[0] == 0)
                            waiting = 0;
                        dialog_draw_portrait(
                            dialog_portrait_index((signed char)dialog_race_char,
                                                  dialog_portrait_key));
                        start = get_ticks();
                    }
                }
            } while (waiting && !poll_event());
        }
        while (!timer_expired() && !poll_event())
            ;
    }
    poll_input_event();
    mouse_wait_release();
    if (save.used) {
        set_draw_origin(0, 0);
        draw_sprite(&save);
        sprite_free(&save);
    }
    set_cursor_arrow();
    /* SC3_PAL_TRACE=<file>: what the twelve UI entries (0xFC..0xFF, the line's
     * colours) and the screen's low range hold after every line - the reported
     * "the second ICOM reply is black" and "the palette is wrong after a
     * conversation" are both visible in this one line per reply */
    {
        const char *pal_dump = getenv("SC3_PAL_TRACE");

        if (pal_dump != NULL && *pal_dump != '\0') {
            FILE *t = fopen(pal_dump, "a");

            if (t != NULL) {
                int k, low = 0;

                for (k = 0; k < 0x2F4; k++)
                    low += palette_lut[k];
                fprintf(t, "line node %u picture 0x%08X: 0xFC..0xFF =", (unsigned)node,
                        (unsigned)dialog_picture);
                for (k = 0; k < 12; k++)
                    fprintf(t, " %02X", palette_lut[0x2F4 + k]);
                fprintf(t, "   low sum %d  pushed %d  iface %d/%d\n", low, (int)dialog_pushed,
                        (int)interface_is_running(), interface_depth_get());
                fclose(t);
            }
        }
    }
    /* SC3_DLINE_DIR=<dir>: the screen as it stands after this line, one PPM per
     * line (`line000.ppm`, `line001.ppm`, вЂ¦) through the palette the game would
     * present.  This is the only way to see *which* reply of a conversation shows
     * its text in the wrong colours: the whole walk runs in one go, so a single
     * dump can only ever be the last one. */
    {
        const char *dir = getenv("SC3_DLINE_DIR");

        if (dir != NULL && *dir != '\0' && screen_surface.pixels != NULL) {
            static int line_no;
            char path[512];
            FILE *f;

            snprintf(path, sizeof(path), "%s\\line%03d.ppm", dir, line_no++);
            f = fopen(path, "wb");
            if (f != NULL) {
                int y;

                fprintf(f, "P6\n640 480\n255\n");
                for (y = 0; y < 480; y++) {
                    const unsigned char *row = get_pixel_addr(0, (short)y);
                    int x;

                    for (x = 0; x < 640 && row != NULL; x++) {
                        int i = row[x];
                        unsigned char rgb[3];

                        rgb[0] = sc3_pal_to8(palette_lut[i * 3]);
                        rgb[1] = sc3_pal_to8(palette_lut[i * 3 + 1]);
                        rgb[2] = sc3_pal_to8(palette_lut[i * 3 + 2]);
                        fwrite(rgb, 1, 3, f);
                    }
                }
                fclose(f);
            }
        }
    }
}

/* --- ../src/dlgeng.c: starting a conversation ---------------------------- */
/* The body of a conversation; `race_dialog_start` (at the end of this file) wraps
 * it, counts the calls and starts the queued post-battle comment on the way out. */
static void race_dialog_start_body(signed char race, unsigned short node)
{
    char text_only;
    short slot;
    char pushed;                        /* this call's own push                 */
    char pushed_before;                 /* what the caller had                  */

    pushed = 0;
    pushed_before = dialog_pushed;
    if (race == (signed char)0x15)
        race = 0x14;
    dialog_fight = 0;
    dialog_game_over = 0;
    dialog_race_char = race;
    slot = dialog_race_slot(race);
    if (slot == -1)
        return;
    if (node == DIALOG_END && race_dialog_table[slot].topic)
        node = race_dialog_table[slot].topic();
    if (node == DIALOG_END)
        return;
    /* `../src/dlgeng.c:72`: a conversation is a *view pushed over the screen*.
     * The port had neither this call nor the `interface_pop()` at the end, so the
     * dialogue ran over a live interface: the clock kept running, the screen
     * under it was never frozen, and - the part a player sees - nothing
     * re-entered the previous screen when the conversation ended.  `interface_pop`
     * is what sends that screen its ENTER_VIEW, and every screen's open is where
     * it reads *its own* palette (`system_view_open` ->
     * `read_picture_header(0x1910000)`, `colony_view_open` -> the colony's
     * record, `orbit_view_open` -> its own).  Without it the screen kept the
     * dialogue's palette and the dialogue's leftovers.
     *
     * PORT-ONLY guard: only a *running* interface can pump the pair.  The self
     * test drives conversations without one (`test_story` walks the prologue with
     * no loop), and there the push would freeze a screen nobody re-enters - that
     * hung the test.  Both calls are guarded together, so `depth` stays balanced. */
    /* PORT-ONLY, and it is the two locals above that make it work when conversations
     * nest: a won battle in the campaign starts ICOM's comment
     * (`event_battle_challenge`, game_story.c:686) *from inside* the conversation
     * that fought.  The flag alone could not remember that: the inner call cleared
     * it, so the outer one skipped its pop and the interface stayed pushed for ever
     * (`depth == 1`, mode 0, the clock paused - no screen came back).  Now each call
     * pushes if an interface is running and pops exactly that push, restoring the
     * flag the caller had. */
    pushed = (char)interface_is_running();
    dialog_pushed = pushed;
    if (pushed)
        interface_push();
    race_set_flag(race, 1, 1);
    race_set_flag(race, 0x40, 1);
    if (dialog_current_node != NULL)
        *dialog_current_node = node;
    if (race == (signed char)11 && node != 0xD2Bu && node != 0xD00u && dialog_race_node != NULL)
        *dialog_race_node = node;
    dialog_portrait_key = choice_get_portrait(node);
    if (dialog_portrait_key == 0)
        dialog_portrait_key = race_get_dialog_node(race);
    text_only = dialog_text_only;
    if (dialog_nested) {
        if (dialog_nested_fullscreen) {
            dialog_text_rect_x1 = 3;
            dialog_text_rect_y1 = 0xB4;
            dialog_text_rect_x2 = 0x255;
            dialog_text_rect_y2 = 0xE7;
        } else {
            dialog_text_rect_x1 = 3;
            dialog_text_rect_y1 = 0x78;
            dialog_text_rect_x2 = 0x255;
            dialog_text_rect_y2 = 0x118;
        }
        dialog_list_rect[0] = dialog_text_rect_x1;
        dialog_list_rect[1] = dialog_text_rect_y1;
        dialog_list_rect[2] = dialog_text_rect_x2;
        dialog_list_rect[3] = dialog_text_rect_y2;
        dialog_viewport_x = 0;
        dialog_viewport_y = 0;
        dialog_text_font = 1;
        dialog_picture = 0;
        dialog_text_only = 1;
        /* ../src/dlgeng.c:110-111: a dotted (nested) conversation is drawn over
         * whatever was on the screen, so the palette has to come back to the
         * dialogue's own before the first line - and the four entries at
         * 0x2F4..0x2F7 are the ones a clip's 0xF8-entry palette would have
         * taken. */
        dialog_palette_restore();
        set_palette_range(&palette_lut[0x2F4], 0xFC, 0xFF);
        play_sfx(0xF16, 1, 0);
    } else {
        if (race == (signed char)11) {
            dialog_text_rect_x1 = 10;
            dialog_text_rect_y1 = 0x28;
            dialog_text_rect_x2 = 0x190;
            dialog_text_rect_y2 = 0x190;
            dialog_list_rect[0] = 10;
            dialog_list_rect[1] = 0x28;
            dialog_list_rect[2] = 0x190;
            dialog_list_rect[3] = 0x190;
            dialog_viewport_x = 0x1AC;
            dialog_viewport_y = 0x108;
            dialog_text_font = 1;
            dialog_picture = 0x3200001;
            dialog_text_only = 1;
            play_sfx(0xF16, 1, 0);
        } else {
            dialog_text_rect_x1 = 10;
            dialog_text_rect_y1 = 0x172;
            dialog_text_rect_x2 = 0x276;
            dialog_text_rect_y2 = 0x1D6;
            dialog_list_rect[0] = 10;
            dialog_list_rect[1] = 0x172;
            dialog_list_rect[2] = 0x276;
            dialog_list_rect[3] = 0x1D6;
            dialog_viewport_x = 0x64;
            dialog_viewport_y = 0x2F;
            dialog_text_font = 1;
            dialog_picture = 0x3200000;
            if (node >= 0x47Bu && node <= 0x557u)
                play_sfx(0xF15, 1, 0);
            else
                play_sfx(0xF17, 1, 0);
        }
        /* ../src: the status bar refresh, then the picture and the portrait,
         * the viewport and the music of the slot */
        sub_013cb0();
        dialog_redraw();
        set_viewport(dialog_viewport_x, dialog_viewport_y);
        music_stop(-2);
        if (race_dialog_table[slot].music != -1)
            music_play_with_trigger((short)race_dialog_table[slot].music, 0);
    }
    if (race_dialog_table[slot].run)
        race_dialog_table[slot].run(node);
    dialog_text_only = text_only;
    set_cursor_arrow();
    race_set_dialog_node(race, dialog_portrait_key);
    set_draw_origin(0, 0);
    if (dialog_game_over && dialog_game_over_reason != NULL) {
        game_over_show(*dialog_game_over_reason);
    } else if (dialog_fight && encounter_is_active()) {
        if (!encounter_run_melee(0, encounter_get_fleet())) {
            game_over_show(6);
        } else if (!encounter_get_flag()) {
            if (dialog_challenge_flag != NULL && *dialog_challenge_flag)
                *dialog_challenge_flag = 0;
            else
                event_battle_challenge(race);
        }
    }
    encounter_clear();
    restore_loaded_view();
    /* `../src/dlgeng.c:174`: and the screen comes back - the pending mode is
     * re-entered, which redraws it whole and re-reads its palette.
     *
     * PORT-ONLY, and it is what broke a won battle in the campaign: **a
     * conversation can start another one from inside itself.**  After a victory
     * this very function calls `event_battle_challenge(race)`, which runs ICOM's
     * comment with a `race_dialog_start` of its own (`game_story.c:686`); that inner
     * call overwrote the single `dialog_pushed` flag, pushed the interface (a second
     * time) and popped it - and when the *outer* conversation ended, the flag was 0,
     * so its pop never happened: the interface stayed `depth == 1` with the mode at 0
     * and the clock paused, i.e. no screen for ever, and every later push/pop was one
     * step out of step.  The flag is remembered per call now, so each conversation
     * pops exactly the push it made (the interface's own depth counter nests
     * correctly: only the outermost push leaves the view). */
    /* `if (pushed)` - *this* call's push, not the flag's current value (see the
     * entry: a nested conversation has its own `pushed`), and the flag goes back to
     * what the caller had. */
    if (pushed)
        interface_pop();
    dialog_pushed = pushed_before;
    /* The queued post-battle comment is *not* started here: this is still one
     * frame of a conversation (the caller's, if the fight came from a nested one),
     * and `race_dialog_start`'s wrapper is what knows whether it is the outermost
     * one.  See the wrapper at the end of this file. */
}

/* --- the conversation's entry point --------------------------------------
 *
 * `../src/dlgeng.c:72`/`:174` push and pop the interface around one conversation;
 * the port adds two things on top, both PORT-ONLY and both about the same defect:
 *
 * 1. **the call is counted** (`dialog_call_depth`, see `dialog_is_running`), so
 *    "is a conversation running" has an answer during the tail as well as during
 *    the walk;
 * 2. **the queued post-battle comment is started here**, after the body returned
 *    and the interface stack is back where the caller left it - never inside
 *    another conversation's frame.  A won campaign fight queues it
 *    (`event_battle_challenge` -> `dialog_challenge_defer`); the player hears ICOM
 *    right after the fight, one conversation later, and nothing nests.
 */
void race_dialog_start(signed char race, unsigned short node)
{
    signed char deferred_race;
    char nested;

    game_log("conversation: race %d, node 0x%X (depth %d)", (int)race, (unsigned)node,
             dialog_call_depth + 1);
    dialog_call_depth++;
    race_dialog_start_body(race, node);
    dialog_call_depth--;
    game_crumb("conversation of race %d ended", (int)race);
    if (dialog_call_depth != 0 || !dialog_challenge_pending())
        return;
    if (!dialog_challenge_take(&deferred_race))
        return;
    /* a nested conversation (an artifact's verb, `dialog_run_nested`) that fought
     * would otherwise start the comment in the nested layout: the comment is a
     * conversation of its own, with its own picture and head */
    nested = dialog_nested;
    dialog_nested = 0;
    event_battle_challenge(deferred_race);
    dialog_nested = nested;
}

