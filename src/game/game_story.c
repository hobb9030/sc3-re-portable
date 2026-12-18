#include "game_story.h"

#include "game_artverbs.h"
#include "game_battle.h"
#include "game_colony.h"
#include "game_fleet.h"
#include "game_hooks.h"
#include "game_objects.h"
#include "game_orbit.h"
#include "game_queue.h"
#include "game_dialog.h"
#include "game_world.h"

#include <stdio.h>
#include <string.h>

static const sc3_data *story_data;

/* The plot's flags.  A byte of the image is a byte of the image: the accessors
 * hand out the address itself, so a save and a dialog slot see the same byte. */
static char *story_byte(uint32_t va)
{
    if (story_data == NULL)
        return NULL;
    return (char *)sc3_data_at(story_data, va);
}

static short *story_short(uint32_t va)
{
    if (story_data == NULL)
        return NULL;
    return (short *)sc3_data_at_n(story_data, va, sizeof(short));
}

static int *story_int(uint32_t va)
{
    if (story_data == NULL)
        return NULL;
    return (int *)sc3_data_at_n(story_data, va, sizeof(int));
}

static char *story_str(uint32_t va)
{
    if (story_data == NULL)
        return NULL;
    return (char *)sc3_data_at(story_data, va);
}

#define dat_0b487c (*story_int(0x000B487Cu))
#define dat_0b4897 (*story_byte(0x000B4897u))
#define dat_0b48c8 (*story_byte(0x000B48C8u))
#define dat_0b48c9 (*story_byte(0x000B48C9u))
#define dat_0b48cc (*story_byte(0x000B48CCu))
#define dat_0b48e9 (*story_byte(0x000B48E9u))
#define dat_0b4930 (*story_int(0x000B4930u))
#define dat_0b4934 (*story_int(0x000B4934u))

/* The later acts' flags.  The types are the image's: every one of these but
 * 0x0B4856 and the four counters is a single byte, and the counters are ints
 * (0x0B486C.., 0x0B4878, 0x0B48FC, 0x0B4904). */
#define dat_0b4856 (*story_short(0x000B4856u))  /* game_over_show's reason      */
#define dat_0b486c (*story_int(0x000B486Cu))    /* how often 0x5E was entered   */
#define dat_0b4870 (*story_int(0x000B4870u))    /* ... and 0x2D                 */
#define dat_0b4874 (*story_int(0x000B4874u))    /* ... and 0x75                 */
#define dat_0b4878 (*story_int(0x000B4878u))    /* the battle challenge's count */
#define dat_0b4880 (*story_byte(0x000B4880u))   /* the plot's second half began */
#define dat_0b4888 (*story_byte(0x000B4888u))   /* the survey fleet returned    */
#define dat_0b488f (*story_byte(0x000B488Fu))   /* waiting for system 0x83      */
#define dat_0b4890 (*story_byte(0x000B4890u))   /* the 0x3F5 fleet was made     */
#define dat_0b4893 (*story_byte(0x000B4893u))   /* 0x5E visited                 */
#define dat_0b4894 (*story_byte(0x000B4894u))   /* 0x2D visited                 */
#define dat_0b4895 (*story_byte(0x000B4895u))   /* 0x75 visited                 */
#define dat_0b489a (*story_byte(0x000B489Au))   /* the sphere was taken         */
#define dat_0b4900 (*story_byte(0x000B4900u))   /* the transport ran            */
#define dat_0b4908 (*story_byte(0x000B4908u))   /* 0x1C's conversation ran      */
#define dat_0b490d (*story_byte(0x000B490Du))   /* 0x16's artefact was used     */
#define dat_0b4910 (*story_byte(0x000B4910u))   /* the 0x42D talk is over       */
#define dat_0b4925 (*story_byte(0x000B4925u))   /* the second raid was made     */
#define dat_0b492b (*story_byte(0x000B492Bu))   /* the two fleets met           */
#define dat_0b48fc (*story_int(0x000B48FCu))    /* how often 0x13 was slowed    */
#define dat_0b4904 (*story_int(0x000B4904u))    /* the 0x14 fleet, -1 when none */

int story_init_world(const sc3_data *data)
{
    story_data = data;
    if (data == NULL)
        return -1;
    if (story_bind_quests(data) != 0)
        return -1;
    return (story_byte(0x000B487Cu) != NULL && story_byte(SC3_STORY_TEXT_VA) != NULL
            && story_byte(SC3_STORY_RACES_VA) != NULL
            && story_short(SC3_STORY_PLANETS_VA) != NULL
            && story_byte(SC3_STORY_RACES2_VA) != NULL
            /* the later acts' flags: the first byte, the last one and the two
             * fields between them that are not bytes */
            && story_short(0x000B4856u) != NULL && story_int(0x000B486Cu) != NULL
            && story_int(0x000B4904u) != NULL && story_byte(0x000B492Bu) != NULL)
               ? 0
               : -1;
}

int story_world_ready(void)
{
    return story_data != NULL;
}

void story_install_hooks(void)
{
    if (story_data == NULL)
        return;
    /* ../src/iface.c:280-286, in its order */
    fleet_set_hook_a(sub_012850);
    fleet_set_hook_b(sub_011bc0);
    orbit_hook_a = sub_010bf0;
    orbit_hook_b = sub_010820;
    fleet_set_hook_c(sub_012520);
    fleet_set_hook_d(sub_010780);
}

int *story_flag_ptr(uint32_t va)
{
    return story_int(va);
}

char *story_text(void)
{
    return story_str(SC3_STORY_TEXT_VA);
}

char story_second_half(void)
{
    if (story_data == NULL)
        return 0;
    return dat_0b4880;
}

/* --- 0x10320: the prologue ----------------------------------------------
 * New Game calls this after the load: the status bar goes away, the viewport
 * moves down by 0x50 (the six messages are printed above the game's view), the
 * six introduction messages are shown and seven events are scheduled - the first
 * two for the same day, then one per day, the twentieth day, the thirtieth and
 * the hundredth. */
void sub_010320(void)
{
    if (story_data == NULL)
        return;
    sub_013cb0();
    set_viewport(0, 0x50);
    show_message_by_id(0x389);
    show_message_by_id(0x385);
    show_message_by_id(0x387);
    show_message_by_id(0x38A);
    show_message_by_id(0x386);
    show_message_by_id(0x388);
    sub_013cf0();
    queue_schedule_event(sub_010510, 0);
    queue_schedule_event(sub_010c50, 0);
    queue_schedule_event(sub_0103e0, 1);
    queue_schedule_event(sub_010400, 2);
    queue_schedule_event(sub_010470, 0x14);
    queue_schedule_event(sub_0105a0, 0x1E);
    queue_schedule_event(sub_010d00, 0x64);
}

/* 0x103E0: the first contact with race 0x0B, at node 0xD00 ("Moo- moo- moooooo
 * are you?").  It runs once. */
int sub_0103e0(void)
{
    race_dialog_start(0x0B, 0xD00);
    return -1;
}

/* 0x10400: a ship of race 4 enters system 0x3D and waits there. */
int sub_010400(void)
{
    int f;

    f = fleet_create(0x86, 2);
    fleet_add_ship(f, 4, -1);
    fleet_enter_system(f, 0x3D);
    fleet_hold(f, 0);
    return -1;
}

/* 0x10450: once the nine races have been met, the player's own race talks. */
int sub_010450(void)
{
    if (!sub_0104e0())
        return 0;
    race_dialog_start(0, 0);
    return -1;
}

/* 0x10470: a ship of race 4 at planet 0x1F1, looked for every twenty days; it is
 * created only if it is not already there. */
int sub_010470(void)
{
    int i, f;

    for (i = 0; i < fleet_count(); i++)
        if (fleet_get_ship_race(i) == (signed char)4
                && fleet_get(i)->planet == (short)0x1F1)
            return 0x14;
    f = fleet_create(0x1F1, 2);
    fleet_add_ship(f, 4, -1);
    fleet_set_flag(f, 0x200, 1);
    return 0x14;
}

/* 0x104E0: have the nine races of the plot been met (their flag 1 set)? */
char sub_0104e0(void)
{
    char *races = story_byte(SC3_STORY_RACES_VA);
    unsigned i;
    char all;

    if (races == NULL)
        return 0;
    all = 1;
    for (i = 0; i < SC3_STORY_RACES; i++)
        if (!race_test_flag(races[i], 1))
            all = 0;
    return all;
}

/* 0x10510: the "Moo" ticker.  Every fifteen days without the nine races the
 * player is reminded of them (nodes 0xD29); once they are met it schedules
 * 0x10450, and the moment artifact 0x3B is consumed it moves 0x10D00 to the next
 * day and leaves the queue. */
int sub_010510(void)
{
    if (story_data == NULL)
        return -1;
    if (!sub_0104e0()) {
        if (++dat_0b487c < 0xF)
            return 0;
        dat_0b487c = 0;
        race_dialog_start(0x0B, 0xD29);
        return 0;
    }
    if (!dat_0b4897) {
        dat_0b4897 = 1;
        queue_schedule_event(sub_010450, 5);
    }
    if (object_is_absent(0x3B)) {
        queue_cancel_event(sub_010d00);
        queue_schedule_event(sub_010d00, 1);
        return -1;
    }
    return 0;
}

/* 0x105A0: the raid.  Three ships of race 0x1A are sent at the richest colony the
 * hostile side (0xF) holds, or at planet 0x22D if there is none. */
int sub_0105a0(void)
{
    struct colony *c;
    int f, i, best;
    short planet;

    if (story_data == NULL)
        return -1;
    f = fleet_create(0x166, 1);
    fleet_add_ship(f, 0x1A, -1);
    fleet_add_ship(f, 0x1A, -1);
    fleet_add_ship(f, 0x1A, -1);
    fleet_set_handlers(f, sub_010660, sub_010720);
    planet = 0x22D;
    best = 0;
    for (i = 0; i < SC3_PLANET_COUNT; i++) {
        c = colony_find((short)i);
        /* ../src/story.c reads the colony's `production`, which in the real
         * 0x50-byte record is +0x1A - the resource units the colony holds */
        if (c != NULL && c->side == (signed char)0xF && best < c->ru) {
            best = c->ru;
            planet = c->planet;
        }
    }
    fleet_enter_system(f, (short)planet_get_system(planet));
    fleet_set_destination(f, planet);
    return 0xA;
}

/* 0x10660: the raid's arrive handler.  It takes half of the planet's production,
 * gives a quarter of that to planet 0x324, composes the distress line out of the
 * planet's name and starts node 0xD14.  Arriving nowhere (-1) destroys the fleet. */
int sub_010660(int fleet, short planet)
{
    char *buf;
    char *fmt;
    int n;

    if (story_data == NULL)
        return -1;
    if (planet == (short)-1) {
        fleet_destroy(fleet);
    } else {
        n = colony_get_production(planet) / 2;
        colony_sub_production(planet, n);
        colony_add_production(0x324, n / 2);
        dat_0b48e9 = 1;
        buf = story_str(SC3_STORY_TEXT_VA);
        fmt = story_str(SC3_STORY_STR_DISTRESS);
        if (buf != NULL && fmt != NULL) {
            /* "Sir, we've received %sdistress call from <planet>" - the flag only
             * decides whether "another " goes in front */
            snprintf(buf, SC3_STORY_TEXT_SIZE, fmt,
                     dat_0b4930 ? story_str(SC3_STORY_STR_ANOTHER) : story_str(SC3_STORY_STR_PLAIN),
                     planet_format_name(planet));
        }
        race_dialog_start(0x0B, 0xD14);
        dat_0b4930++;
        fleet_set_destination(fleet, (short)-1);
    }
    return -1;
}

/* 0x10720: the raid's meet handler.  Meeting nothing (0) is the race 0x1A
 * encounter, and the third of those takes the raid fleet out of the queue;
 * meeting a fleet that is at a planet stops its production first, then both fleets
 * fight it out automatically. */
int sub_010720(int fleet, int other)
{
    struct fleet *f;

    if (story_data == NULL)
        return -1;
    if (other == 0) {
        race_dialog_start(0x1A, 0xC00);
        if (++dat_0b4934 == 3)
            queue_cancel_event(sub_0105a0);
    } else {
        f = fleet_get(other);
        if (f != NULL && f->flags.b.at_planet)
            sub_010660(fleet, f->planet);
        battle_autoresolve(fleet, other);
    }
    return -1;
}

/* 0x10780: the fleet arrive hook (0x0B0D88).  The player's own fleet (0) arriving
 * at a planet starts one of two chains - planet 0x5C's depends on the flag
 * 0x0B48C9 that a dialog sets, planet 0x2BE's on whether it has been asked
 * already. */
int sub_010780(int fleet, short planet)
{
    if (story_data == NULL)
        return 0;
    if (fleet == 0) {
        switch (planet) {
        case 0x5C:
            if (dat_0b48c9 && !dat_0b48cc && !queue_is_scheduled(sub_012720)
                    && !queue_is_scheduled(sub_012700)) {
                queue_schedule_event(sub_012700, 1);
                queue_schedule_event(sub_012720, 5);
            }
            break;
        case 0x2BE:
            if (!queue_is_scheduled(sub_011840) && !choice_is_asked(0xD11, 0))
                queue_schedule_event(sub_011840, 1);
            break;
        default:
            break;
        }
    }
    return 0;
}

/* 0x10820: the orbit's second hook (0x0B0D84) - whether a dig-site marker may be
 * dropped.  The nine rainbow worlds refuse it and start their own dialogue
 * instead; so does planet 0x5C's artifact. */
char sub_010820(void)
{
    short planet;

    if (story_data == NULL)
        return 1;
    switch (digsites_started) {
    case 0:
        sub_019420(sub_010a40, 5);
        break;
    case 1:
        sub_019420(sub_010a30, 5);
        break;
    default:
        break;
    }
    planet = *orbit_planet_ptr();
    switch (planet) {
    case 0x53:
    case 0xDB:
    case 0x177:
    case 0x19B:
    case 0x202:
    case 0x235:
    case 0x285:
    case 0x2D3:
    case 0x314:
        if (!planet_test_flag(planet, 0x1000) && !object_is_absent(0x45)) {
            race_dialog_start(0x0A, 0x4D3);
            return 0;
        }
        if (!object_is_absent(0x45)) {
            race_dialog_start(0x0A, planet == (short)0x53 ? 0x4F5
                                   : planet == (short)0xDB ? 0x4FB
                                                           : 0x4D3);
            return 0;
        }
        if (planet == (short)0x53)
            sub_019420(sub_0109f0, 3);
        else if (planet == (short)0xDB)
            sub_019420(sub_010a10, 3);
        break;
    case 0x5C:
        if (dat_0b48c8 && object_is_absent(0x4C)) {
            race_dialog_start(0x0B, 0xDAA);
            art_verb_run(SC3_STORY_TRANSPORT_VA, 1);
            return 0;
        }
        race_dialog_start(0x0B, 0xDAB);
        return 0;
    case 0x156:
        sub_019420(sub_012610, 1);
        break;
    default:
        break;
    }
    return 1;
}

/* The chain the nine planets' dialogue starts. */
int sub_0109f0(void)
{
    race_dialog_start(0x0A, 0x4F6);
    return -1;
}

int sub_010a10(void)
{
    race_dialog_start(0x0A, 0x4FC);
    return -1;
}

int sub_010a30(void)
{
    return -1;
}

/* 0x10A40: five lines, each eight to twenty days after the last, and each one
 * gives up if a hostile fleet is still there. */
int sub_010a40(void)
{
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0x0A, 0x47F);
    queue_schedule_event(sub_010a80, 0xA);
    return -1;
}

int sub_010a80(void)
{
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0x0A, 0x481);
    queue_schedule_event(sub_010ac0, 0x14);
    return -1;
}

int sub_010ac0(void)
{
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0x0A, 0x484);
    queue_schedule_event(sub_010b00, 0xA);
    return -1;
}

int sub_010b00(void)
{
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0x0A, 0x487);
    queue_schedule_event(sub_010b40, 0xA);
    return -1;
}

int sub_010b40(void)
{
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0x0A, 0x48B);
    queue_schedule_event(sub_010b80, 0xA);
    return -1;
}

int sub_010b80(void)
{
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0x0A, 0x48F);
    queue_schedule_event(sub_012320, 0x64);
    return -1;
}

/* 0x10BC0: a line and the consumption of artifact 0x5B. */
int sub_010bc0(void)
{
    if (story_data == NULL)
        return -1;
    race_dialog_start(0x0A, 0x54C);
    object_consume(0x5B);
    return -1;
}

/* 0x10BF0: the orbit's first hook (0x0B0D80) - whether a colony marker may be
 * dropped.  A rainbow world says no. */
char sub_010bf0(void)
{
    if (story_data == NULL)
        return 1;
    switch (*orbit_planet_ptr()) {
    case 0x53:
    case 0xDB:
    case 0x177:
    case 0x19B:
    case 0x202:
    case 0x235:
    case 0x285:
    case 0x2D3:
    case 0x314:
        return 0;
    default:
        break;
    }
    return 1;
}

/* 0x10C50: while a race-4 ship sits in a system with no owner, keep waiting;
 * otherwise the next event is due in five days. */
int sub_010c50(void)
{
    int i;
    short sys;

    if (story_data == NULL)
        return -1;
    for (i = 1; i < fleet_count(); i++) {
        if (fleet_get_ship_race(i) == (signed char)4) {
            sys = fleet_get(i)->system;
            if (!planet_richest_owner(sys))
                return 0;
        }
    }
    queue_schedule_event(sub_010ca0, 5);
    return -1;
}

/* 0x10CA0: the four planets of 0x0AE582 each get a race-4 ship. */
int sub_010ca0(void)
{
    short *planets = story_short(SC3_STORY_PLANETS_VA);
    int i, f;

    if (planets == NULL)
        return -1;
    race_dialog_start(0x0A, 0x4A2);
    for (i = 0; i < SC3_STORY_PLANETS; i++) {
        f = fleet_create(planets[i], 2);
        fleet_add_ship(f, 4, -1);
        fleet_set_flag(f, 0x200, 1);
    }
    return -1;
}

/* ========================================================================
 * ../src/story2.c (0x10D00-0x1126F)
 * ======================================================================== */

/* The second bit of the high flag byte: `../src/story3.c` views the fleet
 * record's own way and calls it `h1`, which is bit 1 of the 7-bit `h0` field
 * here (the union keeps the image's layout: b0..b4, orbiting, moving,
 * at_planet, then seven bits, then `used`). */
#define FLEET_H1(f) (((f)->flags.b.h0 >> 1) & 1)

/* 0x10D00: the prologue's hundredth day.  Arriving in system 0x5E for the third
 * time is the end of that chain (node 0xA82); the first two times are just the
 * line; anywhere else the system is wiped clean, the message shown and three
 * more events scheduled. */
int sub_010d00(void)
{
    if (story_data == NULL)
        return -1;
    queue_cancel_event(sub_010510);
    if (!dat_0b4897) {
        dat_0b4897 = 1;
        queue_schedule_event(sub_010450, 5);
    }
    if (*current_system_ptr() == (short)0x5E) {
        if (++dat_0b486c >= 3) {
            race_dialog_start(0x17, 0xA82);
            return -1;
        }
        race_dialog_start(0xA, 0x4A4);
        return 0;
    }
    system_reset_contents(0x5E);
    system_mark_visited(0x5E);
    interface_push();
    sub_013cb0();
    set_viewport(0, 0x50);
    show_message_by_id(0x38D);
    sub_013cf0();
    race_dialog_start(0xA, 0x492);
    interface_pop();
    queue_schedule_event(sub_011030, 1);
    queue_schedule_event(sub_010df0, 1);
    queue_schedule_event(sub_010e20, 0xA);
    return -1;
}

/* 0x10DF0: the line if the player is still in 0x5E, otherwise wait. */
int sub_010df0(void)
{
    if (story_data == NULL)
        return -1;
    if (*current_system_ptr() == (short)0x5E) {
        race_dialog_start(0xA, 0x493);
        return -1;
    }
    return 0;
}

/* 0x10E20: race 0x0B speaks unless it has already said its piece (flag 0x40). */
int sub_010e20(void)
{
    if (story_data == NULL)
        return -1;
    if (!race_test_flag(0x11, 0x40))
        race_dialog_start(0xB, 0xD0E);
    return -1;
}

/* 0x10E50: the race-0x11 ship waiting in system 0x80 heads for planet 0x3E0 and
 * carries the two handlers below.  It runs once: the flag on system 0x55 says so. */
void sub_010e50(void)
{
    int i;
    struct fleet *f;

    if (story_data == NULL)
        return;
    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f != NULL && f->system == (short)0x80 && fleet_get_ship_race(i) == (signed char)0x11) {
            fleet_set_planet(i, 0x3E0);
            fleet_set_handlers(i, sub_010ec0, sub_010f00);
            fleet_set_destination(i, 0x2A6);
            break;
        }
    }
    system_set_flag(0x55, 1, 0);
}

/* 0x10EC0: the ship arriving at the planet founds a colony of race 0x11 with 40
 * people, drops its handlers and joins the player's side. */
int sub_010ec0(int fleet, short planet)
{
    colony_create(planet, 0x11, 0x28);
    fleet_set_handlers(fleet, NULL, NULL);
    fleet_set_side(fleet, 0);
    return -1;
}

/* 0x10F00: meeting another fleet only sends it on to 0x2A6 again. */
int sub_010f00(int fleet, int other)
{
    (void)other;
    fleet_set_destination(fleet, 0x2A6);
    return -1;
}

/* 0x10F00's neighbour: the "battle challenge" line.  Not every race gets one -
 * race 9, 0x0E, 0x1A, 0x14 and 0x0C never do, nor does race 4 once artefact 0x3B
 * is gone, nor a class-2 race once the plot's second half has begun - and the
 * three nodes cycle with the counter. */
void event_battle_challenge(signed char race)
{
    int node;

    if (story_data == NULL)
        return;
    /* PORT-ONLY: a won battle runs this *from inside* the conversation that fought
     * (`../src/dlgeng.c:162-171`), and the port's engine cannot be re-entered that way
     * - a nested walk of it is what a won campaign fight against the Daktaklakpak
     * crashed on.  The comment is queued and started when that conversation has ended
     * (see `dialog_challenge_defer`, game_dialog.c): ICOM speaks right after the
     * fight, one conversation later, and nothing is nested. */
    if (dialog_is_running()) {
        dialog_challenge_defer(race);
        return;
    }
    if ((!dat_0b4880 || race_get_class(race) != (char)2) && race != (signed char)9
            && race != (signed char)0xE && race != (signed char)0x1A && race != (signed char)0x14
            && race != (signed char)0xC && (race != (signed char)4 || object_is_absent(0x3B))) {
        switch (++dat_0b4878) {
        case 1:
            node = 0xD05;
            break;
        case 2:
            node = 0xD06;
            break;
        default:
            node = 0xD07;
            break;
        }
        race_dialog_start(0xB, (unsigned short)node);
    }
}

int sub_010fa0(void)
{
    race_dialog_start(0xB, 0xD19);
    return -1;
}

/* 0x10FB0: the ICOM's game over - the line, and then the reason the game over
 * screen is told (0x0B4856 = 10). */
int event_icom_gameover(void)
{
    race_dialog_start(0xB, 0xD1A);
    dat_0b4856 = 0xA;
    return -1;
}

int sub_010ff0(void)
{
    race_dialog_start(0xB, 0xD1F);
    return -1;
}

int sub_011010(void)
{
    race_dialog_start(0xA, 0x521);
    return -1;
}

/* 0x11030: once the five races of 0x0AE58A have been met, a race-2 fleet of three
 * ships appears at planet 0x123. */
int sub_011030(void)
{
    unsigned i;
    char all;
    int f;
    signed char *races = (signed char *)story_byte(SC3_STORY_RACES2_VA);

    if (races == NULL)
        return -1;
    all = 1;
    for (i = 0; i < SC3_STORY_RACES2; i++)
        if (!race_test_flag(races[i], 1))
            all = 0;
    if (all) {
        f = fleet_create(0x123, 2);
        fleet_add_ship(f, 2, -1);
        fleet_add_ship(f, 2, -1);
        fleet_add_ship(f, 2, -1);
        fleet_set_handlers(f, NULL, sub_0110f0);
        fleet_enter_system(f, *current_system_ptr());
        fleet_hold(f, 0);
        queue_schedule_event(sub_011140, 5);
        return -1;
    }
    return 0;
}

/* 0x110F0: meeting another fleet follows it; meeting nothing talks to race 2 and
 * destroys the fleet. */
int sub_0110f0(int fleet, int other)
{
    struct fleet *f;

    if (other) {
        /* `../src/story2.c` reads `fleet_get(fleet)->system` unguarded; the port
         * keeps the question and answers "already there" when the fleet is gone */
        f = fleet_get(fleet);
        if (f != NULL && f->system != *current_system_ptr())
            fleet_enter_system(fleet, *current_system_ptr());
        fleet_hold(fleet, 0);
    } else {
        race_dialog_start(2, 0xCE);
        fleet_destroy(fleet);
    }
    return -1;
}

/* 0x11140: the same shape as 0x10D00 for system 0x2D. */
int sub_011140(void)
{
    if (story_data == NULL)
        return -1;
    if (*current_system_ptr() == (short)0x2D) {
        if (++dat_0b4870 >= 3) {
            race_dialog_start(0x17, 0xA82);
            return -1;
        }
        race_dialog_start(0xA, 0x4A4);
        return 0;
    }
    system_reset_contents(0x2D);
    system_mark_visited(0x2D);
    interface_push();
    sub_013cb0();
    set_viewport(0, 0x50);
    show_message_by_id(0x38E);
    sub_013cf0();
    race_dialog_start(0xA, 0x4A5);
    interface_pop();
    queue_schedule_event(sub_011240, 1);
    queue_schedule_event(sub_011270, 1);
    queue_schedule_event(sub_011220, 0xC);
    queue_schedule_event(sub_011480, 7);
    return -1;
}

int sub_011220(void)
{
    race_dialog_start(0xA, 0x4D2);
    return -1;
}

int sub_011240(void)
{
    if (story_data == NULL)
        return -1;
    if (*current_system_ptr() != (short)0x2D)
        return 0;
    race_dialog_start(0xA, 0x4A6);
    return -1;
}

/* ========================================================================
 * ../src/story3.c (0x11270-0x1188F)
 * ======================================================================== */

/* 0x11270: eighteen ships of race 0xD and its neighbours enter the player's
 * system and meet it with 0x11410; if 0x11480 is waiting it runs now. */
int sub_011270(void)
{
    int f;

    if (story_data == NULL)
        return -1;
    if (*current_system_ptr() != (short)0x2D)
        return 0;
    f = fleet_create(0x147, 2);
    fleet_add_ship(f, 0xD, -1);
    fleet_add_ship(f, 0xD, -1);
    fleet_add_ship(f, 0xD, -1);
    fleet_add_ship(f, 0xD, -1);
    fleet_add_ship(f, 0xD, -1);
    fleet_add_ship(f, 2, -1);
    fleet_add_ship(f, 2, -1);
    fleet_add_ship(f, 4, -1);
    fleet_add_ship(f, 4, -1);
    fleet_add_ship(f, 8, -1);
    fleet_add_ship(f, 8, -1);
    fleet_add_ship(f, 8, -1);
    fleet_add_ship(f, 8, -1);
    fleet_add_ship(f, 8, -1);
    fleet_add_ship(f, 5, -1);
    fleet_add_ship(f, 5, -1);
    fleet_add_ship(f, 0x14, -1);
    fleet_add_ship(f, 0x14, -1);
    fleet_set_handlers(f, NULL, sub_011410);
    fleet_enter_system(f, *current_system_ptr());
    fleet_hold(f, 0);
    if (queue_is_scheduled(sub_011480)) {
        queue_cancel_event(sub_011480);
        sub_011480();
    }
    return -1;
}

/* 0x11410: meeting another fleet destroys it; meeting nothing shows message
 * 0x38B and asks race 0x0D node 0x5E3. */
int sub_011410(int fleet, int other)
{
    if (other) {
        fleet_destroy(other);
        fleet_enter_system(fleet, *current_system_ptr());
        fleet_hold(fleet, 0);
    } else {
        interface_push();
        sub_013cb0();
        set_viewport(0, 0x50);
        show_message_by_id(0x38B);
        sub_013cf0();
        race_dialog_start(0xD, 0x5E3);
        interface_pop();
    }
    return -1;
}

/* 0x11480: the second half of the plot starts.  The flag, then seventeen events
 * between one and 230 days out, and the raid of 0x105A0 is taken out of the
 * queue.  If the player is not in 0x2D, race 0x0B says so first. */
int sub_011480(void)
{
    if (story_data == NULL)
        return -1;
    dat_0b4880 = 1;
    queue_schedule_event(sub_0115c0, 1);
    queue_schedule_event(sub_011650, 1);
    queue_schedule_event(sub_011740, 3);
    queue_schedule_event(sub_011890, 0xA);
    queue_schedule_event(sub_0119c0, 0x14);
    queue_schedule_event(sub_011ad0, 0x28);
    queue_schedule_event(sub_011a30, 0x46);
    queue_schedule_event(sub_011aa0, 0x5A);
    queue_schedule_event(sub_012040, 0x64);
    queue_schedule_event(sub_012250, 0x6E);
    queue_schedule_event(__findenvdel, 0x73);
    if (queue_is_scheduled(sub_012320)) {
        queue_cancel_event(sub_012320);
        queue_schedule_event(sub_012320, 0x82);
    }
    queue_schedule_event(sub_0121d0, 0x8C);
    queue_schedule_event(sub_012220, 0xA0);
    queue_schedule_event(sub_012380, 0xAA);
    queue_schedule_event(sub_012490, 0xE6);
    if (*current_system_ptr() != (short)0x2D)
        race_dialog_start(0xB, 0xD22);
    queue_cancel_event(sub_0105a0);
    return -1;
}

/* 0x115C0: every hostile fleet that is standing still and carries the `h1` flag
 * follows the first player fleet in its own system (except a race-0x14 one). */
int sub_0115c0(void)
{
    int i, j;
    struct fleet *f, *g;

    if (story_data == NULL)
        return -1;
    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f != NULL && f->side && FLEET_H1(f) && !f->flags.b.moving) {
            for (j = 0; j < fleet_count(); j++) {
                g = fleet_get(j);
                if (g != NULL && !g->side && fleet_get_ship_race(j) != (signed char)0x14
                        && g->system == f->system) {
                    fleet_hold(i, j);
                    break;
                }
            }
        }
    }
    return 0;
}

/* 0x11650: while a hostile fleet is about, keep waiting; then race 0x0B's line,
 * race 0x16's flag 2 and 0x116B0 in twenty days. */
int sub_011650(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    interface_push();
    race_dialog_start(0xB, 0xD12);
    interface_pop();
    race_set_flag(0x16, 2, 1);
    queue_schedule_event(sub_0116b0, 0x14);
    return -1;
}

int sub_0116b0(void)
{
    queue_cancel_event(sub_0116d0);
    sub_0116d0();
    return -1;
}

int sub_0116c0(void)
{
    return -1;
}

/* 0x116D0: the artefact goes, race 0x16 becomes class 2 and message 0x395 is
 * shown. */
int sub_0116d0(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    interface_push();
    race_dialog_start(0xB, 0xD13);
    object_mark_used(0x14);
    race_set_class(0x16, 2);
    dat_0b490d = 1;
    sub_013cb0();
    set_viewport(0, 0x50);
    show_message_by_id(0x395);
    sub_013cf0();
    interface_pop();
    return -1;
}

int sub_011740(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0xA, 0x4BF);
    queue_schedule_event(sub_011780, 1);
    return -1;
}

int sub_011780(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0xB, 0xD0A);
    return -1;
}

/* 0x117B0: at planet 0x220 race 7's line runs and race 7 joins the player's
 * fleet - unless race 0x0F is class 2 and race 7 is not class 0. */
int sub_0117b0(void)
{
    if (story_data == NULL)
        return 1;
    if (*orbit_planet_ptr() != (short)0x220)
        return 0;
    interface_push();
    sub_013cb0();
    set_viewport(0, 0x50);
    show_message_by_id(0x398);
    sub_013cf0();
    race_dialog_start(7, 0x6AB);
    interface_pop();
    if (race_get_class(0xF) == (char)2 && race_get_class(7))
        return 0;
    fleet_add_ship(0, 7, -1);
    return -1;
}

/* 0x11840: planet 0x2BE's arrival starts race 0x0B's line and 0x11870. */
int sub_011840(void)
{
    race_dialog_start(0xB, 0xD11);
    queue_schedule_event(sub_011870, 1);
    return -1;
}

int sub_011870(void)
{
    race_dialog_start(0xA, 0x49E);
    return -1;
}

/* ========================================================================
 * ../src/story8.c (0x11890) and ../src/story4.c (0x118F0-0x11B7F)
 * ======================================================================== */

/* 0x11890: race 0x19 says its piece only if it has been met; its flag 2 and its
 * industry rate (70%) are set either way. */
int sub_011890(void)
{
    if (story_data == NULL)
        return -1;
    if (race_test_flag(0x19, 1))
        race_dialog_start(0xB, 0xD0B);
    race_set_flag(0x19, 2, 1);
    colony_set_rate_all_race(0x19, 0, 0x46);
    return -1;
}

int sub_0118f0(void)
{
    race_dialog_start(0xA, 0x4A8);
    return -1;
}

/* 0x11910: the player's race speaks once, unless one of the two lists has been
 * asked already. */
int sub_011910(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    if (!choice_is_asked(0x8C1, 0) && !choice_is_asked(0xDA9, 0))
        race_dialog_start(0, 0x42);
    return -1;
}

/* 0x11960: the second raid - two race-0x1A ships at planet 0x166, and the flag
 * that says it was made.  `../src/story4.c` declares it void (the dialogue slots
 * that call it ignore the result); the port keeps that. */
void sub_011960(void)
{
    int f;

    f = fleet_create(0x166, 1);
    fleet_add_ship(f, 0x1A, -1);
    fleet_add_ship(f, 0x1A, -1);
    dat_0b4925 = 1;
}

int sub_0119a0(void)
{
    race_dialog_start(0xB, 0xDA9);
    return -1;
}

int sub_0119c0(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0xA, 0x497);
    queue_schedule_event(sub_011a00, 0x1E);
    return -1;
}

int sub_011a00(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0xA, 0x4A1);
    return -1;
}

/* 0x11A30: the first colony of race 0x18 anywhere but planet 0x398 changes hands
 * (race 0xC, priority 2) and race 0x0B's line runs.  Comes back in one to twenty
 * days, off the game's own generator. */
int sub_011a30(void)
{
    int i;
    struct colony *c;

    if (story_data == NULL)
        return 1;
    for (i = 0; i < 0x404; i++) {
        c = colony_find((short)i);
        if (c != NULL && c->race == (signed char)0x18 && c->planet != (short)0x398) {
            colony_set_race((short)i, 0xC);
            colony_reset_priority((short)i, 2);
            race_dialog_start(0xB, 0xD15);
            break;
        }
    }
    return sub_06171c() % 20 + 1;
}

int sub_011aa0(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0, 0x33);
    return -1;
}

/* 0x11AD0: six race-4 ships in the player's system, waiting to meet 0x11B80. */
int sub_011ad0(void)
{
    int f;

    f = fleet_create(0x86, 2);
    fleet_add_ship(f, 4, -1);
    fleet_add_ship(f, 4, -1);
    fleet_add_ship(f, 4, -1);
    fleet_add_ship(f, 4, -1);
    fleet_add_ship(f, 4, -1);
    fleet_add_ship(f, 4, -1);
    fleet_set_handlers(f, NULL, sub_011b80);
    fleet_enter_system(f, *current_system_ptr());
    fleet_hold(f, 0);
    return -1;
}

/* ========================================================================
 * ../src/story5.c (0x11B80-0x11F7F)
 * ======================================================================== */

/* 0x11B80: meeting nothing while artefact 0x3B is gone is race 4's line; else the
 * fleet is remade in three days. */
int sub_011b80(int fleet, int other)
{
    (void)fleet;
    if (other == 0 && object_is_absent(0x3B)) {
        race_dialog_start(4, 0x15A);
        return -1;
    }
    queue_schedule_event(sub_011ad0, 3);
    return 0;
}

/* 0x11BC0: fleet hook b - a fleet entering a system.  Six things can happen:
 * the first colony of side 1 in that system hears race 0x0A while 0x11D40 waits
 * and artefact 0x54 is loose; system 0x83 remembers the player came; the three
 * systems the plot empties set their own byte; race 6's fleets stand still while
 * it has not said its piece; and system 0x5C sets its 0x200 flag and schedules
 * its two lines.  (The race-6 loop reuses the `fleet` parameter, exactly as the
 * original does: after it runs, the last two `fleet == 0` tests are false.) */
void sub_011bc0(int fleet, short sys)
{
    int i;
    struct colony *c;

    if (story_data == NULL)
        return;
    if (fleet == 0 && queue_is_scheduled(sub_011d40) && object_is_absent(0x54)
            && object_test_flag(0x54, 0x40)) {
        for (i = 0; i < 0x404; i++) {
            c = colony_find((short)i);
            if (c != NULL && planet_get_system(c->planet) == sys && c->race == (signed char)1) {
                race_dialog_start(0xA, 0x4B0);
                break;
            }
        }
    }
    if (fleet == 0 && sys == (short)0x83 && dat_0b488f) {
        dat_0b488f = 0;
        queue_schedule_event(sub_012b10, 0);
    }
    if (fleet == 0 && system_test_flag(sys, 0x80)) {
        switch (sys) {
        case 0x5E:
            dat_0b4893 = 1;
            break;
        case 0x2D:
            dat_0b4894 = 1;
            break;
        case 0x75:
            dat_0b4895 = 1;
            break;
        default:
            break;
        }
    }
    if (!race_test_flag(6, 0x40) && fleet == 0 && sys == (short)0xC) {
        for (fleet = 0; fleet < fleet_count(); fleet++)
            if (fleet_get_ship_race(fleet) == (signed char)6)
                fleet_hold(fleet, 0);
    }
    if (fleet == 0 && sys == (short)0x5C && !system_test_flag(sys, 0x200)) {
        system_set_flag(sys, 0x200, 1);
        queue_schedule_event(sub_011ea0, 5);
        queue_schedule_event(sub_011f00, 8);
    }
}

/* 0x11D40: the colony side 1 built is taken from it - its industry rate, its
 * ships' crew, artefact 1 and its population all go, its dig site is reset and
 * artefact 0x54 is used.  Race 1's line runs unless the player is at 0x1FD, and
 * 0x12680 follows on the queue. */
int sub_011d40(void)
{
    int i;
    short j;
    struct fleet *f;
    struct ship *s;
    struct colony *c;
    struct object *o;

    if (story_data == NULL)
        return -1;
    if (*current_system_ptr() == (short)0x42)
        return 0;
    colony_set_rate_all_race(1, 0, 0);
    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f != NULL && f->side == 0)
            for (s = f->ships; s != NULL; s = s->next)
                if (s->type == (signed char)1)
                    s->crew = 0;
    }
    o = object_get(1);
    if (o != NULL)
        o->amount = 0;
    for (j = 0; j < (short)0x404; j++) {
        c = colony_find(j);
        if (c != NULL && c->race == (signed char)1)
            c->pop = 0;
    }
    if (*orbit_planet_ptr() != (short)0x1FD)
        race_dialog_start(1, 0xB3);
    digsite_set_flag((short)digsite_find_by_planet(0x53), 1, 0);
    if (object_is_absent(0x54)) {
        race_dialog_start(0xB, 0xD17);
        object_mark_used(0x54);
    }
    dat_0b489a = 1;
    queue_schedule_event(sub_012680, 0);
    return -1;
}

int sub_011e50(void)
{
    race_dialog_start(0xA, 0x4D8);
    return -1;
}

/* 0x11E70 and 0x11E80 are the two handlers the scenario's own fleets carry
 * (`fleets_init_scenario`), so a save can recognise them by their address.  The
 * first one leaves the queue unless it is meeting nothing; the second one is
 * race 0x1C's first contact. */
int sub_011e70(int fleet, int other)
{
    (void)fleet;
    return (other == 0) - 1;
}

int sub_011e80(int fleet, int other)
{
    (void)fleet;
    if (other == 0)
        race_dialog_start(0x1C, dialog_slot27_topic());
    return -1;
}

int sub_011ea0(void)
{
    race_dialog_start(0xB, 0xD23);
    return -1;
}

int sub_011ec0(void)
{
    race_dialog_start(0xB, 0xD24);
    return -1;
}

/* 0x11EE0: dialogue slot 0 schedules this - race 0x0B's line 0xD25. */
int sub_011ee0(void)
{
    race_dialog_start(0xB, 0xD25);
    return -1;
}

int sub_011f00(void)
{
    race_dialog_start(0xB, 0xD26);
    return -1;
}

int sub_011f20(void)
{
    race_dialog_start(0xA, 0x4DC);
    queue_schedule_event(sub_011f50, 2);
    return -1;
}

/* 0x11F50: race 0x0B again, and artefact 0x51 is consumed. */
int sub_011f50(void)
{
    race_dialog_start(0xB, 0xD20);
    object_consume(0x51);
    return -1;
}

/* 0x11F80: race 0x1C's line 0xCFD.  The original also calls `colony_get_race`
 * for the planet under the player and throws the answer away - the call is kept
 * because it is part of the record (it is a query, so nothing depends on it). */
int sub_011f80(void)
{
    if (story_data == NULL)
        return -1;
    (void)colony_get_race(*orbit_planet_ptr());
    race_dialog_start(0x1C, 0xCFD);
    return -1;
}

/* 0x11FB0: are both of the plot's two planets (0x1A2 and 0x389) still unclaimed?
 * The test is flag 0x800 of the planet record; `../src/wip/storywp2.c`'s draft
 * reads it as `q->b3`, which is bit 3 of the *second* flag byte. */
char sub_011fb0(void)
{
    static const short planets[2] = { 0x1A2, 0x389 };
    int i;

    for (i = 0; i < 2; i++)
        if (planet_get(planets[i]) != NULL && planet_test_flag(planets[i], 0x800))
            return 0;
    return 1;
}

/* ========================================================================
 * ../src/story6.c (0x11FF0-0x1231F)
 * ======================================================================== */

/* 0x11FF0: is the system clear of every side-2 fleet but race 0x16's? */
char sub_011ff0(void)
{
    int i;
    struct fleet *f;

    if (story_data == NULL)
        return 1;
    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f != NULL && f->system == *current_system_ptr() && f->side == (signed char)2
                && fleet_get_ship_race(i) != (signed char)0x16)
            return 0;
    }
    return 1;
}

/* 0x12040: system 0x75's chain - entering it for the third time is the end
 * (0xA82), the first two are the line.  Anywhere else: the system is wiped, the
 * message shown, race 0x0B's line runs, two race-0x11 ships of race 0x11's
 * class appear at planet 0x2A6 in system 0x75 (off the map's top-left corner)
 * and 0x12170 waits a day. */
int sub_012040(void)
{
    int r, f;
    struct fleet *p;

    if (story_data == NULL)
        return -1;
    if (*current_system_ptr() == (short)0x75) {
        if (++dat_0b4874 >= 3) {
            race_dialog_start(0x17, 0xA82);
            r = -1;
        } else {
            race_dialog_start(0xA, 0x4A4);
            r = 0;
        }
    } else {
        system_reset_contents(0x75);
        system_mark_visited(0x75);
        interface_push();
        sub_013cb0();
        set_viewport(0, 0x50);
        show_message_by_id(0x38F);
        sub_013cf0();
        race_dialog_start(0xB, 0xD09);
        interface_pop();
        queue_schedule_event(sub_012170, 1);
        f = fleet_create(0x2A6, race_get_class(0x11));
        fleet_add_ship(f, 0x11, -1);
        fleet_add_ship(f, 0x11, -1);
        fleet_enter_system(f, 0x75);
        fleet_set_side(f, 1);
        p = fleet_get(f);
        if (p != NULL) {
            p->x -= 0xF0000;
            p->y -= 0xF0000;
        }
        r = -1;
    }
    return r;
}

int sub_012170(void)
{
    if (story_data == NULL)
        return -1;
    if (*current_system_ptr() == (short)0x75) {
        race_dialog_start(0xA, 0x4C9);
        return -1;
    }
    return 0;
}

int sub_0121a0(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    race_dialog_start(0, 0x70);
    return -1;
}

int sub_0121d0(void)
{
    race_dialog_start(0x1A, 0xBB9);
    return -1;
}

/* 0x11FD0's neighbour in the queue: `__findenvdel` waits for the survey fleet to
 * come back and then runs race 0x0A's line 0x4D0. */
int __findenvdel(void)
{
    if (story_data == NULL)
        return -1;
    if (!dat_0b4888)
        return 0;
    race_dialog_start(0xA, 0x4D0);
    return -1;
}

int sub_012220(void)
{
    digsite_set_flag((short)digsite_find_by_planet(0x2A6), 1, 0);
    return -1;
}

/* 0x12250: race 0x13's industry slows to 30% for parts and stops at 0, and its
 * count is raised. */
int sub_012250(void)
{
    if (story_data == NULL)
        return -1;
    queue_schedule_event(sub_0122a0, 3);
    colony_set_rate_all_race(0x13, 0, 0x1E);
    colony_set_rate_all_race(0x13, 3, 0);
    dat_0b48fc++;
    return -1;
}

int sub_0122a0(void)
{
    race_dialog_start(0xB, 0xD0F);
    race_set_flag(0x17, 2, 1);
    return -1;
}

/* 0x122D0: the transport verb's event - race 0x0A's line, artefact 0x3D is
 * consumed and race 0x13's industry goes back to full. */
int sub_0122d0(void)
{
    if (story_data == NULL)
        return -1;
    race_dialog_start(0xA, 0x4FF);
    object_consume(0x3D);
    colony_set_rate_all_race(0x13, 0, 0x64);
    colony_set_rate_all_race(0x13, 3, 0x64);
    dat_0b4900 = 1;
    return -1;
}

/* ========================================================================
 * ../src/story7.c (0x12320-0x12D3F)
 * ======================================================================== */

/* 0x12320: once the second half has begun race 0x0A's line runs; otherwise try
 * again in 130 days (unless a hostile fleet is about, which means "today again"). */
int sub_012320(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present())
        return 0;
    if (dat_0b4880) {
        race_dialog_start(0xA, 0x490);
        return -1;
    }
    return 0x82;
}

int sub_012360(void)
{
    race_dialog_start(0xB, 0xDAC);
    return -1;
}

/* 0x12380: race 0x0A's line, then 0x123C0 a day later and 0x12450 in ten. */
int sub_012380(void)
{
    race_dialog_start(0xA, 0x4D5);
    queue_schedule_event(sub_0123c0, 1);
    queue_schedule_event(sub_012450, 0xA);
    return -1;
}

/* 0x123C0: at planet 0xD5 a race-0x14 fleet is built at 0x2D0, comes in through
 * system 0x1D and flies to the planet. */
int sub_0123c0(void)
{
    if (story_data == NULL)
        return -1;
    if (*orbit_planet_ptr() != (short)0xD5)
        return 0;
    dat_0b4904 = fleet_create(0x2D0, 2);
    fleet_add_ship(dat_0b4904, 0x15, -1);
    fleet_enter_system(dat_0b4904, 0x1D);
    fleet_set_destination(dat_0b4904, 0xD5);
    fleet_set_handlers(dat_0b4904, NULL, sub_012430);
    return -1;
}

/* 0x12430: meeting nothing ends the chain early. */
int sub_012430(int fleet, int other)
{
    (void)fleet;
    if (other == 0) {
        queue_cancel_event(sub_012450);
        sub_012450();
        return -1;
    }
    return 0;
}

/* 0x12450: the fleet goes and race 0x14's line runs; the counter is set to -1. */
int sub_012450(void)
{
    race_dialog_start(0x14, 0x8E9);
    fleet_destroy(dat_0b4904);
    dat_0b4904 = -1;
    queue_cancel_event(sub_0123c0);
    return -1;
}

/* 0x12490: race 0x1B's line once its flag 0x40 is set, then 0x124E0. */
int sub_012490(void)
{
    if (story_data == NULL)
        return -1;
    if (fleet_hostile_present() || !race_test_flag(0x1B, 0x40))
        return 0;
    race_dialog_start(0, 0x68);
    queue_schedule_event(sub_0124e0, 0x14);
    return -1;
}

int sub_0124e0(void)
{
    race_dialog_start(0xA, 0x513);
    return -1;
}

int sub_012500(void)
{
    race_dialog_start(0xA, 0x515);
    return -1;
}

/* 0x12520: fleet hook c - two fleets meeting.  Race 4 against anything with the
 * second half begun fights it out on its own; otherwise the one encounter the
 * plot stages is a race-0x1A and a race-0x1B fleet, once artefact 0x50 is loose:
 * both become class 0, message 0x397 is shown and race 0x0B's line runs. */
int sub_012520(int a, int b)
{
    signed char ra, rb;

    if (story_data == NULL)
        return 0;
    ra = (signed char)fleet_get_ship_race(a);
    rb = (signed char)fleet_get_ship_race(b);
    if (!dat_0b4880 && (ra == (signed char)4 || rb == (signed char)4) && a && b) {
        battle_autoresolve(a, b);
    } else {
        if (dat_0b492b || !object_is_absent(0x50))
            return 0;
        if (!((ra == (signed char)0x1A || rb == (signed char)0x1A)
                && (ra == (signed char)0x1B || rb == (signed char)0x1B)))
            return 0;
        race_set_class(0x1A, 0);
        race_set_class(0x1B, 0);
        interface_push();
        sub_013cb0();
        set_viewport(0, 0);
        show_message_by_id(0x397);
        sub_013cf0();
        race_dialog_start(0xB, 0xD1C);
        dat_0b492b = 1;
        object_mark_used(0x50);
        interface_pop();
    }
    return -1;
}

int sub_012610(void)
{
    race_dialog_start(0xA, 0x50D);
    return -1;
}

/* 0x12630: every race-2 fleet in system 0x2E is flagged 0x200 (it does not move
 * on its own any more). */
void sub_012630(void)
{
    int i;
    struct fleet *f;

    for (i = 0; i < fleet_count(); i++) {
        f = fleet_get(i);
        if (f != NULL && f->system == (short)0x2E && fleet_get_ship_race(i) == (signed char)2)
            fleet_set_flag(i, 0x200, 1);
    }
}

/* 0x12680: race 1's colony at the planet the player is over answers - with 0x4B0
 * while artefact 0x54 is loose, else with 0x4B2. */
int sub_012680(void)
{
    if (story_data == NULL)
        return -1;
    if (colony_get_race(*orbit_planet_ptr()) != (signed char)1)
        return 0;
    race_dialog_start(0xA, object_test_flag(0x54, 0x40) && object_is_absent(0x54) ? 0x4B0 : 0x4B2);
    return -1;
}

int sub_0126e0(void)
{
    race_dialog_start(0xA, 0x51B);
    return -1;
}

int sub_012700(void)
{
    race_dialog_start(0xA, 0x4FD);
    return -1;
}

int sub_012720(void)
{
    race_dialog_start(0xB, 0xD1D);
    return -1;
}

int sub_012740(void)
{
    race_dialog_start(0x10, 0x6D7);
    return -1;
}

int sub_012760(void)
{
    race_dialog_start(0x14, 0x998);
    return -1;
}

int sub_012780(void)
{
    race_dialog_start(0x1C, 0xCF5);
    return -1;
}

/* 0x127A0: planet 0x5C loses its artefact, planet 0x2D0 is marked explored and a
 * fleet of five race-0x14 ships is made there; 0x12810 follows in ten days. */
void sub_0127a0(void)
{
    int i, f;

    system_set_flag(0x5C, 1, 0);
    system_mark_visited(0x5C);
    planet_mark_explored(0x2D0);
    f = fleet_create(0x2D0, 0);
    for (i = 0; i < 5; i++)
        fleet_add_ship(f, 0x14, 0);
    queue_schedule_event(sub_012810, 0xA);
}

int sub_012810(void)
{
    queue_schedule_event(sub_012830, 1);
    return -1;
}

int sub_012830(void)
{
    race_dialog_start(0xA, 0x539);
    return -1;
}

/* 0x12850: fleet hook a - the player's own fleet entering system 0x83.  Without
 * a race-0x14 ship on board it is refused (and race 0x0A says why); with one,
 * the planet's own talk runs once each. */
char sub_012850(int fleet, short system)
{
    if (story_data == NULL)
        return 1;
    if (fleet == 0 && system == (short)0x83 && !dat_0b4908) {
        if (!fleet_has_ship_of_race(fleet, 0x14)) {
            race_dialog_start(0xA, 0x53F);
            return 0;
        }
        if (!choice_is_asked(0x541, 0))
            race_dialog_start(0xA, 0x541);
        if (!dat_0b4908)
            queue_schedule_event(sub_0128e0, 0);
    }
    return 1;
}

int sub_0128c0(void)
{
    race_dialog_start(0xB, 0xD1B);
    return -1;
}

int sub_0128e0(void)
{
    race_dialog_start(0xB, 0xD21);
    return -1;
}

int sub_012900(void)
{
    race_dialog_start(0xB, 0xD12);
    dat_0b4910 = 1;
    return -1;
}

/* 0x12920: message 0x396 on its own. */
int sub_012920(void)
{
    if (story_data == NULL)
        return -1;
    interface_push();
    sub_013cb0();
    set_viewport(0, 0x50);
    show_message_by_id(0x396);
    sub_013cf0();
    interface_pop();
    return -1;
}

/* 0x12960: the jettison verb's fleet - twelve race-0x11 ships at planet 0x2A6,
 * on side 1 and flagged 0x200, with 0x12A10 as its meeting handler, plus 0x12AF0
 * in eight days and 0x12B10 in ten. */
int sub_012960(void)
{
    int i, f;

    if (story_data == NULL)
        return -1;
    f = fleet_create(0x2A6, 1);
    for (i = 0; i < 0xC; i++)
        fleet_add_ship(f, 0x11, -1);
    fleet_set_side(f, 1);
    fleet_set_flag(f, 0x200, 1);
    fleet_enter_system(f, *current_system_ptr());
    fleet_hold(f, 0);
    fleet_set_handlers(f, NULL, sub_012a10);
    queue_schedule_event(sub_012af0, 8);
    queue_schedule_event(sub_012b10, 0xA);
    return -1;
}

int sub_012a10(int fleet, int other)
{
    (void)fleet;
    if (other == 0) {
        race_dialog_start(0x11, 0x7EA);
        return -1;
    }
    return 0;
}

/* 0x12A30: race 0x11 is wiped out - its colonies, its ships, artefact 0xF, the
 * planet's flag 2 and system 0x55's flag 4.  (The original reads
 * `colony_find(i)->side` without a test, i.e. it dereferences NULL for every
 * planet without a colony; the port skips those, like `colony_get_race` does.) */
int sub_012a30(void)
{
    short i;
    int n;
    struct fleet *f;
    struct ship *s, *next;
    struct colony *c;

    if (story_data == NULL)
        return -1;
    race_dialog_start(0x11, 0x7F1);
    for (i = 0; i < (short)0x404; i++) {
        c = colony_find(i);
        if (c != NULL && c->race == (signed char)0x11)
            colony_clear(i);
    }
    for (n = 1; n < fleet_count(); n++) {
        f = fleet_get(n);
        if (f != NULL)
            for (s = f->ships; s != NULL; s = next) {
                next = s->next;
                if (s->type == (signed char)0x11)
                    ship_remove(n, s);
            }
    }
    object_mark_used(0xF);
    planet_set_flag(0x2A6, 2, 0);
    system_set_flag(0x55, 4, 0);
    return -1;
}

int sub_012af0(void)
{
    race_dialog_start(0, 0x56);
    return -1;
}

/* 0x12B10: system 0x83's answer.  In it: fifteen race-9 ships at planet 0x3F5 on
 * side 3, message 0x390 and the flag that says the 0x3F5 fleet exists; anywhere
 * else the wait flag goes up and race 0x0B's line 0xD2A runs. */
int sub_012b10(void)
{
    int i, f;

    if (story_data == NULL)
        return -1;
    if (*current_system_ptr() == (short)0x83) {
        dat_0b488f = 0;
        f = fleet_create(0x3F5, 3);
        for (i = 0; i < 0xF; i++)
            fleet_add_ship(f, 9, -1);
        fleet_set_handlers(f, NULL, sub_012be0);
        fleet_set_flag(f, 0x200, 1);
        fleet_hold(f, 0);
        interface_push();
        sub_013cb0();
        set_viewport(0, 0);
        show_message_by_id(0x390);
        sub_013cf0();
        dat_0b4890 = 1;
        interface_pop();
        return -1;
    }
    dat_0b488f = 1;
    race_dialog_start(0xB, 0xD2A);
    return -1;
}

/* 0x12BE0: meeting another fleet destroys it and re-forms the plot's fleets
 * (0x115C0); meeting nothing is race 9's line and, while the interface runs, the
 * chain that ends the plot - 0x12900 in five days, 0x12C90 in ten, 0x121A0 in
 * ninety and 0x12CD0 in a hundred. */
int sub_012be0(int fleet, int other)
{
    (void)fleet;
    if (other) {
        fleet_destroy(other);
        sub_0115c0();
    } else {
        race_dialog_start(9, 0x42D);
        if (interface_is_running()) {
            interface_push();
            sub_013cb0();
            set_viewport(0, 0);
            show_message_by_id(0x391);
            sub_013cf0();
            race_dialog_start(9, 0x42E);
            interface_pop();
            queue_schedule_event(sub_012900, 5);
            queue_schedule_event(sub_012c90, 0xA);
            queue_schedule_event(sub_0121a0, 0x5A);
            queue_schedule_event(sub_012cd0, 0x64);
        }
    }
    return -1;
}

/* 0x12C90: the final line while the nine races have been met; until then 0xD28
 * asks again every ten days. */
int sub_012c90(void)
{
    if (story_data == NULL)
        return -1;
    if (race_met_enough()) {
        race_dialog_start(0xB, 0xD27);
    } else {
        race_dialog_start(0xB, 0xD28);
        queue_schedule_event(sub_012c90, 0xA);
    }
    return -1;
}

/* 0x12CD0: the end.  With the nine races met the credits roll (message 0x394, a
 * second of pause, the credits screen and `interface_stop`); without them it is
 * the game over screen. */
int sub_012cd0(void)
{
    if (story_data == NULL)
        return -1;
    interface_push();
    sub_013cb0();
    set_viewport(0, 0x50);
    if (race_met_enough()) {
        show_message_by_id(0x394);
        delay_ticks(0x3E8);
        sub_013cf0();
        credits_screen(1);
        interface_stop();
    } else {
        show_message_by_id(0x393);
        sub_013cf0();
        game_over_show(7);
    }
    interface_pop();
    return -1;
}

/* --- ../src/sysmisc.c: the nine quest records ----------------------------
 * 0x0B4950 is `{short planet; char state}[9]`, and the three questions the plot
 * asks about it are these.  The port had two of them as counting stand-ins that
 * always answered 0 - which silently told the plot "no quest is done" - so they
 * are real now, and `quest_all_planets_marked` (missed by the decompiler, its
 * address is 0x28FF0) with them. */
#define SC3_QUEST_TABLE_VA 0x000B4950u
#define SC3_QUEST_COUNT    9
#define SC3_QUEST_STRIDE   3            /* short planet, char state */

static const uint8_t *quest_table;

int story_bind_quests(const sc3_data *data)
{
    quest_table = (const uint8_t *)world_at(SC3_QUEST_TABLE_VA);
    SC3_UNUSED(data);
    return quest_table != NULL ? 0 : -1;
}

/* a record's planet and state, at its stride */
static short quest_planet(int i)
{
    short p;

    memcpy(&p, quest_table + (size_t)i * SC3_QUEST_STRIDE, 2);
    return p;
}

static char quest_state(int i)
{
    return (char)quest_table[(size_t)i * SC3_QUEST_STRIDE + 2];
}

/* the accessors the self test walks the nine records with */
short story_quest_planet(int i)
{
    return (quest_table != NULL && i >= 0 && i < SC3_QUEST_COUNT)
        ? quest_planet(i) : (short)-1;
}

char story_quest_state(int i)
{
    return (quest_table != NULL && i >= 0 && i < SC3_QUEST_COUNT)
        ? quest_state(i) : (char)-1;
}

void story_quest_set_state(int i, char state)
{
    if (quest_table != NULL && i >= 0 && i < SC3_QUEST_COUNT)
        ((uint8_t *)quest_table)[(size_t)i * SC3_QUEST_STRIDE + 2] = (uint8_t)state;
}

/* 0x28F10: every record's state is 1 */
char quests_all_done(void)
{
    int i;

    if (quest_table == NULL)
        return 0;
    for (i = 0; i < SC3_QUEST_COUNT; i++)
        if (quest_state(i) != 1)
            return 0;
    return 1;
}

/* 0x28FC0: some quest planet carries flag 0x4000 */
char quest_any_planet_marked(void)
{
    int i;
    char r;

    if (quest_table == NULL)
        return 0;
    r = 0;
    for (i = 0; i < SC3_QUEST_COUNT; i++)
        if ((r = planet_test_flag(quest_planet(i), 0x4000)) != 0)
            return 1;
    return r;
}

/* 0x28FF0: every quest planet carries it (the last planet's answer is the
 * function's, as the original's `return r` after the loop) */
char quest_all_planets_marked(void)
{
    int i;
    char r;

    if (quest_table == NULL)
        return 0;
    for (i = 0; i < SC3_QUEST_COUNT; i++)
        if ((r = planet_test_flag(quest_planet(i), 0x4000)) == 0)
            return r;
    return 1;
}
