/* The verbs of the artifacts and the devices - artverb1.c, artverb2.c and the
 * draft wip/artmmrn.c, SC3.EXE 0x29C30-0x2B52F (75 functions).
 *
 * A verb takes a mode: **0** asks whether it can be done and returns the text of
 * its menu entry (or NULL for none - a leading '!' marks it disabled), **1** does
 * it.  `orbit_object_menu` (game_orbit_dialogs.c) is the caller: it reads the
 * four verb pointers out of the object record (+0x12) and looks each one up in
 * `art_verbs[]` below.
 *
 * Everything a verb touches lives in the image's `_DATA`: the object table, the
 * fleet and colony tables, the race flags, the story flags at 0x0B4883-0x0B490A
 * and the texts at 0x0A7118 onward.  The handful of neighbour subsystems a verb
 * calls into (the message boxes, the game-over screen, the encounter set-up and
 * the three story functions the queue schedules) are counted stand-ins in
 * game_hooks.c, exactly as `../src` declares them.
 *
 * Two places read through a pointer the original does not test:
 * `artifact_activate_mmrnmhrm_device` walks every planet of the colony list and
 * reads `colony_find(n)->side` without a NULL check (1028 planets, 26 have a
 * colony - the original faults there), and the same draft's ship loop reads
 * `f->ships` of a fleet it did test.  The port guards the first one and says so.
 */
#ifndef SC3_GAME_ARTVERBS_H
#define SC3_GAME_ARTVERBS_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* 0x0B5A18: the twenty "this artifact did that" effects the examine verb reads
 * (6 bytes each: the object, the race and a value) - it ends exactly where the
 * planet table starts, 0x0B5A90. */
SC3_PACK_PUSH
struct art_effect {
    signed char object;
    signed char race;
    int value;
};
SC3_PACK_POP

#define SC3_ART_EFFECT_VA   0x000B5A18u
#define SC3_ART_EFFECTS     20
#define SC3_ART_TEXT_VA     0x000E5750u   /* the composed text, 0xC0 bytes */
#define SC3_ART_TEXT_SIZE   0x000000C0u

/* Binds the texts, the effects table, the story flags and the text buffer.
 * 0 on success. */
int artverbs_init_world(const sc3_data *data);
int artverbs_ready(void);

/* Runs the verb whose code address is `va` in the image (`mode` 0 or 1).  NULL
 * means "not a verb of a ported subsystem", which the menu shows as no entry. */
char *art_verb_run(uint32_t va, unsigned char mode);

/* How many of the object table's verb pointers the port answers (for the test). */
int art_verb_ported_count(void);
int art_verb_total_count(void);

/* The port's own name for a verb address, for a test that wants to see which
 * verb an object's menu would offer; NULL when the address is not ported. */
const char *art_verb_name(uint32_t va);

/* One verb is also called directly from elsewhere in the game: slot 16's
 * dialogue walks the 0x29F90 verb (`../src/dlg16.c:193` calls `sub_029f90(1)`,
 * which is why it was a stand-in in game_hooks.c until this module arrived). */
char *sub_029f90(unsigned char mode);

#endif /* SC3_GAME_ARTVERBS_H */
