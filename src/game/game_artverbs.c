/* The verbs of the artifacts - see game_artverbs.h.
 *
 * The bodies are `../src/artverb1.c`, `../src/artverb2.c` and the draft
 * `../src/wip/artmmrn.c` with the four porting edits PORTING.md lists: the
 * globals become pointers bound inside the image, `sprintf` gets a bound, the
 * `struct ship` `state` field is the port's `crew` (+0x01), and the one
 * unchecked `colony_find` is guarded.  The texts keep the `dat_0aXXXX` names of
 * the reconstruction so a body can be read against it line for line.
 */
#include "game_artverbs.h"

#include "game_colony.h"
#include "game_dialog.h"
#include "game_fleet.h"
#include "game_encounter.h"
#include "game_hooks.h"
#include "game_iface.h"
#include "game_orbit.h"     /* menu_object */
#include "game_objects.h"
#include "game_queue.h"
#include "game_story.h"     /* the story functions the verbs schedule */
#include "game_tctx.h"
#include "game_world.h"

#include <stdio.h>
#include <string.h>

static const sc3_data *art_data;

/* A text of the image as a host string (a plain `char *`, which `text_printf`
 * and `text_get` both accept), or NULL. */
static char *art_str(uint32_t va)
{
    return (char *)sc3_data_at(art_data, va);
}

/* A byte of the image, for the story flags and the composed-text buffer. */
static char *art_byte(uint32_t va)
{
    return (char *)sc3_data_at(art_data, va);
}

/* --- the texts of the module (../src/artverb.h) -------------------------- */
#define dat_0a7118 art_str(0x000A7118u)
#define dat_0a7120 art_str(0x000A7120u)
#define dat_0a713c art_str(0x000A713Cu)
#define dat_0a7144 art_str(0x000A7144u)
#define dat_0a7250 art_str(0x000A7250u)
#define dat_0a728c art_str(0x000A728Cu)
#define dat_0a7298 art_str(0x000A7298u)
#define dat_0a72a4 art_str(0x000A72A4u)
#define dat_0a72e8 art_str(0x000A72E8u)
#define dat_0a7344 art_str(0x000A7344u)
#define dat_0a73a8 art_str(0x000A73A8u)
#define dat_0a73b4 art_str(0x000A73B4u)
#define dat_0a73c0 art_str(0x000A73C0u)
#define dat_0a7410 art_str(0x000A7410u)
#define dat_0a74f4 art_str(0x000A74F4u)
#define dat_0a7540 art_str(0x000A7540u)
#define dat_0a7548 art_str(0x000A7548u)
#define dat_0a7558 art_str(0x000A7558u)
#define dat_0a756c art_str(0x000A756Cu)
#define dat_0a75bc art_str(0x000A75BCu)
#define dat_0a7604 art_str(0x000A7604u)
#define dat_0a763c art_str(0x000A763Cu)
#define dat_0a7660 art_str(0x000A7660u)
#define dat_0a76c4 art_str(0x000A76C4u)
#define dat_0a76c8 art_str(0x000A76C8u)
#define dat_0a76d0 art_str(0x000A76D0u)
#define dat_0a76d8 art_str(0x000A76D8u)
#define dat_0a7740 art_str(0x000A7740u)
#define dat_0a778c art_str(0x000A778Cu)
#define dat_0a77d4 art_str(0x000A77D4u)
#define dat_0a77f4 art_str(0x000A77F4u)
#define dat_0a7988 art_str(0x000A7988u)
#define dat_0a7a04 art_str(0x000A7A04u)
#define dat_0a7a50 art_str(0x000A7A50u)
#define dat_0a7a80 art_str(0x000A7A80u)
#define dat_0a7a8c art_str(0x000A7A8Cu)
#define dat_0a7a98 art_str(0x000A7A98u)
#define dat_0a7ad4 art_str(0x000A7AD4u)
#define dat_0a7b8c art_str(0x000A7B8Cu)
#define dat_0a7bd8 art_str(0x000A7BD8u)
#define dat_0a7bec art_str(0x000A7BECu)
#define dat_0a7cf4 art_str(0x000A7CF4u)
#define dat_0a7d10 art_str(0x000A7D10u)
#define dat_0a7d2c art_str(0x000A7D2Cu)
#define dat_0a7d88 art_str(0x000A7D88u)
#define dat_0a7ebc art_str(0x000A7EBCu)
#define dat_0a7ed8 art_str(0x000A7ED8u)
#define dat_0a7f0c art_str(0x000A7F0Cu)
#define dat_0a7f10 art_str(0x000A7F10u)
#define dat_0a7f18 art_str(0x000A7F18u)
#define dat_0a7ffc art_str(0x000A7FFCu)
#define dat_0a80ac art_str(0x000A80ACu)
#define dat_0a8100 art_str(0x000A8100u)
#define dat_0a8120 art_str(0x000A8120u)
#define dat_0a8174 art_str(0x000A8174u)
#define dat_0a818c art_str(0x000A818Cu)
#define dat_0a81f8 art_str(0x000A81F8u)
#define dat_0a8248 art_str(0x000A8248u)
#define dat_0a8254 art_str(0x000A8254u)
#define dat_0a8260 art_str(0x000A8260u)
#define dat_0a826c art_str(0x000A826Cu)
#define dat_0a8274 art_str(0x000A8274u)
#define dat_0a82c8 art_str(0x000A82C8u)
#define dat_0a82d0 art_str(0x000A82D0u)
#define dat_0a82d8 art_str(0x000A82D8u)
#define dat_0a83c8 art_str(0x000A83C8u)
#define dat_0a842c art_str(0x000A842Cu)
#define dat_0a8444 art_str(0x000A8444u)
#define dat_0a8458 art_str(0x000A8458u)
#define dat_0a846c art_str(0x000A846Cu)
#define dat_0a8478 art_str(0x000A8478u)
#define dat_0a84d8 art_str(0x000A84D8u)
#define dat_0a84f0 art_str(0x000A84F0u)
#define dat_0a85c8 art_str(0x000A85C8u)
#define dat_0a85dc art_str(0x000A85DCu)
#define dat_0a85e8 art_str(0x000A85E8u)
#define dat_0a863c art_str(0x000A863Cu)
#define dat_0a8670 art_str(0x000A8670u)
#define dat_0a869c art_str(0x000A869Cu)
#define dat_0a86e4 art_str(0x000A86E4u)
#define dat_0a86f0 art_str(0x000A86F0u)
#define dat_0a86fc art_str(0x000A86FCu)

/* --- the story flags (0x0B4883 .. 0x0B490A) ------------------------------
 * One byte each.  They are the state the artifact stories keep between
 * conversations; nothing else in the port writes them yet, so the values the
 * verbs read are the image's own (all zero) plus what the verbs set. */
#define dat_0b4883 (*art_byte(0x000B4883u))
#define dat_0b4884 (*art_byte(0x000B4884u))
#define dat_0b4886 (*art_byte(0x000B4886u))
#define dat_0b4899 (*art_byte(0x000B4899u))
#define dat_0b489a (*art_byte(0x000B489Au))
#define dat_0b489b (*art_byte(0x000B489Bu))
#define dat_0b48ad (*art_byte(0x000B48ADu))
#define dat_0b48b4 (*art_byte(0x000B48B4u))
#define dat_0b48c8 (*art_byte(0x000B48C8u))
#define dat_0b48d0 (*art_byte(0x000B48D0u))
#define dat_0b48e1 (*art_byte(0x000B48E1u))
#define dat_0b490a (*art_byte(0x000B490Au))

/* the composed text of `artifact_examine_effects` */
#define dat_0e5750 art_byte(SC3_ART_TEXT_VA)

/* the twenty artifact effects (0x0B5A18) */
#define dat_0b5a18 ((struct art_effect *)sc3_data_at_n(art_data, SC3_ART_EFFECT_VA, \
    SC3_ART_EFFECTS * sizeof(struct art_effect)))

int artverbs_init_world(const sc3_data *data)
{
    int i;

    art_data = data;
    if (data == NULL)
        return -1;
    if (art_str(0x000A7118u) == NULL || dat_0b5a18 == NULL || dat_0e5750 == NULL
            || art_byte(0x000B490Au) == NULL)
        return -1;
    for (i = 0; i < 82; i++)
        ;                                   /* the texts are bound on use */
    return 0;
}

int artverbs_ready(void)
{
    return art_data != NULL && dat_0b5a18 != NULL && dat_0e5750 != NULL;
}

/* --- artverb1.c (0x29C30-0x2A93F) --------------------------------------- */

char fleet_has_ship_type_14(void)
{
    struct ship *s;

    for (s = fleet_ship_next(0, NULL); s != NULL; s = fleet_ship_next(0, s))
        if (s->type == (unsigned char)20)
            return 1;
    return 0;
}

char *obj_verb_icom_examine(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7120);
        return NULL;
    }
    return NULL;
}

char *obj_verb_icom_talk(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a713c;
    case 1:
        race_dialog_start(11, 0xD2B);
        return NULL;
    }
    return NULL;
}

void assemble_sentience_collector(void)
{
    object_mark_used(100);
    object_mark_used(0x5B);
    object_mark_used(0x5C);
    object_mark_used(0x5D);
    text_printf(dat_0a7144);
    object_consume(0x5E);
    sub_015fd0(0);
    race_dialog_start(10, 0x550);
}

char *obj_verb_ebon_hinge_examine(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7250);
        return NULL;
    }
    return NULL;
}

char *obj_verb_ebon_hinge_assemble(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (object_is_absent(100) && object_is_absent(0x5B) && object_is_absent(0x5C)
                && object_is_absent(0x5D))
            return dat_0a728c;
        return dat_0a7298;
    case 1:
        assemble_sentience_collector();
        return NULL;
    }
    return NULL;
}

char *obj_verb_thresher_examine(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        dialog_run_nested((signed char)10, 0x54C);
        return NULL;
    }
    return NULL;
}

char *obj_verb_thresher_assemble(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (object_is_absent(100) && object_is_absent(0x5B) && object_is_absent(0x5C)
                && object_is_absent(0x5D))
            return dat_0a728c;
        return dat_0a7298;
    case 1:
        assemble_sentience_collector();
        return NULL;
    }
    return NULL;
}

char *obj_verb_collator_examine(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a72a4);
        return NULL;
    }
    return NULL;
}

char *sub_029e70(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (object_is_absent(100) && object_is_absent(0x5B) && object_is_absent(0x5C)
                && object_is_absent(0x5D))
            return dat_0a728c;
        return dat_0a7298;
    case 1:
        assemble_sentience_collector();
        return NULL;
    }
    return NULL;
}

char *sub_029ed0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a72e8);
        return NULL;
    }
    return NULL;
}

char *sub_029f00(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (object_is_absent(100) && object_is_absent(0x5B) && object_is_absent(0x5C)
                && object_is_absent(0x5D))
            return dat_0a728c;
        return dat_0a7298;
    case 1:
        assemble_sentience_collector();
        return NULL;
    }
    return NULL;
}

char *sub_029f60(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7344);
        return NULL;
    }
    return NULL;
}

char *sub_029f90(unsigned char mode)
{
    struct fleet *f;
    struct ship *s;
    int i;

    switch (mode) {
    case 0:
        if (object_test_flag(0x58, 0x40) && !object_test_flag(0x58, 0x80)) {
            for (i = 0; i < fleet_count(); i++) {
                f = fleet_get(i);
                if (f != NULL && f->system == *current_system_ptr()
                        && fleet_get_ship_race(i) == (signed char)15)
                    return dat_0a73a8;
            }
        }
        return dat_0a73b4;
    case 1:
        text_printf(dat_0a73c0);
        for (i = 0; i < fleet_count(); i++) {
            f = fleet_get(i);
            if (f != NULL && f->system == *current_system_ptr()
                    && fleet_get_ship_race(i) == (signed char)15) {
                fleet_set_side(i, 0);
                for (s = f->ships; s != NULL; s = s->next)
                    s->type = 7;
            }
            colony_set_race(*orbit_planet_ptr(), 7);
            colony_reset_priority(*orbit_planet_ptr(), 0);
            object_set_flag(0x58, 0x80, 1);
        }
        return NULL;
    }
    return NULL;
}

void repair_ultron(void)
{
    object_mark_used(0x60);
    object_mark_used(0x61);
    object_mark_used(0x62);
    text_printf(dat_0a7410);
    sub_015fd0(0);
    race_dialog_start(10, 0x4CE);
    object_set_flag(0x4D, 0x40, 1);
}

char *obj_verb_sheath_examine(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a74f4);
        return NULL;
    }
    return NULL;
}

char *obj_verb_ultron_fix(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (!object_is_absent(0x4D))
            return dat_0a7540;
        if (object_is_absent(0x60) && object_is_absent(0x61) && object_is_absent(0x62))
            return dat_0a7548;
        return dat_0a7558;
    case 1:
        repair_ultron();
        return NULL;
    }
    return NULL;
}

char *obj_verb_flange_examine(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a756c);
        return NULL;
    }
    return NULL;
}

char *sub_02a1d0(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (!object_is_absent(0x4D))
            return dat_0a7540;
        if (object_is_absent(0x60) && object_is_absent(0x61) && object_is_absent(0x62))
            return dat_0a7548;
        return dat_0a7558;
    case 1:
        repair_ultron();
        return NULL;
    }
    return NULL;
}

char *obj_verb_crystal_examine(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a75bc);
        return NULL;
    }
    return NULL;
}

char *sub_02a260(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (!object_is_absent(0x4D))
            return dat_0a7540;
        if (object_is_absent(0x60) && object_is_absent(0x61) && object_is_absent(0x62))
            return dat_0a7548;
        return dat_0a7558;
    case 1:
        repair_ultron();
        return NULL;
    }
    return NULL;
}

char *sub_02a2c0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7604);
        return NULL;
    }
    return NULL;
}

char *sub_02a2f0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a763c);
        return NULL;
    }
    return NULL;
}

char *sub_02a320(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7660);
        return NULL;
    }
    return NULL;
}

char *sub_02a350(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (*orbit_planet_ptr() == (short)0xAA
                && ((object_is_absent(0x65) && !dat_0b4884) || dat_0b4886))
            return dat_0a76c4;
        return dat_0a7540;
    case 1:
        dat_0b4884 = 1;
        if (!dat_0b4886)
            race_dialog_start(10, 0x52C);
        else
            race_dialog_start(10, 0x532);
        return NULL;
    }
    return NULL;
}

char *sub_02a3c0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, 0x53A);
        return NULL;
    }
    return NULL;
}

char *artifact_revive(unsigned char mode)
{
    struct ship *s;

    s = fleet_ship_next(0, NULL);
    switch (mode) {
    case 0:
        if (fleet_has_ship_type_14())
            return dat_0a76c8;
        return dat_0a76d0;
    case 1:
        dat_0b490a = 1;
        race_dialog_start(10, 0x53B);
        for (; s != NULL; s = fleet_ship_next(0, s)) {
            if (s->type == (unsigned char)20) {
                s->crew = (signed char)res_dispatch(20, s->kind);
                return NULL;
            }
        }
        return NULL;
    }
    return NULL;
}

char *sub_02a480(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a76d8);
        return NULL;
    }
    return NULL;
}

char *sub_02a4b0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7740);
        return NULL;
    }
    return NULL;
}

char *sub_02a4e0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a778c);
        return NULL;
    }
    return NULL;
}

char *sub_02a510(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a77d4;
    case 1:
        game_over_screen(dat_0a77f4);
        return NULL;
    }
    return NULL;
}

char *sub_02a530(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0b48ad ? dat_0a7988 : dat_0a7a04);
        return NULL;
    }
    return NULL;
}

char *sub_02a570(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (dat_0b48ad && !dat_0b48b4)
            return dat_0a73a8;
        return dat_0a73b4;
    case 1:
        dat_0b48b4 = 1;
        if (!race_test_flag(4, 0x20))
            race_set_flag(4, 0x20, 1);
        text_printf(dat_0a7a50);
        return NULL;
    }
    return NULL;
}

char *sub_02a5e0(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (dat_0b48b4)
            return dat_0a7a80;
        return dat_0a7a8c;
    case 1:
        dat_0b48b4 = 0;
        text_printf(dat_0a7a98);
        return NULL;
    }
    return NULL;
}

char *sub_02a620(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, 0x51A);
        return NULL;
    }
    return NULL;
}

char *sub_02a650(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (object_is_absent(0x4D) && object_test_flag(0x4D, 0x40))
            return dat_0a7548;
        return dat_0a7558;
    case 1:
        object_mark_used(0x59);
        text_printf(dat_0a7ad4);
        object_set_flag(0x4D, 0x80, 1);
        return NULL;
    }
    return NULL;
}

char *sub_02a6c0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7b8c);
        return NULL;
    }
    return NULL;
}

char *sub_02a6f0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7bd8);
        return NULL;
    }
    return NULL;
}

void artifact_skim_rainbow_world(void)
{
    struct object *o;

    o = object_get(0x53);
    if (o != NULL && o->amount <= 90)
        o->amount += 10;
    planet_set_flag(*orbit_planet_ptr(), 0x1000, 1);
    text_printf(dat_0a7bec, o != NULL ? (int)o->amount : 0);
}

char *sub_02a770(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, 0x4E2);
        return NULL;
    }
    return NULL;
}

char *sub_02a7a0(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (planet_test_flag(*orbit_planet_ptr(), 0x200)
                && !planet_test_flag(*orbit_planet_ptr(), 0x1000)
                && object_is_absent(0x53) && object_is_absent(0x44)
                && object_is_absent(0x45))
            return dat_0a7cf4;
        return dat_0a7d10;
    case 1:
        artifact_skim_rainbow_world();
        return NULL;
    }
    return NULL;
}

char *sub_02a820(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, 0x4E1);
        return NULL;
    }
    return NULL;
}

char *sub_02a850(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (planet_test_flag(*orbit_planet_ptr(), 0x200)
                && !planet_test_flag(*orbit_planet_ptr(), 0x1000)
                && object_is_absent(0x53) && object_is_absent(0x44)
                && object_is_absent(0x45))
            return dat_0a76c4;
        return dat_0a7540;
    case 1:
        artifact_skim_rainbow_world();
        return NULL;
    }
    return NULL;
}

char *sub_02a8d0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, dat_0b4899 ? 0x4BA : 0x4B8);
        return NULL;
    }
    return NULL;
}

char *sub_02a910(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a7d2c);
        return NULL;
    }
    return NULL;
}

/* --- wip/artmmrn.c: the Mmrnmhrm device (0x2A940) -----------------------
 * The original walks all 1028 planets and reads `colony_find(n)->side` without
 * testing the pointer - 26 of those planets have a colony.  The port keeps the
 * walk and skips the planets that do not have one (that guard is the only
 * difference from `../src/wip/artmmrn.c`). */
char *artifact_activate_mmrnmhrm_device(unsigned char mode)
{
    struct fleet *f;
    struct ship *s;
    struct colony *c;
    int i;
    short n;

    switch (mode) {
    case 0:
        if (object_is_absent(0x49) && object_is_absent(0x40)
                && *orbit_planet_ptr() == (short)0x1FD && dat_0b4899)
            return dat_0a73a8;
        return dat_0a73b4;
    case 1:
        object_mark_used(0x49);
        object_mark_used(0x40);
        object_mark_used(0x4B);
        object_mark_used(0x57);
        dat_0b489b = 1;
        text_printf(dat_0a7d88);
        sub_015fd0(0);
        race_dialog_start(1, 0xB6);
        colony_set_rate_all_race(1, 0, 100);
        for (i = 0; i < fleet_count(); i++) {
            f = fleet_get(i);
            if (f != NULL) {
                for (s = f->ships; s != NULL; s = s->next)
                    if (s->type == (unsigned char)1 && s->crew == (signed char)0)
                        s->crew = 0x2A;
            }
        }
        for (n = 0; n < (short)0x404; n++) {
            c = colony_find(n);
            if (c != NULL && c->side == (signed char)1)
                c->pop = 200;
        }
        return NULL;
    }
    return NULL;
}

/* --- artverb2.c (0x2AA60-0x2B52F) --------------------------------------- */

char *sub_02aa60(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        if (!object_test_flag(0x4D, 0x40)) {
            text_printf(dat_0a7ebc);
            return NULL;
        }
        if (!object_test_flag(0x4D, 0x80)) {
            race_dialog_start(10, 0x4CE);
            return NULL;
        }
        text_printf(dat_0a7ed8);
        return NULL;
    }
    return NULL;
}

char *ultron_repair(unsigned char mode)
{
    switch (mode) {
    case 0:
        if ((object_is_absent(0x60) && object_is_absent(0x61) && object_is_absent(0x62))
                || (object_is_absent(0x59) && object_test_flag(0x4D, 0x40)))
            return dat_0a7f0c;
        return dat_0a7f10;
    case 1:
        if (object_is_absent(0x60) && object_is_absent(0x61) && object_is_absent(0x62)) {
            object_mark_used(0x60);
            object_mark_used(0x61);
            object_mark_used(0x62);
            text_printf(dat_0a7f18);
            object_set_flag(0x4D, 0x40, 1);
        } else {
            object_mark_used(0x59);
            text_printf(dat_0a7ffc);
            object_set_flag(0x4D, 0x80, 1);
        }
        return NULL;
    }
    return NULL;
}

char *sub_02abd0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a80ac);
        return NULL;
    }
    return NULL;
}

void sub_02ac00(void)
{
    object_mark_used(0x4F);
    object_mark_used(0x4E);
    object_consume(0x50);
    race_dialog_start(10, 0x517);
}

char *sub_02ac30(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (object_is_absent(0x4F) && dat_0b48e1)
            return dat_0a8100;
        return dat_0a7540;
    case 1:
        sub_02ac00();
        return NULL;
    }
    return NULL;
}

char *sub_02ac70(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a8120);
        return NULL;
    }
    return NULL;
}

char *sub_02aca0(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (object_is_absent(0x4E) && dat_0b48e1)
            return dat_0a8174;
        return dat_0a7540;
    case 1:
        sub_02ac00();
        return NULL;
    }
    return NULL;
}

char *sub_02ace0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a818c);
        return NULL;
    }
    return NULL;
}

char *sub_02ad10(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, 0x4DF);
        return NULL;
    }
    return NULL;
}

char *sub_02ad40(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (object_is_absent(0x5F) && planet_test_flag(*orbit_planet_ptr(), 0x800))
            return dat_0a76c4;
        return dat_0a7540;
    case 1:
        race_dialog_start(10, 0x4E0);
        dat_0b48d0 = 1;
        planet_set_flag(*orbit_planet_ptr(), 0x800, 0);
        fleet_add_ship(fleet_get_or_create(*orbit_planet_ptr(), 0), 0x1C, -1);
        colony_reset_priority(*orbit_planet_ptr(), 1);
        if (sub_011fb0()) {
            race_set_class(8, 0);
            object_mark_used(0x51);
            object_mark_used(0x56);
            object_mark_used(0x52);
            object_mark_used(0x5F);
        }
        return NULL;
    }
    return NULL;
}

char *sub_02ae20(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a81f8);
        return NULL;
    }
    return NULL;
}

char *sub_02ae50(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, 0x4E3);
        return NULL;
    }
    return NULL;
}

char *artifact_jettison(unsigned char mode)
{
    struct object *o;

    switch (mode) {
    case 0:
        o = object_get(0x53);
        if (o != NULL && o->amount >= 100 && *orbit_planet_ptr() == (short)0x3F5)
            return dat_0a8248;
        return dat_0a8254;
    case 1:
        object_mark_used(0x53);
        interface_push();
        encounter_start_dialog(1);
        if (interface_is_running()) {
            sub_013cb0();
            set_viewport(0, 0x50);
            show_message_by_id(0x399);
            show_message_by_id(0x39A);
            sub_013cf0();
            queue_schedule_event(sub_012960, 5);
        }
        interface_pop();
        return NULL;
    }
    return NULL;
}

char *sub_02af20(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, 0x4AB);
        return NULL;
    }
    return NULL;
}

char *artifact_power_toggle(unsigned char mode)
{
    struct colony *c;
    short n;

    switch (mode) {
    case 0:
        if (object_test_flag(0x54, 0x40))
            return dat_0a8260;
        return dat_0a826c;
    case 1:
        if (object_test_flag(0x54, 0x40)) {
            object_set_flag(0x54, 0x40, 0);
            race_dialog_start(10, 0x4AE);
            return NULL;
        }
        object_set_flag(0x54, 0x40, 1);
        if (!dat_0b489a) {
            for (n = 0; n < (short)0x404; n++) {
                c = colony_find(n);
                if (c != NULL && planet_get_system(c->planet) == *current_system_ptr()
                        && c->side == (signed char)1) {
                    race_dialog_start(10, 0x4B0);
                    return NULL;
                }
            }
        }
        race_dialog_start(10, 0x4AD);
        return NULL;
    }
    return NULL;
}

char *sub_02b030(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a8274);
        return NULL;
    }
    return NULL;
}

char *artifact_launch_larvacide(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (*orbit_planet_ptr() == (short)0x86)
            return dat_0a82c8;
        return dat_0a82d0;
    case 1:
        object_mark_used(0x55);
        text_printf(dat_0a82d8);
        sub_015fd0(0);
        race_dialog_start(13, 0x5F8);
        return NULL;
    }
    return NULL;
}

char *sub_02b0c0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a83c8);
        return NULL;
    }
    return NULL;
}

char *artifact_use_serum(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (planet_test_flag(*orbit_planet_ptr(), 0x800))
            return dat_0a76c4;
        return dat_0a7540;
    case 1:
        race_dialog_start(10, 0x4DE);
        planet_set_flag(*orbit_planet_ptr(), 0x800, 0);
        race_set_class(8, (signed char)(sub_011fb0() ? 0 : 1));
        colony_reset_priority(*orbit_planet_ptr(), 0);
        queue_schedule_event(sub_012360, 1);
        return NULL;
    }
    return NULL;
}

char *sub_02b190(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, object_test_flag(0x5A, 0x40) ? 0x543 : 0x542);
        return NULL;
    }
    return NULL;
}

char *sub_02b1e0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a842c);
        return NULL;
    }
    return NULL;
}

char *artifact_transport_ortog(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (dat_0b4884 && *orbit_planet_ptr() == (short)0xAA && object_is_absent(0x65))
            return dat_0a8444;
        if (dat_0b4883)
            return dat_0a8458;
        return dat_0a846c;
    case 1:
        object_mark_used(0x65);
        text_printf(dat_0a8478);
        dat_0b4886 = 1;
        race_dialog_start(16, 0x6D7);
        return NULL;
    }
    return NULL;
}

char *sub_02b290(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, object_test_flag(0x57, 0x40) ? 0x4BD : 0x4BB);
        return NULL;
    }
    return NULL;
}

char *sub_02b2e0(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        race_dialog_start(10, 0x4FE);
        return NULL;
    }
    return NULL;
}

char *artifact_transport_to_surface(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (*orbit_planet_ptr() == (short)0x5C && dat_0b48c8)
            return dat_0a84d8;
        return dat_0a846c;
    case 1:
        object_mark_used(0x4C);
        queue_schedule_event(sub_0122d0, 1);
        return NULL;
    }
    return NULL;
}

char *sub_02b360(unsigned char mode)
{
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        text_printf(dat_0a84f0);
        return NULL;
    }
    return NULL;
}

char *artifact_discharge_sentience(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (*orbit_planet_ptr() == (short)0x403 && race_met_enough())
            return dat_0a85c8;
        return dat_0a85dc;
    case 1:
        text_printf(dat_0a85e8);
        queue_cancel_event(sub_012cd0);
        sub_012cd0();
        return NULL;
    }
    return NULL;
}

char *artifact_examine_effects(unsigned char mode)
{
    int i, found;

    found = -1;
    switch (mode) {
    case 0:
        return dat_0a7118;
    case 1:
        if (!object_test_flag(menu_object, 0x20)) {
            text_printf(dat_0a863c);
            return NULL;
        }
        for (i = 0; i < 20; i++) {
            if (menu_object == dat_0b5a18[i].object) {
                found = i;
                break;
            }
        }
        if (found == -1 || !race_test_flag(dat_0b5a18[found].race, 1)) {
            text_printf(dat_0a8670);
            return NULL;
        }
        /* the original sprintf's into the 0xC0-byte buffer at 0x0E5750.  The
         * effect's `value` is an image address of the text ("much larger crew
         * compartment" 0x0A7070, ../src/artverb.h:37 `struct effect`), which
         * the original can pass as `%s` because its image is mapped there; the
         * port passed the raw address and the Windows build crashed reading
         * 0x000A7070.  It goes through `art_str` like every other text here. */
        {
            const char *race = race_name(dat_0b5a18[found].race);
            const char *what = art_str((uint32_t)dat_0b5a18[found].value);

            snprintf(dat_0e5750, (size_t)SC3_ART_TEXT_SIZE, dat_0a869c,
                     race != NULL ? race : "", what != NULL ? what : "");
        }
        text_printf(dat_0e5750);
        return NULL;
    }
    return NULL;
}

char *artifact_research_at_colony(unsigned char mode)
{
    switch (mode) {
    case 0:
        if (colony_can_host_object(*orbit_planet_ptr())
                && !object_test_flag(menu_object, 0x20))
            return dat_0a86e4;
        return dat_0a86f0;
    case 1:
        text_printf(dat_0a86fc);
        object_assign_to_planet(*orbit_planet_ptr(), menu_object);
        return NULL;
    }
    return NULL;
}

/* --- the dispatch table -------------------------------------------------
 * The object table keeps four *code addresses* per record (+0x12 .. +0x21); the
 * port keeps the addresses and looks them up here, which is the same shape the
 * dialogue layer uses for its callback tables. */
struct art_verb {
    uint32_t va;
    char *(*fn)(unsigned char mode);
};

static const struct art_verb art_verbs[] = {
    { 0x00029C60u, obj_verb_icom_examine },
    { 0x00029C90u, obj_verb_icom_talk },
    { 0x00029D20u, obj_verb_ebon_hinge_examine },
    { 0x00029D50u, obj_verb_ebon_hinge_assemble },
    { 0x00029DB0u, obj_verb_thresher_examine },
    { 0x00029DE0u, obj_verb_thresher_assemble },
    { 0x00029E40u, obj_verb_collator_examine },
    { 0x00029E70u, sub_029e70 },
    { 0x00029ED0u, sub_029ed0 },
    { 0x00029F00u, sub_029f00 },
    { 0x00029F60u, sub_029f60 },
    { 0x00029F90u, sub_029f90 },
    { 0x0002A110u, obj_verb_sheath_examine },
    { 0x0002A140u, obj_verb_ultron_fix },
    { 0x0002A1A0u, obj_verb_flange_examine },
    { 0x0002A1D0u, sub_02a1d0 },
    { 0x0002A230u, obj_verb_crystal_examine },
    { 0x0002A260u, sub_02a260 },
    { 0x0002A2C0u, sub_02a2c0 },
    { 0x0002A2F0u, sub_02a2f0 },
    { 0x0002A320u, sub_02a320 },
    { 0x0002A350u, sub_02a350 },
    { 0x0002A3C0u, sub_02a3c0 },
    { 0x0002A3F0u, artifact_revive },
    { 0x0002A480u, sub_02a480 },
    { 0x0002A4B0u, sub_02a4b0 },
    { 0x0002A4E0u, sub_02a4e0 },
    { 0x0002A510u, sub_02a510 },
    { 0x0002A530u, sub_02a530 },
    { 0x0002A570u, sub_02a570 },
    { 0x0002A5E0u, sub_02a5e0 },
    { 0x0002A620u, sub_02a620 },
    { 0x0002A650u, sub_02a650 },
    { 0x0002A6C0u, sub_02a6c0 },
    { 0x0002A6F0u, sub_02a6f0 },
    { 0x0002A770u, sub_02a770 },
    { 0x0002A7A0u, sub_02a7a0 },
    { 0x0002A820u, sub_02a820 },
    { 0x0002A850u, sub_02a850 },
    { 0x0002A8D0u, sub_02a8d0 },
    { 0x0002A910u, sub_02a910 },
    { 0x0002A940u, artifact_activate_mmrnmhrm_device },
    { 0x0002AA60u, sub_02aa60 },
    { 0x0002AAD0u, ultron_repair },
    { 0x0002ABD0u, sub_02abd0 },
    { 0x0002AC30u, sub_02ac30 },
    { 0x0002AC70u, sub_02ac70 },
    { 0x0002ACA0u, sub_02aca0 },
    { 0x0002ACE0u, sub_02ace0 },
    { 0x0002AD10u, sub_02ad10 },
    { 0x0002AD40u, sub_02ad40 },
    { 0x0002AE20u, sub_02ae20 },
    { 0x0002AE50u, sub_02ae50 },
    { 0x0002AE80u, artifact_jettison },
    { 0x0002AF20u, sub_02af20 },
    { 0x0002AF50u, artifact_power_toggle },
    { 0x0002B030u, sub_02b030 },
    { 0x0002B060u, artifact_launch_larvacide },
    { 0x0002B0C0u, sub_02b0c0 },
    { 0x0002B0F0u, artifact_use_serum },
    { 0x0002B190u, sub_02b190 },
    { 0x0002B1E0u, sub_02b1e0 },
    { 0x0002B210u, artifact_transport_ortog },
    { 0x0002B290u, sub_02b290 },
    { 0x0002B2E0u, sub_02b2e0 },
    { 0x0002B310u, artifact_transport_to_surface },
    { 0x0002B360u, sub_02b360 },
    { 0x0002B390u, artifact_discharge_sentience },
    { 0x0002B3E0u, artifact_examine_effects },
    { 0x0002B4C0u, artifact_research_at_colony },
};

static const int art_verb_count = (int)(sizeof(art_verbs) / sizeof(art_verbs[0]));

char *art_verb_run(uint32_t va, unsigned char mode)
{
    int i;

    if (va == 0)
        return NULL;
    for (i = 0; i < art_verb_count; i++)
        if (art_verbs[i].va == va && art_verbs[i].fn != NULL)
            return art_verbs[i].fn(mode);
    return NULL;
}

const char *art_verb_name(uint32_t va)
{
    int i;

    for (i = 0; i < art_verb_count; i++)
        if (art_verbs[i].va == va)
            return art_verbs[i].fn != NULL ? "ported" : NULL;
    return NULL;
}

int art_verb_ported_count(void)
{
    int i, n = 0;

    for (i = 0; i < art_verb_count; i++)
        if (art_verbs[i].fn != NULL)
            n++;
    return n;
}

int art_verb_total_count(void)
{
    return art_verb_count;
}
