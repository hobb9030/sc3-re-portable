/* The story's first act - ../src/story.c, SC3.EXE 0x10320-0x10CFF.
 *
 * These are the callbacks of the event queue and the handlers the plot's fleets
 * report through.  A queue callback returns the number of days until it should
 * run again: 0 for "next day", a positive number for "after that many days", and
 * -1 for "leave the queue".  `sub_010320` is the one that starts it all: New Game
 * in the main menu calls it right after `RESTART.DAT` is loaded, and it schedules
 * seven of the functions below.
 *
 * The rest of the plot is the same shape and lives in the same file:
 * `../src/story2.c` .. `story8.c` (0x10D00-0x12D3F).  They are the callbacks the
 * first act schedules, the handlers of the fleets it creates and the story
 * functions the dialogue slots reach for; `sub_010d00` is the one the prologue
 * schedules for day 100, and every chain below hangs off it.
 *
 * The plot lives in the image's flag bytes (`0x0B487C`, `0x0B4897`, `0x0B48C8`,
 * `0x0B48C9`, `0x0B48CC`, `0x0B48E9`, `0x0B4930`, `0x0B4934` and the ones the
 * later acts use, 0x0B4856-0x0B492B), whose meaning `../src/dlg*.c` and
 * `../src/story*.c` share: nine of them are the races the player has to meet
 * (`0x0AE578`), five more the races a later act checks (`0x0AE58A`), four are the
 * planets a later raid targets (`0x0AE582`), and `0x0E5750` is the buffer a
 * composed line is built in.
 *
 * Six of these functions are the game's hooks, installed by `init_game_subsystems`
 * the way `../src/iface.c:280` installs them: `sub_012850` (fleet hook a),
 * `sub_011bc0` (fleet hook b), `sub_012520` (fleet hook c) and `sub_010780` (fleet
 * hook d, the arrive hook), plus `sub_010bf0` and `sub_010820` (the two orbit
 * hooks, 0x0B0D80 and 0x0B0D84) - the pair that decides whether a colony or a
 * dig-site marker may be dropped on a planet.
 */
#ifndef SC3_GAME_STORY_H
#define SC3_GAME_STORY_H

#include "sc3/sc3_types.h"
#include "sc3/sc3_data.h"

#define SC3_STORY_TEXT_VA     0x000E5750u   /* the composed line, 0xC0 bytes */
#define SC3_STORY_TEXT_SIZE   0xC0
#define SC3_STORY_RACES_VA    0x000AE578u   /* signed char[9]: the nine to meet */
#define SC3_STORY_RACES       9
#define SC3_STORY_RACES2_VA   0x000AE58Au   /* signed char[5]: the later act's */
#define SC3_STORY_RACES2      5
#define SC3_STORY_PLANETS_VA  0x000AE582u   /* short[4]: the raid targets       */
#define SC3_STORY_PLANETS     4
#define SC3_STORY_FLAG_VA     0x000B487Cu   /* int: the "Moo" ticker           */

/* The story's own two strings (0x0A0004 and 0x0A0014). */
#define SC3_STORY_STR_ANOTHER 0x000A0004u   /* "another "                   */
#define SC3_STORY_STR_PLAIN   0x000A0010u   /* ""                           */
#define SC3_STORY_STR_DISTRESS 0x000A0014u  /* "Sir, we've received %s…"    */

/* `artifact_transport_to_surface` (0x2B310), which the plot calls as a verb. */
#define SC3_STORY_TRANSPORT_VA 0x0002B310u

int  story_init_world(const sc3_data *data);
int  story_world_ready(void);
/* Installs the six hooks above: the four the fleets report through
 * (0x12850, 0x11BC0, 0x12520, 0x10780) and the two of the orbit view
 * (0x10BF0, 0x10820). */
void story_install_hooks(void);
/* ../src/sysmisc.c: the nine quest records of 0x0B4950 and the three
 * questions the plot asks about them */
int  story_bind_quests(const sc3_data *data);
char quests_all_done(void);
char quest_any_planet_marked(void);
char quest_all_planets_marked(void);
/* the record's planet (and its state byte), for the tests */
short story_quest_planet(int i);
char story_quest_state(int i);
void  story_quest_set_state(int i, char state);

/* 0x10320: the prologue - the six introduction messages and the seven events. */
void sub_010320(void);
int  sub_0103e0(void);
int  sub_010400(void);
int  sub_010450(void);
int  sub_010470(void);
char sub_0104e0(void);
int  sub_010510(void);
int  sub_0105a0(void);
int  sub_010660(int fleet, short planet);
int  sub_010720(int fleet, int other);
int  sub_010780(int fleet, short planet);
char sub_010820(void);
int  sub_0109f0(void);
int  sub_010a10(void);
int  sub_010a30(void);
int  sub_010a40(void);
int  sub_010a80(void);
int  sub_010ac0(void);
int  sub_010b00(void);
int  sub_010b40(void);
int  sub_010b80(void);
int  sub_010bc0(void);
char sub_010bf0(void);
int  sub_010c50(void);
int  sub_010ca0(void);

/* --- ../src/story2.c (0x10D00-0x1126F) ---------------------------------- */
int  sub_010d00(void);                  /* the prologue's day-100 event      */
int  sub_010df0(void);
int  sub_010e20(void);
void sub_010e50(void);                  /* 0x10E50: story slot 18 schedules it */
int  sub_010ec0(int fleet, short planet);
int  sub_010f00(int fleet, int other);
void event_battle_challenge(signed char race);
int  sub_010fa0(void);
int  event_icom_gameover(void);
int  sub_010ff0(void);
int  sub_011010(void);
int  sub_011030(void);
int  sub_0110f0(int fleet, int other);
int  sub_011140(void);
int  sub_011220(void);
int  sub_011240(void);

/* --- ../src/story3.c (0x11270-0x1188F) ---------------------------------- */
int  sub_011270(void);
int  sub_011410(int fleet, int other);
int  sub_011480(void);
int  sub_0115c0(void);
int  sub_011650(void);
int  sub_0116b0(void);
int  sub_0116c0(void);
int  sub_0116d0(void);
int  sub_011740(void);
int  sub_011780(void);
int  sub_0117b0(void);
int  sub_011840(void);
int  sub_011870(void);

/* --- ../src/story4.c (0x118F0-0x11B7F) and story8.c --------------------- */
int  sub_011890(void);                  /* ../src/story8.c: the 0x11890 event */
int  sub_0118f0(void);
int  sub_011910(void);
void sub_011960(void);                  /* the raid fleet story slot 19 makes */
int  sub_0119a0(void);
int  sub_0119c0(void);
int  sub_011a00(void);
int  sub_011a30(void);
int  sub_011aa0(void);
int  sub_011ad0(void);

/* --- ../src/story5.c (0x11B80-0x11F7F) ---------------------------------- */
int  sub_011b80(int fleet, int other);
void sub_011bc0(int fleet, short system);   /* fleet hook b               */
int  sub_011d40(void);
int  sub_011e50(void);
int  sub_011e70(int fleet, int other);      /* the two callbacks the
                                               scenario's fleets carry    */
int  sub_011e80(int fleet, int other);
int  sub_011ea0(void);
int  sub_011ec0(void);
int  sub_011ee0(void);
int  sub_011f00(void);
int  sub_011f20(void);
int  sub_011f50(void);
int  sub_011f80(void);                  /* ../src/wip/storywp2.c: the two drafts */
char sub_011fb0(void);

/* --- ../src/story6.c (0x11FF0-0x1231F) ---------------------------------- */
char sub_011ff0(void);
int  sub_012040(void);
int  sub_012170(void);
int  sub_0121a0(void);
int  sub_0121d0(void);
int  __findenvdel(void);
int  sub_012220(void);
int  sub_012250(void);
int  sub_0122a0(void);
int  sub_0122d0(void);

/* --- ../src/story7.c (0x12320-0x12D3F) ---------------------------------- */
int  sub_012320(void);
int  sub_012360(void);
int  sub_012380(void);
int  sub_0123c0(void);
int  sub_012430(int fleet, int other);
int  sub_012450(void);
int  sub_012490(void);
int  sub_0124e0(void);
int  sub_012500(void);
int  sub_012520(int a, int b);          /* fleet hook c                   */
int  sub_012610(void);
void sub_012630(void);                  /* the story function slot 2 calls */
int  sub_012680(void);
int  sub_0126e0(void);
int  sub_012700(void);
int  sub_012720(void);
int  sub_012740(void);
int  sub_012760(void);
int  sub_012780(void);
void sub_0127a0(void);                  /* the story function slot 7-8 calls */
int  sub_012810(void);
int  sub_012830(void);
char sub_012850(int fleet, short system);   /* fleet hook a               */
int  sub_0128c0(void);
int  sub_0128e0(void);
int  sub_012900(void);
int  sub_012920(void);
int  sub_012960(void);                  /* the jettison verb schedules it */
int  sub_012a10(int fleet, int other);
int  sub_012a30(void);
int  sub_012af0(void);
int  sub_012b10(void);
int  sub_012be0(int fleet, int other);
int  sub_012c90(void);
int  sub_012cd0(void);                  /* the discharge verb schedules it */

/* The flags the tests read back. */
int *story_flag_ptr(uint32_t va);      /* any of the one-byte flags, as int *  */
char *story_text(void);                /* the 0xC0-byte composed line          */

/* The plot's "the second half has begun" byte (0x0B4880).  `../src/fltmeet.c` and
 * `../src/wip/fleetwip.c` read it to decide whether a meeting of the player's
 * fleet and a hostile one is fought out on the spot, so the fleet module needs it
 * without the whole story. */
char story_second_half(void);

#endif /* SC3_GAME_STORY_H */
