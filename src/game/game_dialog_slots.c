/* The per-race dialogue slots, portable: ../src/dlg00.c and the ones that follow.
 *
 * A slot is the *content* of a race's conversation: `topic()` is where the
 * dialogue starts, `run(node)` builds the state (which answers are selected) and
 * then walks the tree, and the dialog tables' node and list records name the
 * slot's small callback functions by index.
 *
 * `race_dialog_table` and the two callback tables in the data object hold **code
 * pointers of the original**, so the port cannot use them: it binds what it has
 * ported by *matching the original address* the reconstruction gives each
 * function against the tables (`dialog_slots_bind_callbacks`), and everything it
 * has not ported stays a counting stand-in in game_hooks.c.
 *
 * Ported so far: slot 0 (race 0, ../src/dlg00.c, 0x57FF0-0x58378) - its `topic`,
 * its state builder and all ten of its callbacks.
 */
#include "game_dialog.h"
#include "game_artverbs.h"

#include <string.h>       /* strcpy/strcat: the slots build their lines in buffers */
#include "game_encounter.h"
#include "game_hooks.h"
#include "game_colony.h"
#include "game_fleet.h"
#include "game_objects.h"
#include "game_story.h"   /* the story functions the slots schedule */
#include "game_queue.h"
#include "game_world.h"

static const sc3_data *slot_data;
static unsigned char *dat_0b488d;      /* story flags the slots set and read */
static unsigned char *dat_0b488e;
static unsigned char *dat_0b4896;
static unsigned char *dat_0b4898;
static unsigned char *dat_0b48c8;

/* The three callback tables of the image and how far each one reaches.  The
 * ends are the next known structure of the image (the item flags at 0x0D3336,
 * the list table at 0x0D844C) and the counter of the dynamic handlers at
 * 0x0CB454.  The dynamic table has *holes* (zero entries), so a zero is skipped
 * rather than ending the scan - the first version of this got that wrong and
 * left two of slot 17's handlers unbound. */
#define SC3_DIALOG_NODE_CALLBACK_VA   0x0D2F6Cu   /* element 0 is the count */
#define SC3_DIALOG_NODE_CALLBACKS     242u
#define SC3_DIALOG_LIST_CALLBACK_VA   0x0D7D88u   /* element 0 is the count */
#define SC3_DIALOG_LIST_CALLBACKS     433u
#define SC3_DIALOG_DYN_TABLE_VA       0x0CA9E8u
#define SC3_DIALOG_DYN_COUNT          667u
#define SC3_DIALOG_DYN_TEXT_VA       0x0CA9C0u   /* the computed texts (5 nodes, 76 answers) */
#define SC3_DIALOG_CALLBACKS_MAX      667   /* the longest of the four tables */

static void (*node_callback[SC3_DIALOG_CALLBACKS_MAX])(unsigned short node);
static void (*list_callback[SC3_DIALOG_CALLBACKS_MAX])(unsigned short list, unsigned short item);
static unsigned short (*dyn_node[SC3_DIALOG_CALLBACKS_MAX])(void);
static unsigned char *(*dyn_text[SC3_DIALOG_CALLBACKS_MAX])(void);
static int slots_bound;
static int slots_unbound;

int dialog_slot_node_run(int index, unsigned short node)
{
    if (index < 0 || index >= SC3_DIALOG_CALLBACKS_MAX || node_callback[index] == NULL)
        return 0;
    slots_bound++;
    node_callback[index](node);
    return 1;
}

int dialog_slot_list_run(int index, unsigned short list, unsigned short item)
{
    if (index < 0 || index >= SC3_DIALOG_CALLBACKS_MAX || list_callback[index] == NULL)
        return 0;
    slots_bound++;
    list_callback[index](list, item);
    return 1;
}

int dialog_slots_run_count(void)
{
    return slots_bound;
}

int dialog_slots_unbound_count(void)
{
    return slots_unbound;
}

/* --- ../src/dlg00.c: race 0 ------------------------------------------------- */
#define SLOT00_TOPIC  0x84u

/* The stand-in for a story function this slot schedules and the port has not
 * ported (../src/story*.c). */
int sub_011ee0(void);

unsigned short dialog_slot00_topic(void)
{
    return SLOT00_TOPIC;
}

/* sub_058170: an answer of a list was taken. */
static void slot00_sub170(unsigned short list, unsigned short item)
{
    switch (item) {
    case 0:
        choice_set_selected(list, 2, 1);
        break;
    case 2:
        choice_set_selected(list, 7, 1);
        break;
    case 1:
        choice_set_selected(list, 3, 1);
        break;
    case 3:
        choice_set_selected(list, 6, 1);
        break;
    case 4:
        choice_set_selected(list, 5, 1);
        break;
    }
    if (choice_is_asked(list, 7) && choice_is_asked(list, 6) && choice_is_asked(list, 5)
            && !choice_is_asked(list, 8))
        choice_set_selected(list, 8, 1);
    if (item != (unsigned short)9)
        choice_set_selected(list, item, 0);
}

/* sub_058250 */
static void slot00_sub250(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)2) {
        choice_set_selected(list, 3, 1);
        choice_set_selected(list, item, 0);
    }
}

/* sub_058290: the planet is visited and the story continues on the next day. */
static void slot00_sub290(unsigned short node)
{
    (void)node;
    system_set_flag(0x5A, 1, 0);
    system_mark_visited(0x5A);
    planet_mark_explored(0x2BE);
    queue_schedule_event(sub_011ee0, 0);
}

/* sub_0582d0 */
static void slot00_sub2d0(unsigned short node)
{
    (void)node;
}

/* sub_0582e0 */
static void slot00_sub2e0(unsigned short node)
{
    (void)node;
    if (dat_0b4896 != NULL)
        *dat_0b4896 = 1;
}

/* sub_0582f0 */
static void slot00_sub2f0(unsigned short list, unsigned short item)
{
    switch (item) {
    case 3:
        choice_set_selected(list, 4, 1);
        break;
    case 4:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 5, 1);
        break;
    }
}

/* sub_058340 */
static void slot00_sub340(unsigned short node)
{
    (void)node;
    if (dat_0b488e != NULL)
        *dat_0b488e = 1;
}

/* sub_058350: the reason the game ends */
static void slot00_sub350(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 5;
}

/* sub_058360 */
static void slot00_sub360(unsigned short node)
{
    (void)node;
    if (dat_0b488d != NULL)
        *dat_0b488d = 1;
}

/* sub_058370 */
static void slot00_sub370(unsigned short node)
{
    (void)node;
    if (dat_0b4898 != NULL)
        *dat_0b4898 = 1;
}

/* sub_058000: which answers this race may offer. */
static void dialog_slot00_build(void)
{
    choice_set_selected(0x800E, 0, (char)!race_test_flag(6, 1));
    choice_set_selected(0x800E, 1, (char)(race_test_flag(6, 1) || (dat_0b48c8 && *dat_0b48c8)));
    choice_set_selected(0x800E, 2, (char)(race_test_flag(6, 1) || (dat_0b48c8 && *dat_0b48c8)));
    choice_set_selected(0x800E, 3, (char)(dat_0b48c8 && *dat_0b48c8));
    choice_set_selected(0x8014, 2, (char)!object_test_flag(0x4D, 4));
    choice_set_selected(0x8016, 4, (char)(dat_0b4896 && *dat_0b4896));
    choice_set_selected(0x801F, 0, (char)!(dat_0b488e && *dat_0b488e));
    choice_set_selected(0x801F, 0, (char)(dat_0b488e && *dat_0b488e));
    choice_set_selected(0x8001, 9, (char)system_test_flag(0x5A, 4));
}

void dialog_slot00_run(unsigned short node)
{
    dialog_slot00_build();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot00_topic() : node);
}

/* --- binding ---------------------------------------------------------------- */
/* The original address of every function of slot 0 that the port has ported,
 * from ../src/dlg00.c (0x57FF0-0x58378).  The callback tables of the image hold
 * these addresses, which is how the port finds the index each one is named by. */
static const struct slot_callback {
    unsigned int address;
    int kind;                       /* 0 = node callback, 1 = list callback */
    void *fn;
} slot0_callbacks[] = {
    { 0x058170u, 1, (void *)slot00_sub170 },
    { 0x058250u, 1, (void *)slot00_sub250 },
    { 0x058290u, 0, (void *)slot00_sub290 },
    { 0x0582d0u, 1, (void *)slot00_sub2d0 },   /* the image has it in the LIST table */
    { 0x0582e0u, 0, (void *)slot00_sub2e0 },
    { 0x0582f0u, 1, (void *)slot00_sub2f0 },
    { 0x058340u, 0, (void *)slot00_sub340 },
    { 0x058350u, 0, (void *)slot00_sub350 },
    { 0x058360u, 0, (void *)slot00_sub360 },
    { 0x058370u, 0, (void *)slot00_sub370 },
};



/* --- ../src/dlg01.c: race 1 (0x58380-0x585F0) ------------------------------- */
static unsigned char *dat_0b4880;
static unsigned char *dat_0b4891;
static unsigned char *dat_0b489a;
static unsigned char *dat_0b489b;
static unsigned char *dat_0b48ab;
static unsigned char *dat_0b48ac;
static int *dat_0b4930;

int sub_0128c0(void);           /* a story function the slot schedules */

unsigned short dialog_slot01_topic(void)
{
    unsigned short node = 0xFFFFu;

    if (!planet_test_flag(0x1FD, 0x2000)) {
        if (orbit_planet_ptr() != NULL && *orbit_planet_ptr() == (short)0x1FD) {
            planet_set_flag(*orbit_planet_ptr(), 0x2000, 1);
            node = 0x88;
        } else {
            node = 0x87;
        }
    } else if (encounter_is_none()) {
        if (dat_0b489a && *dat_0b489a && !(dat_0b489b && *dat_0b489b))
            node = 0xD2D;
        else if (race_get_class(1))
            node = 0xB4;
        else if (dat_0b4880 && *dat_0b4880)
            node = 0x8F;
        else if (system_test_flag(0x5E, 4))
            node = 0x8D;
        else if (dat_0b4930 && *dat_0b4930)
            node = 0x8C;
        else
            node = 0x8B;
    }
    return node;
}

static void dialog_slot01_choices(void)
{
    choice_set_selected(0x8036, 4, (char)(dat_0b488d && *dat_0b488d));
    choice_set_selected(0x8036, 5, (char)(dat_0b48ac && *dat_0b48ac));
    choice_set_selected(0x8036, 6, (char)(object_is_absent(0x5E) && !race_get_class(1)));
    choice_set_selected(0x803D, 2, (char)(dat_0b48ab && *dat_0b48ab));
    choice_set_selected(0x803D, 3, (char)(dat_0b48ac && *dat_0b48ac));
    choice_set_selected(0x803D, 4, (char)(dat_0b48ab && *dat_0b48ab));
    choice_set_selected(0x803D, 5, (char)(dat_0b48ab && *dat_0b48ab));
    choice_set_selected(0x803D, 6, (char)(dat_0b48ab && *dat_0b48ab));
}

void dialog_slot01_run(unsigned short node)
{
    dialog_slot01_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot01_topic() : node);
}

/* sub_058570 вЂ¦ sub_0585E0 */
static void slot01_sub570(unsigned short node)
{
    (void)node;
    race_set_class(1, 1);
}

static void slot01_sub580(unsigned short node)
{
    (void)node;
    race_set_class(1, 0);
}

static void slot01_sub590(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_0128c0, 1);
    system_set_flag(0x83, 1, 0);
    system_mark_visited(0x83);
}

static void slot01_sub5c0(unsigned short node)
{
    (void)node;
    race_set_met(1);
}

static void slot01_sub5d0(unsigned short node)
{
    (void)node;
    if (dat_0b4891 != NULL)
        *dat_0b4891 = 1;
}

static void slot01_sub5e0(unsigned short node)
{
    (void)node;
    planet_mark_explored(0x1FD);
}

static const struct slot_callback slot1_callbacks[] = {
    { 0x058570u, 0, (void *)slot01_sub570 },
    { 0x058580u, 0, (void *)slot01_sub580 },
    { 0x058590u, 0, (void *)slot01_sub590 },
    { 0x0585c0u, 0, (void *)slot01_sub5c0 },
    { 0x0585d0u, 0, (void *)slot01_sub5d0 },
    { 0x0585e0u, 0, (void *)slot01_sub5e0 },
};

/* --- ../src/dlg12.c: race 12 (0x5BD40-0x5BDF3) ------------------------------ */
static unsigned *dat_0b48d4;   /* the topic counter */
static unsigned char *dat_0b4920;

unsigned short dialog_slot12_topic(void)
{
    unsigned n = 0;

    if (dat_0b48d4 != NULL) {
        n = *dat_0b48d4;
        *dat_0b48d4 = n + 1;
    }
    switch (n) {
    case 0:
        return 0x558;
    case 1:
        return 0x55B;
    default:
        return 0x55E;
    }
}

static void dialog_slot12_choices(void)
{
    choice_set_selected(0x8278, 6, (char)(dat_0b4920 && *dat_0b4920));
    choice_set_selected(0x8278, 7,
                        (char)(race_test_flag(12, 1) && race_get_class(12) == (char)2));
}

void dialog_slot12_run(unsigned short node)
{
    dialog_slot12_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot12_topic() : node);
}

/* --- binding of a slot ------------------------------------------------------
 * The kind of callback (node, list, dynamic handler or computed text) is not
 * guessed: the address is looked up in the four tables of the image, which are
 * the authority.  One function can sit at several indexes - the dialogue's "end"
 * sentinel `dialog_end` is entry 11, 12, 389 and 618 of the dynamic table - so
 * every match is registered. */
static int register_all(const sc3_data *data, unsigned int table_va, unsigned int count,
                        unsigned int address, void *fn)
{
    unsigned i;
    const uint32_t *p;
    int hits = 0;

    for (i = 0; i < count; i++) {
        p = (const uint32_t *)sc3_data_at_n(data, table_va + i * 4, 4);
        if (p == NULL || *p != address)
            continue;
        if (table_va == SC3_DIALOG_NODE_CALLBACK_VA) {
            node_callback[i] = (void (*)(unsigned short))fn;
        } else if (table_va == SC3_DIALOG_LIST_CALLBACK_VA) {
            list_callback[i] = (void (*)(unsigned short, unsigned short))fn;
        } else if (table_va == SC3_DIALOG_DYN_TABLE_VA) {
            dyn_node[i] = (unsigned short (*)(void))fn;
        } else {
            dyn_text[i] = (unsigned char *(*)(void))fn;
        }
        slots_bound++;
        hits++;
    }
    return hits;
}

static void bind_function(const sc3_data *data, unsigned int address, void *fn)
{
    int hits = 0;

    hits += register_all(data, SC3_DIALOG_NODE_CALLBACK_VA, SC3_DIALOG_NODE_CALLBACKS, address,
                         fn);
    hits += register_all(data, SC3_DIALOG_LIST_CALLBACK_VA, SC3_DIALOG_LIST_CALLBACKS, address,
                         fn);
    hits += register_all(data, SC3_DIALOG_DYN_TABLE_VA, SC3_DIALOG_DYN_COUNT, address, fn);
    hits += register_all(data, SC3_DIALOG_DYN_TEXT_VA, SC3_DIALOG_DYN_COUNT, address, fn);
    if (hits == 0) {
        fprintf(stderr, "UNBOUND 0x%X\n", address);
        slots_unbound++;
    }
}


static int bind_slot_table(const sc3_data *data, const struct slot_callback *table, int count)
{
    int i;
    int before = slots_unbound;

    for (i = 0; i < count; i++)
        bind_function(data, table[i].address, table[i].fn);
    return slots_unbound - before;   /* how many did not match */
}
/* --- ../src/dlg09.c: race 9 (0x5A060-0x5A130) ------------------------------- */

unsigned short dialog_slot09_topic(void)
{
    unsigned short node = 0xFFFFu;

    if (!race_test_flag(9, 8)) {
        race_set_flag(9, 8, 1);
        node = 0x42D;
    }
    return node;
}

void dialog_slot09_run(unsigned short node)
{
    dialog_run_tree(node == 0xFFFFu ? dialog_slot09_topic() : node);
}

/* sub_05A0D0: the answer is taken off the list. */
static void slot09_sub0d0(unsigned short list, unsigned short item)
{
    choice_set_selected(list, item, 0);
}

/* sub_05A0F0: the story continues on the next day. */
static void slot09_sub0f0(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_010bc0, 1);
}

/* dialog_slot09_set_met */
void dialog_slot09_set_met(void)
{
    race_set_met(9);
}

/* sub_05A120: the reason the game ends */
static void slot09_sub120(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0x15;
}

static const struct slot_callback slot9_callbacks[] = {
    /* `dialog_slot09_set_met` is 0x5A110 (`../src/dlg09.c:38`, `names.csv`), not
     * 0x5A050: that address is `../src/dlg08.c:214 sub_05a050`, which
     * `slot08_sub050` already implements.  Binding it here too made the entry
     * depend on which table was bound last (slot 8 is, so the right body won and
     * the mistake stayed hidden); 0x5A110 has no caller in the image, so nothing
     * needs binding for the setter. */
    { 0x05a0d0u, 0, (void *)slot09_sub0d0 },
    { 0x05a0f0u, 0, (void *)slot09_sub0f0 },
    { 0x05a120u, 0, (void *)slot09_sub120 },
};

/* --- story flags and counters of the image, by address ----------------------
 * The slots read and write a few dozen story bytes by absolute address in the
 * original.  This cache turns `*dat_0b4880` into `*byte_at(0x0B4880)`, so a
 * ported slot needs no per-slot statics. */
static unsigned int  ptr_cache_va[96];
static void         *ptr_cache_p[96];
static int           ptr_cache_n;

static const sc3_data *slot_data_ptr;

static void *data_at(unsigned int va, unsigned size)
{
    int i;

    for (i = 0; i < ptr_cache_n; i++)
        if (ptr_cache_va[i] == va)
            return ptr_cache_p[i];
    if (ptr_cache_n < (int)(sizeof(ptr_cache_va) / sizeof(ptr_cache_va[0]))) {
        void *p = sc3_data_at_n(slot_data_ptr, va, size);

        if (p == NULL)
            return NULL;
        ptr_cache_va[ptr_cache_n] = va;
        ptr_cache_p[ptr_cache_n] = p;
        ptr_cache_n++;
        return p;
    }
    return sc3_data_at_n(slot_data_ptr, va, size);
}

static unsigned char *byte_at(unsigned int va)
{
    return (unsigned char *)data_at(va, 1);
}

static int *int_at(unsigned int va)
{
    return (int *)data_at(va, sizeof(int));
}

static short *short_at(unsigned int va)
{
    return (short *)data_at(va, sizeof(short));
}

/* --- the dynamic handlers (the table at 0x0CA9E8) ---------------------------
 * A transition at 0xC000+ is a little function that *returns* the node to go to
 * (`dat_0ca9e8[node - 0xC000]()`).  The port registers the ones it has ported by
 * their original address, like the callback tables. */


int dialog_slot_text_run(int index, unsigned char **text)
{
    if (index < 0 || index >= SC3_DIALOG_CALLBACKS_MAX || dyn_text[index] == NULL)
        return 0;
    slots_bound++;
    *text = dyn_text[index]();
    return 1;
}

int dialog_slot_dyn_run(int index, unsigned short *node)
{
    if (index < 0 || index >= SC3_DIALOG_CALLBACKS_MAX || dyn_node[index] == NULL)
        return 0;
    slots_bound++;
    *node = dyn_node[index]();
    return 1;
}

/* --- ../src/dlg17.c: race 17 (0x5DE40-0x5E040) ------------------------------ */
/* sub_05dea0: the next node depends on a story flag. */
static unsigned short slot17_sub0a0(void)
{
    return (unsigned short)((byte_at(0x0B492B) && *byte_at(0x0B492B)) ? 0x75D : 0x75E);
}

/* sub_05dfc0 */
static unsigned short slot17_subfc0(void)
{
    return (unsigned short)(quests_all_done() ? 0x6F1 : 0x6F3);
}

unsigned short dialog_slot17_topic(void)
{
    return 0x6D7;
}

static void dialog_slot17_choices(void)
{
    choice_set_selected(0x8339, 4, (char)(byte_at(0x0B488C) && *byte_at(0x0B488C)));
}

void dialog_slot17_run(unsigned short node)
{
    dialog_slot17_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot17_topic() : node);
}

/* sub_05dec0 */
static void slot17_sub0c0(unsigned short list, unsigned short item)
{
    switch (item) {
    case 0:
        choice_set_selected(list, 1, 1);
        choice_set_selected(list, item, 0);
        break;
    case 1:
        choice_set_selected(list, 3, 1);
        choice_set_selected(list, item, 0);
        break;
    }
}

/* sub_05df10: an answer enables the answer the voice map names */
static void slot17_subf10(unsigned short list, unsigned short item)
{
    const short *map = (const short *)data_at(0x0DBBA8u, 16 * 4);
    long i;

    for (i = 0; i < 16; i++) {
        if (map == NULL)
            break;
        if (map[i * 2] == (short)item) {
            choice_set_selected(list, item, 0);
            if (map[i * 2 + 1] != (short)-1)
                choice_set_selected(list, (unsigned short)map[i * 2 + 1], 1);
        }
    }
}

/* sub_05df70 and sub_05df90 */
static void slot17_subf70(unsigned short list, unsigned short item)
{
    if (list == 0)
        choice_set_selected(list, item, 0);
}

/* sub_05dfb0: the reason the game ends */
static void slot17_subfb0(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 2;
}

/* sub_05dfe0 */
static void slot17_subfe0(unsigned short node)
{
    (void)node;
    object_set_flag(0x58, 0x40, 1);
}

/* sub_05e000 */
static void slot17_sub000(unsigned short node)
{
    (void)node;
}

/* sub_05e010 */
static void slot17_sub010(unsigned short node)
{
    (void)node;
    object_consume(0x5D);
    race_set_flag(0x10, 1, 1);
}

/* sub_05e030 */
static void slot17_sub030(unsigned short node)
{
    (void)node;
    object_consume(0x5A);
}

static const struct slot_callback slot17_callbacks[] = {
    { 0x05dea0u, 2, (void *)slot17_sub0a0 },
    { 0x05dec0u, 1, (void *)slot17_sub0c0 },
    { 0x05df10u, 1, (void *)slot17_subf10 },
    { 0x05df70u, 1, (void *)slot17_subf70 },
    { 0x05df90u, 1, (void *)slot17_subf70 },
    { 0x05dfb0u, 0, (void *)slot17_subfb0 },
    { 0x05dfc0u, 2, (void *)slot17_subfc0 },
    { 0x05dfe0u, 0, (void *)slot17_subfe0 },
    { 0x05e000u, 0, (void *)slot17_sub000 },
    { 0x05e010u, 0, (void *)slot17_sub010 },
    { 0x05e030u, 0, (void *)slot17_sub030 },
};

/* --- ../src/dlg21.c: race 20 (0x5DC70-0x5DE40) ------------------------------ */
unsigned short dialog_slot21_topic(void)
{
    unsigned short node = 0xFFFFu;

    if (fleet_get_ship_race(encounter_get_fleet()) == (char)0x15) {
        if (!object_is_absent(0x53))
            node = 0x992;
    } else if (!race_test_flag(20, 8)) {
        node = 0x8E9;
        race_set_flag(20, 8, 1);
    } else if (fleet_get_ship_race(encounter_get_fleet()) == (char)0x14
               && short_at(0x0B4852) != NULL && *short_at(0x0B4852) == (short)0x3F0) {
        node = 0x9AE;
    } else if (encounter_is_active() && short_at(0x0B4850) != NULL
               && *short_at(0x0B4850) != (short)0x83) {
        node = 0x991;
    }
    return node;
}

static void dialog_slot21_choices(void)
{
    choice_set_selected(0x8422, 1, (char)(object_is_absent(0x5E) && !race_is_met(20)));
}

void dialog_slot21_run(unsigned short node)
{
    dialog_slot21_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot21_topic() : node);
}

/* sub_05dd90 */
static void slot21_subd90(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0xD;
    dialog_end_game_over();
}

/* sub_05dda0 */
static void slot21_subda0(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)6)
        choice_set_selected(list, item, 0);
}

/* sub_05ddc0 and sub_05ddf0 */
static void slot21_subdc0(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)1)
        choice_set_selected(list, item, 0);
}

/* sub_05dde0 */
static void slot21_subde0(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0xC;
}

/* sub_05de10 */
static void slot21_sube10(unsigned short node)
{
    (void)node;
    race_set_met(20);
}

/* sub_05de20 */
static void slot21_sube20(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4909) != NULL)
        *byte_at(0x0B4909) = 1;
}

/* sub_05de30 */
static void slot21_sube30(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4908) != NULL)
        *byte_at(0x0B4908) = 1;
}

static const struct slot_callback slot21_callbacks[] = {
    { 0x05dd90u, 0, (void *)slot21_subd90 },
    { 0x05dda0u, 1, (void *)slot21_subda0 },
    { 0x05ddc0u, 1, (void *)slot21_subdc0 },
    { 0x05dde0u, 0, (void *)slot21_subde0 },
    { 0x05ddf0u, 1, (void *)slot21_subdc0 },
    { 0x05de10u, 0, (void *)slot21_sube10 },
    { 0x05de20u, 0, (void *)slot21_sube20 },
    { 0x05de30u, 0, (void *)slot21_sube30 },
};

/* --- ../src/dlg23.c: race 23 (0x5E610-0x5E950) ------------------------------ */
unsigned short dialog_slot23_topic(void)
{
    unsigned short node = 0xFFFFu;

    if (race_get_class(23)) {
        node = 0xA80;
    } else if (!planet_test_flag(0x90, 0x2000)) {
        planet_mark_explored(0x90);
        if (short_at(0x0B4852) != NULL && *short_at(0x0B4852) == (short)0x90) {
            planet_set_flag(0x90, 0x2000, 1);
            node = 0xA3E;
        } else {
            node = 0xA3D;
        }
    } else if (encounter_is_none()) {
        if (race_test_flag(23, 2)) {
            race_set_flag(23, 2, 0);
            node = 0xA7C;
        } else if (int_at(0x0B4930) != NULL && *int_at(0x0B4930) && !choice_is_asked(0xA43, 0)) {
            node = 0xA43;
        } else if (race_test_flag(0, 1) && !choice_is_asked(0xA48, 0)) {
            node = 0xA48;
        } else {
            node = 0xA42;
        }
    }
    return node;
}

static void dialog_slot23_choices(void)
{
    choice_set_selected(0x8450, 3, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x8450, 4, (char)(byte_at(0x0B48F3) && *byte_at(0x0B48F3)));
    choice_set_selected(0x8450, 5, (char)(byte_at(0x0B491D) && *byte_at(0x0B491D)));
    choice_set_selected(0x8450, 6, (char)(byte_at(0x0B4892) && *byte_at(0x0B4892)));
    choice_set_selected(0x8450, 7,
                        (char)(byte_at(0x0B48CE) && *byte_at(0x0B48CE) && byte_at(0x0B4902)
                                   && *byte_at(0x0B4902) && !(byte_at(0x0B488C) && *byte_at(0x0B488C))
                                   && !choice_is_asked(0x8450, 7)));
    choice_set_selected(0x8450, 9, (char)(object_is_absent(0x5E) && !race_get_class(23)));
    choice_set_selected(0x8450, 8, (char)(object_is_absent(0x49) && !choice_is_asked(0x8450, 8)));
}

void dialog_slot23_run(unsigned short node)
{
    dialog_slot23_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot23_topic() : node);
}

/* sub_05e870 */
static void slot23_sub870(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0;
}

/* sub_05e880 */
static void slot23_sub880(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)1) {
        choice_set_selected(list, 2, 1);
        choice_set_selected(list, 3, 1);
    }
}

/* sub_05e8c0 and sub_05e8d0 */
static void slot23_sub8c0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4892) != NULL)
        *byte_at(0x0B4892) = 1;
}

static void slot23_sub8d0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4892) != NULL)
        *byte_at(0x0B4892) = 0;
}

/* sub_05e8e0 */
static void slot23_sub8e0(unsigned short node)
{
    (void)node;
    object_consume(0x4C);
}

/* sub_05e8f0 and sub_05e920 */
static void slot23_sub8f0(unsigned short node)
{
    (void)node;
    race_set_class(23, 1);
}

static void slot23_sub920(unsigned short node)
{
    (void)node;
    race_set_class(23, 0);
}

/* sub_05e910 */
static void slot23_sub910(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48C9) != NULL)
        *byte_at(0x0B48C9) = 1;
}

/* sub_05e930 */
static void slot23_sub930(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4899) != NULL)
        *byte_at(0x0B4899) = 1;
}

/* sub_05e940 */
static void slot23_sub940(unsigned short node)
{
    (void)node;
    race_set_met(23);
}

static const struct slot_callback slot23_callbacks[] = {
    { 0x05e870u, 0, (void *)slot23_sub870 },
    { 0x05e880u, 1, (void *)slot23_sub880 },
    { 0x05e8c0u, 0, (void *)slot23_sub8c0 },
    { 0x05e8d0u, 0, (void *)slot23_sub8d0 },
    { 0x05e8e0u, 0, (void *)slot23_sub8e0 },
    { 0x05e8f0u, 0, (void *)slot23_sub8f0 },
    { 0x05e910u, 0, (void *)slot23_sub910 },
    { 0x05e920u, 0, (void *)slot23_sub920 },
    { 0x05e930u, 0, (void *)slot23_sub930 },
    { 0x05e940u, 0, (void *)slot23_sub940 },
};

/* --- ../src/dlg20.c: race 19 (0x5D930-0x5DC70) ------------------------------ */
void sub_011960(void);         /* story functions the slots schedule */
int sub_0119a0(void);

/* sub_05dbb0: the first visit asks one of two nodes.  It is called directly by
 * the topic, not through a callback table, so it is not registered. */
static unsigned short slot20_subbb0(void)
{
    return (unsigned short)(choice_is_asked(0x895, 0) ? 0x896 : 0x895);
}

/* sub_05db80 */
static unsigned short slot20_subb80(void)
{
    return (unsigned short)(race_test_flag(19, 1) ? 0x89D : 0x89B);
}

/* sub_05dc50 */
static unsigned short slot20_subc50(void)
{
    return (unsigned short)(choice_is_asked(0x8DB, 0) ? 0x898 : 0x8DB);
}

unsigned short dialog_slot20_topic(void)
{
    unsigned short node = 0xFFFFu;
    int *state = int_at(0x0B48FC);

    if (state != NULL && *state != 0 && byte_at(0x0B4902) && !*byte_at(0x0B4902))
        *byte_at(0x0B4902) = 1;
    if (!planet_test_flag(0x7A, 0x2000)) {
        planet_mark_explored(0x7A);
        if (short_at(0x0B4852) != NULL && *short_at(0x0B4852) == (short)0x7A) {
            planet_set_flag(0x7A, 0x2000, 1);
            node = 0x87D;
        } else {
            node = 0x87C;
        }
    } else if (encounter_is_none()) {
        if (state != NULL && *state == 0) {
            node = slot20_subbb0();
        } else if (state != NULL && *state == 1 && byte_at(0x0B4900) && !*byte_at(0x0B4900)) {
            if (byte_at(0x0B4925) && !*byte_at(0x0B4925)) {
                sub_011960();
                queue_schedule_event(sub_0119a0, 1);
            }
            node = 0x8CB;
        } else if (byte_at(0x0B4900) && !*byte_at(0x0B4900)) {
            node = 0x8D8;
        } else if (object_is_absent(0x5E) && !race_is_met(19)) {
            node = 0x8E5;
        } else {
            node = 0x8DA;
        }
    }
    return node;
}

static void dialog_slot20_choices(void)
{
    choice_set_selected(0x83B4, 2, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x83B4, 3, (char)(byte_at(0x0B4896) && *byte_at(0x0B4896)
                                         && !choice_is_asked(0x83B4, 3)));
    choice_set_selected(0x83B4, 4,
                        (char)(object_is_absent(0x4D)
                                   && !object_test_flag(0x4D,
                                                        (unsigned short)(byte_at(0x0B4923)
                                                                             && *byte_at(0x0B4923)))));
    choice_set_selected(0x83C5, 1, (char)race_test_flag(6, 1));
    choice_set_selected(0x83C7, 1, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x83C7, 2, (char)!(byte_at(0x0B4903) && *byte_at(0x0B4903)));
    choice_set_selected(0x83C7, 3, (char)(byte_at(0x0B4903) && *byte_at(0x0B4903)));
}

void dialog_slot20_run(unsigned short node)
{
    dialog_slot20_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot20_topic() : node);
}

/* sub_05dbd0 */
static void slot20_subbd0(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)1)
        choice_set_selected(list, item, 0);
}

/* sub_05dbf0 */
static void slot20_subbf0(unsigned short node)
{
    (void)node;
    if (!(byte_at(0x0B4925) && *byte_at(0x0B4925)))
        sub_011960();
}

/* sub_05dc00 */
static void slot20_subc00(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4901) != NULL)
        *byte_at(0x0B4901) = 1;
}

/* sub_05dc10 */
static void slot20_subc10(unsigned short list, unsigned short item)
{
    if (item == 0)
        choice_set_selected(list, item, 0);
}

/* sub_05dc30 */
static void slot20_subc30(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4903) != NULL)
        *byte_at(0x0B4903) = 1;
}

/* sub_05dc40 */
static void slot20_subc40(unsigned short node)
{
    (void)node;
    race_set_met(19);
}

static const struct slot_callback slot20_callbacks[] = {
    { 0x05db80u, 2, (void *)slot20_subb80 },
    { 0x05dbd0u, 1, (void *)slot20_subbd0 },
    { 0x05dbf0u, 0, (void *)slot20_subbf0 },
    { 0x05dc00u, 0, (void *)slot20_subc00 },
    { 0x05dc10u, 1, (void *)slot20_subc10 },
    { 0x05dc30u, 0, (void *)slot20_subc30 },
    { 0x05dc40u, 0, (void *)slot20_subc40 },
    { 0x05dc50u, 2, (void *)slot20_subc50 },
};

/* --- ../src/dlg27.c: race 28 (0x5FDA0-0x601B0) ------------------------------ */
int sub_011e50(void);          /* story functions the slots schedule */
int sub_011f80(void);
int sub_0126e0(void);

unsigned short dialog_slot27_topic(void)
{
    if (!planet_test_flag(0x3D8, 0x2000)) {
        planet_set_flag(0x3D8, 0x2000, 1);
        return 0xC8D;
    }
    if (byte_at(0x0B494D) && *byte_at(0x0B494D))
        return 0xCB1;
    if (race_get_class(28)) {
        if (byte_at(0x0B494B) && *byte_at(0x0B494B))
            return 0xCF1;
        return 0xCEF;
    }
    if (byte_at(0x0B494B) && *byte_at(0x0B494B))
        return 0xCF1;
    return 0xCC1;
}

/* dialog_slot27_voice: the answer a node is voiced with, from the voice map. */
short dialog_slot27_voice(unsigned short node, unsigned short item)
{
    const short *map = (const short *)data_at(0x0DBC04u, 8 * 4);
    long i;

    for (i = 0; i < 8; i++) {
        if (map == NULL)
            break;
        if (map[i * 2] == (short)node)
            return map[i * 2 + 1];
    }
    return (short)choice_is_valid(node, item);
}

static void dialog_slot27_choices(void)
{
    choice_set_selected(0x855C, 0, (char)!(byte_at(0x0B4949) && *byte_at(0x0B4949)));
    choice_set_selected(0x855C, 2, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x855C, 1, 1);
    choice_set_selected(0x855C, 3,
                        (char)(byte_at(0x0B4949) && *byte_at(0x0B4949)
                                   && !(byte_at(0x0B4948) && *byte_at(0x0B4948))
                                   && !choice_is_asked(0x855C, 3)));
    choice_set_selected(0x855C, 4,
                        (char)(byte_at(0x0B4948) && *byte_at(0x0B4948)
                                   && !choice_is_asked(0x855C, 4)));
    choice_set_selected(0x855C, 5,
                        (char)(byte_at(0x0B494A) && *byte_at(0x0B494A)
                                   && !choice_is_asked(0x855C, 5)));
    choice_set_selected(0x855C, 6, (char)(byte_at(0x0B494E) && *byte_at(0x0B494E)));
    choice_set_selected(0x855C, 7,
                        (char)(choice_is_asked(0x521, 0) && !object_is_absent(0x65)
                                   && !object_test_flag(0x65, 4)));
    choice_set_selected(0x855C, 8, (char)(object_is_absent(0x5E) && !race_is_met(28)));
}

void dialog_slot27_run(unsigned short node)
{
    dialog_slot27_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot27_topic() : node);
}

/* sub_060030 */
static void slot27_sub030(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B494D) != NULL)
        *byte_at(0x0B494D) = 1;
}

/* sub_060040 */
static void slot27_sub040(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B494D) != NULL)
        *byte_at(0x0B494D) = 0;
    race_set_class(28, 0);
}

/* sub_060060 */
static void slot27_sub060(unsigned short node)
{
    (void)node;
    race_set_class(28, 1);
}

/* sub_060080 */
static void slot27_sub080(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)9)
        choice_set_selected(list, item, 0);
}

/* sub_0600a0 */
static void slot27_sub0a0(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_011e50, 1);
}

/* sub_0600c0 */
static void slot27_sub0c0(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)2) {
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 3, 1);
    }
}

/* sub_0600f0 */
static void slot27_sub0f0(unsigned short node)
{
    (void)node;
    object_consume(0x5F);
}

/* sub_060100 */
static void slot27_sub100(unsigned short node)
{
    (void)node;
    object_mark_used(0x57);
    object_mark_used(0x3C);
    queue_schedule_event(sub_011f80, 1);
}

/* sub_060130 */
static void slot27_sub130(unsigned short node)
{
    (void)node;
    object_set_flag(0x57, 0x40, 1);
    object_consume(0x57);
    object_consume(0x40);
}

/* sub_060160 */
static void slot27_sub160(unsigned short node)
{
    (void)node;
    object_consume(0x65);
}

/* sub_060170 */
static void slot27_sub170(unsigned short node)
{
    (void)node;
    system_mark_visited(0x7F);
}

/* sub_060180 */
static void slot27_sub180(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_0126e0, 3);
}

/* sub_0601a0 */
static void slot27_sub1a0(unsigned short node)
{
    (void)node;
    race_set_met(28);
}

static const struct slot_callback slot27_callbacks[] = {
    { 0x060030u, 0, (void *)slot27_sub030 },
    { 0x060040u, 0, (void *)slot27_sub040 },
    { 0x060060u, 0, (void *)slot27_sub060 },
    { 0x060080u, 1, (void *)slot27_sub080 },
    { 0x0600a0u, 0, (void *)slot27_sub0a0 },
    { 0x0600c0u, 1, (void *)slot27_sub0c0 },
    { 0x0600f0u, 0, (void *)slot27_sub0f0 },
    { 0x060100u, 0, (void *)slot27_sub100 },
    { 0x060130u, 0, (void *)slot27_sub130 },
    { 0x060160u, 0, (void *)slot27_sub160 },
    { 0x060170u, 0, (void *)slot27_sub170 },
    { 0x060180u, 0, (void *)slot27_sub180 },
    { 0x0601a0u, 0, (void *)slot27_sub1a0 },
};

/* --- ../src/dlg14.c: race 24 (0x5E950-0x5ECE0) ------------------------------ */
unsigned short dialog_slot14_topic(void)
{
    unsigned short node = 0xFFFFu;

    if (!planet_test_flag(0x398, 0x2000)) {
        planet_mark_explored(0x398);
        if (short_at(0x0B4852) != NULL && *short_at(0x0B4852) != (short)0x398) {
            node = 0xA84;
        } else {
            planet_set_flag(0x398, 0x2000, 1);
            node = 0xA85;
        }
    } else if (encounter_is_none()) {
        if (race_test_flag(24, 2)) {
            race_set_flag(24, 2, 0);
            node = 0xB10;
        } else {
            node = 0xA91;
        }
    }
    return node;
}

static void dialog_slot14_choices(void)
{
    choice_set_selected(0x8469, 0, 1);
    choice_set_selected(0x8469, 1, 1);
    choice_set_selected(0x8469, 2, (char)race_test_flag(12, 1));
    choice_set_selected(0x8469, 3, (char)race_test_flag(12, 1));
    choice_set_selected(0x8469, 4, (char)(object_is_absent(0x5E) && !race_is_met(24)));
    choice_set_selected(0x846C, 0, 1);
    choice_set_selected(0x846C, 1, 1);
    choice_set_selected(0x846D, 0, 1);
    choice_set_selected(0x846E, 0, 1);
    choice_set_selected(0x8470, 0, 1);
    choice_set_selected(0x8472, 0, 1);
    choice_set_selected(0x8474, 0, 1);
    choice_set_selected(0x8477, 0, 1);
    choice_set_selected(0x8479, 0, 1);
    choice_set_selected(0x8479, 1, 1);
}

void dialog_slot14_run(unsigned short node)
{
    dialog_slot14_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot14_topic() : node);
}

/* sub_05eb70 */
static void slot14_sub70(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)5)
        choice_set_selected(list, item, 0);
}

/* sub_05eb90 and sub_05ec70 */
static void slot14_sub90(unsigned short list, unsigned short item)
{
    if (item <= (unsigned short)1)
        choice_set_selected(list, item, 0);
}

/* sub_05ebb0 вЂ¦ sub_05ec50: "the answer is taken off the list" */
static void slot14_subB0(unsigned short list, unsigned short item)
{
    if (item == 0)
        choice_set_selected(list, item, 0);
}

/* sub_05ec90 */
static void slot14_subC90(unsigned short node)
{
    (void)node;
    race_set_met(24);
}

/* sub_05eca0: the dialogue ends */
static unsigned short slot14_subCA0(void)
{
    return 0xFFFFu;
}

/* sub_05ecb0 */
static void slot14_subCB0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4920) != NULL)
        *byte_at(0x0B4920) = 1;
}

/* sub_05ecc0 */
static void slot14_subCC0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4891) != NULL)
        *byte_at(0x0B4891) = 1;
}

/* sub_05ecd0 */
static void slot14_subCD0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B488D) != NULL)
        *byte_at(0x0B488D) = 1;
}

static const struct slot_callback slot14_callbacks[] = {
    { 0x05eb70u, 1, (void *)slot14_sub70 },
    { 0x05eb90u, 1, (void *)slot14_sub90 },
    { 0x05ebb0u, 1, (void *)slot14_subB0 },
    { 0x05ebd0u, 1, (void *)slot14_subB0 },
    { 0x05ebf0u, 1, (void *)slot14_subB0 },
    { 0x05ec10u, 1, (void *)slot14_subB0 },
    { 0x05ec30u, 1, (void *)slot14_subB0 },
    { 0x05ec50u, 1, (void *)slot14_subB0 },
    { 0x05ec70u, 1, (void *)slot14_sub90 },
    { 0x05ec90u, 0, (void *)slot14_subC90 },
    { 0x05eca0u, 2, (void *)slot14_subCA0 },
    { 0x05ecb0u, 0, (void *)slot14_subCB0 },
    { 0x05ecc0u, 0, (void *)slot14_subCC0 },
    { 0x05ecd0u, 0, (void *)slot14_subCD0 },
};

/* --- ../src/dlg07.c: race 6 (0x59570-0x599F0) ------------------------------- */
unsigned short dialog_slot07_topic(void)
{
    unsigned short node = 0xFFFFu;

    if (!race_test_flag(6, 8)) {
        race_set_flag(6, 8, 1);
        node = 0x320;
    } else if (!(byte_at(0x0B48CD) && *byte_at(0x0B48CD))) {
        node = 0x321;
    } else if (byte_at(0x0B4900) && *byte_at(0x0B4900)) {
        if (!(byte_at(0x0B48A1) && *byte_at(0x0B48A1)))
            node = 0x323;
        else
            node = 0x324;
    } else if (encounter_is_none()) {
        node = 0x322;
    }
    return node;
}

/* dialog_slot07_voice: the answer a node is voiced with, from the voice map. */
short dialog_slot07_voice(unsigned short node, unsigned short item)
{
    const short *map = (const short *)data_at(0x0DBA48u, 7 * 4);
    long i;

    for (i = 0; i < 7; i++) {
        if (map == NULL)
            break;
        if (map[i * 2] == (short)node)
            return map[i * 2 + 1];
    }
    return (short)choice_is_valid(node, item);
}

static void dialog_slot07_choices(void)
{
    choice_set_selected(0x8194, 2, (char)(byte_at(0x0B48CD) && *byte_at(0x0B48CD)));
    choice_set_selected(0x8194, 3, (char)(byte_at(0x0B48CA) && *byte_at(0x0B48CA)));
    choice_set_selected(0x8194, 4, (char)(byte_at(0x0B48CD) && *byte_at(0x0B48CD)));
    choice_set_selected(0x81A1, 3, (char)(byte_at(0x0B489C) && *byte_at(0x0B489C)));
    choice_set_selected(0x81A1, 4, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x81A1, 5,
                        (char)(!choice_is_asked(0x81A1, 5)
                                   && byte_at(0x0B48C9) && *byte_at(0x0B48C9)));
    choice_set_selected(0x81A1, 6,
                        (char)(byte_at(0x0B48CE) && *byte_at(0x0B48CE)
                                   && !object_test_flag(0x4C, 4)));
    choice_set_selected(0x81A1, 7, (char)object_is_absent(0x4C));
    choice_set_selected(0x81A1, 2, (char)choice_is_asked(0x33, 0));
    choice_set_selected(0x819D, 2, (char)!choice_is_asked(0x819D, 2));
    choice_set_selected(0x81D7, 0, (char)(byte_at(0x0B4901) && *byte_at(0x0B4901)));
    choice_set_selected(0x81D7, 1, (char)!(byte_at(0x0B4901) && *byte_at(0x0B4901)));
    choice_set_selected(0x81F0, 1, (char)(race_test_flag(0x10, 1) && !choice_is_asked(0x81F0, 1)));
    choice_set_selected(0x81F0, 2, (char)(object_is_absent(0x5E) && !race_is_met(6)));
    choice_set_selected(0x81C5, 2, (char)(byte_at(0x0B48C9) && *byte_at(0x0B48C9)));
    choice_set_selected(0x81C6, 2, (char)(byte_at(0x0B48C9) && *byte_at(0x0B48C9)));
    choice_set_selected(0x81C7, 1, (char)(byte_at(0x0B48C9) && *byte_at(0x0B48C9)));
    choice_set_selected(0x81CA, 2, (char)(byte_at(0x0B48C9) && *byte_at(0x0B48C9)));
}

void dialog_slot07_run(unsigned short node)
{
    dialog_slot07_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot07_topic() : node);
}

/* sub_0598c0 */
static void slot07_sub8c0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48CD) != NULL)
        *byte_at(0x0B48CD) = 1;
}

/* sub_0598d0 */
static void slot07_sub8d0(unsigned short list, unsigned short item)
{
    switch (item) {
    case 2:
    case 8:
        break;
    default:
        choice_set_selected(list, item, 0);
    }
}

/* sub_059900 */
static void slot07_sub900(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48CA) != NULL)
        *byte_at(0x0B48CA) = 1;
    planet_mark_explored(0x5C);
}

/* sub_059920 */
static void slot07_sub920(unsigned short list, unsigned short item)
{
    switch (item) {
    case 0:
    case 2:
        break;
    default:
        choice_set_selected(list, item, 0);
    }
}

/* sub_059940: the reason the game ends */
static void slot07_sub940(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0xB;
    dialog_end_game_over();
}

/* sub_059950 */
static void slot07_sub950(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48C8) != NULL)
        *byte_at(0x0B48C8) = 1;
}

/* sub_059960 */
static void slot07_sub960(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48A1) != NULL)
        *byte_at(0x0B48A1) = 1;
}

/* sub_059970 */
static void slot07_sub970(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48CB) != NULL)
        *byte_at(0x0B48CB) = 1;
}

/* sub_059980 */
static void slot07_sub980(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)1)
        choice_set_selected(list, item, 0);
}

/* sub_0599a0 */
static void slot07_sub9a0(unsigned short node)
{
    (void)node;
    race_set_class(6, 0);
}

/* sub_0599b0 */
static void slot07_sub9b0(unsigned short node)
{
    (void)node;
    race_set_met(6);
}

/* sub_0599c0 */
static unsigned short slot07_sub9c0(void)
{
    return (unsigned short)(choice_is_asked(0x33C, 0) ? 0x33E : 0x33C);
}

/* sub_0599e0 */
static void slot07_sub9e0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4881) != NULL)
        *byte_at(0x0B4881) = 1;
}

static const struct slot_callback slot07_callbacks[] = {
    { 0x0598c0u, 0, (void *)slot07_sub8c0 },
    { 0x0598d0u, 1, (void *)slot07_sub8d0 },
    { 0x059900u, 0, (void *)slot07_sub900 },
    { 0x059920u, 1, (void *)slot07_sub920 },
    { 0x059940u, 0, (void *)slot07_sub940 },
    { 0x059950u, 0, (void *)slot07_sub950 },
    { 0x059960u, 0, (void *)slot07_sub960 },
    { 0x059970u, 0, (void *)slot07_sub970 },
    { 0x059980u, 1, (void *)slot07_sub980 },
    { 0x0599a0u, 0, (void *)slot07_sub9a0 },
    { 0x0599b0u, 0, (void *)slot07_sub9b0 },
    { 0x0599c0u, 2, (void *)slot07_sub9c0 },
    { 0x0599e0u, 0, (void *)slot07_sub9e0 },
};

/* The dialogue's shared sentinels of ../src/dlgclip.c: every "the conversation
 * ends here" transition of the dynamic table points at `dialog_end` (0x57E50),
 * which is entry 11, 12, 389 and 618 - hence the all-hits binder above. */
unsigned short dialog_end(void);
unsigned short dialog_end_and_fight(void);
unsigned short dialog_end_game_over(void);

static const struct slot_callback shared_callbacks[] = {
    { 0x057E20u, 2, (void *)dialog_end_and_fight },
    { 0x057E50u, 2, (void *)dialog_end },
    { 0x057E60u, 2, (void *)dialog_end_game_over },
};
/* --- ../src/dlg18.c: race 17 (0x5CF30-0x5D490) ------------------------------ */
void sub_010e50(void);         /* story functions the slot schedules */
int sub_012a30(void);

unsigned short dialog_slot18_topic(void)
{
    unsigned short node = 0xFFFFu;

    if (!race_test_flag(17, 8)) {
        planet_mark_explored(0x2A6);
        race_set_flag(17, 8, 1);
        node = 0x77A;
    } else if (short_at(0x0B4850) != NULL && *short_at(0x0B4850) == (short)0x75) {
        if (system_test_flag(0x75, 0x200)) {
            node = 0x7B9;
        } else {
            system_set_flag(0x75, 0x200, 1);
            node = 0x7B8;
        }
    } else if (short_at(0x0B4852) != NULL && *short_at(0x0B4852) == (short)0x2A6) {
        node = 0x790;
    }
    return node;
}

static void dialog_slot18_choices(void)
{
    choice_set_selected(0x8366, 5, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x8366, 3, (char)(byte_at(0x0B4891) && *byte_at(0x0B4891)));
    choice_set_selected(0x8363, 3, (char)choice_is_asked(0x49E, 0));
    choice_set_selected(0x8365, 9, (char)(byte_at(0x0B48F3) && *byte_at(0x0B48F3)));
    choice_set_selected(0x8365, 10, (char)(byte_at(0x0B48F5) && *byte_at(0x0B48F5)));
    choice_set_selected(0x8365, 3,
                        (char)(byte_at(0x0B48F1) && *byte_at(0x0B48F1) && object_is_absent(0x43)));
    choice_set_selected(0x8365, 4,
                        (char)(byte_at(0x0B48F2) && *byte_at(0x0B48F2) && object_is_absent(0x43)));
    choice_set_selected(0x8365, 5,
                        (char)(short_at(0x0B4850) && *short_at(0x0B4850) == (short)0x80
                                   && race_test_flag(15, 1)));
    choice_set_selected(0x8365, 6, (char)object_test_flag(0x2A, 4));
    choice_set_selected(0x8365, 7, (char)object_test_flag(0x64, 4));
    choice_set_selected(0x836A, 6, (char)object_is_absent(0x43));
    choice_set_selected(0x836B, 4, (char)(byte_at(0x0B488C) && *byte_at(0x0B488C)));
}

void dialog_slot18_run(unsigned short node)
{
    dialog_slot18_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot18_topic() : node);
}

/* sub_05d190: the answer opens the next two */
static void slot18_sub190(unsigned short list, unsigned short item)
{
    switch (item) {
    case 1:
        choice_set_selected(list, 2, 1);
        choice_set_selected(list, 5, 1);
        break;
    case 2:
        choice_set_selected(list, 3, 1);
        break;
    case 3:
        choice_set_selected(list, 6, 1);
        break;
    }
}

/* sub_05d1f0 */
static void slot18_sub1f0(unsigned short list, unsigned short item)
{
    if (item == 0) {
        choice_set_selected(list, 1, 1);
        choice_set_selected(list, 2, 1);
        choice_set_selected(list, 4, 1);
    }
}

/* sub_05d230 */
static void slot18_sub230(unsigned short list, unsigned short item)
{
    (void)list;                 /* the original ignores it and opens an answer of 0x8367 */
    if (item == (unsigned short)1)
        choice_set_selected(0x8367, 2, 1);
}

/* sub_05d250: the story step (a node callback) */
static void slot18_sub250(unsigned short node)
{
    (void)node;
    sub_010e50();
}

/* sub_05d260 */
static unsigned short slot18_sub260(void)
{
    return (unsigned short)((byte_at(0x0B4892) && *byte_at(0x0B4892)) ? 0x7EC : 0x7EE);
}

/* sub_05d280 */
static unsigned short slot18_sub280(void)
{
    if (!planet_test_flag(0x2A6, 0x2000)) {
        planet_set_flag(0x2A6, 0x2000, 1);
        return 0x8364;
    }
    return 0x8365;
}


/* sub_05d2d0 */
static void slot18_sub2d0(unsigned short list, unsigned short item)
{
    switch (item) {
    case 7:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 8, 1);
        break;
    case 8:
        choice_set_selected(list, item, 0);
        break;
    case 10:
        if (byte_at(0x0B48F5) != NULL)
            *byte_at(0x0B48F5) = 0;
        break;
    }
}

/* sub_05d340 */
static void slot18_sub340(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48F3) != NULL)
        *byte_at(0x0B48F3) = 1;
}

/* sub_05d350 */
static void slot18_sub350(unsigned short list, unsigned short item)
{
    switch (item) {
    case 2:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 3, 1);
        break;
    case 3:
        choice_set_selected(list, item, 0);
        break;
    }
}

/* sub_05d3a0 */
static void slot18_sub3a0(unsigned short list, unsigned short item)
{
    switch (item) {
    case 3:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 4, 1);
        break;
    case 4:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 5, 1);
        break;
    case 5:
        choice_set_selected(list, item, 0);
        break;
    }
}

/* sub_05d420 */
static void slot18_sub420(unsigned short node)
{
    (void)node;
    object_mark_used(0x43);
    if (byte_at(0x0B48F1) != NULL)
        *byte_at(0x0B48F1) = 1;
    if (byte_at(0x0B48F2) != NULL)
        *byte_at(0x0B48F2) = 0;
}

/* sub_05d440 */
static void slot18_sub440(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48F2) != NULL)
        *byte_at(0x0B48F2) = 1;
}

/* sub_05d450 */
static void slot18_sub450(unsigned short node)
{
    (void)node;
    object_mark_used(0x43);
    if (byte_at(0x0B48F1) != NULL)
        *byte_at(0x0B48F1) = 1;
}

/* sub_05d470: the reason the game ends */
static void slot18_sub470(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0x13;
}

/* sub_05d480 */
static void slot18_sub480(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_012a30, 0);
}

static const struct slot_callback slot18_callbacks[] = {
    { 0x05d190u, 1, (void *)slot18_sub190 },
    { 0x05d1f0u, 1, (void *)slot18_sub1f0 },
    { 0x05d230u, 1, (void *)slot18_sub230 },
    { 0x05d250u, 0, (void *)slot18_sub250 },
    { 0x05d260u, 2, (void *)slot18_sub260 },
    { 0x05d280u, 2, (void *)slot18_sub280 },
    { 0x05d2d0u, 1, (void *)slot18_sub2d0 },
    { 0x05d340u, 0, (void *)slot18_sub340 },
    { 0x05d350u, 1, (void *)slot18_sub350 },
    { 0x05d3a0u, 1, (void *)slot18_sub3a0 },
    { 0x05d420u, 0, (void *)slot18_sub420 },
    { 0x05d440u, 0, (void *)slot18_sub440 },
    { 0x05d450u, 0, (void *)slot18_sub450 },
    { 0x05d470u, 0, (void *)slot18_sub470 },
    { 0x05d480u, 0, (void *)slot18_sub480 },
};

/* --- ../src/dlg19.c: race 18 (0x5D490-0x5D930) ------------------------------ */
char sub_011fb0(void);         /* story functions, not ported */
char quest_any_planet_marked(void);
void orbit_planet_mark(void);

unsigned short dialog_slot19_topic(void)
{
    unsigned short node = 0xFFFFu;
    short *planet = short_at(0x0B4852);

    if (planet != NULL && planet_test_flag(*planet, 0x200)) {
        node = 0x7F9;
    } else if (planet != NULL && *planet == (short)0x283) {
        if (!(byte_at(0x0B48F9) && *byte_at(0x0B48F9))) {
            node = 0x814;
        } else if (encounter_is_active()) {
            node = 0x816;
        } else if (!race_test_flag(18, 8)) {
            race_set_flag(18, 8, 1);
            node = 0x817;
        } else {
            node = 0x87A;
        }
    } else if (encounter_is_active()) {
        node = 0x87B;
    }
    return node;
}

static void dialog_slot19_choices(void)
{
    choice_set_selected(0x836D, 0, (char)(byte_at(0x0B48FA) && *byte_at(0x0B48FA)));
    choice_set_selected(0x836D, 1, (char)(byte_at(0x0B48F7) && *byte_at(0x0B48F7)));
    choice_set_selected(0x8391, 0, (char)(object_is_absent(0x5E) && !race_is_met(18)));
    choice_set_selected(0x8391, 1, (char)(byte_at(0x0B490F) && *byte_at(0x0B490F)));
    choice_set_selected(0x8391, 2,
                        (char)(!choice_is_asked(0x8391, 2) && byte_at(0x0B48F7)
                                   && *byte_at(0x0B48F7)));
    choice_set_selected(0x8391, 3, (char)(byte_at(0x0B48F6) && *byte_at(0x0B48F6)));
    choice_set_selected(0x8391, 4, 0);
    choice_set_selected(0x8391, 5,
                        (char)(!choice_is_asked(0x8391, 5) && byte_at(0x0B48F8)
                                   && *byte_at(0x0B48F8)));
    choice_set_selected(0x8391, 6,
                        (char)(!choice_is_asked(0x8391, 6) && byte_at(0x0B48F8)
                                   && *byte_at(0x0B48F8)));
    choice_set_selected(0x8391, 7, 0);
    choice_set_selected(0x8392, 0, 1);
    choice_set_selected(0x8392, 1, 1);
    choice_set_selected(0x8392, 2, 1);
    choice_set_selected(0x8392, 3, 1);
    choice_set_selected(0x8392, 4, 1);
    choice_set_selected(0x8392, 5, 1);
    choice_set_selected(0x8381, 0, (char)sub_011fb0());
}

void dialog_slot19_run(unsigned short node)
{
    dialog_slot19_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot19_topic() : node);
}

/* sub_05d750 */
static void slot19_sub750(unsigned short node)
{
    (void)node;
    orbit_planet_mark();
}

/* sub_05d760 */
static void slot19_sub760(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48F6) != NULL)
        *byte_at(0x0B48F6) = 1;
    if (byte_at(0x0B48FB) != NULL)
        *byte_at(0x0B48FB) = 1;
}

/* sub_05d770 */
static void slot19_sub770(unsigned short list, unsigned short item)
{
    (void)list;
    if (item <= (unsigned short)1)
        if (byte_at(0x0B48F7) != NULL)
            *byte_at(0x0B48F7) = 1;
}

/* sub_05d780 */
static void slot19_sub780(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4891) != NULL)
        *byte_at(0x0B4891) = 1;
}

/* sub_05d790 */
static void slot19_sub790(unsigned short list, unsigned short item)
{
    (void)list;
    if (item == 0 && byte_at(0x0B48F9) != NULL)
        *byte_at(0x0B48F9) = 1;
}

/* sub_05d7a0 вЂ¦ sub_05d7d0: four reasons the game ends */
static void slot19_sub7a0(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0xE;
    dialog_end_game_over();
}

static void slot19_sub7b0(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0xF;
    dialog_end_game_over();
}

static void slot19_sub7c0(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0x10;
    dialog_end_game_over();
}

static void slot19_sub7d0(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0x11;
    dialog_end_game_over();
}

/* sub_05d7e0 */
static void slot19_sub7e0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48FA) != NULL)
        *byte_at(0x0B48FA) = 1;
    object_consume(0x44);
}

/* sub_05d800 */
static void slot19_sub800(unsigned short node)
{
    (void)node;
    object_consume(0x45);
}

/* sub_05d810 */
static void slot19_sub810(unsigned short list, unsigned short item)
{
    switch (item) {
    case 3:
        choice_set_selected(list, 4, 1);
        choice_set_selected(list, 7, 1);
        choice_set_selected(list, item, 0);
        break;
    default:
        choice_set_selected(list, 7, 1);
        choice_set_selected(list, item, 0);
        break;
    case 7:
    case 8:
        break;
    }
}

/* sub_05d870 */
static void slot19_sub870(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)6)
        choice_set_selected(list, item, 0);
}

/* sub_05d890 */
static unsigned short slot19_sub890(void)
{
    return (unsigned short)(choice_is_asked(0x8391, 2) ? 0x83E : 0x8393);
}

/* sub_05d8c0 */
static unsigned short slot19_sub8c0(void)
{
    if (!quest_any_planet_marked() || (byte_at(0x0B48FA) && *byte_at(0x0B48FA)))
        return 0x84A;
    return 0x852;
}

/* sub_05d8e0 */
static void slot19_sub8e0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48F8) != NULL)
        *byte_at(0x0B48F8) = 1;
}

/* sub_05d8f0 */
static void slot19_sub8f0(unsigned short node)
{
    (void)node;
    race_set_met(18);
}

/* sub_05d900 */
static void slot19_sub900(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48FA) != NULL)
        *byte_at(0x0B48FA) = 1;
}

/* sub_05d910 */
static void slot19_sub910(unsigned short node)
{
    (void)node;
}

/* sub_05d920 */
static void slot19_sub920(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4881) != NULL)
        *byte_at(0x0B4881) = 1;
}

static const struct slot_callback slot19_callbacks[] = {
    { 0x05d750u, 0, (void *)slot19_sub750 },
    { 0x05d760u, 0, (void *)slot19_sub760 },
    { 0x05d770u, 1, (void *)slot19_sub770 },
    { 0x05d780u, 0, (void *)slot19_sub780 },
    { 0x05d790u, 1, (void *)slot19_sub790 },
    { 0x05d7a0u, 0, (void *)slot19_sub7a0 },
    { 0x05d7b0u, 0, (void *)slot19_sub7b0 },
    { 0x05d7c0u, 0, (void *)slot19_sub7c0 },
    { 0x05d7d0u, 0, (void *)slot19_sub7d0 },
    { 0x05d7e0u, 0, (void *)slot19_sub7e0 },
    { 0x05d800u, 0, (void *)slot19_sub800 },
    { 0x05d810u, 1, (void *)slot19_sub810 },
    { 0x05d870u, 1, (void *)slot19_sub870 },
    { 0x05d890u, 2, (void *)slot19_sub890 },
    { 0x05d8c0u, 2, (void *)slot19_sub8c0 },
    { 0x05d8e0u, 0, (void *)slot19_sub8e0 },
    { 0x05d8f0u, 0, (void *)slot19_sub8f0 },
    { 0x05d900u, 0, (void *)slot19_sub900 },
    { 0x05d910u, 0, (void *)slot19_sub910 },
    { 0x05d920u, 0, (void *)slot19_sub920 },
};

/* --- ../src/dlg04.c: race slot 4 (0x58AE0-0x58FB0) -------------------------- */
/* The topic lives in wip/dlg04tp.c in the reconstruction, which is behaviourally
 * complete (it differs from the original only in register allocation). */





unsigned short dialog_slot04_topic(void)
{
    unsigned short node;

    if (byte_at(0x0B48B4) && *byte_at(0x0B48B4))
        return 0x26E;
    if (!(byte_at(0x0B4880) && *byte_at(0x0B4880))
            && fleet_test_flag(encounter_get_fleet(), 0x200)
            && byte_at(0x0B48AE) && *byte_at(0x0B48AE))
        return 0x158;
    if (!object_is_absent(0x3B))
        return 0x14E;
    if (byte_at(0x0B48AF) && *byte_at(0x0B48AF) && !(byte_at(0x0B48AE) && *byte_at(0x0B48AE))) {
        node = short_at(0x0B48B2) != NULL ? (unsigned short)*short_at(0x0B48B2) : 0xFFFFu;
        if (node == 0xFFFFu) {
            if (short_at(0x0B48B2) != NULL)
                *short_at(0x0B48B2) = (short)0x14F;
            node = 0x14F;
        }
        return node;
    }
    if (!(byte_at(0x0B48AE) && *byte_at(0x0B48AE)))
        return 0x14F;
    return (unsigned short)(encounter_is_pending() ? 0x159 : 0x158);
}

/* dialog_slot04_voice: the answer a node is voiced with, from the voice map. */
short dialog_slot04_voice(unsigned short node, unsigned short item)
{
    const short *map = (const short *)data_at(0x0DB9DCu, 17 * 4);
    long i;

    for (i = 0; i < 17; i++) {
        if (map == NULL)
            break;
        if (map[i * 2] == (short)node)
            return map[i * 2 + 1];
    }
    return (short)choice_is_valid(node, item);
}

static void dialog_slot04_choices(void)
{
    choice_set_selected(0x80E6, 4, (char)(byte_at(0x0B48DD) && *byte_at(0x0B48DD)));
    choice_set_selected(0x80E6, 5,
                        (char)(!choice_is_asked(0x80E6, 5) && byte_at(0x0B4885)
                                   && *byte_at(0x0B4885)));
    choice_set_selected(0x80E6, 6,
                        (char)(!choice_is_asked(0x80E6, 6) && byte_at(0x0B48D1)
                                   && *byte_at(0x0B48D1)));
    choice_set_selected(0x80E6, 7,
                        (char)(!choice_is_asked(0x80E6, 7) && byte_at(0x0B48B0)
                                   && *byte_at(0x0B48B0)));
    choice_set_selected(0x80E6, 8,
                        (char)(!choice_is_asked(0x80E6, 8) && byte_at(0x0B4883)
                                   && *byte_at(0x0B4883)));
    choice_set_selected(0x80E6, 10, (char)(byte_at(0x0B48AA) && *byte_at(0x0B48AA)));
    choice_set_selected(0x80E6, 9,
                        (char)(!choice_is_asked(0x80E6, 9) && byte_at(0x0B4883) && *byte_at(0x0B4883)
                                   && byte_at(0x0B488C) && *byte_at(0x0B488C)
                                   && byte_at(0x0B48B1) && *byte_at(0x0B48B1)
                                   && !(byte_at(0x0B48AA) && *byte_at(0x0B48AA))));
    choice_set_selected(0x810D, 9, (char)object_test_flag(0x63, 0x10));
}

/* dialog_slot04_after: the remembered node walks down the chain in 0x0DBA20. */
static void dialog_slot04_after(void)
{
    const short *chain = (const short *)data_at(0x0DBA20u, 8 * 2);
    short *remembered = short_at(0x0B48B2);
    long i;

    if (!(byte_at(0x0B48AF) && *byte_at(0x0B48AF)) || chain == NULL || remembered == NULL)
        return;
    for (i = 0; i < 7; i++) {
        if (*remembered == chain[i]) {
            if (*remembered == (short)0x157)
                *byte_at(0x0B48AF) = 0;
            else
                *remembered = chain[i + 1];
        }
    }
}

void dialog_slot04_run(unsigned short node)
{
    dialog_slot04_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot04_topic() : node);
    dialog_slot04_after();
}

/* sub_058dd0 */
static void slot04_subdd0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48AE) != NULL)
        *byte_at(0x0B48AE) = 1;
}

/* sub_058de0 */
static void slot04_subde0(unsigned short node)
{
    (void)node;
    object_consume(0x54);
    queue_schedule_event(sub_011d40, 0x14);
    fleet_destroy(encounter_get_fleet());
}

/* sub_058e10 */
static void slot04_sube10(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_011d40, 10);
    fleet_destroy(encounter_get_fleet());
}

/* sub_058e30 */
static void slot04_sube30(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48B1) != NULL)
        *byte_at(0x0B48B1) = 1;
}

/* sub_058e40 */
static void slot04_sube40(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48AA) != NULL)
        *byte_at(0x0B48AA) = 1;
}

/* sub_058e50 */
static void slot04_sube50(unsigned short node)
{
    (void)node;
    object_consume(0x38);
    queue_schedule_event(sub_011010, 0x14);
}

/* sub_058e70 */
static void slot04_sube70(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)9) {
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 10, 1);
    }
}

/* sub_058ea0 */
static void slot04_subea0(unsigned short node)
{
    (void)node;
    object_consume(0x55);
}

/* sub_058eb0 */
static unsigned short slot04_subeb0(void)
{
    short *node = short_at(0x0B4854);

    return (unsigned short)((node != NULL && *node == (short)0x17C) + 0x80C9);
}

/* sub_058ed0 */
static unsigned short slot04_subed0(void)
{
    return (unsigned short)((object_is_absent(0x63) == 0) + 0x263);
}

/* sub_058ef0: the clip, the status bar and the message */
static void slot04_subef0(unsigned short node)
{
    (void)node;
    dialog_clip_play(0x262);
    sub_013cb0();
    set_viewport(0, 0);
    show_message_by_id(0x392);
    sub_013cf0();
    fleet_destroy(encounter_get_fleet());
    if (byte_at(0x0B48AA) != NULL)
        *byte_at(0x0B48AA) = 1;
}

/* sub_058f30 вЂ¦ sub_058f70 */
static void slot04_subf30(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48AC) != NULL)
        *byte_at(0x0B48AC) = 1;
}

static void slot04_subf40(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48AB) != NULL)
        *byte_at(0x0B48AB) = 1;
}

static void slot04_subf50(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4891) != NULL)
        *byte_at(0x0B4891) = 1;
}

static void slot04_subf60(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B488D) != NULL)
        *byte_at(0x0B488D) = 1;
}

static void slot04_subf70(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48B0) != NULL)
        *byte_at(0x0B48B0) = 1;
}

/* sub_058f80 */
static void slot04_subf80(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)3)
        choice_set_selected(list, item, 0);
}

/* sub_058fa0 */
static void slot04_subfa0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4881) != NULL)
        *byte_at(0x0B4881) = 1;
}

static const struct slot_callback slot04_callbacks[] = {
    { 0x058dd0u, 0, (void *)slot04_subdd0 },
    { 0x058de0u, 0, (void *)slot04_subde0 },
    { 0x058e10u, 0, (void *)slot04_sube10 },
    { 0x058e30u, 0, (void *)slot04_sube30 },
    { 0x058e40u, 0, (void *)slot04_sube40 },
    { 0x058e50u, 0, (void *)slot04_sube50 },
    { 0x058e70u, 1, (void *)slot04_sube70 },
    { 0x058ea0u, 0, (void *)slot04_subea0 },
    { 0x058eb0u, 2, (void *)slot04_subeb0 },
    { 0x058ed0u, 2, (void *)slot04_subed0 },
    { 0x058ef0u, 0, (void *)slot04_subef0 },
    { 0x058f30u, 0, (void *)slot04_subf30 },
    { 0x058f40u, 0, (void *)slot04_subf40 },
    { 0x058f50u, 0, (void *)slot04_subf50 },
    { 0x058f60u, 0, (void *)slot04_subf60 },
    { 0x058f70u, 0, (void *)slot04_subf70 },
    { 0x058f80u, 1, (void *)slot04_subf80 },
    { 0x058fa0u, 0, (void *)slot04_subfa0 },
};

/* --- ../src/dlg02.c: race slot 2 (0x585F0-0x58AE0) -------------------------- */
void sub_012630(void);         /* a story function the slot schedules */

unsigned short dialog_slot02_topic(void)
{
    short *planet = short_at(0x0B4852);

    if (!race_test_flag(2, 8)) {
        race_set_flag(2, 8, 1);
        return 0xB8;
    }
    if (!race_get_class(2))
        return 0x147;
    if (byte_at(0x0B48A8) && *byte_at(0x0B48A8) && planet != NULL && *planet == (short)0x156)
        return 0x13C;
    if (object_is_absent(0x41)) {
        if (byte_at(0x0B48DE) && *byte_at(0x0B48DE)) {
            if (choice_is_asked(0x80A6, 0))
                return 0x13B;
            return 0x130;
        }
        if (choice_is_asked(0x11C, 0))
            return 0x128;
        return 0x11C;
    }
    if (int_at(0x0B48A4) != NULL && *int_at(0x0B48A4))
        return 0x12C;
    if (byte_at(0x0B489E) && *byte_at(0x0B489E)) {
        if (byte_at(0x0B489F) && *byte_at(0x0B489F))
            return 0x10F;
        return 0x10D;
    }
    if (byte_at(0x0B48A1) && *byte_at(0x0B48A1)) {
        if (choice_is_asked(0xF6, 0))
            return 0x10B;
        return 0xF6;
    }
    if (!encounter_get_flag()) {
        if (byte_at(0x0B48A9) && *byte_at(0x0B48A9))
            return 0xD9;
        if (byte_at(0x0B489C) && *byte_at(0x0B489C))
            return 0xD0;
        return 0xCC;
    }
    return 0xC9;
}

/* dialog_slot02_voice: six nodes are voiced with nothing, the rest by the map. */
short dialog_slot02_voice(unsigned short node, unsigned short item)
{
    const short *silent = (const short *)data_at(0x0DB974u, 6 * 2);
    const short *map = (const short *)data_at(0x0DB980u, 23 * 4);
    long i;

    for (i = 0; i < 6; i++) {
        if (silent == NULL)
            break;
        if (silent[i] == (short)node)
            return -1;
    }
    for (i = 0; i < 23; i++) {
        if (map == NULL)
            break;
        if (map[i * 2] == (short)node)
            return map[i * 2 + 1];
    }
    return (short)choice_is_valid(node, item);
}

static void dialog_slot02_choices(void)
{
    choice_set_selected(0x804D, 1, (char)(byte_at(0x0B488A) && *byte_at(0x0B488A)));
    choice_set_selected(0x8053, 2, (char)(byte_at(0x0B489C) && *byte_at(0x0B489C)));
    choice_set_selected(0x8054, 2, (char)(byte_at(0x0B4880) && *byte_at(0x0B4880)));
    choice_set_selected(0x8055, 3, (char)(byte_at(0x0B489C) && *byte_at(0x0B489C)));
    choice_set_selected(0x8056, 0,
                        (char)(!choice_is_asked(0x8056, 0)
                                   && !(byte_at(0x0B48A9) && *byte_at(0x0B48A9))
                                   && byte_at(0x0B489C) && *byte_at(0x0B489C)));
    choice_set_selected(0x8056, 3, (char)(byte_at(0x0B4880) && *byte_at(0x0B4880)));
    choice_set_selected(0x8076, 2, (char)(byte_at(0x0B48A1) && *byte_at(0x0B48A1)));
    choice_set_selected(0x8076, 3, (char)(byte_at(0x0B4880) && *byte_at(0x0B4880)));
    choice_set_selected(0x8077, 1, (char)(byte_at(0x0B48A1) && *byte_at(0x0B48A1)));
    choice_set_selected(0x808B, 0, (char)(byte_at(0x0B489D) && *byte_at(0x0B489D)));
    choice_set_selected(0x808B, 1,
                        (char)(!choice_is_asked(0x808B, 1)
                                   && !(byte_at(0x0B489D) && *byte_at(0x0B489D))));
    choice_set_selected(0x808B, 3, (char)(byte_at(0x0B4880) && *byte_at(0x0B4880)));
    choice_set_selected(0x808C, 1, (char)(byte_at(0x0B489D) && *byte_at(0x0B489D)));
    choice_set_selected(0x808C, 3, (char)(byte_at(0x0B4880) && *byte_at(0x0B4880)));
    choice_set_selected(0x809D, 0, (char)object_is_absent(0x41));
    choice_set_selected(0x80A5, 2, (char)object_is_absent(0x41));
    choice_set_selected(0x80B8, 0, (char)(object_is_absent(0x5E) && !race_is_met(2)));
    choice_set_selected(0x8069, 1, (char)(byte_at(0x0B489D) && *byte_at(0x0B489D)));
}

void dialog_slot02_run(unsigned short node)
{
    dialog_slot02_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot02_topic() : node);
}

/* sub_0589e0 */
static void slot02_sub9e0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48A0) != NULL)
        *byte_at(0x0B48A0) = 1;
}

/* sub_0589f0 */
static void slot02_sub9f0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48A9) != NULL)
        *byte_at(0x0B48A9) = 1;
}

/* sub_058a00 */
static unsigned short slot02_suba00(void)
{
    return (unsigned short)(((byte_at(0x0B489F) && *byte_at(0x0B489F)) != 0) + 0x11D);
}

/* sub_058a20 */
static void slot02_suba20(unsigned short node)
{
    (void)node;
}

/* sub_058a30 */
static void slot02_suba30(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B489E) != NULL)
        *byte_at(0x0B489E) = 1;
}

/* sub_058a40 */
static void slot02_suba40(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B489F) != NULL)
        *byte_at(0x0B489F) = 1;
}

/* sub_058a50 */
static void slot02_suba50(unsigned short node)
{
    (void)node;
    planet_mark_explored(0x159);
    planet_mark_explored(0x156);
}

/* sub_058a70 */
static void slot02_suba70(unsigned short node)
{
    (void)node;
    object_mark_used(0x41);
    digsite_special_reset();
    if (int_at(0x0B48A4) != NULL)
        (*int_at(0x0B48A4))++;
}

/* sub_058a90 */
static void slot02_suba90(unsigned short node)
{
    (void)node;
    sub_012630();
    if (byte_at(0x0B48A8) != NULL)
        *byte_at(0x0B48A8) = 1;
    dialog_end();
}

/* sub_058ab0 */
static void slot02_suab0(unsigned short node)
{
    (void)node;
    race_set_class(2, 0);
    object_mark_used(0x41);
}

/* sub_058ad0 */
static void slot02_suad0(unsigned short node)
{
    (void)node;
    race_set_met(2);
}

static const struct slot_callback slot02_callbacks[] = {
    { 0x0589e0u, 0, (void *)slot02_sub9e0 },
    { 0x0589f0u, 0, (void *)slot02_sub9f0 },
    { 0x058a00u, 2, (void *)slot02_suba00 },
    { 0x058a20u, 0, (void *)slot02_suba20 },
    { 0x058a30u, 0, (void *)slot02_suba30 },
    { 0x058a40u, 0, (void *)slot02_suba40 },
    { 0x058a50u, 0, (void *)slot02_suba50 },
    { 0x058a70u, 0, (void *)slot02_suba70 },
    { 0x058a90u, 0, (void *)slot02_suba90 },
    { 0x058ab0u, 0, (void *)slot02_suab0 },
    { 0x058ad0u, 0, (void *)slot02_suad0 },
};

/* --- ../src/dlg24.c: race 25 (0x5ECE0-0x5F280) ------------------------------ */
int sub_011910(void);          /* a story function the slot schedules */

unsigned short dialog_slot24_topic(void)
{
    unsigned short node = 0xFFFFu;
    short *planet = short_at(0x0B4852);

    if (!planet_test_flag(0x18C, 0x2000)) {
        planet_mark_explored(0x18C);
        if (planet != NULL && *planet == (short)0x18C) {
            node = 0xB33;
            planet_set_flag(0x18C, 0x2000, 1);
        } else {
            node = 0xB68;
        }
    } else if (encounter_is_none()) {
        if (race_test_flag(25, 2)) {
            race_set_flag(25, 2, 0);
            if ((byte_at(0x0B4888) && *byte_at(0x0B4888))
                    && (byte_at(0x0B491E) && *byte_at(0x0B491E))) {
                if (race_get_class(7) == (char)2 && !race_get_class(25))
                    node = 0xB9D;
                else if (!(byte_at(0x0B4922) && *byte_at(0x0B4922)))
                    node = 0xB9B;
            } else {
                node = 0xB69;
            }
        } else if ((byte_at(0x0B4888) && *byte_at(0x0B4888))
                   && !(byte_at(0x0B4887) && *byte_at(0x0B4887))) {
            node = 0xB7B;
        } else if (object_test_flag(0x4D, 0x80)) {
            node = 0xB3C;
        } else {
            node = 0xB3E;
        }
    }
    return node;
}

static void dialog_slot24_choices(void)
{
    choice_set_selected(0x8495, 4, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x8495, 5, (char)object_is_absent(0x5E));
    choice_set_selected(0x8495, 2, (char)!object_test_flag(0x4D, 4));
    choice_set_selected(0x849F, 0, (char)(byte_at(0x0B491C) && *byte_at(0x0B491C)));
    choice_set_selected(0x84A9, 1,
                        (char)(object_is_absent(0x4D) && !object_test_flag(0x4D, 0x40)));
    choice_set_selected(0x84A9, 2,
                        (char)(object_is_absent(0x4D) && object_test_flag(0x4D, 0x40)
                                   && !object_test_flag(0x4D, 0x80)));
    choice_set_selected(0x84A9, 3,
                        (char)(object_is_absent(0x4D) && object_test_flag(0x4D, 0x40)
                                   && !object_test_flag(0x4D, 0x80)));
    choice_set_selected(0x84A9, 4,
                        (char)(object_is_absent(0x4D) && object_test_flag(0x4D, 0x80)));
    choice_set_selected(0x84A9, 5, (char)(race_get_class(25) != 0));
    choice_set_selected(0x84A9, 6, (char)object_is_absent(0x5E));
    choice_set_selected(0x84B6, 0, 1);
    choice_set_selected(0x84B6, 1, 1);
    choice_set_selected(0x84B6, 2, 1);
}

void dialog_slot24_run(unsigned short node)
{
    dialog_slot24_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot24_topic() : node);
}

/* sub_05f040 */
static unsigned short slot24_sub040(void)
{
    return (unsigned short)(system_test_flag(0x83, 4) ? 0x84B9 : 0xB97);
}

/* sub_05f070: the clips and the portrait of the remembered node */
static void slot24_sub070(unsigned short node)
{
    (void)node;
    if (race_get_dialog_node(25) == (short)6) {
        dialog_clip_play(0x20D);
    } else {
        dialog_clip_play(0x206);
        dialog_clip_play(0x20D);
        dialog_clip_play(0x207);
    }
    dialog_draw_portrait(dialog_portrait_index(25, race_get_dialog_node(25)));
}

/* sub_05f0d0 */
static void slot24_sub0d0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4888) != NULL)
        *byte_at(0x0B4888) = 1;
    queue_schedule_event(sub_011910, 10);
}

/* sub_05f0f0 */
static void slot24_sub0f0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4921) != NULL)
        *byte_at(0x0B4921) = 1;
}

/* sub_05f100 */
static void slot24_sub100(unsigned short list, unsigned short item)
{
    if (item <= (unsigned short)1) {
        choice_set_selected(list, 0, 0);
        choice_set_selected(list, 1, 0);
    }
}

/* sub_05f130, sub_05f150 and sub_05f1a0: the rate goes down by 10 */
static void slot24_sub130(unsigned short node)
{
    (void)node;
    colony_adjust_rate_all_race(25, -10);
}

/* sub_05f170 */
static void slot24_sub170(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4922) != NULL)
        *byte_at(0x0B4922) = 1;
}

/* sub_05f180 */
static void slot24_sub180(unsigned short node)
{
    (void)node;
    race_set_class(25, 1);
}

/* sub_05f1c0 */
static void slot24_sub1c0(unsigned short list, unsigned short item)
{
    choice_set_selected(list, item, 0);
}

/* sub_05f1e0 */
static void slot24_sub1e0(unsigned short node)
{
    (void)node;
    colony_adjust_rate_all_race(25, 10);
}

/* sub_05f200 */
static void slot24_sub200(unsigned short node)
{
    (void)node;
    colony_adjust_rate_all_race(25, 15);
}

/* sub_05f220 */
static void slot24_sub220(unsigned short node)
{
    (void)node;
    system_set_flag(0x83, 1, 0);
    system_mark_visited(0x83);
}

/* sub_05f240 */
static void slot24_sub240(unsigned short node)
{
    (void)node;
    race_set_met(25);
}

/* sub_05f250 */
static void slot24_sub250(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4891) != NULL)
        *byte_at(0x0B4891) = 1;
}

/* sub_05f260 */
static void slot24_sub260(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4923) != NULL)
        *byte_at(0x0B4923) = 1;
}

/* sub_05f270 */
static void slot24_sub270(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4887) != NULL)
        *byte_at(0x0B4887) = 1;
}

static const struct slot_callback slot24_callbacks[] = {
    { 0x05f040u, 2, (void *)slot24_sub040 },
    { 0x05f070u, 0, (void *)slot24_sub070 },
    { 0x05f0d0u, 0, (void *)slot24_sub0d0 },
    { 0x05f0f0u, 0, (void *)slot24_sub0f0 },
    { 0x05f100u, 1, (void *)slot24_sub100 },
    { 0x05f130u, 0, (void *)slot24_sub130 },
    { 0x05f150u, 0, (void *)slot24_sub130 },
    { 0x05f170u, 0, (void *)slot24_sub170 },
    { 0x05f180u, 0, (void *)slot24_sub180 },
    { 0x05f1a0u, 0, (void *)slot24_sub130 },
    { 0x05f1c0u, 1, (void *)slot24_sub1c0 },
    { 0x05f1e0u, 0, (void *)slot24_sub1e0 },
    { 0x05f200u, 0, (void *)slot24_sub200 },
    { 0x05f220u, 0, (void *)slot24_sub220 },
    { 0x05f240u, 0, (void *)slot24_sub240 },
    { 0x05f250u, 0, (void *)slot24_sub250 },
    { 0x05f260u, 0, (void *)slot24_sub260 },
    { 0x05f270u, 0, (void *)slot24_sub270 },
};

/* --- ../src/dlg26.c: race 27 (0x5F7F0-0x5FDA0) ------------------------------ */
unsigned short dialog_slot26_topic(void)
{
    const unsigned short *chain4 = (const unsigned short *)data_at(0x0DBBF8u, 4 * 2);
    const unsigned short *chain2 = (const unsigned short *)data_at(0x0DBC00u, 2 * 2);
    unsigned *counter4 = (unsigned *)data_at(0x0B493C, sizeof(unsigned));
    unsigned *counter2 = (unsigned *)data_at(0x0B4944, sizeof(unsigned));

    if (!race_test_flag(27, 8)) {
        race_set_flag(27, 8, 1);
        return 0xC21;
    }
    if (byte_at(0x0B4938) && *byte_at(0x0B4938))
        return 0xC2F;
    if (!race_get_class(27)) {
        if (!(byte_at(0x0B492B) && *byte_at(0x0B492B)))
            return 0xC2A;
        return 0xC2E;
    }
    if (race_test_flag(27, 0x10))
        return 0xC2C;
    if (byte_at(0x0B4898) && *byte_at(0x0B4898))
        return 0xC28;
    if (!race_test_flag(27, 4)) {
        unsigned i;

        if (chain4 == NULL || counter4 == NULL)
            return 0xC21;
        if (*counter4 >= 4)
            *counter4 = 0;
        i = (*counter4)++;
        return chain4[i];
    }
    if (chain2 != NULL && counter2 != NULL) {
        unsigned i;

        if (*counter2 >= 2)
            *counter2 = 0;
        i = (*counter2)++;
        return chain2[i];
    }
    return 0xC21;
}

static void dialog_slot26_choices(void)
{
    short *planet = short_at(0x0B4852);

    choice_set_selected(0x850F, 0, 1);
    choice_set_selected(0x850F, 1, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x850F, 2, (char)(byte_at(0x0B4891) && *byte_at(0x0B4891)));
    choice_set_selected(0x850F, 3, 1);
    choice_set_selected(0x850F, 4, 1);
    choice_set_selected(0x850F, 5,
                        (char)((byte_at(0x0B4885) && *byte_at(0x0B4885)) && planet != NULL
                                   && *planet == (short)0xD3));
    choice_set_selected(0x8518, 2,
                        (char)((byte_at(0x0B4885) && *byte_at(0x0B4885)) && planet != NULL
                                   && *planet == (short)0xD3));
    choice_set_selected(0x852E, 0, 1);
    choice_set_selected(0x852E, 1, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x852E, 2, (char)(byte_at(0x0B4891) && *byte_at(0x0B4891)));
    choice_set_selected(0x852E, 3, 1);
    choice_set_selected(0x852E, 4, 0);
    choice_set_selected(0x852E, 5, 1);
    choice_set_selected(0x852E, 6, 1);
    choice_set_selected(0x852E, 7, (char)object_is_absent(0x4F));
    choice_set_selected(0x852E, 8, 0);
    choice_set_selected(0x852E, 9, 0);
    choice_set_selected(0x852E, 10, 0);
    choice_set_selected(0x852E, 11, (char)(byte_at(0x0B48E6) && *byte_at(0x0B48E6)));
    choice_set_selected(0x852E, 12, (char)object_is_absent(0x4E));
    choice_set_selected(0x852E, 13, (char)(byte_at(0x0B492A) && *byte_at(0x0B492A)));
    choice_set_selected(0x852E, 14, (char)object_is_absent(0x50));
    choice_set_selected(0x8532, 2, (char)(byte_at(0x0B4940) && *byte_at(0x0B4940)));
    choice_set_selected(0x8532, 3, (char)(byte_at(0x0B4940) && *byte_at(0x0B4940)));
    choice_set_selected(0x8519, 1, (char)(byte_at(0x0B488B) && *byte_at(0x0B488B)));
}

void dialog_slot26_run(unsigned short node)
{
    dialog_slot26_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot26_topic() : node);
}

/* sub_05fb80 */
static void slot26_sub80(unsigned short node)
{
    (void)node;
}

/* sub_05fb90 */
static void slot26_sub90(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)6)
        choice_set_selected(list, item, 0);
}

/* sub_05fbb0 */
static void slot26_subb0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4939) != NULL)
        *byte_at(0x0B4939) = 1;
    if (byte_at(0x0B4881) != NULL)
        *byte_at(0x0B4881) = 1;
}

/* sub_05fbc0 */
static void slot26_subc0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4881) != NULL)
        *byte_at(0x0B4881) = 1;
}

/* sub_05fbd0 */
static void slot26_subd0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4938) != NULL)
        *byte_at(0x0B4938) = 1;
}

/* sub_05fbe0 */
static void slot26_sube0(unsigned short node)
{
    (void)node;
    race_set_class(27, 0);
    race_set_flag(27, 0x10, 1);
}

/* sub_05fc40 */
static void slot26_sub40(unsigned short list, unsigned short item)
{
    switch (item) {
    case 2:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 3, 1);
        break;
    case 3:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 4, 1);
        break;
    case 7:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 8, 1);
        break;
    case 8:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 9, 1);
        break;
    case 9:
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 10, 1);
        break;
    default:
        choice_set_selected(list, item, 0);
        break;
    case 15:
        break;
    }
}

/* sub_05fd40 */
static void slot26_subd40(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4940) != NULL)
        *byte_at(0x0B4940) = 1;
}

/* sub_05fd50 */
static void slot26_subd50(unsigned short node)
{
    (void)node;
    race_set_class(27, 1);
}

/* sub_05fd70 */
static void slot26_subd70(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)3)
        choice_set_selected(list, item, 0);
}

/* sub_05fd90 */
static void slot26_subd90(unsigned short node)
{
    (void)node;
    planet_mark_explored(0x214);
}

static const struct slot_callback slot26_callbacks[] = {
    { 0x05fb80u, 0, (void *)slot26_sub80 },
    { 0x05fb90u, 1, (void *)slot26_sub90 },
    { 0x05fbb0u, 0, (void *)slot26_subb0 },
    { 0x05fbc0u, 0, (void *)slot26_subc0 },
    { 0x05fbd0u, 0, (void *)slot26_subd0 },
    { 0x05fbe0u, 0, (void *)slot26_sube0 },
    { 0x05fc40u, 1, (void *)slot26_sub40 },
    { 0x05fd40u, 0, (void *)slot26_subd40 },
    { 0x05fd50u, 0, (void *)slot26_subd50 },
    { 0x05fd70u, 1, (void *)slot26_subd70 },
    { 0x05fd90u, 0, (void *)slot26_subd90 },
};

/* --- ../src/dlg15.c: race 14 (0x5C3E0-0x5C990) ------------------------------ */
int sub_012500(void);          /* a story function the slot schedules */

unsigned short dialog_slot15_topic(void)
{
    short *planet = short_at(0x0B4852);

    if (!race_test_flag(14, 8)) {
        race_set_flag(14, 8, 1);
        return 0x604;
    }
    if (!(byte_at(0x0B48E4) && *byte_at(0x0B48E4)))
        return 0x608;
    if (!(byte_at(0x0B48E5) && *byte_at(0x0B48E5)))
        return 0x613;
    if (!object_is_absent(0x63) && !(byte_at(0x0B48E3) && *byte_at(0x0B48E3))) {
        if (race_test_flag(14, 4))
            return 0x618;
        return 0x615;
    }
    if (object_is_absent(0x63)) {
        if (planet != NULL && *planet == (short)0x3EA && (byte_at(0x0B48E0) && *byte_at(0x0B48E0))) {
            if (encounter_is_active())
                return 0x677;
            return 0x622;
        }
        if (race_test_flag(14, 4))
            return 0x620;
        return 0x616;
    }
    if (encounter_is_active())
        return 0x677;
    if (object_is_absent(0x5E))
        return 0x67B;
    return 0x676;
}

static void dialog_slot15_choices(void)
{
    choice_set_selected(0x82E5, 0,
                        (char)(object_is_absent(0x5A) && (byte_at(0x0B48DF) && *byte_at(0x0B48DF))));
    choice_set_selected(0x82E5, 10,
                        (char)(object_is_absent(0x41) && !choice_is_asked(0x82E5, 10)));
    choice_set_selected(0x82E5, 11,
                        (char)(object_is_absent(0x4F) && !choice_is_asked(0x82E5, 11)));
    choice_set_selected(0x82E5, 12,
                        (char)(object_is_absent(0x4E) && !choice_is_asked(0x82E5, 12)));
    choice_set_selected(0x82E5, 13,
                        (char)((byte_at(0x0B489A) && *byte_at(0x0B489A))
                                   && !object_test_flag(0x4B, 4)));
    choice_set_selected(0x82D8, 2, (char)(byte_at(0x0B48E2) && *byte_at(0x0B48E2)));
    choice_set_selected(0x8306, 0, 1);
    choice_set_selected(0x8306, 1, 1);
    choice_set_selected(0x8306, 2, 0);
    choice_set_selected(0x8308, 1,
                        (char)(object_test_flag(0x5A, 4) && !object_is_absent(0x5A)
                                   && object_is_absent(0x5E) && !race_is_met(14)));
    choice_set_selected(0x8308, 2,
                        (char)(object_test_flag(0x5A, 4) && !object_is_absent(0x5A)
                                   && object_is_absent(0x5E) && !race_is_met(14)));
}

void dialog_slot15_run(unsigned short node)
{
    dialog_slot15_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot15_topic() : node);
}

/* sub_05c740 */
static void slot15_sub740(unsigned short node)
{
    (void)node;
    object_consume(0x4B);
    if (byte_at(0x0B48DF) != NULL)
        *byte_at(0x0B48DF) = 1;
}

/* sub_05c760 */
static void slot15_sub760(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48E6) != NULL)
        *byte_at(0x0B48E6) = 1;
    queue_schedule_event(sub_012500, 0x14);
}

/* sub_05c780 */
static void slot15_sub780(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48E1) != NULL)
        *byte_at(0x0B48E1) = 1;
}

/* sub_05c790 */
static void slot15_sub790(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48DE) != NULL)
        *byte_at(0x0B48DE) = 1;
}

/* sub_05c7a0 */
static void slot15_sub7a0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48E5) != NULL)
        *byte_at(0x0B48E5) = 1;
    object_set_flag(0x63, 0x10, 1);
    digsite_set_flag((short)digsite_find_by_planet(0x66), 1, 0);
}

/* sub_05c7e0 */
static void slot15_sub7e0(unsigned short node)
{
    (void)node;
    object_mark_used(0x63);
    if (byte_at(0x0B48E3) != NULL)
        *byte_at(0x0B48E3) = 1;
}

/* sub_05c800 */
static void slot15_sub800(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48E0) != NULL)
        *byte_at(0x0B48E0) = 1;
    planet_mark_explored(0x3EA);
}

/* sub_05c850 */
static void slot15_sub850(unsigned short list, unsigned short item)
{
    switch (item) {
    case 1:
        choice_set_selected(list, 2, 1);
        choice_set_selected(list, item, 0);
        break;
    case 2:
        choice_set_selected(list, 4, 1);
        choice_set_selected(list, item, 0);
        break;
    case 4:
        choice_set_selected(list, 9, 1);
        choice_set_selected(list, item, 0);
        break;
    case 3:
        choice_set_selected(list, 5, 1);
        choice_set_selected(list, item, 0);
        break;
    case 5:
        choice_set_selected(list, 6, 1);
        choice_set_selected(list, item, 0);
        break;
    case 6:
        choice_set_selected(list, 7, 1);
        choice_set_selected(list, item, 0);
        break;
    case 7:
        choice_set_selected(list, 8, 1);
        choice_set_selected(list, item, 0);
        break;
    case 14:
        break;
    }
}

/* sub_05c900 */
static void slot15_sub900(unsigned short node)
{
    (void)node;
    object_mark_used(0x5A);
}

/* sub_05c910 */
static void slot15_sub910(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)3) {
        choice_set_selected(list, item, 0);
        if (choice_is_asked(list, 0) && choice_is_asked(list, 1))
            choice_set_selected(list, 2, 1);
    }
}

/* sub_05c960 */
static void slot15_sub960(unsigned short node)
{
    (void)node;
    race_set_met(14);
}

/* sub_05c970 */
static void slot15_sub970(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48E4) != NULL)
        *byte_at(0x0B48E4) = 1;
}

/* sub_05c980 */
static void slot15_sub980(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48E2) != NULL)
        *byte_at(0x0B48E2) = 1;
}

static const struct slot_callback slot15_callbacks[] = {
    { 0x05c740u, 0, (void *)slot15_sub740 },
    { 0x05c760u, 0, (void *)slot15_sub760 },
    { 0x05c780u, 0, (void *)slot15_sub780 },
    { 0x05c790u, 0, (void *)slot15_sub790 },
    { 0x05c7a0u, 0, (void *)slot15_sub7a0 },
    { 0x05c7e0u, 0, (void *)slot15_sub7e0 },
    { 0x05c800u, 0, (void *)slot15_sub800 },
    { 0x05c850u, 1, (void *)slot15_sub850 },
    { 0x05c900u, 0, (void *)slot15_sub900 },
    { 0x05c910u, 1, (void *)slot15_sub910 },
    { 0x05c960u, 0, (void *)slot15_sub960 },
    { 0x05c970u, 0, (void *)slot15_sub970 },
    { 0x05c980u, 0, (void *)slot15_sub980 },
};

/* --- ../src/dlg22.c: race 22 (0x5E040-0x5E610) ------------------------------ */
char sub_011ff0(void);         /* story functions, not ported */




unsigned short dialog_slot22_topic(void)
{
    unsigned short node = 0xFFFFu;
    short *planet = short_at(0x0B4852);

    if ((byte_at(0x0B4911) && *byte_at(0x0B4911)) || (byte_at(0x0B4910) && *byte_at(0x0B4910))) {
        *byte_at(0x0B4910) = 0;
        node = 0xA33;
    } else if (!planet_test_flag(0x1AA, 0x2000)) {
        planet_mark_explored(0x1AA);
        if (planet != NULL && *planet != (short)0x1AA) {
            node = 0x9B0;
        } else {
            planet_set_flag(0x1AA, 0x2000, 1);
            node = 0x9B1;
        }
    } else if (encounter_is_none()) {
        if (race_get_class(22) == (char)2 && planet != NULL
                && colony_get_race(*planet) == (char)0x16) {
            if (byte_at(0x0B490D) && *byte_at(0x0B490D)) {
                *byte_at(0x0B490D) = 0;
                node = 0x9FA;
            } else if (sub_011ff0()) {
                node = 0xA0B;
            }
        } else if (race_test_flag(22, 2) && !choice_is_asked(0xA0B, 0)) {
            queue_cancel_event(sub_0116b0);
            race_set_flag(22, 2, 0);
            if (byte_at(0x0B490E) != NULL)
                *byte_at(0x0B490E) = 1;
            node = 0x9F6;
        } else {
            node = 0x9C4;
        }
    } else if (race_get_class(22) && sub_011ff0()) {
        if (!(byte_at(0x0B4912) && *byte_at(0x0B4912))) {
            *byte_at(0x0B4912) = 1;
            node = 0xA2D;
        } else {
            node = 0xA2F;
        }
    }
    return node;
}

static void dialog_slot22_choices(void)
{
    choice_set_selected(0x8428, 0, 1);
    choice_set_selected(0x8428, 1, 1);
    choice_set_selected(0x8428, 2, 1);
    choice_set_selected(0x8428, 3, 1);
    choice_set_selected(0x8428, 4, 1);
    choice_set_selected(0x8428, 5, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x8428, 6, (char)(object_is_absent(0x5E) && !race_get_class(22)));
    choice_set_selected(0x843F, 3, (char)(byte_at(0x0B490C) && *byte_at(0x0B490C)));
    choice_set_selected(0x8440, 1,
                        (char)((byte_at(0x0B4903) && *byte_at(0x0B4903))
                                   || choice_is_asked(0x8D5, 0)));
    choice_set_selected(0x8440, 2, (char)(byte_at(0x0B48D1) && *byte_at(0x0B48D1)));
    choice_set_selected(0x8440, 3, (char)(byte_at(0x0B48A0) && *byte_at(0x0B48A0)));
}

void dialog_slot22_run(unsigned short node)
{
    dialog_slot22_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot22_topic() : node);
}

/* sub_05e320 and sub_05e370: the clips and the portrait of the remembered node */
static void slot22_sub320(unsigned short node)
{
    (void)node;
    if (race_get_dialog_node(22) == (short)3)
        dialog_clip_play(0x1D0);
    else
        dialog_clip_play(0x1CE);
    dialog_draw_portrait(dialog_portrait_index(22, race_get_dialog_node(22)));
}

static void slot22_sub370(unsigned short node)
{
    (void)node;
    if (race_get_dialog_node(22) == (short)3)
        dialog_clip_play(0x1D2);
    else
        dialog_clip_play(0x1CF);
    dialog_draw_portrait(dialog_portrait_index(22, race_get_dialog_node(22)));
}

/* sub_05e3c0 */
static void slot22_sub3c0(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_0116d0, 10);
}

/* sub_05e3e0 */
static void slot22_sub3e0(unsigned short list, unsigned short item)
{
    if (item <= (unsigned short)4)
        choice_set_selected(list, item, 0);
}

/* sub_05e400: every race that is not an ally loses ten percent of its rate */
static void slot22_sub400(unsigned short node)
{
    int i;

    (void)node;
    for (i = 0; i < 29; i++)
        if (!race_get_class((signed char)i) && i != 17)
            colony_adjust_rate_all_race((signed char)i, -10);
}

/* sub_05e440: three scripted nodes, then a random one */
static unsigned short slot22_sub440(void)
{
    const unsigned short *chain = (const unsigned short *)data_at(0x0DBBE8u, 3 * 2);
    unsigned *counter = (unsigned *)data_at(0x0B4918, sizeof(unsigned));

    if (chain == NULL || counter == NULL)
        return 0xFFFFu;
    if (*counter <= 2)
        return chain[(*counter)++];
    return chain[sub_06171c() % 3];
}

/* sub_05e480 */
static void slot22_sub480(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B490C) != NULL)
        *byte_at(0x0B490C) = 1;
}

/* sub_05e490 */
static void slot22_sub490(unsigned short node)
{
    (void)node;
    if (int_at(0x0B4914) != NULL)
        (*int_at(0x0B4914))++;
}

/* sub_05e4a0 */
static unsigned short slot22_sub4a0(void)
{
    return (unsigned short)((int_at(0x0B4914) != NULL && *int_at(0x0B4914) > 20) ? 0xA36 : 0xA35);
}

/* sub_05e4c0 */
static void slot22_sub4c0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4911) != NULL)
        *byte_at(0x0B4911) = 1;
}

/* sub_05e4d0 */
static void slot22_sub4d0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4911) != NULL)
        *byte_at(0x0B4911) = 0;
    race_set_class(22, 0);
    queue_schedule_event(sub_012920, 0);
}

/* sub_05e500 */
static void slot22_sub500(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48B0) != NULL)
        *byte_at(0x0B48B0) = 1;
}

/* sub_05e510 */
static void slot22_sub510(unsigned short node)
{
    (void)node;
    race_set_met(22);
}

/* sub_05e520 */
static void slot22_sub520(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4891) != NULL)
        *byte_at(0x0B4891) = 1;
}

/* sub_05e530 */
static void slot22_sub530(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B490F) != NULL)
        *byte_at(0x0B490F) = 1;
}

/* sub_05e540: which of the four follow-up nodes comes next */
static unsigned short slot22_sub540(void)
{
    if (!choice_is_asked(0xA17, 0))
        return 0xA17;
    if (((byte_at(0x0B4903) && *byte_at(0x0B4903)) || choice_is_asked(0x8D5, 0))
            && !object_test_flag(0x61, 4) && choice_is_asked(0x8440, 1))
        return 0xA18;
    if (!choice_is_asked(0xA19, 0))
        return 0xA19;
    if (!(byte_at(0x0B490B) && *byte_at(0x0B490B))) {
        *byte_at(0x0B490B) = 1;
        return 0xA20;
    }
    return 0xA26;
}

/* sub_05e5e0 */
static void slot22_sub5e0(unsigned short node)
{
    (void)node;
    object_consume(0x61);
}

/* sub_05e5f0 */
static void slot22_sub5f0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48C2) != NULL)
        *byte_at(0x0B48C2) = 1;
}

/* sub_05e600 */
static void slot22_sub600(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B489C) != NULL)
        *byte_at(0x0B489C) = 1;
}

static const struct slot_callback slot22_callbacks[] = {
    { 0x05e320u, 0, (void *)slot22_sub320 },
    { 0x05e370u, 0, (void *)slot22_sub370 },
    { 0x05e3c0u, 0, (void *)slot22_sub3c0 },
    { 0x05e3e0u, 1, (void *)slot22_sub3e0 },
    { 0x05e400u, 0, (void *)slot22_sub400 },
    { 0x05e440u, 2, (void *)slot22_sub440 },
    { 0x05e480u, 0, (void *)slot22_sub480 },
    { 0x05e490u, 0, (void *)slot22_sub490 },
    { 0x05e4a0u, 2, (void *)slot22_sub4a0 },
    { 0x05e4c0u, 0, (void *)slot22_sub4c0 },
    { 0x05e4d0u, 0, (void *)slot22_sub4d0 },
    { 0x05e500u, 0, (void *)slot22_sub500 },
    { 0x05e510u, 0, (void *)slot22_sub510 },
    { 0x05e520u, 0, (void *)slot22_sub520 },
    { 0x05e530u, 0, (void *)slot22_sub530 },
    { 0x05e540u, 2, (void *)slot22_sub540 },
    { 0x05e5e0u, 0, (void *)slot22_sub5e0 },
    { 0x05e5f0u, 0, (void *)slot22_sub5f0 },
    { 0x05e600u, 0, (void *)slot22_sub600 },
};

/* --- ../src/dlg25.c: race 26 (0x5F280-0x5F7F0) ------------------------------ */
int sub_0118f0(void);          /* a story function the slot schedules */
int sub_0121d0(void);

/* sub_05f5a0: three nodes, picked at random */
static unsigned short slot25_sub5a0(void)
{
    static const unsigned short nodes[3] = { 0xBA8, 0xBA9, 0xBAE };

    return nodes[sub_06171c() % 3];
}

/* sub_05f760: four scripted nodes, then a random one of 0x0DBBF0. */
static unsigned short slot25_sub760(void)
{
    const unsigned short *chain = (const unsigned short *)data_at(0x0DBBF0u, 4 * 2);
    unsigned *counter = (unsigned *)data_at(0x0B492C, sizeof(unsigned));
    unsigned n;

    if (counter == NULL)
        return 0xFFFFu;
    n = ++(*counter);
    switch (n - 1) {
    case 0:
        return 0xC15;
    case 1:
        return 0xC17;
    case 2:
        return 0xC1A;
    case 3:
        return 0xC1C;
    }
    if (chain == NULL)
        return 0xFFFFu;
    return chain[sub_06171c() % 4];
}

unsigned short dialog_slot25_topic(void)
{
    unsigned short node = 0xFFFFu;
    short *planet = short_at(0x0B4852);

    if (encounter_is_none()) {
        if (race_get_class(26)) {
            node = 0xBE9;
        } else if (byte_at(0x0B492B) && *byte_at(0x0B492B)) {
            if (byte_at(0x0B4929) && *byte_at(0x0B4929))
                node = 0xBF0;
            else
                node = 0xBFD;
        } else if (!race_test_flag(26, 8)) {
            race_set_flag(26, 8, 1);
            node = 0xBA0;
            planet_mark_explored(0x324);
        } else if ((byte_at(0x0B4927) && *byte_at(0x0B4927))
                   && (byte_at(0x0B48C0) && *byte_at(0x0B48C0))) {
            node = 0xBAF;
        } else if ((byte_at(0x0B4928) && *byte_at(0x0B4928)) && !race_get_class(8)) {
            node = 0xBB1;
        } else if ((byte_at(0x0B4926) && *byte_at(0x0B4926)) && !race_get_class(2)) {
            node = 0xBB7;
        } else {
            node = slot25_sub5a0();
        }
    } else if (planet != NULL && *planet == (short)0x166) {
        node = 0xC02;
        planet_mark_explored(0x166);
    } else if (byte_at(0x0B492B) && *byte_at(0x0B492B)) {
        node = 0xC1E;
    } else if (race_get_class(26) == (char)2) {
        node = slot25_sub760();
    }
    return node;
}

static void dialog_slot25_choices(void)
{
    choice_set_selected(0x84CB, 4, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x84CB, 5,
                        (char)((byte_at(0x0B48E8) && *byte_at(0x0B48E8))
                                   && !race_test_flag(26, 4)));
    choice_set_selected(0x84CB, 6,
                        (char)((int_at(0x0B4934) != NULL && *int_at(0x0B4934))
                                   && !choice_is_asked(0x84CB, 6)));
    choice_set_selected(0x84CB, 7, (char)(byte_at(0x0B4921) && *byte_at(0x0B4921)));
    choice_set_selected(0x84CB, 8,
                        (char)((byte_at(0x0B4888) && *byte_at(0x0B4888))
                                   && !object_test_flag(0x4D, 4) && !choice_is_asked(0x84CB, 8)));
    choice_set_selected(0x84CB, 9,
                        (char)(object_test_flag(0x4D, 4) && !choice_is_asked(0x84CB, 9)));
    choice_set_selected(0x84CB, 10, (char)object_is_absent(0x3A));
    choice_set_selected(0x84EE, 0, (char)object_is_absent(0x5E));
    choice_set_selected(0x84FE, 0, 1);
    choice_set_selected(0x84FE, 1, (char)(byte_at(0x0B4880) && *byte_at(0x0B4880)));
}

void dialog_slot25_run(unsigned short node)
{
    dialog_slot25_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot25_topic() : node);
}

/* sub_05f5d0 */
static void slot25_sub5d0(unsigned short list, unsigned short item)
{
    (void)list;
    if (item == (unsigned short)2 && dialog_game_over_code != NULL)
        *dialog_game_over_code = 1;
}

/* sub_05f5e0 and sub_05f5f0 */
static void slot25_sub5e0(unsigned short list, unsigned short item)
{
    (void)list;
    if (item == (unsigned short)1 && dialog_game_over_code != NULL)
        *dialog_game_over_code = item;
}

/* sub_05f600 */
static unsigned short slot25_sub600(void)
{
    if (!race_get_class(8) && !race_get_class(2))
        return 0xBB9;
    return 0xBA7;
}

/* sub_05f630 */
static void slot25_sub630(unsigned short node)
{
    (void)node;
    race_set_class(26, 2);
}

/* sub_05f650, sub_05f660 and sub_05f670 */
static void slot25_sub650(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4926) != NULL)
        *byte_at(0x0B4926) = 0;
}

static void slot25_sub660(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4928) != NULL)
        *byte_at(0x0B4928) = 0;
}

static void slot25_sub670(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4927) != NULL)
        *byte_at(0x0B4927) = 0;
}

/* sub_05f6b0 */
static void slot25_sub6b0(unsigned short list, unsigned short item)
{
    switch (item) {
    case 1:
    case 2:
    case 3:
    case 8:
    case 9:
    case 10:
        choice_set_selected(list, item, 0);
        break;
    default:
        break;
    }
}

/* sub_05f6e0 */
static void slot25_sub6e0(unsigned short list, unsigned short item)
{
    (void)list;
    if (item == (unsigned short)1)
        choice_set_selected(0x84CB, 11, 1);
}

/* sub_05f700 */
static void slot25_sub700(unsigned short node)
{
    (void)node;
    race_set_class(26, 2);
    queue_cancel_event(sub_0121d0);
}

/* sub_05f720 */
static void slot25_sub720(unsigned short node)
{
    (void)node;
    object_consume(0x59);
    if (byte_at(0x0B4929) != NULL)
        *byte_at(0x0B4929) = 0;
}

/* sub_05f740 */
static void slot25_sub740(unsigned short node)
{
    (void)node;
    race_set_met(26);
}

/* sub_05f7c0 */
static void slot25_sub7c0(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)2)
        choice_set_selected(list, item, 0);
}

/* sub_05f7e0 */
static void slot25_sub7e0(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_0118f0, 0);
}

static const struct slot_callback slot25_callbacks[] = {
    { 0x05f5d0u, 1, (void *)slot25_sub5d0 },
    { 0x05f5e0u, 1, (void *)slot25_sub5e0 },
    { 0x05f5f0u, 1, (void *)slot25_sub5e0 },
    { 0x05f600u, 2, (void *)slot25_sub600 },
    { 0x05f630u, 0, (void *)slot25_sub630 },
    { 0x05f650u, 0, (void *)slot25_sub650 },
    { 0x05f660u, 0, (void *)slot25_sub660 },
    { 0x05f670u, 0, (void *)slot25_sub670 },
    { 0x05f6b0u, 1, (void *)slot25_sub6b0 },
    { 0x05f6e0u, 1, (void *)slot25_sub6e0 },
    { 0x05f700u, 0, (void *)slot25_sub700 },
    { 0x05f720u, 0, (void *)slot25_sub720 },
    { 0x05f740u, 0, (void *)slot25_sub740 },
    { 0x05f7c0u, 1, (void *)slot25_sub7c0 },
    { 0x05f7e0u, 0, (void *)slot25_sub7e0 },
};

/* --- ../src/dlg16.c: race slots 5 and 16 (0x5C990-0x5CF30) -----------------
 * One module serves both slots: `dialogue slot 5` is race 7 and `slot 16` is
 * race 15, and the topic itself branches on `dialog_race_char == 7`. */
char colonies_side5_all_flagged(void);   /* story helpers, not ported */
int  sub_0116c0(void);
int  sub_0117b0(void);

unsigned short dialog_slot05_16_topic(void)
{
    unsigned short node = 0xFFFFu;
    short *planet = short_at(0x0B4852);

    if (!planet_test_flag(0x22D, 0x2000)) {
        planet_mark_explored(0x22D);
        if (planet != NULL && *planet != (short)0x22D) {
            node = 0x67D;
        } else {
            planet_set_flag(0x22D, 0x2000, 1);
            node = 0x67E;
        }
    } else if (dialog_race_char == 7) {
        if (encounter_is_none()) {
            if (!colony_get_side(planet != NULL ? *planet : 0))
                node = 0x6B6;
            else
                node = 0x6D1;
        } else if (!race_get_class(7)) {
            node = 0x6C8;
        } else {
            node = 0x6D5;
        }
    } else if (encounter_is_none()) {
        if (byte_at(0x0B48E9) && *byte_at(0x0B48E9)) {
            unsigned *counter = (unsigned *)data_at(0x0B48EC, sizeof(unsigned));

            switch (counter != NULL ? *counter : 0) {
            case 0:
                node = 0x697;
                break;
            case 1:
                node = 0x69A;
                break;
            case 2:
            default:
                node = 0x69E;
                break;
            }
            *byte_at(0x0B48E9) = 0;
            if (byte_at(0x0B48EA) != NULL)
                *byte_at(0x0B48EA) = 1;
            if (counter != NULL)
                (*counter)++;
        } else if (race_get_class(15)) {
            node = 0x6CC;
        } else if (fleet_has_ship_of_race(0, 7)) {
            node = 0x6B4;
        } else {
            node = 0x682;
        }
    } else if (race_get_class(15)) {
        node = 0x6D0;
    }
    return node;
}

static void dialog_slot05_16_choices(void)
{
    choice_set_selected(0x830E, 4, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x830E, 3, (char)(byte_at(0x0B4891) && *byte_at(0x0B4891)));
    choice_set_selected(0x830E, 5, (char)(byte_at(0x0B491F) && *byte_at(0x0B491F)));
    choice_set_selected(0x830E, 6, (char)(byte_at(0x0B48E7) && *byte_at(0x0B48E7)));
    choice_set_selected(0x830E, 7,
                        (char)(!queue_is_scheduled(sub_0117b0) && !choice_is_asked(0x6AB, 0)
                                   ? 1 : (byte_at(0x0B491E) && *byte_at(0x0B491E))));
    choice_set_selected(0x8325, 0, 1);
    choice_set_selected(0x8325, 1, 1);
    choice_set_selected(0x8325, 2, 1);
    choice_set_selected(0x8325, 3, 1);
    choice_set_selected(0x8325, 4, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x8325, 5, (char)(object_is_absent(0x5E) && !race_is_met(7)));
    choice_set_selected(0x8327, 0, 1);
    choice_set_selected(0x8327, 1, (char)(byte_at(0x0B4880) && *byte_at(0x0B4880)));
    choice_set_selected(0x8328, 3,
                        (char)(object_is_absent(0x58) && object_test_flag(0x58, 0x40)));
    choice_set_selected(0x8329, 4,
                        (char)(object_is_absent(0x58) && object_test_flag(0x58, 0x40)));
}

void dialog_slot05_16_run(unsigned short node)
{
    dialog_slot05_16_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot05_16_topic() : node);
}

/* sub_05cd10 */
static void slot05_16_subd10(unsigned short node)
{
    (void)node;
    race_set_class(7, 0);
    queue_schedule_event(sub_0116c0, 1);
}

/* sub_05cd30 */
static void slot05_16_subd30(unsigned short node)
{
    (void)node;
    race_set_class(7, 2);
    queue_schedule_event(sub_0116c0, 1);
}

/* sub_05cd60 */
static unsigned short slot05_16_subd60(void)
{
    unsigned *counter = (unsigned *)data_at(0x0B48EC, sizeof(unsigned));

    switch (counter != NULL ? *counter : 0) {
    case 0:
        return 0x69A;
    case 1:
        return 0x697;
    case 2:
    default:
        return 0x69E;
    }
}

/* sub_05cd90 */
static unsigned short slot05_16_subd90(void)
{
    const unsigned short *chain = (const unsigned short *)data_at(0x0DBBA0u, 3 * 2);

    if (chain == NULL)
        return 0xFFFFu;
    return chain[sub_06171c() % 3];
}

/* sub_05cdb0 */
static void slot05_16_subdb0(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)2) {
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 3, 1);
    }
}

/* sub_05cde0 and sub_05cdf0 */
static void slot05_16_subde0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48E7) != NULL)
        *byte_at(0x0B48E7) = 1;
}

static void slot05_16_subdf0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48E8) != NULL)
        *byte_at(0x0B48E8) = 1;
}

/* sub_05ce00 */
static void slot05_16_sube00(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_0117b0, 2);
}

/* sub_05ce20 */
static void slot05_16_sube20(unsigned short node)
{
    (void)node;
    race_set_class(15, 2);
}

/* sub_05ce40 */
static void slot05_16_sube40(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)3) {
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 4, 1);
        choice_set_selected(list, 5, 1);
    }
}

/* sub_05ce90 */
static void slot05_16_sube90(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48F0) != NULL)
        *byte_at(0x0B48F0) = 1;
}

/* sub_05cea0 */
static void slot05_16_subea0(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)6)
        choice_set_selected(list, item, 0);
}

/* sub_05cec0 */
static void slot05_16_subec0(unsigned short node)
{
    (void)node;
    race_set_met(7);
}

/* sub_05ced0 */
static void slot05_16_subed0(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)2)
        choice_set_selected(list, item, 0);
}

/* sub_05cef0 */
static unsigned short slot05_16_subef0(void)
{
    return (unsigned short)(colonies_side5_all_flagged() ? 0x6D3 : 0x6D2);
}

/* sub_05cf10 */
static void slot05_16_subf10(unsigned short node)
{
    (void)node;
    race_set_class(7, 0);
}

/* sub_05cf20 */
static void slot05_16_subf20(unsigned short node)
{
    (void)node;
    sub_029f90(1);
}

/* sub_05CD30, sub_05CD60 and sub_05CDE0 are not referenced anywhere in the image
 * (the three bytes appear only once, in `dialog_slot05_16_topic`''s table), so
 * there is no index to bind them to.  They are kept - they are still code of the
 * module - and this array keeps the compiler from calling them unused. */
static const void *const slot05_16_unreferenced[] = {
    (void *)slot05_16_subd30,
    (void *)slot05_16_subd60,
    (void *)slot05_16_subde0,
};

static const struct slot_callback slot05_16_callbacks[] = {
    { 0x05cd10u, 0, (void *)slot05_16_subd10 },
    { 0x05cd90u, 2, (void *)slot05_16_subd90 },
    { 0x05cdb0u, 1, (void *)slot05_16_subdb0 },
    { 0x05cdf0u, 0, (void *)slot05_16_subdf0 },
    { 0x05ce00u, 0, (void *)slot05_16_sube00 },
    { 0x05ce20u, 0, (void *)slot05_16_sube20 },
    { 0x05ce40u, 1, (void *)slot05_16_sube40 },
    { 0x05ce90u, 0, (void *)slot05_16_sube90 },
    { 0x05cea0u, 1, (void *)slot05_16_subea0 },
    { 0x05cec0u, 0, (void *)slot05_16_subec0 },
    { 0x05ced0u, 1, (void *)slot05_16_subed0 },
    { 0x05cef0u, 2, (void *)slot05_16_subef0 },
    { 0x05cf10u, 0, (void *)slot05_16_subf10 },
    { 0x05cf20u, 0, (void *)slot05_16_subf20 },
};

/* --- ../src/dlg13.c: race slot 13 (0x5BE00-0x5C3E0) ------------------------- */
int sub_010ff0(void);          /* story functions the slot schedules */
void sub_0127a0(void);

unsigned short dialog_slot13_topic(void)
{
    unsigned short node = 0xFFFFu;

    if (!race_test_flag(13, 8)) {
        race_set_flag(13, 8, 1);
        node = 0x56F;
    } else if (byte_at(0x0B4880) && *byte_at(0x0B4880)) {
        node = (unsigned short)(!race_get_class(13) ? 0xFFFF : 0x5E8);
    } else if (!choice_is_asked(0x5E3, 0) && system_get(0x2D) == NULL) {
        node = 0x5E3;
    } else {
        unsigned *step = (unsigned *)data_at(0x0B48D8, sizeof(unsigned));
        unsigned n = step != NULL ? *step : 0;

        switch (n) {
        case 1:
            node = 0x587;
            break;
        case 2:
            node = 0x588;
            break;
        case 3:
            node = 0x58B;
            break;
        default:
            break;
        }
    }
    return node;
}

static void dialog_slot13_choices(void)
{
    choice_set_selected(0x8279, 3,
                        (char)(!choice_is_asked(0x8279, 3) && choice_is_asked(0x572, 0)));
    choice_set_selected(0x8279, 4,
                        (char)(!choice_is_asked(0x8279, 4) && choice_is_asked(0x573, 0)));
    choice_set_selected(0x829C, 1, (char)(byte_at(0x0B4880) && *byte_at(0x0B4880)));
    choice_set_selected(0x827A, 2, (char)!choice_is_asked(0x827A, 2));
    choice_set_selected(0x828E, 4, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x828F, 0, 1);
    choice_set_selected(0x828F, 1, 1);
    choice_set_selected(0x828F, 2, 1);
    choice_set_selected(0x828F, 3, 1);
    choice_set_selected(0x828F, 4, 1);
    choice_set_selected(0x82C4, 1, (char)(byte_at(0x0B48DC) && *byte_at(0x0B48DC)));
    choice_set_selected(0x82C4, 2,
                        (char)(!choice_is_asked(0x82C4, 2) && byte_at(0x0B48B0)
                                   && *byte_at(0x0B48B0)));
    choice_set_selected(0x82C4, 3,
                        (char)(!choice_is_asked(0x82C4, 3) && byte_at(0x0B489C)
                                   && *byte_at(0x0B489C)));
    choice_set_selected(0x82C4, 4, (char)(byte_at(0x0B4909) && *byte_at(0x0B4909)));
}

void dialog_slot13_run(unsigned short node)
{
    dialog_slot13_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot13_topic() : node);
}

/* sub_05c0d0 */
static void slot13_sub0d0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B488A) != NULL)
        *byte_at(0x0B488A) = 1;
    if (byte_at(0x0B488B) != NULL)
        *byte_at(0x0B488B) = 1;
}

/* sub_05c0e0 and sub_05c0f0: the next step, then the fight */
static void slot13_sub0e0(unsigned short node)
{
    (void)node;
    unsigned *step = (unsigned *)data_at(0x0B48D8, sizeof(unsigned));

    if (step != NULL)
        *step = 2;
    dialog_end_and_fight();
}

static void slot13_sub0f0(unsigned short node)
{
    (void)node;
    unsigned *step = (unsigned *)data_at(0x0B48D8, sizeof(unsigned));

    if (step != NULL)
        *step = 3;
    dialog_end_and_fight();
}

/* sub_05c100 */
static void slot13_sub100(unsigned short node)
{
    (void)node;
    unsigned *step = (unsigned *)data_at(0x0B48D8, sizeof(unsigned));

    if (step != NULL)
        *step = 1;
}

/* sub_05c110 */
static void slot13_sub110(unsigned short list, unsigned short item)
{
    switch (item) {
    case 2:
    case 4:
        break;
    default:
        choice_set_selected(list, item, 0);
        break;
    }
}

/* sub_05c140 */
static void slot13_sub140(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)2)
        choice_set_selected(list, item, 0);
}

/* sub_05c160 */
static unsigned short slot13_sub160(void)
{
    unsigned *step = (unsigned *)data_at(0x0B48D8, sizeof(unsigned));

    switch (step != NULL ? *step : 0) {
    case 1:
        return 0x587;
    case 2:
        return 0x588;
    case 3:
        return 0x58E;
    default:
        break;
    }
    return 0xFFFFu;
}

/* sub_05c190 */
static void slot13_sub190(unsigned short list, unsigned short item)
{
    switch (item) {
    case 0:
        choice_set_selected(list, 1, 1);
        /* fall through */
    case 1:
        choice_set_selected(list, 2, 1);
        /* fall through */
    case 2:
        choice_set_selected(list, item, 0);
        break;
    default:
        break;
    }
}

/* sub_05c1f0 */
static void slot13_sub1f0(unsigned short list, unsigned short item)
{
    if (item != (unsigned short)5)
        choice_set_selected(list, item, 0);
}

/* sub_05c210 */
static void slot13_sub210(unsigned short node)
{
    (void)node;
}

/* sub_05c220 */
static void slot13_sub220(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)3) {
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 4, 1);
    }
}

/* sub_05c250 */
static void slot13_sub250(unsigned short list, unsigned short item)
{
    switch (item) {
    case 0:
        choice_set_selected(list, 1, 1);
        /* fall through */
    case 1:
        choice_set_selected(list, 2, 1);
        choice_set_selected(list, item, 0);
        break;
    default:
        break;
    }
}

/* sub_05c2a0: the story step and the end */
static void slot13_sub2a0(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_010ff0, 0);
    dialog_end();
}

/* sub_05c2c0 */
static unsigned short slot13_sub2c0(void)
{
    short *system = short_at(0x0B4850);

    if (system != NULL && (*system == (short)0x2E || *system == (short)0x83))
        return 0x5E9;
    return 0x5EA;
}

/* sub_05c2f0 */
static void slot13_sub2f0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48DC) != NULL)
        *byte_at(0x0B48DC) = 1;
}

/* sub_05c300 */
static void slot13_sub300(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48B0) != NULL)
        *byte_at(0x0B48B0) = 1;
}

/* sub_05c310 */
static void slot13_sub310(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B489D) != NULL)
        *byte_at(0x0B489D) = 1;
}

/* sub_05c320 */
static void slot13_sub320(unsigned short list, unsigned short item)
{
    switch (item) {
    case 3:
        choice_set_selected(list, 5, 1);
        /* fall through */
    default:
        choice_set_selected(list, item, 0);
        break;
    case 5:
        break;
    }
}

/* sub_05c360 */
static void slot13_sub360(unsigned short node)
{
    (void)node;
    fleet_set_flag(encounter_get_fleet(), 0x200, 0);
}

/* sub_05c380 */
static void slot13_sub380(unsigned short node)
{
    (void)node;
    race_set_class(13, 0);
}

/* sub_05c390 */
static void slot13_sub390(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48AD) != NULL)
        *byte_at(0x0B48AD) = 1;
    sub_0127a0();
}

/* sub_05c3a0 */
static void slot13_sub3a0(unsigned short node)
{
    (void)node;
    system_set_flag(0x7F, 1, 0);
    system_mark_visited(0x7F);
    planet_mark_explored(0x3D8);
}

/* sub_05c3d0 */
static void slot13_sub3d0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48DD) != NULL)
        *byte_at(0x0B48DD) = 1;
}

static const struct slot_callback slot13_callbacks[] = {
    { 0x05c0d0u, 0, (void *)slot13_sub0d0 },
    { 0x05c0e0u, 0, (void *)slot13_sub0e0 },
    { 0x05c0f0u, 0, (void *)slot13_sub0f0 },
    { 0x05c100u, 0, (void *)slot13_sub100 },
    { 0x05c110u, 1, (void *)slot13_sub110 },
    { 0x05c140u, 1, (void *)slot13_sub140 },
    { 0x05c160u, 2, (void *)slot13_sub160 },
    { 0x05c190u, 1, (void *)slot13_sub190 },
    { 0x05c1f0u, 1, (void *)slot13_sub1f0 },
    { 0x05c210u, 0, (void *)slot13_sub210 },
    { 0x05c220u, 1, (void *)slot13_sub220 },
    { 0x05c250u, 1, (void *)slot13_sub250 },
    { 0x05c2a0u, 0, (void *)slot13_sub2a0 },
    { 0x05c2c0u, 2, (void *)slot13_sub2c0 },
    { 0x05c2f0u, 0, (void *)slot13_sub2f0 },
    { 0x05c300u, 0, (void *)slot13_sub300 },
    { 0x05c310u, 0, (void *)slot13_sub310 },
    { 0x05c320u, 1, (void *)slot13_sub320 },
    { 0x05c360u, 0, (void *)slot13_sub360 },
    { 0x05c380u, 0, (void *)slot13_sub380 },
    { 0x05c390u, 0, (void *)slot13_sub390 },
    { 0x05c3a0u, 0, (void *)slot13_sub3a0 },
    { 0x05c3d0u, 0, (void *)slot13_sub3d0 },
};

/* --- ../src/dlg06.c: race 5 (0x58FB0-0x59570) ------------------------------- */
int sub_010fa0(void);          /* a story function the slot schedules */
int event_icom_gameover(void); /* ../src/story2.c, not ported */

unsigned short dialog_slot06_topic(void)
{
    unsigned short node = 0xFFFFu;
    short *planet = short_at(0x0B4852);
    short colony = planet != NULL ? *planet : 0;

    if (!race_test_flag(5, 8)) {
        race_set_flag(5, 8, 1);
        node = 0x272;
    } else if (!(byte_at(0x0B4880) && *byte_at(0x0B4880))) {
        int *visits = int_at(0x0B48BC);

        if (visits == NULL || *visits == 0
                || (byte_at(0x0B48C1) && *byte_at(0x0B48C1))) {
            node = 0x2A3;
        } else {
            unsigned *step = (unsigned *)data_at(0x0B48B8, sizeof(unsigned));
            const unsigned short *chain = (const unsigned short *)data_at(0x0DBA30u, 6 * 2);

            if (step != NULL && chain != NULL && *step < 6) {
                node = chain[(*step)++];
            } else if (!choice_is_asked(0x2A9, 0)) {
                node = 0x2A9;
            } else {
                node = 0x2B0;
            }
        }
    } else if (encounter_is_none() && (byte_at(0x0B48C2) && *byte_at(0x0B48C2))) {
        if (!colony_test_flag(colony, 1)) {
            if (!choice_is_asked(0x2C9, 0))
                node = 0x2C9;
            else
                node = 0x2EC;
        } else if (!colony_get_side(colony)) {
            if (!colony_test_flag(colony, 2)) {
                colony_set_flag(colony, 2, 1);
                node = 0x2F0;
            } else {
                node = 0x301;
            }
        }
    } else if (!fleet_get_side(encounter_get_fleet())) {
        node = 0x2C9;
    } else {
        node = 0x2B0;
    }
    return node;
}

static void dialog_slot06_choices(void)
{
    short *planet = short_at(0x0B4852);
    short colony = planet != NULL ? *planet : 0;

    choice_set_selected(0x811A, 1, (char)(byte_at(0x0B488B) && *byte_at(0x0B488B)));
    choice_set_selected(0x8153, 2, (char)(byte_at(0x0B48C2) && *byte_at(0x0B48C2)));
    choice_set_selected(0x816E, 0,
                        (char)(colony_get_race(colony) == (char)5
                                   && race_get_class(5) == (char)2));
    choice_set_selected(0x8171, 1, can_afford(colony));
    choice_set_selected(0x8173, 4, colonies_side5_all_flagged());
    choice_set_selected(0x817E, 0,
                        (char)(!colony_get_side(colony) && object_is_absent(0x5E)
                                   && !race_is_met(5)));
    choice_set_selected(0x817F, 8, (char)!colony_get_side(colony));
    choice_set_selected(0x817F, 9, (char)(colony_get_side(colony) != 0));
    choice_set_selected(0x8180, 6, (char)!colony_get_side(colony));
    choice_set_selected(0x8180, 7, (char)(colony_get_side(colony) != 0));
    choice_set_selected(0x8143, 3, (char)!(byte_at(0x0B4880) && *byte_at(0x0B4880)));
}

/* dialog_slot06_voice: three nodes are voiced with the answer they name. */
short dialog_slot06_voice(unsigned short node, unsigned short item)
{
    const short *map = (const short *)data_at(0x0DBA3Cu, 3 * 4);
    long i;

    for (i = 0; i < 3; i++) {
        if (map == NULL)
            break;
        if (map[i * 2] == (short)node)
            return (short)choice_is_valid((unsigned short)map[i * 2 + 1], 0);
    }
    return (short)choice_is_valid(node, item);
}

void dialog_slot06_run(unsigned short node)
{
    dialog_slot06_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot06_topic() : node);
}

/* sub_059320 */
static void slot06_sub320(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)1)
        choice_set_selected(list, item, 0);
}

/* sub_059340 */
static void slot06_sub340(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B488B) != NULL)
        *byte_at(0x0B488B) = 1;
}

/* sub_059350 */
static void slot06_sub350(unsigned short list, unsigned short item)
{
    switch (item) {
    case 0:
    case 2:
    case 4:
        choice_set_selected(list, item, 0);
        break;
    default:
        break;
    }
    choice_set_selected(list, 5, 0);
}

/* sub_059390 */
static unsigned short slot06_sub390(void)
{
    return (unsigned short)((byte_at(0x0B48C1) && *byte_at(0x0B48C1)) ? 0x814D : 0x8139);
}

/* sub_0593b0 */
static void slot06_sub3b0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48C1) != NULL)
        *byte_at(0x0B48C1) = 1;
}

/* sub_0593c0 */
static void slot06_sub3c0(unsigned short list, unsigned short item)
{
    switch (item) {
    case 1:
        choice_set_selected(list, 2, 1);
        choice_set_selected(list, item, 0);
        break;
    case 2:
        choice_set_selected(list, item, 0);
        break;
    default:
        break;
    }
}

/* sub_059410 */
static void slot06_sub410(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)2)
        choice_set_selected(list, item, 0);
}

/* sub_059430 */
static void slot06_sub430(unsigned short node)
{
    (void)node;
    ru_spend(5);
}

/* sub_059440: after the fourth visit the ICOM game over is scheduled */
static void slot06_sub440(unsigned short node)
{
    int *visits = int_at(0x0B48BC);

    (void)node;
    if (visits != NULL && ++(*visits) > 3)
        queue_schedule_event(event_icom_gameover, 1);
    dialog_end_and_fight();
}

/* sub_059470 */
static void slot06_sub470(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_010fa0, 0);
}

/* sub_059480 */
static unsigned short slot06_sub480(void)
{
    if (!(byte_at(0x0B48C0) && *byte_at(0x0B48C0))) {
        *byte_at(0x0B48C0) = 1;
        return 0x2F1;
    }
    return 0x2F6;
}

/* sub_0594a0 */
static void slot06_sub4a0(unsigned short node)
{
    (void)node;
    object_consume(0x53);
}

/* sub_0594b0 */
static void slot06_sub4b0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48C3) != NULL)
        *byte_at(0x0B48C3) = 1;
}

/* sub_0594c0 */
static unsigned short slot06_sub4c0(void)
{
    return (unsigned short)((byte_at(0x0B48C3) && *byte_at(0x0B48C3)) ? 0x314 : 0x316);
}

/* sub_0594e0 */
static void slot06_sub4e0(unsigned short list, unsigned short item)
{
    if (item == 0) {
        choice_set_selected(list, item, 0);
        choice_set_selected(list, 1, 1);
    }
}

/* sub_059510 */
static void slot06_sub510(unsigned short node)
{
    (void)node;
    planet_mark_explored(0x86);
}

/* sub_059520 */
static unsigned short slot06_sub520(void)
{
    short *planet = short_at(0x0B4852);

    return (unsigned short)cost_get(planet != NULL ? *planet : 0);
}

/* sub_059530 */
static void slot06_sub530(unsigned short node)
{
    short *planet = short_at(0x0B4852);

    (void)node;
    colony_join_side5(planet != NULL ? *planet : 0);
    if (colonies_side5_all_flagged())
        race_set_class(5, 0);
}

/* sub_059560 */
static void slot06_sub560(unsigned short node)
{
    (void)node;
    race_set_met(5);
}

static const struct slot_callback slot06_callbacks[] = {
    { 0x059320u, 1, (void *)slot06_sub320 },
    { 0x059340u, 0, (void *)slot06_sub340 },
    { 0x059350u, 1, (void *)slot06_sub350 },
    { 0x059390u, 2, (void *)slot06_sub390 },
    { 0x0593b0u, 0, (void *)slot06_sub3b0 },
    { 0x0593c0u, 1, (void *)slot06_sub3c0 },
    { 0x059410u, 1, (void *)slot06_sub410 },
    { 0x059430u, 0, (void *)slot06_sub430 },
    { 0x059440u, 0, (void *)slot06_sub440 },
    { 0x059470u, 0, (void *)slot06_sub470 },
    { 0x059480u, 2, (void *)slot06_sub480 },
    { 0x0594a0u, 0, (void *)slot06_sub4a0 },
    { 0x0594b0u, 0, (void *)slot06_sub4b0 },
    { 0x0594c0u, 2, (void *)slot06_sub4c0 },
    { 0x0594e0u, 1, (void *)slot06_sub4e0 },
    { 0x059510u, 0, (void *)slot06_sub510 },
    { 0x059520u, 2, (void *)slot06_sub520 },
    { 0x059530u, 0, (void *)slot06_sub530 },
    { 0x059560u, 0, (void *)slot06_sub560 },
};

/* --- ../src/dlg08.c: race 8 (0x599F0-0x5A060) ------------------------------- */
char sub_011fb0(void);         /* story functions, not ported */
int  sub_011f20(void);
int  sub_012360(void);

unsigned short dialog_slot08_topic(void)
{
    if (!race_test_flag(8, 8)) {
        race_set_flag(8, 8, 1);
        return 0x3A1;
    }
    if (!(byte_at(0x0B48D1) && *byte_at(0x0B48D1)))
        return 0x3A1;
    if (encounter_is_none()) {
        if (race_get_class(8) == (char)2 && object_is_absent(0x56) && !choice_is_asked(0x3DB, 0))
            return 0x3DB;
        if (sub_011fb0()) {
            if (!choice_is_asked(0x3EE, 0))
                return 0x3EE;
            if (race_get_class(8) == (char)1)
                return 0x427;
            return 0x42A;
        }
        return (unsigned short)((byte_at(0x0B48D0) && *byte_at(0x0B48D0)) ? 0x3BD : 0x3BE);
    }
    if (encounter_is_pending())
        return 0x3BE;
    return 0x3BB;
}

/* dialog_slot08_voice */
short dialog_slot08_voice(unsigned short node, unsigned short item)
{
    if (node == (unsigned short)0x3EB)
        return (short)(((byte_at(0x0B48CF) && *byte_at(0x0B48CF)) ? 0 : 1) + 0xE72);
    if (node == (unsigned short)0x42C)
        return 0x3EC;
    if (node == (unsigned short)0x3ED)
        return 0x3B9;
    if (node == (unsigned short)0x3BD)
        return 0x3A2;
    return (short)choice_is_valid(node, item);
}

static void dialog_slot08_choices(void)
{
    choice_set_selected(0x8206, 5, (char)(byte_at(0x0B48B0) && *byte_at(0x0B48B0)));
    choice_set_selected(0x8207, 2,
                        (char)((byte_at(0x0B48B0) && *byte_at(0x0B48B0))
                                   && !choice_is_asked(0x8207, 2)));
    choice_set_selected(0x8207, 3,
                        (char)((byte_at(0x0B48B0) && *byte_at(0x0B48B0))
                                   && choice_is_asked(0x8207, 2)));
    choice_set_selected(0x8207, 4, (char)(byte_at(0x0B48B0) && *byte_at(0x0B48B0)));
    choice_set_selected(0x8207, 5, (char)(object_is_absent(0x56) && !object_is_absent(0x51)));
    choice_set_selected(0x8207, 6, (char)object_is_absent(0x51));
    choice_set_selected(0x8224, 0, (char)!race_test_flag(0x14, 1));
    choice_set_selected(0x8240, 0, (char)(object_is_absent(0x5E) && !race_is_met(8)));
    choice_set_selected(0x8240, 10, (char)(!race_get_class(8) && race_test_flag(0x12, 1)));
    choice_set_selected(0x8240, 11, (char)sub_011fb0());
    choice_set_selected(0x8240, 12, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x822B, 0, (char)!(byte_at(0x0B48D0) && *byte_at(0x0B48D0)));
    choice_set_selected(0x822B, 1, (char)(byte_at(0x0B48D0) && *byte_at(0x0B48D0)));
}

void dialog_slot08_run(unsigned short node)
{
    dialog_slot08_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot08_topic() : node);
}

/* sub_059d40: one of two strings of the image (a computed text) */
static unsigned char *slot08_subd40(void)
{
    unsigned int va = (byte_at(0x0B48CF) && *byte_at(0x0B48CF)) ? 0x0AAF88u : 0x0AAFC0u;

    return (unsigned char *)sc3_data_at(slot_data_ptr, va);
}

/* sub_059d60: the clips and the portrait of the remembered node */
static void slot08_subd60(unsigned short node)
{
    (void)node;
    if (race_get_dialog_node(8) == (short)4)
        dialog_clip_play(0xA6);
    else
        dialog_clip_play(0xA7);
    dialog_draw_portrait(dialog_portrait_index(8, race_get_dialog_node(8)));
}

/* sub_059db0 */
static void slot08_subdb0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48D1) != NULL)
        *byte_at(0x0B48D1) = 1;
}

/* sub_059dc0 */
static void slot08_subdc0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B488D) != NULL)
        *byte_at(0x0B488D) = 1;
}

/* sub_059dd0 */
static unsigned short slot08_subdd0(void)
{
    return (unsigned short)(object_test_flag(0x52, 4) ? 0x3D5 : 0x3D3);
}

/* sub_059e00 */
static void slot08_sube00(unsigned short node)
{
    (void)node;
    object_consume(0x52);
    queue_schedule_event(sub_011f20, 2);
}

/* sub_059e20 */
static void slot08_sube20(unsigned short node)
{
    (void)node;
    system_set_flag(0x52, 1, 0);
    system_mark_visited(0x52);
    planet_mark_explored(0x283);
}

/* sub_059e50 and sub_059ec0 and sub_059ff0 */
static void slot08_sube50(unsigned short node)
{
    (void)node;
}

/* sub_059e60 */
static void slot08_sube60(unsigned short node)
{
    short *planet = short_at(0x0B4852);
    short p = planet != NULL ? *planet : 0;

    (void)node;
    if (byte_at(0x0B494B) != NULL)
        *byte_at(0x0B494B) = 1;
    planet_set_flag(p, 0x800, 0);
    if (sub_011fb0())
        race_set_class(8, 0);
    else
        race_set_class(8, 1);
    colony_reset_priority(p, 0);
    queue_schedule_event(sub_012360, 1);
}

/* sub_059ed0 */
static void slot08_subed0(unsigned short node)
{
    short *planet = short_at(0x0B4852);

    (void)node;
    planet_set_flag(planet != NULL ? *planet : 0, 0x800, 0);
    race_set_class(8, 1);
}

/* sub_059f00 */
static void slot08_subf00(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48CF) != NULL)
        *byte_at(0x0B48CF) = 1;
}

/* sub_059f10 and sub_059f20 */
static void slot08_subf10(unsigned short node)
{
    (void)node;
    race_set_class(8, 0);
}

static void slot08_subf20(unsigned short node)
{
    (void)node;
    race_set_class(8, 1);
}

/* sub_059f60 */
static void slot08_subf60(unsigned short list, unsigned short item)
{
    switch (item) {
    case 1:
        choice_set_selected(list, 2, 1);
        choice_set_selected(list, item, 0);
        break;
    case 2:
        choice_set_selected(list, 3, 1);
        choice_set_selected(list, item, 0);
        break;
    case 3:
        choice_set_selected(list, 4, 1);
        choice_set_selected(list, item, 0);
        break;
    case 4:
        choice_set_selected(list, 5, 1);
        choice_set_selected(list, item, 0);
        break;
    case 6:
    case 7:
    case 8:
        choice_set_selected(list, 7, 1);
        choice_set_selected(list, item, 0);
        break;
    default:
        break;
    }
}

/* sub_05a000 */
static void slot08_sub000(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48F6) != NULL)
        *byte_at(0x0B48F6) = 1;
}

/* sub_05a010 */
static void slot08_sub010(unsigned short node)
{
    (void)node;
    race_set_met(8);
}

/* sub_05a020 */
static void slot08_sub020(unsigned short list, unsigned short item)
{
    (void)list;
    if (item == (unsigned short)5 && byte_at(0x0B48D2) != NULL)
        *byte_at(0x0B48D2) = 1;
}

/* sub_05a030 */
static void slot08_sub030(unsigned short list, unsigned short item)
{
    (void)list;
    if (item >= (unsigned short)2 && item <= (unsigned short)4 && byte_at(0x0B48D2) != NULL)
        *byte_at(0x0B48D2) = 1;
}

/* sub_05a050 */
static void slot08_sub050(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4881) != NULL)
        *byte_at(0x0B4881) = 1;
}

static const struct slot_callback slot08_callbacks[] = {
    { 0x059d40u, 2, (void *)slot08_subd40 },
    { 0x059d60u, 0, (void *)slot08_subd60 },
    { 0x059db0u, 0, (void *)slot08_subdb0 },
    { 0x059dc0u, 0, (void *)slot08_subdc0 },
    { 0x059dd0u, 2, (void *)slot08_subdd0 },
    { 0x059e00u, 0, (void *)slot08_sube00 },
    { 0x059e20u, 0, (void *)slot08_sube20 },
    { 0x059e50u, 0, (void *)slot08_sube50 },
    { 0x059e60u, 0, (void *)slot08_sube60 },
    { 0x059ec0u, 0, (void *)slot08_sube50 },
    { 0x059ed0u, 0, (void *)slot08_subed0 },
    { 0x059f00u, 0, (void *)slot08_subf00 },
    { 0x059f10u, 0, (void *)slot08_subf10 },
    { 0x059f20u, 0, (void *)slot08_subf20 },
    { 0x059f60u, 1, (void *)slot08_subf60 },
    { 0x059ff0u, 0, (void *)slot08_sube50 },
    { 0x05a000u, 0, (void *)slot08_sub000 },
    { 0x05a010u, 0, (void *)slot08_sub010 },
    { 0x05a020u, 1, (void *)slot08_sub020 },
    { 0x05a030u, 1, (void *)slot08_sub030 },
    { 0x05a050u, 0, (void *)slot08_sub050 },
};

/* --- ../src/dlg10.c: race 10 (0x5A130-0x5A710) ------------------------------ */
int sub_011ec0(void);          /* story functions the slot schedules */
int sub_012740(void);
int sub_012760(void);
int sub_012780(void);

unsigned short dialog_slot10_topic(void)
{
    unsigned short node = 0xFFFFu;
    short *planet = short_at(0x0B4852);

    if (planet == NULL || !planet_test_flag(*planet, 0x2000)) {
        planet_mark_explored(0x1CD);
        if (planet == NULL || *planet != (short)0x1CD) {
            node = 0x453;
        } else {
            planet_set_flag(*planet, 0x2000, 1);
            node = 0x454;
        }
    } else if (encounter_is_none()) {
        node = 0x459;
    }
    return node;
}

static void dialog_slot10_choices(void)
{
    choice_set_selected(0x8258, 2,
                        (char)((byte_at(0x0B4891) && *byte_at(0x0B4891))
                                   && encounter_is_none()));
    choice_set_selected(0x8258, 3, (char)(byte_at(0x0B488D) && *byte_at(0x0B488D)));
    choice_set_selected(0x8258, 4, (char)(object_is_absent(0x5E) && !race_is_met(10)));
}

void dialog_slot10_run(unsigned short node)
{
    dialog_slot10_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot10_topic() : node);
}

/* sub_05a250 */
static unsigned short slot10_sub250(void)
{
    const unsigned short *chain = (const unsigned short *)data_at(0x0DBA64u, 4 * 2);

    if (chain == NULL)
        return 0xFFFFu;
    return chain[sub_06171c() % 4];
}

/* sub_05a270: the amount of object 0x53 picks the node.  The original leaves the
 * node undefined for an amount outside the table, and so does the port (0xFFFF). */
static unsigned short slot10_sub270(void)
{
    struct object *o = object_get(0x53);
    unsigned amount = o != NULL ? o->amount : 0;

    switch (amount) {
    case 10:
        return 0x4E4;
    case 20:
        return 0x4E5;
    case 30:
        return 0x4E6;
    case 40:
        return 0x4E7;
    case 50:
        return 0x4E8;
    case 60:
        return 0x4E9;
    case 70:
        return 0x4EA;
    case 80:
        return 0x4EB;
    case 90:
        return 0x4EC;
    case 100:
        return 0x4ED;
    default:
        break;
    }
    return 0xFFFFu;
}

/* sub_05a340 */
static unsigned short slot10_sub340(void)
{
    return 0x4EE;
}

/* sub_05a350 */
static unsigned short slot10_sub350(void)
{
    if (object_is_absent(0x65))
        return 0x8270;
    return slot10_sub250();
}

/* sub_05a370 */
static void slot10_sub370(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4886) != NULL)
        *byte_at(0x0B4886) = 1;
    object_mark_used(0x65);
    object_mark_used(0x38);
    queue_schedule_event(sub_012740, 0);
    dialog_end();
}

/* sub_05a3a0 */
static void slot10_sub3a0(unsigned short node)
{
    (void)node;
    queue_schedule_event(sub_012760, 0);
    dialog_end();
}

/* sub_05a3c0 */
static unsigned short slot10_sub3c0(void)
{
    return (unsigned short)(object_test_flag(0x5A, 0x40) ? 0x547 : 0x546);
}

/* sub_05a3f0: the clips, the portrait and the reason the game ends */
static void slot10_sub3f0(unsigned short node)
{
    (void)node;
    if (race_get_dialog_node(10) == (short)3)
        dialog_clip_play(0xE4);
    else
        dialog_clip_play(0xCF);
    dialog_draw_portrait(dialog_portrait_index(10, race_get_dialog_node(10)));
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 8;
}

/* sub_05a440 */
static void slot10_sub440(unsigned short node)
{
    (void)node;
    object_consume(0x3B);
}

/* sub_05a450 */
static void slot10_sub450(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B488D) != NULL)
        *byte_at(0x0B488D) = 1;
}

/* sub_05a460 */
static void slot10_sub460(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B491F) != NULL)
        *byte_at(0x0B491F) = 1;
}

/* sub_05a470 */
static void slot10_sub470(unsigned short node)
{
    (void)node;
    object_consume(0x58);
}

/* sub_05a480 */
static void slot10_sub480(unsigned short node)
{
    (void)node;
    system_set_flag(0x16, 1, 0);
    system_mark_visited(0x16);
    planet_mark_explored(0xA4);
    queue_schedule_event(sub_011ec0, 0);
}

/* sub_05a4c0 */
static void slot10_sub4c0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B491C) != NULL)
        *byte_at(0x0B491C) = 1;
}

/* sub_05a4d0 */
static void slot10_sub4d0(unsigned short node)
{
    (void)node;
    planet_mark_explored(0x5C);
    planet_mark_explored(0x3C6);
}

/* sub_05a4f0, sub_05a500, sub_05a530, sub_05a650 … sub_05a680: consume an object */
static void slot10_sub4f0(unsigned short node)
{
    (void)node;
    object_consume(0x4D);
}

static void slot10_sub500(unsigned short node)
{
    (void)node;
    object_consume(0x49);
    object_consume(0x3C);
}

/* sub_05a520 */
static void slot10_sub520(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B491E) != NULL)
        *byte_at(0x0B491E) = 1;
}

static void slot10_sub530(unsigned short node)
{
    (void)node;
    object_consume(0x3A);
}

/* sub_05a540 */
static void slot10_sub540(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B491D) != NULL)
        *byte_at(0x0B491D) = 1;
}

/* sub_05a550 */
static void slot10_sub550(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48F6) != NULL)
        *byte_at(0x0B48F6) = 1;
}

/* sub_05a560 */
static void slot10_sub560(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4949) != NULL)
        *byte_at(0x0B4949) = 1;
    object_consume(0x56);
}

/* sub_05a580 */
static void slot10_sub580(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4948) != NULL)
        *byte_at(0x0B4948) = 1;
}

/* sub_05a590 */
static void slot10_sub590(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B494B) != NULL)
        *byte_at(0x0B494B) = 1;
}

/* sub_05a5a0 */
static void slot10_sub5a0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B494A) != NULL)
        *byte_at(0x0B494A) = 1;
    queue_schedule_event(sub_012780, 0);
}

/* sub_05a5c0, sub_05a630 */
static void slot10_sub5c0(unsigned short node)
{
    (void)node;
}

/* sub_05a5d0 */
static void slot10_sub5d0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B4883) != NULL)
        *byte_at(0x0B4883) = 1;
    digsite_set_flag((short)digsite_find_by_planet(0x53), 1, 1);
}

/* sub_05a600 */
static void slot10_sub600(unsigned short node)
{
    (void)node;
    digsite_set_flag((short)digsite_find_by_planet(0xDB), 1, 1);
}

/* sub_05a620 */
static void slot10_sub620(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B488C) != NULL)
        *byte_at(0x0B488C) = 1;
}

/* sub_05a640 */
static void slot10_sub640(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48CC) != NULL)
        *byte_at(0x0B48CC) = 1;
}

static void slot10_sub650(unsigned short node)
{
    (void)node;
    object_consume(0x63);
}

static void slot10_sub660(unsigned short node)
{
    (void)node;
    object_consume(0x41);
}

static void slot10_sub670(unsigned short node)
{
    (void)node;
    object_consume(0x4F);
}

static void slot10_sub680(unsigned short node)
{
    (void)node;
    object_consume(0x4E);
}

/* sub_05a690 */
static void slot10_sub690(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B494E) != NULL)
        *byte_at(0x0B494E) = 1;
}

/* sub_05a6a0 */
static unsigned short slot10_sub6a0(void)
{
    return (unsigned short)(object_test_flag(0x54, 0x40) ? 0x4AC : 0x4AE);
}

/* sub_05a6d0 */
static void slot10_sub6d0(unsigned short node)
{
    (void)node;
    race_set_met(10);
}

/* sub_05a6e0: one of four strings of the image (a computed text) */
static unsigned char *slot10_sub6e0(void)
{
    const uint32_t *table = (const uint32_t *)data_at(0x0DBA6Cu, 4 * 4);
    unsigned int va;

    if (table == NULL)
        return NULL;
    va = table[sub_06171c() & 3];
    return (unsigned char *)sc3_data_at(slot_data_ptr, va);
}

/* sub_05a6f0 */
static unsigned short slot10_sub6f0(void)
{
    if ((byte_at(0x0B4894) && *byte_at(0x0B4894)) || (byte_at(0x0B4895) && *byte_at(0x0B4895)))
        return 0x825F;
    return 0x496;
}

static const struct slot_callback slot10_callbacks[] = {
    { 0x05a250u, 2, (void *)slot10_sub250 },
    { 0x05a270u, 2, (void *)slot10_sub270 },
    { 0x05a340u, 2, (void *)slot10_sub340 },
    { 0x05a350u, 2, (void *)slot10_sub350 },
    { 0x05a370u, 0, (void *)slot10_sub370 },
    { 0x05a3a0u, 0, (void *)slot10_sub3a0 },
    { 0x05a3c0u, 2, (void *)slot10_sub3c0 },
    { 0x05a3f0u, 0, (void *)slot10_sub3f0 },
    { 0x05a440u, 0, (void *)slot10_sub440 },
    { 0x05a450u, 0, (void *)slot10_sub450 },
    { 0x05a460u, 0, (void *)slot10_sub460 },
    { 0x05a470u, 0, (void *)slot10_sub470 },
    { 0x05a480u, 0, (void *)slot10_sub480 },
    { 0x05a4c0u, 0, (void *)slot10_sub4c0 },
    { 0x05a4d0u, 0, (void *)slot10_sub4d0 },
    { 0x05a4f0u, 0, (void *)slot10_sub4f0 },
    { 0x05a500u, 0, (void *)slot10_sub500 },
    { 0x05a520u, 0, (void *)slot10_sub520 },
    { 0x05a530u, 0, (void *)slot10_sub530 },
    { 0x05a540u, 0, (void *)slot10_sub540 },
    { 0x05a550u, 0, (void *)slot10_sub550 },
    { 0x05a560u, 0, (void *)slot10_sub560 },
    { 0x05a580u, 0, (void *)slot10_sub580 },
    { 0x05a590u, 0, (void *)slot10_sub590 },
    { 0x05a5a0u, 0, (void *)slot10_sub5a0 },
    { 0x05a5c0u, 0, (void *)slot10_sub5c0 },
    { 0x05a5d0u, 0, (void *)slot10_sub5d0 },
    { 0x05a600u, 0, (void *)slot10_sub600 },
    { 0x05a620u, 0, (void *)slot10_sub620 },
    { 0x05a630u, 0, (void *)slot10_sub5c0 },
    { 0x05a640u, 0, (void *)slot10_sub640 },
    { 0x05a650u, 0, (void *)slot10_sub650 },
    { 0x05a660u, 0, (void *)slot10_sub660 },
    { 0x05a670u, 0, (void *)slot10_sub670 },
    { 0x05a680u, 0, (void *)slot10_sub680 },
    { 0x05a690u, 0, (void *)slot10_sub690 },
    { 0x05a6a0u, 2, (void *)slot10_sub6a0 },
    { 0x05a6d0u, 0, (void *)slot10_sub6d0 },
    { 0x05a6e0u, 2, (void *)slot10_sub6e0 },
    { 0x05a6f0u, 2, (void *)slot10_sub6f0 },
};

/* --- ../src/dlg11.c: race slot 11 (0x5A710-0x5BD3A) --------------------------
 * The "hint" dialogue.  Its 16 {predicate, node} pairs live in the image as
 * `struct hint dat_0dba88[16]` (code pointers, like the callback tables), so the
 * port keeps them as a local table of its own functions - the same shape, the
 * same order, the same rotating cursor `dat_0B4864`. */

/* The text buffer `dat_0e5750` (0x0E5750, 0xC0 bytes) is the image's own, not a
 * copy: `sub_05a810` returns it "as it stands" (../src/dlg11.c:79-82) for node
 * 0xD14, ICOM's "Sir, we've received %sdistress call from the Mycon on %s.", and
 * that line was composed into the image's buffer by the raid's arrive handler
 * (../src/story.c:222, game_story.c sub_010660).  The port used to keep a private
 * 1024-byte buffer here, never written by the story, so ICOM came on the line with
 * an empty text (the Janus-8 alarm).  The longest line the slot composes itself
 * (sub_05a8a0, all ten races unmet) is 147 bytes. */
#define SLOT11_TEXT_VA   0x000E5750u
#define SLOT11_TEXT_SIZE 0xC0u
static char slot11_fallback[SLOT11_TEXT_SIZE];

static char *slot11_text_buffer(void)
{
    char *p = (char *)data_at(SLOT11_TEXT_VA, SLOT11_TEXT_SIZE);

    return p != NULL ? p : slot11_fallback;
}
#define slot11_buffer (slot11_text_buffer())

static unsigned char s11_byte(unsigned int va)
{
    unsigned char *p = byte_at(va);

    return (unsigned char)(p != NULL ? *p : 0);
}

static void s11_set(unsigned int va, unsigned char value)
{
    unsigned char *p = byte_at(va);

    if (p != NULL)
        *p = value;
}

static int s11_int(unsigned int va)
{
    int *p = int_at(va);

    return p != NULL ? *p : 0;
}

static short s11_short(unsigned int va)
{
    short *p = short_at(va);

    return (short)(p != NULL ? *p : 0);
}

static const char *s11_text(unsigned int va)
{
    const char *p = (const char *)sc3_data_at(slot_data_ptr, va);

    return p != NULL ? p : "";
}

/* dat_0dbb08[i] and friends: an array of string pointers in the image. */
static const char *s11_text_array(unsigned int va, unsigned index)
{
    const uint32_t *p = (const uint32_t *)data_at(va + index * 4, 4);

    if (p == NULL)
        return "";
    return s11_text(*p);
}

/* the hint predicates and nodes, forward */
static char hint01_pred(void);
static unsigned short hint01_node(void);
static char hint02_pred(void);
static unsigned short hint02_node(void);
static char hint03_pred(void);
static unsigned short hint03_node(void);
static unsigned short hint04_node(void);
static char hint05_pred(void);
static unsigned short hint05_node(void);
static char hint06_pred(void);
static unsigned short hint06_node(void);
static char hint07_pred(void);
static unsigned short hint07_node(void);
static char hint08_pred(void);
static unsigned short hint08_node(void);
static char hint09_pred(void);
static unsigned short hint09_node(void);
static char hint10_pred(void);
static unsigned short hint10_node(void);
static char hint11_pred(void);
static unsigned short hint11_node(void);
static char hint12_pred(void);
static unsigned short hint12_node(void);
static char hint13_pred(void);
static unsigned short hint13_node(void);
static char hint14_pred(void);
static unsigned short hint14_node(void);
static char hint15_pred(void);
static unsigned short hint15_node(void);
static unsigned short hint00_node(void);

struct slot11_hint {
    char (*pred)(void);
    unsigned short (*node)(void);
};

static const struct slot11_hint hint_table[16] = {
    { NULL, hint00_node },
    { hint01_pred, hint01_node },
    { hint02_pred, hint02_node },
    { hint03_pred, hint03_node },
    { NULL, hint04_node },
    { hint05_pred, hint05_node },
    { hint06_pred, hint06_node },
    { hint07_pred, hint07_node },
    { hint08_pred, hint08_node },
    { hint09_pred, hint09_node },
    { hint10_pred, hint10_node },
    { hint11_pred, hint11_node },
    { hint12_pred, hint12_node },
    { hint13_pred, hint13_node },
    { hint14_pred, hint14_node },
    { hint15_pred, hint15_node },
};

unsigned short dialog_slot11_topic(void)
{
    return 0xDA5;
}

static void dialog_slot11_choices(void)
{
    choice_set_selected(0x857F, 2, (char)(s11_short(0x0B4850) != (short)0x2D));
    choice_set_selected(0x8595, 2, (char)(s11_short(0x0B4860) != (short)-1));
}

void dialog_slot11_run(unsigned short node)
{
    dialog_slot11_choices();
    dialog_run_tree(node == 0xFFFFu ? dialog_slot11_topic() : node);
}

/* sub_05a7a0 */
static void slot11_sub7a0(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 9;
}

/* sub_05a7b0: the cost of joining, formatted into the buffer */
static unsigned char *slot11_sub7b0(void)
{
    snprintf(slot11_buffer, SLOT11_TEXT_SIZE, s11_text(0x0AB578u), (int)cost_get(s11_short(0x0B4852)));
    return (unsigned char *)slot11_buffer;
}

/* sub_05a7e0 */
static void slot11_sub7e0(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0x14;
}

/* sub_05a7f0 */
static void slot11_sub7f0(unsigned short node)
{
    (void)node;
    s11_set(0x0B488D, 1);
}

/* sub_05a800 */
static void slot11_sub800(unsigned short node)
{
    (void)node;
    if (dialog_game_over_code != NULL)
        *dialog_game_over_code = 0x12;
}

/* sub_05a810: the buffer as it stands */
static unsigned char *slot11_sub810(void)
{
    return (unsigned char *)slot11_buffer;
}

/* sub_05a820 */
static void slot11_sub820(unsigned short node)
{
    (void)node;
    s11_set(0x0B48CE, 1);
}

/* sub_05a830 */
static void slot11_sub830(unsigned short node)
{
    (void)node;
    system_set_flag(0x7A, 1, 0);
    system_mark_visited(0x7A);
    planet_mark_explored(0x3A9);
}

/* sub_05a860 */
static void slot11_sub860(unsigned short node)
{
    (void)node;
    object_consume(0x5C);
}

/* sub_05acf0: the two flags of the "asked" state */
static char slot11_subcf0(void)
{
    return (char)((*byte_at(0x0B4888) != 0) && (*byte_at(0x0B4887) == 0));
}

/* sub_05aec0 */
static char slot11_subec0(void)
{
    return (char)((*byte_at(0x0B491E) != 0) && !choice_is_asked(0x6AA, 0));
}

/* sub_05af50 */
static char slot11_subf50(void)
{
    return (char)((*byte_at(0x0B48AC) != 0) && !choice_is_asked(0x4B2, 0));
}

/* sub_05afd0 */
static char slot11_subfd0(void)
{
    return (char)(choice_is_asked(0xD0F, 0) && *byte_at(0x0B4900) == 0);
}

/* sub_05b580: has the player met race 18 */
static char slot11_sub580(void)
{
    return race_test_flag(18, 1);
}

/* sub_05b9a0 */
static char slot11_sub9a0(void)
{
    return (char)(object_test_flag(0x3A, 4) && *byte_at(0x0B4887) == 0);
}

/* sub_05aa20: the next opening topic of the ten races of the first act (0xFFFF
 * = nothing new), then the second act's chain.  The order is the original's:
 * the ten flags, then the queued sub_010c50, then 0x5E's flag, then object 0x3B,
 * then system 0x2D's two answers, then race 22. */
static unsigned short slot11_suba20(void)
{
    if (!sub_0104e0()) {
        if (!race_test_flag(10, 1))
            return 0xD2F;
        if (!race_test_flag(22, 1))
            return 0xD30;
        if (!race_test_flag(23, 1))
            return 0xD34;
        if (!race_test_flag(26, 1))
            return 0xD31;
        if (!race_test_flag(15, 1))
            return 0xD35;
        if (!race_test_flag(19, 1))
            return 0xD32;
        if (!race_test_flag(25, 1))
            return 0xD37;
        if (!race_test_flag(24, 1))
            return 0xD33;
        if (!race_test_flag(1, 1))
            return 0xD36;
        return 0xFFFFu;
    }
    if (queue_is_scheduled(sub_010c50))
        return 0xD2E;
    if (system_test_flag(0x5E, 0x80) && *byte_at(0x0B4893) == 0)
        return 0xD38;
    if (*byte_at(0x0B48AE) == 0 && object_is_absent(0x3B))
        return 0xD3A;
    if (system_test_flag(0x2D, 0x80)) {
        if (*byte_at(0x0B4894) == 0)
            return 0xD3B;
        if (!choice_is_asked(0x77A, 0))
            return 0xD39;
        return 0xFFFFu;
    }
    if (race_test_flag(22, 2) && *byte_at(0x0B490E) == 0)
        return 0xD3C;
    if (race_get_class(22) == (char)2 && !choice_is_asked(0xA0B, 0))
        return 0xD3D;
    return 0xFFFFu;
}

/* sub_05ac00: the second act's opening topics, in the original's order */
static unsigned short slot11_subc00(void)
{
    if (*byte_at(0x0B491D) != 0 && !choice_is_asked(0x8450, 5)
            && !choice_is_asked(0xD48, 0))
        return 0xD48;
    if (race_test_flag(24, 2))
        return 0xD4E;
    if (choice_is_asked(0x33, 0) && !race_test_flag(6, 1))
        return 0xD4F;
    if (system_test_flag(0x75, 0x80) && *byte_at(0x0B4895) == 0)
        return 0xD50;
    if (*byte_at(0x0B48F3) != 0 && !choice_is_asked(0x8450, 4))
        return 0xD51;
    if (choice_is_asked(0x4D5, 0) && !choice_is_asked(0x8E9, 0))
        return 0xD88;
    return 0xFFFFu;
}

/* --- ../src/dlg02.c, dlg08.c, dlg10.c, dlg17.c, dlg18.c, dlg21.c, dlg24.c,
 * dlg25.c: the small handlers the five- and six-line bodies of these slots are
 * (a flag, a class, a marked object, or a two-choice list).  Bound in each
 * slot's own callback table under its original address. --------------------- */

/* dlg02.c: sub_058ab0 - the race joins as class 0 and object 0x41 is used */
static void slot02_subab0(unsigned short node)
{
    (void)node;
    race_set_class(2, 0);
    object_mark_used(0x41);
}

/* dlg02.c: sub_058ad0 */
static void slot02_subad0(unsigned short node)
{
    (void)node;
    race_set_met(2);
}

/* dlg08.c: sub_059ec0 - an empty handler (the node only moves the tree on) */
static void slot08_subec0(unsigned short node)
{
    (void)node;
}

/* dlg08.c: sub_059ff0 - the same */
static void slot08_subff0(unsigned short node)
{
    (void)node;
}

/* dlg10.c: sub_05a630 - empty */
static void slot10_sub630(unsigned short node)
{
    (void)node;
}

/* dlg17.c: sub_05dea0 - the next node depends on one flag */
static int slot17_subea0(void)
{
    return *byte_at(0x0B492B) != 0 ? 0x75D : 0x75E;
}

/* dlg17.c: sub_05dec0 - picking item 0 or 1 moves the highlight on */
static void slot17_subec0(unsigned short list, unsigned short item)
{
    switch (item) {
    case 0:
        choice_set_selected(list, 1, 1);
        choice_set_selected(list, item, 0);
        break;
    case 1:
        choice_set_selected(list, 3, 1);
        choice_set_selected(list, item, 0);
        break;
    default:
        break;
    }
}

/* dlg17.c: sub_05df90 - list 0 lets the choice stand, any other clears it */
static void slot17_subf90(unsigned short list, unsigned short item)
{
    if (list == 0)
        choice_set_selected(list, item, 0);
}

/* dlg18.c: sub_05d2c0 */
static void slot18_sub2c0(unsigned short node)
{
    (void)node;
    if (byte_at(0x0B48F4) != NULL)
        *byte_at(0x0B48F4) = 1;
}

/* dlg21.c: sub_05ddf0 */
static void slot21_subdf0(unsigned short list, unsigned short item)
{
    if (item == (unsigned short)1)
        choice_set_selected(list, item, 0);
}

/* dlg24.c: sub_05f150 / sub_05f1a0 - race 25's colonies lose ten points each */
static void slot24_sub150(unsigned short node)
{
    (void)node;
    colony_adjust_rate_all_race(25, -10);
}

static void slot24_sub1a0(unsigned short node)
{
    (void)node;
    colony_adjust_rate_all_race(25, -10);
}

/* dlg25.c: sub_05f5f0 - item 1 becomes the game-over code */
static void slot25_sub5f0(unsigned short list, unsigned short item)
{
    (void)list;
    if (item == (unsigned short)1) {
        if (short_at(0x0B4856) != NULL)
            *short_at(0x0B4856) = (short)item;
    }
}

/* sub_05a870: how many races are still unmet */
static unsigned char *slot11_sub870(void)
{
    snprintf(slot11_buffer, SLOT11_TEXT_SIZE, s11_text(0x0AB5B8u), 13 - race_met_count());
    return (unsigned char *)slot11_buffer;
}

/* sub_05a8a0: the list of unmet races, built with strcat as the original does */
static unsigned char *slot11_sub8a0(void)
{
    const signed char *races = (const signed char *)data_at(0x0DBA7Cu, 10);
    int n = 0, last = 0;
    unsigned i;

    for (i = 0; i < 10; i++) {
        if (races == NULL || !race_test_flag(races[i], 1)) {
            last = (int)i;
            n++;
        }
    }
    strcpy(slot11_buffer, s11_text(0x0AB624u));
    for (i = 0; i < 10; i++) {
        if (races == NULL || !race_test_flag(races[i], 1)) {
            if (n > 1 && (int)i == last)
                strcat(slot11_buffer, s11_text(n > 2 ? 0x0AB658u : 0x0AB65Cu));
            strcat(slot11_buffer, s11_text_array(0x0B35CCu, (unsigned)(unsigned char)races[i]));
            if (n > 2 && (int)i < last)
                strcat(slot11_buffer, s11_text(0x0AB664u));
        }
    }
    strcat(slot11_buffer, s11_text(0x0AB668u));
    return (unsigned char *)slot11_buffer;
}

/* sub_05aa20 */
static unsigned short hint00_node(void)
{
    if (!sub_0104e0()) {
        if (!race_test_flag(10, 1))
            return 0xD2F;
        if (!race_test_flag(22, 1))
            return 0xD30;
        if (!race_test_flag(23, 1))
            return 0xD34;
        if (!race_test_flag(26, 1))
            return 0xD31;
        if (!race_test_flag(15, 1))
            return 0xD35;
        if (!race_test_flag(19, 1))
            return 0xD32;
        if (!race_test_flag(25, 1))
            return 0xD37;
        if (!race_test_flag(24, 1))
            return 0xD33;
        if (!race_test_flag(1, 1))
            return 0xD36;
        return 0xFFFFu;
    }
    if (queue_is_scheduled(sub_010c50))
        return 0xD2E;
    if (system_test_flag(0x5E, 0x80) && !s11_byte(0x0B4893))
        return 0xD38;
    if (!s11_byte(0x0B48AE) && object_is_absent(0x3B))
        return 0xD3A;
    if (system_test_flag(0x2D, 0x80)) {
        if (!s11_byte(0x0B4894))
            return 0xD3B;
        if (!choice_is_asked(0x77A, 0))
            return 0xD39;
        return 0xFFFFu;
    }
    if (race_test_flag(22, 2) && !s11_byte(0x0B490E))
        return 0xD3C;
    if (race_get_class(22) == (char)2 && !choice_is_asked(0xA0B, 0))
        return 0xD3D;
    return 0xFFFFu;
}

/* sub_05ac00 */
static unsigned short hint04_node(void)
{
    if (s11_byte(0x0B491D) && !choice_is_asked(0x8450, 5) && !choice_is_asked(0xD48, 0))
        return 0xD48;
    if (race_test_flag(24, 2))
        return 0xD4E;
    if (choice_is_asked(0x33, 0) && !race_test_flag(6, 1))
        return 0xD4F;
    if (system_test_flag(0x75, 0x80) && !s11_byte(0x0B4895))
        return 0xD50;
    if (s11_byte(0x0B48F3) && !choice_is_asked(0x8450, 4))
        return 0xD51;
    if (choice_is_asked(0x4D5, 0) && !choice_is_asked(0x8E9, 0))
        return 0xD88;
    return 0xFFFFu;
}

/* sub_05acf0 */
static char hint01_pred(void)
{
    return (char)(s11_byte(0x0B4888) && !s11_byte(0x0B4887));
}

/* sub_05ad10 */
static unsigned short hint01_node(void)
{
    if (choice_is_asked(0x42, 0) && !choice_is_asked(0x83B4, 3))
        return 0xD3E;
    if (!object_test_flag(0x4D, 4)) {
        if (s11_byte(0x0B4925))
            return 0xD3F;
        return 0xFFFFu;
    }
    if (!object_test_flag(0x4D, 0x40)) {
        if (!choice_is_asked(0x84A9, 1) && !s11_byte(0x0B4903))
            return 0xD40;
        if (!s11_byte(0x0B4903) && !choice_is_asked(0x8D5, 0))
            return 0xD41;
        if (!object_test_flag(0x60, 4))
            return 0xD42;
        if (!object_test_flag(0x62, 4))
            return 0xD43;
        if (!object_test_flag(0x61, 4))
            return 0xD44;
        return 0xD45;
    }
    if (s11_byte(0x0B4887))
        return 0xFFFFu;
    if (!choice_is_asked(0x84A9, 2) && !choice_is_asked(0x84A9, 3))
        return 0xD46;
    if ((choice_is_asked(0x84A9, 2) || choice_is_asked(0x84A9, 3)) && !choice_is_asked(0xD47, 0))
        return 0xD47;
    if (object_is_absent(0x4D) && object_test_flag(0x4D, 0x80))
        return 0xD46;
    return 0xFFFFu;
}

/* sub_05aec0 */
static char hint02_pred(void)
{
    return (char)(s11_byte(0x0B491E) && !choice_is_asked(0x6AA, 0));
}

/* sub_05aef0 */
static unsigned short hint02_node(void)
{
    if (!choice_is_asked(0x6A9, 0))
        return 0xD49;
    if (!choice_is_asked(0x6AB, 0))
        return 0xD4A;
    if (!choice_is_asked(0x6AA, 0) && !choice_is_asked(0xD4B, 0))
        return 0xD4B;
    return 0xFFFFu;
}

/* sub_05af50 */
static char hint03_pred(void)
{
    return (char)(s11_byte(0x0B48AC) && !choice_is_asked(0x4B2, 0));
}

/* sub_05af80 */
static unsigned short hint03_node(void)
{
    if (object_is_absent(0x54) && s11_byte(0x0B489A))
        return 0xD4C;
    if (choice_is_asked(0xB3, 0) && !choice_is_asked(0x4B2, 0))
        return 0xD4D;
    return 0xFFFFu;
}

/* sub_05afd0 */
static char hint05_pred(void)
{
    return (char)(choice_is_asked(0xD0F, 0) && !s11_byte(0x0B4900));
}

/* sub_05b000 */
static unsigned short hint05_node(void)
{
    if (!choice_is_asked(0xA7C, 0))
        return 0xD52;
    if (!choice_is_asked(0x81A1, 5))
        return 0xD53;
    if (!s11_byte(0x0B48CA))
        return 0xD54;
    if (s11_byte(0x0B48CE) && !choice_is_asked(0x8450, 7))
        return 0xD55;
    if (object_is_absent(0x4C))
        return 0xD56;
    if (s11_byte(0x0B4900) && !s11_byte(0x0B4901))
        return 0xD58;
    return 0xFFFFu;
}

/* sub_05b0a0 */
static char hint06_pred(void)
{
    return (char)(s11_byte(0x0B48C2) && !colonies_side5_all_flagged()
                  && !choice_is_asked(0xD5B, 0));
}

/* sub_05b0d0 */
static unsigned short hint06_node(void)
{
    if (!choice_is_asked(0x8153, 2))
        return 0xD59;
    if (!s11_byte(0x0B48C0))
        return 0xD5A;
    if (!colonies_side5_all_flagged())
        return 0xD5B;
    return 0xFFFFu;
}

/* sub_05b120 */
static char hint07_pred(void)
{
    return (char)(s11_byte(0x0B48D1) && race_get_class(8) && choice_is_asked(0x80E6, 6));
}

/* sub_05b160 */
static unsigned short hint07_node(void)
{
    if (!s11_byte(0x0B48B0))
        return 0xD5C;
    if (!s11_byte(0x0B48D2) && !choice_is_asked(0xD5D, 0))
        return 0xD5D;
    if (!choice_is_asked(0xA29, 0))
        return 0xD5E;
    if (!choice_is_asked(0x5EF, 0))
        return 0xD60;
    if (!race_test_flag(28, 0x40))
        return 0xD61;
    if (!choice_is_asked(0x855C, 0))
        return 0xD62;
    if (!object_test_flag(0x56, 4))
        return 0xD63;
    if (!object_test_flag(0x52, 4))
        return 0xD64;
    if (!object_test_flag(0x5F, 4) && s11_byte(0x0B4948))
        return 0xD65;
    if (!choice_is_asked(0xCF5, 0) && object_is_absent(0x51) && object_is_absent(0x5F))
        return 0xD66;
    if (s11_byte(0x0B48D0) && !sub_011fb0())
        return 0xD67;
    if (sub_011fb0() && race_get_class(8) && !choice_is_asked(0xD68, 0))
        return 0xD68;
    return 0xFFFFu;
}

/* sub_05b2d0 */
static char hint08_pred(void)
{
    return (char)(choice_is_asked(0x490, 0) && !object_test_flag(0x4B, 4));
}

/* sub_05b300 */
static unsigned short hint08_node(void)
{
    if (!system_test_flag(0x16, 2))
        return 0xD69;
    if (!s11_byte(0x0B48E5) && s11_short(0x0B4850) == (short)0x81)
        return 0xD6A;
    if (!object_test_flag(0x63, 4) && choice_is_asked(0x611, 0))
        return 0xD6B;
    if (!s11_byte(0x0B48E3) && object_is_absent(0x63))
        return 0xD6C;
    return 0xFFFFu;
}

/* sub_05b390 */
static char hint09_pred(void)
{
    return (char)(race_get_class(22) == (char)2 && race_test_flag(2, 0x40)
                  && !s11_byte(0x0B490F) && race_get_class(2));
}

/* sub_05b3e0 */
static unsigned short hint09_node(void)
{
    if (!s11_byte(0x0B489C))
        return 0xD6D;
    if (!s11_byte(0x0B48A9))
        return 0xD6E;
    if (!s11_byte(0x0B48DC) && !s11_byte(0x0B489D))
        return 0xD6F;
    if (!s11_byte(0x0B48A1) && s11_byte(0x0B4900))
        return 0xD70;
    if (s11_byte(0x0B48A1) && !choice_is_asked(0xF8, 0))
        return 0xD71;
    if (s11_byte(0x0B48A1) && s11_byte(0x0B489D) && choice_is_asked(0xF8, 0)
            && !planet_test_flag(0x156, 2))
        return 0xD72;
    if (!object_test_flag(0x41, 4) && choice_is_asked(0x11B, 0))
        return 0xD73;
    if (race_test_flag(14, 0x40)) {
        if (!s11_byte(0x0B48DE) && object_is_absent(0x41))
            return 0xD74;
        if (!choice_is_asked(0x13A, 0))
            return 0xD75;
        if (s11_short(0x0B4852) != (short)0x156 && !choice_is_asked(0x13C, 0)
                && !choice_is_asked(0xD76, 0))
            return 0xD76;
        if (race_get_class(2))
            return 0xD77;
        if (!s11_byte(0x0B48A0))
            return 0xD78;
        if (!s11_byte(0x0B490F))
            return 0xD79;
    }
    return 0xFFFFu;
}

/* sub_05b580 */
static char hint10_pred(void)
{
    return (char)race_test_flag(18, 1);
}

/* sub_05b5a0 */
static unsigned short hint10_node(void)
{
    struct object *o = object_get(0x53);

    if (!planet_test_flag(0x53, 4))
        return 0xD7A;
    if (!planet_test_flag(0xDB, 4))
        return 0xD7B;
    if (!planet_test_flag(0x177, 4))
        return 0xD7C;
    if (!planet_test_flag(0x19B, 4))
        return 0xD7D;
    if (!planet_test_flag(0x202, 4))
        return 0xD7E;
    if (!planet_test_flag(0x235, 4))
        return 0xD7F;
    if (!planet_test_flag(0x285, 4))
        return 0xD80;
    if (!planet_test_flag(0x2D3, 4))
        return 0xD81;
    if (!planet_test_flag(0x314, 4))
        return 0xD82;
    if (object_is_absent(0x53) && object_is_absent(0x44) && object_is_absent(0x45)
            && (o == NULL || o->amount != 100))
        return 0xDA8;
    return 0xFFFFu;
}

/* sub_05b6e0 */
static char hint11_pred(void)
{
    return (char)(sub_011fb0() && !object_test_flag(0x57, 4));
}

/* sub_05b710 */
static unsigned short hint11_node(void)
{
    if (!planet_test_flag(0x53, 4))
        return 0xD83;
    if (system_test_flag(0x52, 1))
        return 0xD84;
    if (!planet_test_flag(0x283, 4) && choice_is_asked(0x424, 0))
        return 0xD85;
    if (object_is_absent(0x45)) {
        if (!object_test_flag(0x3E, 4))
            return 0xD86;
        if (!object_test_flag(0x57, 4))
            return 0xD87;
    }
    return 0xFFFFu;
}

/* sub_05b7c0 */
static char hint12_pred(void)
{
    return (char)(object_is_absent(0x49) && object_is_absent(0x40) && object_is_absent(0x4B)
                  && object_is_absent(0x57));
}

/* sub_05b800 */
static unsigned short hint12_node(void)
{
    if (!choice_is_asked(0xCFB, 0))
        return 0xD89;
    if (!s11_byte(0x0B4899))
        return 0xD8A;
    if (object_is_absent(0x4B))
        return 0xD8B;
    return 0xFFFFu;
}

/* sub_05b850 */
static char hint13_pred(void)
{
    return (char)(s11_byte(0x0B488C) && object_is_absent(0x3E) && !choice_is_asked(0xD93, 0));
}

/* sub_05b880 */
static unsigned short hint13_node(void)
{
    if (s11_byte(0x0B4883) && !choice_is_asked(0x229, 0))
        return 0xD8D;
    if (!object_is_absent(0x38) && !object_test_flag(0x38, 4) && s11_byte(0x0B48B1)
            && choice_is_asked(0x23B, 0))
        return 0xD8E;
    if (!choice_is_asked(0x6D7, 0) && object_is_absent(0x65))
        return 0xD8F;
    if (choice_is_asked(0x82E5, 0) && !choice_is_asked(0xD90, 0))
        return 0xD90;
    if (!object_test_flag(0x55, 4))
        return 0xD91;
    if (object_is_absent(0x55) && (choice_is_asked(0x306, 0) || planet_test_flag(0x86, 4)))
        return 0xD92;
    if (s11_byte(0x0B48AD))
        return 0xD93;
    return 0xFFFFu;
}

/* sub_05b9a0 */
static char hint14_pred(void)
{
    return (char)(object_test_flag(0x3A, 4) && !s11_byte(0x0B4887));
}

/* sub_05b9d0 */
static unsigned short hint14_node(void)
{
    if (!race_get_class(26) && !choice_is_asked(0xD8C, 0))
        return 0xD8C;
    if (choice_is_asked(0x68, 0)) {
        if (!race_test_flag(27, 0x40))
            return 0xD94;
        if (!race_get_class(27)) {
            if (!race_test_flag(14, 1) && !s11_byte(0x0B48E6) && object_is_absent(0x4F))
                return 0xD95;
            if (!choice_is_asked(0x667, 0) && object_is_absent(0x4E))
                return 0xD96;
            if (object_is_absent(0x59) && !object_test_flag(0x4D, 0x80))
                return 0xD98;
            if (!s11_byte(0x0B4887) && object_test_flag(0x4D, 0x80))
                return 0xD99;
        }
    }
    return 0xFFFFu;
}

/* sub_05bae0 */
static char hint15_pred(void)
{
    return (char)system_test_flag(0x7A, 4);
}

/* sub_05bb00 */
static unsigned short hint15_node(void)
{
    struct object *o = object_get(0x53);

    if (!system_test_flag(0x82, 2))
        return 0xD9A;
    if (!object_test_flag(0x39, 4))
        return 0xD9B;
    if (!s11_byte(0x0B490A))
        return 0xD9C;
    if (!choice_is_asked(0x998, 0))
        return 0xD9D;
    if (!system_test_flag(0x83, 2) && choice_is_asked(0xD1B, 0))
        return 0xD9F;
    if (object_is_absent(0x53) && object_is_absent(0x44) && object_is_absent(0x45)) {
        if (o != NULL && o->amount != 100)
            return 0xD9E;
        if (s11_short(0x0B4852) == (short)0x3F5)
            return 0xDA1;
        return 0xDA0;
    }
    if (s11_byte(0x0B4890)) {
        if (!race_test_flag(9, 0x40))
            return 0xDA2;
        if (!object_is_absent(0x5E))
            return 0xDA3;
        if (!race_met_enough())
            return 0xDA4;
        return 0xDA5;
    }
    return 0xFFFFu;
}

/* sub_05bc40: the cursor rotates through the sixteen hints */
static int slot11_next_cursor(void)
{
    int *cursor = int_at(0x0B4864);
    int n;

    if (cursor == NULL)
        return 0;
    n = ++(*cursor);
    if (n == 16)
        *cursor = 0;
    return *cursor;
}

/* sub_05bc70: walk the hints from the cursor and take the first node they give */
static unsigned short slot11_hint_walk(void)
{
    int *cursor = int_at(0x0B4864);
    int start = cursor != NULL ? *cursor : 0;
    int i = start;
    unsigned short node = 0xFFFFu;

    do {
        slot11_next_cursor();
        if (hint_table[i].pred == NULL || hint_table[i].pred())
            node = hint_table[i].node();
        if (node != 0xFFFFu)
            return node;
        i = cursor != NULL ? *cursor : 0;
        if (i == start)
            break;
    } while (node == 0xFFFFu);
    return 0xDA5;
}

/* sub_05bcd0 */
static unsigned short slot11_subcd0(void)
{
    return (unsigned short)s11_short(0x0B4860);
}

/* sub_05bce0, sub_05bd00 and sub_05bd20: a random line out of a list of the image */
static unsigned char *slot11_subce0(void)
{
    return (unsigned char *)s11_text_array(0x0DBB08u, (unsigned)sub_06171c() % 11);
}

static unsigned char *slot11_subd00(void)
{
    return (unsigned char *)s11_text_array(0x0DBB34u, (unsigned)sub_06171c() % 15);
}

static unsigned char *slot11_subd20(void)
{
    return (unsigned char *)s11_text_array(0x0DBB70u, (unsigned)sub_06171c() % 12);
}

/* sub_05A7F0 is not referenced by any table of the image (the same happens in
 * slot 5/16); it stays as code of the module. */
static const void *const slot11_unreferenced[] = {
    (void *)slot11_sub7f0,
};

static const struct slot_callback slot11_callbacks[] = {
    { 0x05a7a0u, 0, (void *)slot11_sub7a0 },
    { 0x05a7b0u, 2, (void *)slot11_sub7b0 },
    { 0x05a7e0u, 0, (void *)slot11_sub7e0 },

    { 0x05a800u, 0, (void *)slot11_sub800 },
    { 0x05a810u, 2, (void *)slot11_sub810 },
    { 0x05a820u, 0, (void *)slot11_sub820 },
    { 0x05a830u, 0, (void *)slot11_sub830 },
    { 0x05a860u, 0, (void *)slot11_sub860 },
    { 0x05a870u, 2, (void *)slot11_sub870 },
    { 0x05a8a0u, 2, (void *)slot11_sub8a0 },
    { 0x05bc70u, 2, (void *)slot11_hint_walk },
    { 0x05bcd0u, 2, (void *)slot11_subcd0 },
    { 0x05bce0u, 2, (void *)slot11_subce0 },
    { 0x05bd00u, 2, (void *)slot11_subd00 },
    { 0x05bd20u, 2, (void *)slot11_subd20 },
};

int dialog_slots_init(const sc3_data *data)
{
    slot_data = data;
    dat_0b488d = (unsigned char *)sc3_data_at(data, 0x0B488Du);
    dat_0b488e = (unsigned char *)sc3_data_at(data, 0x0B488Eu);
    dat_0b4896 = (unsigned char *)sc3_data_at(data, 0x0B4896u);
    dat_0b4898 = (unsigned char *)sc3_data_at(data, 0x0B4898u);
    dat_0b48c8 = (unsigned char *)sc3_data_at(data, 0x0B48C8u);
    dat_0b4880 = (unsigned char *)sc3_data_at(data, 0x0B4880u);
    dat_0b4891 = (unsigned char *)sc3_data_at(data, 0x0B4891u);
    dat_0b489a = (unsigned char *)sc3_data_at(data, 0x0B489Au);
    dat_0b489b = (unsigned char *)sc3_data_at(data, 0x0B489Bu);
    dat_0b48ab = (unsigned char *)sc3_data_at(data, 0x0B48ABu);
    dat_0b48ac = (unsigned char *)sc3_data_at(data, 0x0B48ACu);
    dat_0b48d4 = (unsigned *)sc3_data_at_n(data, 0x0B48D4u, sizeof(unsigned));
    dat_0b4920 = (unsigned char *)sc3_data_at(data, 0x0B4920u);
    dat_0b4930 = (int *)sc3_data_at_n(data, 0x0B4930u, sizeof(int));
    dialog_game_over_code = (int *)sc3_data_at(data, 0x0B4856u);
    if (dat_0b488d == NULL || dat_0b488e == NULL || dat_0b4896 == NULL
            || dat_0b4898 == NULL || dat_0b48c8 == NULL || dat_0b4891 == NULL)
        return -1;

    slots_bound = 0;
    slots_unbound = 0;
    slot_data_ptr = data;
    ptr_cache_n = 0;
    race_dialog_table[0].topic = dialog_slot00_topic;
    race_dialog_table[0].run = dialog_slot00_run;
    race_dialog_table[1].topic = dialog_slot01_topic;
    race_dialog_table[1].run = dialog_slot01_run;
    race_dialog_table[12].topic = dialog_slot12_topic;
    race_dialog_table[12].run = dialog_slot12_run;
    race_dialog_table[9].topic = dialog_slot09_topic;
    race_dialog_table[9].run = dialog_slot09_run;
    race_dialog_table[17].topic = dialog_slot17_topic;
    race_dialog_table[17].run = dialog_slot17_run;
    race_dialog_table[21].topic = dialog_slot21_topic;
    race_dialog_table[21].run = dialog_slot21_run;
    race_dialog_table[23].topic = dialog_slot23_topic;
    race_dialog_table[23].run = dialog_slot23_run;
    race_dialog_table[20].topic = dialog_slot20_topic;
    race_dialog_table[20].run = dialog_slot20_run;
    race_dialog_table[11].topic = dialog_slot11_topic;
    race_dialog_table[11].run = dialog_slot11_run;
    race_dialog_table[10].topic = dialog_slot10_topic;
    race_dialog_table[10].run = dialog_slot10_run;
    race_dialog_table[8].topic = dialog_slot08_topic;
    race_dialog_table[8].run = dialog_slot08_run;
    race_dialog_table[8].voice = (int (*)(unsigned short, unsigned short))dialog_slot08_voice;
    race_dialog_table[6].topic = dialog_slot06_topic;
    race_dialog_table[6].run = dialog_slot06_run;
    race_dialog_table[6].voice = (int (*)(unsigned short, unsigned short))dialog_slot06_voice;
    race_dialog_table[13].topic = dialog_slot13_topic;
    race_dialog_table[13].run = dialog_slot13_run;
    race_dialog_table[5].topic = dialog_slot05_16_topic;
    race_dialog_table[5].run = dialog_slot05_16_run;
    race_dialog_table[16].topic = dialog_slot05_16_topic;
    race_dialog_table[16].run = dialog_slot05_16_run;
    race_dialog_table[25].topic = dialog_slot25_topic;
    race_dialog_table[25].run = dialog_slot25_run;
    race_dialog_table[22].topic = dialog_slot22_topic;
    race_dialog_table[22].run = dialog_slot22_run;
    race_dialog_table[15].topic = dialog_slot15_topic;
    race_dialog_table[15].run = dialog_slot15_run;
    race_dialog_table[26].topic = dialog_slot26_topic;
    race_dialog_table[26].run = dialog_slot26_run;
    race_dialog_table[24].topic = dialog_slot24_topic;
    race_dialog_table[24].run = dialog_slot24_run;
    race_dialog_table[2].topic = dialog_slot02_topic;
    race_dialog_table[2].run = dialog_slot02_run;
    race_dialog_table[2].voice = (int (*)(unsigned short, unsigned short))dialog_slot02_voice;
    race_dialog_table[4].topic = dialog_slot04_topic;
    race_dialog_table[4].run = dialog_slot04_run;
    race_dialog_table[4].voice = (int (*)(unsigned short, unsigned short))dialog_slot04_voice;
    race_dialog_table[19].topic = dialog_slot19_topic;
    race_dialog_table[19].run = dialog_slot19_run;
    race_dialog_table[18].topic = dialog_slot18_topic;
    race_dialog_table[18].run = dialog_slot18_run;
    race_dialog_table[7].topic = dialog_slot07_topic;
    race_dialog_table[7].run = dialog_slot07_run;
    race_dialog_table[7].voice = (int (*)(unsigned short, unsigned short))dialog_slot07_voice;
    race_dialog_table[14].topic = dialog_slot14_topic;
    race_dialog_table[14].run = dialog_slot14_run;
    race_dialog_table[27].topic = dialog_slot27_topic;
    race_dialog_table[27].run = dialog_slot27_run;
    race_dialog_table[27].voice = (int (*)(unsigned short, unsigned short))dialog_slot27_voice;
    if (bind_slot_table(data, slot0_callbacks,
                        (int)(sizeof(slot0_callbacks) / sizeof(slot0_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot1_callbacks,
                        (int)(sizeof(slot1_callbacks) / sizeof(slot1_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot9_callbacks,
                        (int)(sizeof(slot9_callbacks) / sizeof(slot9_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot17_callbacks,
                        (int)(sizeof(slot17_callbacks) / sizeof(slot17_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot21_callbacks,
                        (int)(sizeof(slot21_callbacks) / sizeof(slot21_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot23_callbacks,
                        (int)(sizeof(slot23_callbacks) / sizeof(slot23_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot20_callbacks,
                        (int)(sizeof(slot20_callbacks) / sizeof(slot20_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot27_callbacks,
                        (int)(sizeof(slot27_callbacks) / sizeof(slot27_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot14_callbacks,
                        (int)(sizeof(slot14_callbacks) / sizeof(slot14_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot07_callbacks,
                        (int)(sizeof(slot07_callbacks) / sizeof(slot07_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot18_callbacks,
                        (int)(sizeof(slot18_callbacks) / sizeof(slot18_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot19_callbacks,
                        (int)(sizeof(slot19_callbacks) / sizeof(slot19_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot02_callbacks,
                        (int)(sizeof(slot02_callbacks) / sizeof(slot02_callbacks[0]))) != 0)
        return -1;
    /* Slot 4's eighteen handlers were defined and never bound, so the image's
     * node-callback table kept NULLs at dword indices 22..35 and any conversation
     * that reached one printed "UNPORTED node callback" and stopped (the nodes are
     * 345, 365, 402, 409, 418, 448, 462, 518, 540, 550, 552, 557, 570, 573, 591
     * and 621 - mostly race 2's; four of its addresses live in the list and
     * dynamic tables instead, which `bind_function` also fills). */
    if (bind_slot_table(data, slot04_callbacks,
                        (int)(sizeof(slot04_callbacks) / sizeof(slot04_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot24_callbacks,
                        (int)(sizeof(slot24_callbacks) / sizeof(slot24_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot26_callbacks,
                        (int)(sizeof(slot26_callbacks) / sizeof(slot26_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot15_callbacks,
                        (int)(sizeof(slot15_callbacks) / sizeof(slot15_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot22_callbacks,
                        (int)(sizeof(slot22_callbacks) / sizeof(slot22_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot25_callbacks,
                        (int)(sizeof(slot25_callbacks) / sizeof(slot25_callbacks[0]))) != 0)
        return -1;
    (void)slot05_16_unreferenced;
    if (bind_slot_table(data, slot05_16_callbacks,
                        (int)(sizeof(slot05_16_callbacks) / sizeof(slot05_16_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot13_callbacks,
                        (int)(sizeof(slot13_callbacks) / sizeof(slot13_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot06_callbacks,
                        (int)(sizeof(slot06_callbacks) / sizeof(slot06_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot08_callbacks,
                        (int)(sizeof(slot08_callbacks) / sizeof(slot08_callbacks[0]))) != 0)
        return -1;
    if (bind_slot_table(data, slot10_callbacks,
                        (int)(sizeof(slot10_callbacks) / sizeof(slot10_callbacks[0]))) != 0)
        return -1;
    (void)slot11_unreferenced;
    if (bind_slot_table(data, slot11_callbacks,
                        (int)(sizeof(slot11_callbacks) / sizeof(slot11_callbacks[0]))) != 0)
        return -1;
    bind_slot_table(data, shared_callbacks,
                    (int)(sizeof(shared_callbacks) / sizeof(shared_callbacks[0])));
    return 0;
}
