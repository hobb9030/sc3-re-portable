/* Encounters - ../src/encount.c, encdlg.c, encmelee.c, encmele2.c and the two
 * battle helpers of wip/encmewip.c, SC3.EXE 0x2C5E0-0x2CBFF and 0x14CD0-0x1503F.
 *
 * `encounter_fleet` and `encounter_flag` are the game's note that the player's
 * flagship has met something: `encounter_mark(a, b)` records the fleet and
 * whether the *other* side came to the player, and the dialogue slots read the
 * pair back to decide what an answer means (`encounter_is_none`,
 * `encounter_is_active`, `encounter_is_pending`, `encounter_get_fleet`,
 * `encounter_get_flag`).  They are transient host state, not data of the image
 * (the original keeps them in its .bss), and a load does not carry them.
 *
 * The two fleet hooks that feed the module live in game_fleet.c
 * (`fleet_arrive` from wip/fleetwip.c, `fleet_meet` from fltmeet.c).
 *
 * **The melee is not ported yet**, so `encounter_run_melee` takes the original's
 * own "battles are skipped" path (`dat_0aef62`, LEGEND.INI's build-time option
 * 0x0AEF62): the loser's fleet is destroyed and the winner reported, which is
 * exactly what the game does for a player who switched the fights off.  The
 * melee's own state (`melee_names`, `melee_rosters`, `melee_player`, the class
 * table, ...) is bound here all the same: `sub_014d80` builds the rosters out of
 * the two fleets and `sub_014ee0` writes them back, and that pair *is* the melee
 * module's interface to the encounters - the phase P6 of ROADMAP.md hands
 * `hyper_melee_screen` over to it and drops the skip flag.
 *
 * Addresses, read out of the image's code (0x14CD0, 0x14D80, 0x14EE0, 0x14FD0):
 *
 *   melee_device      0x0C1284  short[2]              (0xFFFF = no device)
 *   melee_player      0x0C1288  short[2][28]          [0] = ships, [1+k] = per class
 *   melee_menu_hidden 0x0C15F0  char
 *   melee_names       0x0C162C  short[2][25]          the class of each roster slot
 *   dat_0c1690        0x0C1690  unsigned short[2]     the side of each player
 *   melee_score       0x0C1694  unsigned short[2]     the class costs of a side
 *   melee_classes     0x0C16B8  0x16-byte records     the score is the first short
 *   melee_rosters     0x0E5E50  struct ship *[2][25]  the ships in the battle
 *   dat_0e5f18        0x0E5F18  struct ship *[2][25]  ... and as they were before it
 *   dat_0e0570        0x0E0570  short[2]              ships that did not fit
 *   dat_0aef28        0x0AEF28  short[]               race -> melee class + 1
 *   dat_0aef62        0x0AEF62  char                  battles are skipped
 */
#ifndef SC3_GAME_ENCOUNTER_H
#define SC3_GAME_ENCOUNTER_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

/* The melee globals the encounter code touches, bound inside the loaded image.
 * The arrays are the image's own; the pointers address them flat (a `short p[2]
 * [28]` is `short *` at p*28 + k here - the same bytes the original's C sees). */
struct melee_data {
    short *device;                  /* 0x0C1284: short[2]                  */
    short *player;                  /* 0x0C1288: short[2][28]              */
    char *menu_hidden;              /* 0x0C15F0                            */
    short *names;                   /* 0x0C162C: short[2][25]              */
    unsigned short *side;           /* 0x0C1690: unsigned short[2]         */
    unsigned short *score;          /* 0x0C1694: unsigned short[2]         */
    /* The class records are 0x16 bytes each and the image's own code reads the
     * record's *first* short (0x14D80's score and the melee setup's "%4d"
     * labels: `*(short *)(0x0C16B8 + k * 0x16)`); the reconstruction's
     * `struct ship_class.cost` puts that value at +0x02, which no instruction of
     * the image does.  The port therefore reads the record as shorts with a
     * stride of SC3_MELEE_CLASS_SHORTS. */
    short *classes;                 /* 0x0C16B8                            */
    struct ship **rosters;          /* 0x0E5E50: 2 x 25 ship pointers      */
    struct ship **before;           /* 0x0E5F18: 2 x 25, as they were      */
    short *overflow;                /* 0x0E0570: short[2]                  */
    short *race_class;              /* 0x0AEF28: race -> class + 1         */
    char *skip_battles;             /* 0x0AEF62                            */
    int ready;
};

#define SC3_MELEE_CLASSES    27
#define SC3_MELEE_ROSTER     25
#define SC3_MELEE_NAMES_VA   0x000C162Cu
#define SC3_MELEE_PLAYER_VA  0x000C1288u
#define SC3_MELEE_DEVICE_VA  0x000C1284u
#define SC3_MELEE_MENU_VA    0x000C15F0u
#define SC3_MELEE_SIDE_VA    0x000C1690u
#define SC3_MELEE_SCORE_VA   0x000C1694u
#define SC3_MELEE_CLASS_VA   0x000C16B8u
#define SC3_MELEE_CLASS_SIZE 0x16
#define SC3_MELEE_CLASS_SHORTS (SC3_MELEE_CLASS_SIZE / 2)   /* 11 shorts */
#define SC3_MELEE_ROSTER_VA  0x000E5E50u
#define SC3_MELEE_BEFORE_VA  0x000E5F18u
#define SC3_MELEE_OVERFLOW_VA 0x000E0570u
#define SC3_MELEE_RACE_CLASS_VA 0x000AEF28u
#define SC3_MELEE_SKIP_VA    0x000AEF62u

struct ship;
struct colony;

/* Binds the arrays above inside the image.  0 on success. */
int  encounter_init_world(const sc3_data *data);
int  encounter_world_ready(void);
const struct melee_data *melee_data(void);

/* PORT-ONLY, and gone once the melee is ported (ROADMAP P6): without a battle
 * view the port plays the original's "battles are skipped" mode, so the loser of
 * a fight loses its fleet.  A save does not carry this byte (it is not in the
 * GOLB table), so the start-up of a game re-asserts it. */
void encounter_set_battles_skipped(int skipped);

/* The transient pair, for the fleet hooks (they put them on the image's globals). */
int  *encounter_fleet_ptr(void);
char *encounter_flag_ptr(void);

/* --- ../src/encount.c: 0x2C5E0-0x2C69F ---------------------------------- */
void encounter_mark(int a, int b);
void encounter_clear(void);
char encounter_is_none(void);
char encounter_is_active(void);
int  encounter_get_fleet(void);
char encounter_get_flag(void);
char encounter_is_pending(void);

/* --- ../src/encdlg.c: 0x2CB90-0x2CBFF ----------------------------------- */
/* First contact with a colony: the race speaks (the original reads the record's
 * `side`, which lives at +0x09 - in the port's `struct colony` that offset is
 * the *race*, so the argument is the colony and the field is `->race`). */
void first_contact_colony(struct colony *c);
void encounter_start_dialog(int n);

/* --- ../src/encmelee.c: 0x14CD0-0x14D7F -------------------------------- */
void sector_view_reset(unsigned char side);

/* --- wip/encmewip.c and ../src/encmele2.c: 0x14D80-0x1503F -------------- */
void sub_014d80(int a, int b);      /* the two fleets become the melee rosters */
char sub_014fb0(void);              /* the player still has a ship of class 3  */
void sub_014ee0(int a, int b);      /* the rosters go back into the fleets     */
char encounter_run_melee(int a, int b);

#endif /* SC3_GAME_ENCOUNTER_H */
