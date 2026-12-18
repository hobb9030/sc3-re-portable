/* The 27 ship classes of HyperMelee: the image's templates, the catalogue and
 * the table that ties a class to its five routines.
 *
 * The image keeps, at 0x0C1218, an array of 27 pointers to 0x5A-byte templates
 * (`struct mship`: speed, crew, energy, the five function addresses, the sprite
 * sets, the sounds) and at 0x0C16A4 a 27-entry catalogue (`struct
 * melee_class_info`).  `melee_battle_bind` copies the templates into the port's
 * own records - a battle owns its ships' state, and nothing may write into the
 * image's data through a template - and translates their five function
 * addresses through `melee_class_ops`.
 *
 * The table below is *hand-written*, one row per class, because a class's
 * behaviour is a choice of functions and the port has no way to derive it: the
 * address each row names is the one the image's template holds, and the self
 * test compares the two, so a wrong row cannot pass unnoticed.
 *
 * The rows are the port's picture of `..\src\weights`: the weapon module is
 * game_melee_w_049.c .. game_melee_w_055.c (a mechanical translation of
 * ../src/w4*.c and w5*.c), and the AI of every class is the module's too.
 */
#include "game_melee_battle.h"

#include "game_melee_w_api.h"

#include "sc3/sc3_data.h"

#include <stddef.h>
#include <string.h>

#define VA_SHIP_DEFS   0x000C1218u
#define VA_CLASS_INFO  0x000C16A4u
#define CLASS_INFO_SIZE 0x16
#define SHIP_TEMPLATE_SIZE 0x5A

struct melee_ship melee_ship_templates[MELEE_SHIP_CLASSES];
struct melee_ship *melee_ship_defs[MELEE_SHIP_CLASSES];
struct melee_ship_class melee_classes[MELEE_SHIP_CLASSES];
struct melee_ship melee_ships[2];
/* The ships in a battle, `[2][25]`: the image's own array at 0x0E5E50
 * (`melee_rosters` of ../src), bound by `melee_battle_bind`.  It has to be the
 * image's: an encounter's fight fills it (`sub_014d80`, game_encounter.c) and
 * reads it back (`sub_014ee0`), and the battle keeps it up to date in between
 * (`game_frame_update` writes the crew back, a lost ship's slot is closed).  A
 * private array here left the campaign's battle with empty rosters - the write
 * of the crew at the end of a round went through NULL (KNOWN-ISSUES A2).  The
 * private array below only stands in until the image is bound. */
static unsigned char *melee_rosters_unbound[2][25];
unsigned char *(*melee_rosters)[25] = melee_rosters_unbound;

void melee_rosters_bind(void *image_array)
{
    melee_rosters = image_array != NULL ? (unsigned char *(*)[25])image_array
                                        : melee_rosters_unbound;
}

static const struct melee_class_info *class_info_table;

/* --- the table ----------------------------------------------------------- */
/* One row per class: the five addresses the image's template holds, then the
 * port's five routines.  `sub_04a220` is the function of the address 0x4A220,
 * so a row can be read against `../src`, and 0 means the image has none. */

/* The image's own signatures do not always match the five slots: a char where
 * the port wants unsigned char, an int where it wants unsigned char, a
 * function that ignores its argument where the slot passes one.  The casts
 * say so once, here, and the rows below stay readable as the image's. */
#define PRE(fn)  ((void (*)(struct melee_obj *))(fn))
#define SPEC(fn) PRE(fn)
#define INIT(fn) PRE(fn)
#define WEAP(fn) ((unsigned char (*)(struct melee_obj *, struct melee_obj **))(fn))
#define AIF(fn)  ((void (*)(struct melee_obj *, struct melee_ai *, int))(fn))

static const struct melee_class_ops class_ops[MELEE_SHIP_CLASSES] = {
    [0] = { 0x4A220, 0x00000, 0x4A040, 0x4A3E0, 0x4A100,
            PRE(sub_04a220), NULL, WEAP(sub_04a040), INIT(sub_04a3e0), AIF(sub_04a100) },
    [1] = { 0x4AF70, 0x4A720, 0x4A5E0, 0x4AFD0, 0x4A6D0,
            PRE(sub_04af70), SPEC(sub_04a720), WEAP(sub_04a5e0), INIT(sub_04afd0), AIF(sub_04a6d0) },
    [2] = { 0x4B710, 0x4B870, 0x4B000, 0x4B8C0, 0x4B4F0,
            PRE(sub_04b710), SPEC(sub_04b870), WEAP(sub_04b000), INIT(sub_04b8c0), AIF(sub_04b4f0) },
    [3] = { 0x4BCB0, 0x4BCC0, 0x4B900, 0x4BCF0, 0x4BC60,
            PRE(sub_04bcb0), SPEC(sub_04bcc0), WEAP(sub_04b900), INIT(sub_04bcf0), AIF(sub_04bc60) },
    [4] = { 0x4C290, 0x4C720, 0x4BD20, 0x4C770, 0x4C050,
            PRE(sub_04c290), SPEC(sub_04c720), WEAP(sub_04bd20), INIT(sub_04c770), AIF(sub_04c050) },
    [5] = { 0x4C9F0, 0x4CA30, 0x4C7B0, 0x4CA90, 0x4C8E0,
            PRE(sub_04c9f0), SPEC(sub_04ca30), WEAP(sub_04c7b0), INIT(sub_04ca90), AIF(sub_04c8e0) },
    [6] = { 0x4CC80, 0x4D560, 0x4CAD0, 0x4D760, 0x4CB90,
            PRE(sub_04cc80), SPEC(sub_04d560), WEAP(sub_04cad0), INIT(sub_04d760), AIF(sub_04cb90) },
    [7] = { 0x4E1F0, 0x4E6D0, 0x4DBD0, 0x4E720, 0x4DD70,
            PRE(sub_04e1f0), SPEC(sub_04e6d0), WEAP(sub_04dbd0), INIT(sub_04e720), AIF(sub_04dd70) },
    [8] = { 0x4E8F0, 0x4EA20, 0x4E760, 0x4EA30, 0x4E7F0,
            PRE(sub_04e8f0), SPEC(sub_04ea20), WEAP(sub_04e760), INIT(sub_04ea30), AIF(sub_04e7f0) },
    [9] = { 0x00000, 0x4EE10, 0x4ECD0, 0x4EE40, 0x4EDA0,
            NULL, SPEC(sub_04ee10), WEAP(sub_04ecd0), INIT(sub_04ee40), AIF(sub_04eda0) },
    [10] = { 0x4F570, 0x4F500, 0x4F160, 0x4F5B0, 0x4F210,
             PRE(sub_04f570), SPEC(sub_04f500), WEAP(sub_04f160), INIT(sub_04f5b0), AIF(sub_04f210) },
    [11] = { 0x4FAE0, 0x4FC60, 0x4F5E0, 0x4FD20, 0x4F9A0,
             PRE(sub_04fae0), SPEC(sub_04fc60), WEAP(sub_04f5e0), INIT(sub_04fd20), AIF(sub_04f9a0) },
    [12] = { 0x4FF90, 0x500E0, 0x4FD60, 0x500F0, 0x4FE10,
             PRE(sub_04ff90), SPEC(sub_0500e0), WEAP(sub_04fd60), INIT(sub_0500f0), AIF(sub_04fe10) },
    [13] = { 0x00000, 0x504B0, 0x50400, 0x50520, 0x502E0,
             NULL, SPEC(sub_0504b0), WEAP(sub_050400), INIT(sub_050520), AIF(sub_0502e0) },
    [14] = { 0x51B10, 0x00000, 0x50A70, 0x51BF0, 0x50C60,
             PRE(sub_051b10), NULL, WEAP(sub_050a70), INIT(sub_051bf0), AIF(sub_050c60) },
    [15] = { 0x51F70, 0x524B0, 0x51C30, 0x52520, 0x51D80,
             PRE(sub_051f70), SPEC(sub_0524b0), WEAP(sub_051c30), INIT(sub_052520), AIF(sub_051d80) },
    [16] = { 0x52A90, 0x52BE0, 0x52590, 0x52C70, 0x52690,
             PRE(sub_052a90), SPEC(sub_052be0), WEAP(sub_052590), INIT(sub_052c70), AIF(sub_052690) },
    [17] = { 0x52F30, 0x53010, 0x52CB0, 0x53200, 0x52DD0,
             PRE(sub_052f30), SPEC(sub_053010), WEAP(sub_052cb0), INIT(sub_053200), AIF(sub_052dd0) },
    [18] = { 0x00000, 0x53900, 0x53850, 0x53960, 0x53780,
             NULL, SPEC(sub_053900), WEAP(sub_053850), INIT(sub_053960), AIF(sub_053780) },
    [19] = { 0x00000, 0x53D50, 0x53990, 0x53DB0, 0x53D00,
             NULL, SPEC(sub_053d50), WEAP(sub_053990), INIT(sub_053db0), AIF(sub_053d00) },
    [20] = { 0x00000, 0x546F0, 0x53E00, 0x54750, 0x545C0,
             NULL, SPEC(sub_0546f0), WEAP(sub_053e00), INIT(sub_054750), AIF(sub_0545c0) },
    [21] = { 0x54B00, 0x00000, 0x54790, 0x54C40, 0x54960,
             PRE(sub_054b00), NULL, WEAP(sub_054790), INIT(sub_054c40), AIF(sub_054960) },
    [22] = { 0x54FE0, 0x54F80, 0x54E20, 0x55100, 0x54ED0,
             PRE(sub_054fe0), SPEC(sub_054f80), WEAP(sub_054e20), INIT(sub_055100), AIF(sub_054ed0) },
    [23] = { 0x553A0, 0x556C0, 0x55130, 0x55740, 0x55270,
             PRE(sub_0553a0), SPEC(sub_0556c0), WEAP(sub_055130), INIT(sub_055740), AIF(sub_055270) },
    [24] = { 0x55B50, 0x55CE0, 0x55780, 0x55D40, 0x55930,
             PRE(sub_055b50), SPEC(sub_055ce0), WEAP(sub_055780), INIT(sub_055d40), AIF(sub_055930) },
    [25] = { 0x00000, 0x4DB30, 0x4DA80, 0x4DBA0, 0x4D960,
             NULL, SPEC(sub_04db30), WEAP(sub_04da80), INIT(sub_04dba0), AIF(sub_04d960) },
    [26] = { 0x535E0, 0x535F0, 0x53240, 0x53620, 0x53590,
             PRE(sub_0535e0), SPEC(sub_0535f0), WEAP(sub_053240), INIT(sub_053620), AIF(sub_053590) },
};

const struct melee_class_ops *melee_class_behaviour(int cls)
{
    if (cls < 1 || cls > MELEE_SHIP_CLASSES)
        return NULL;
    return &class_ops[cls - 1];
}

const struct melee_class_info *melee_class_record(int cls)
{
    if (class_info_table == NULL || cls < 1 || cls > MELEE_SHIP_CLASSES)
        return NULL;
    return (const struct melee_class_info *)((const unsigned char *)class_info_table
                                             + (size_t)(cls - 1) * CLASS_INFO_SIZE);
}

int melee_battle_template_va(int cls)
{
    const unsigned char *p;
    uint32_t va;

    if (melee_image == NULL || cls < 1 || cls > MELEE_SHIP_CLASSES)
        return -1;
    p = melee_image + (VA_SHIP_DEFS - melee_image_base) + (size_t)(cls - 1) * 4;
    va = *(const uint32_t *)p;
    return (int)va;
}

/* --- reading the templates ----------------------------------------------- */
static char *image_string(uint32_t va)
{
    if (va < melee_image_base || va >= melee_image_end)
        return NULL;
    return (char *)(melee_image + (va - melee_image_base));
}

/* The image's 0x5A-byte template as the port's record.  The five function
 * addresses are replaced by the class's routines; everything else is copied
 * field by field, so the port's struct (which is not packed) can hold it. */
static void template_to_ship(int cls, const unsigned char *p, struct melee_ship *s)
{
    const struct melee_class_ops *ops = &class_ops[cls - 1];

    memset(s, 0, sizeof(*s));
    s->cls = *(const unsigned short *)(p + 0x00);
    s->name = image_string(*(const uint32_t *)(p + 0x02));
    s->tooltip = image_string(*(const uint32_t *)(p + 0x06));
    s->f0a = image_string(*(const uint32_t *)(p + 0x0A));
    s->catalogue = image_string(*(const uint32_t *)(p + 0x0E));
    s->ent = NULL;                              /* +0x12: runtime            */
    s->keys = *(const signed char *)(p + 0x16);
    s->flags = p[0x17];
    s->flags2 = p[0x18];
    s->weapon_wait = *(const signed char *)(p + 0x19);
    s->special_wait = *(const signed char *)(p + 0x1A);
    s->regen_wait = *(const signed char *)(p + 0x1B);
    s->f1c = p[0x1C];
    s->f1d = p[0x1D];
    s->f1e = p[0x1E];
    s->regen = *(const signed char *)(p + 0x1F);
    s->weapon_cost = *(const signed char *)(p + 0x20);
    s->f21 = *(const signed char *)(p + 0x21);
    s->regen_reload = *(const signed char *)(p + 0x22);
    s->turn_reload = p[0x23];
    s->turn_rate = p[0x24];
    s->thrust_reload = p[0x25];
    s->weapon_reload = *(const signed char *)(p + 0x26);
    s->special_reload = *(const signed char *)(p + 0x27);
    s->mass = p[0x28];
    s->side = *(const unsigned short *)(p + 0x29);
    s->crew = *(const signed char *)(p + 0x2B);
    s->max_crew = *(const signed char *)(p + 0x2C);
    s->energy = *(const signed char *)(p + 0x2D);
    s->max_energy = *(const signed char *)(p + 0x2E);
    s->pre = ops->pre;
    s->special = ops->special;
    s->weapon = ops->weapon;
    s->init = ops->init;
    s->input = NULL;                            /* +0x3F: the device         */
    s->ai = ops->ai;
    s->f47 = *(const unsigned short *)(p + 0x47);
    s->f49 = *(const unsigned short *)(p + 0x49);
    memcpy(s->sprites, p + 0x4B, 5);
    memcpy(s->sfx, p + 0x50, sizeof(s->sfx));
    s->death_sfx = *(const short *)(p + 0x58);
}

/* The addresses the image holds for a class: used by the self test to prove the
 * table above is the image's table. */
int melee_template_addresses(int cls, uint32_t *pre, uint32_t *special, uint32_t *weapon,
                             uint32_t *init, uint32_t *ai)
{
    const unsigned char *p;

    if (melee_image == NULL || cls < 1 || cls > MELEE_SHIP_CLASSES)
        return -1;
    p = melee_image + (melee_battle_template_va(cls) - (int)melee_image_base);
    if (pre)
        *pre = *(const uint32_t *)(p + 0x2F);
    if (special)
        *special = *(const uint32_t *)(p + 0x33);
    if (weapon)
        *weapon = *(const uint32_t *)(p + 0x37);
    if (init)
        *init = *(const uint32_t *)(p + 0x3B);
    if (ai)
        *ai = *(const uint32_t *)(p + 0x43);
    return 0;
}

int melee_battle_load_ship_defs(const struct sc3_data *exe_image)
{
    int i;

    class_info_table = (const struct melee_class_info *)sc3_data_at_n(
        exe_image, VA_CLASS_INFO, MELEE_SHIP_CLASSES * CLASS_INFO_SIZE);
    if (class_info_table == NULL)
        return -1;
    for (i = 0; i < MELEE_SHIP_CLASSES; i++) {
        const unsigned char *entry = (const unsigned char *)sc3_data_at_n(
            exe_image, VA_SHIP_DEFS + (uint32_t)i * 4, 4);
        uint32_t va;
        const unsigned char *tpl;

        if (entry == NULL)
            return -1;
        va = *(const uint32_t *)entry;
        tpl = (const unsigned char *)sc3_data_at_n(exe_image, va, SHIP_TEMPLATE_SIZE);
        if (tpl == NULL)
            return -1;
        template_to_ship(i + 1, tpl, &melee_ship_templates[i]);
        melee_ship_defs[i] = &melee_ship_templates[i];
        melee_classes[i].avail = class_info_table[i].available;
        melee_classes[i].cost = class_info_table[i].cost;
    }
    melee_fleet[0] = &melee_ships[0];
    melee_fleet[1] = &melee_ships[1];
    /* The two players' devices are the menu bar's `player_input` (one array -
     * see game_melee_battle.h); `menubar_init_world` clears it. */
    return 0;
}
