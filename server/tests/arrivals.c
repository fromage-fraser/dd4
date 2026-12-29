/* Only run via arrivals.py. Characters and world edits belong to this process. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "exploration.h"
#include "layout.h"

#define SEEN (EXPL_VISITED | EXPL_OBSERVED)
#define room(v) get_room_index(v)
#define known(c,v) exploration_known(c, room(v))
#define linked(c,v,d) exploration_linked(c, room(v), d)

static CHAR_DATA *player(char *name, int level, int vnum)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->outsize = 2000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->connected = CON_PLAYING;
        assert(!load_char_obj(d, name));
        CHAR_DATA *ch = d->character;
        assert(ch && ch->desc == d);
        ch->level = level;
        ch->position = POS_STANDING;
        ch->class = CLASS_THIEF;
        ch->hit = ch->max_hit = 200;
        ch->move = ch->max_move = 500;
        PC_DATA *pc = ch->pcdata;
        pc->perm_str = pc->perm_int = pc->perm_wis = pc->perm_dex = pc->perm_con = 15;
        ch->next = char_list;
        char_list = ch;
        exploration_start(ch);
        char_to_room(ch, room(vnum));
        exploration_arrive(ch, TRIP_LOGIN);
        return ch;
}

static void paths(void)
{
        CHAR_DATA *ch = player("Beryl", 1, 3700);
        assert(known(ch, 3700) == SEEN && exploration_revision(ch) == 1);
        look_into_room(ch, room(3701));
        do_look(ch, "auto");
        do_look(ch, "down");
        move_char(ch, DIR_NORTH);
        assert(ch->in_room == room(3700) && !known(ch, 3701));
        EXIT_DATA *ex = ch->in_room->exit[DIR_DOWN];
        int flags = ex->exit_info;
        SET_BIT(ex->exit_info, EX_CLOSED | EX_SECRET);
        move_char(ch, DIR_DOWN);
        assert(ch->in_room == room(3700) && exploration_revision(ch) == 1);
        SET_BIT(ch->affected_by, AFF_PASS_DOOR | AFF_DEAF | AFF_INVISIBLE);
        move_char(ch, DIR_DOWN);
        ex->exit_info = flags;
        assert(ch->in_room == room(3701) && known(ch, 3701) == SEEN);
        assert(linked(ch, 3700, DIR_DOWN) && !linked(ch, 3701, DIR_UP));
        exploration_arrive(ch, TRIP_LOGIN);
        do_look(ch, "auto");
        assert(exploration_revision(ch) == 3 && !save_char_obj(ch));
        puts("PASS login, level one, remote views, rejection, secret door, pass door, repeated updates");

        CHAR_DATA *leader = player("Carmen", 20, 3725);
        CHAR_DATA *follower = player("Duncan", 20, 3725);
        follower->desc->pProtocol->bGMCP = TRUE;
        follower->master = leader;
        move_char(leader, DIR_EAST);
        assert(leader->in_room == room(3726) && follower->in_room == room(3726));
        assert(exploration_revision(leader) == 4 && exploration_revision(follower) == 4);
        assert(linked(leader, 3725, DIR_EAST) && linked(follower, 3725, DIR_EAST));
        assert(linked(leader, 3726, DIR_WEST) && linked(follower, 3726, DIR_WEST));
        follower->master = NULL;
        move_char_flee(leader, DIR_WEST);
        assert(leader->in_room == room(3725) && follower->in_room == room(3726));
        move_char_reason(follower, DIR_WEST, TRIP_CONFUSION);
        assert(follower->in_room == room(3725) && exploration_revision(follower) == 4);
        move_char(leader, DIR_EAST);
        assert(exploration_revision(leader) == 4);
        puts("PASS independent text and GMCP followers, return links, fleeing, confusion, revisits");
}

static void returns(void)
{
        CHAR_DATA *ch = player("Linden", 20, 3054);
        ROOM_INDEX_DATA *a = room(3054), *b = room(3001);
        EXIT_DATA *back = b->exit[DIR_NORTH];
        assert(back && back->to_room == a && !b->shuffle[DIR_NORTH]);
        exploration_move(ch, b, TRIP_TELEPORT, -1);
        assert(exit_view(ch, b, DIR_NORTH) == WAY_VISIBLE);
        move_char_reason(ch, DIR_NORTH, TRIP_CONFUSION);
        assert(ch->in_room == a && !linked(ch, 3001, DIR_NORTH) && !linked(ch, 3054, DIR_SOUTH));

        SET_BIT(ch->affected_by, AFF_BLIND);
        move_char(ch, DIR_SOUTH);
        REMOVE_BIT(ch->affected_by, AFF_BLIND);
        assert(ch->in_room == b && !linked(ch, 3001, DIR_NORTH) && !linked(ch, 3054, DIR_SOUTH));
        exploration_move(ch, a, TRIP_TELEPORT, -1);

        /* An old map can have the outward link and still lack the way back. */
        assert(exploration_connect(ch, a, DIR_SOUTH));
        assert(exploration_note(ch, b->exit[DIR_SOUTH]->to_room, EXPL_OBSERVED));
        b->exit[DIR_NORTH] = b->exit[DIR_SOUTH];
        move_char(ch, DIR_SOUTH);
        assert(ch->in_room == b && !linked(ch, 3001, DIR_NORTH));
        assert(!linked(ch, 3001, DIR_SOUTH));
        b->exit[DIR_NORTH] = back;
        exploration_move(ch, a, TRIP_TELEPORT, -1);
        b->shuffle[DIR_NORTH] = 4;
        move_char(ch, DIR_SOUTH);
        b->shuffle[DIR_NORTH] = 0;
        assert(ch->in_room == b && !linked(ch, 3001, DIR_NORTH));
        exploration_move(ch, a, TRIP_TELEPORT, -1);
        int flags = back->exit_info;
        SET_BIT(back->exit_info, EX_ISDOOR | EX_CLOSED | EX_LOCKED);
        move_char(ch, DIR_SOUTH);
        assert(ch->in_room == b && linked(ch, 3001, DIR_NORTH));
        assert(exit_view(ch, b, DIR_NORTH) == WAY_KNOWN);
        ch->desc->outtop = 0;
        do_exits(ch, "");
        assert(strstr(ch->desc->outbuf, a->name) && strstr(ch->desc->outbuf, " (locked)"));
        assert(IS_SET(back->exit_info, EX_LOCKED));
        back->exit_info = flags;
        puts("PASS return needs a matching stable exit, old routes fill in, locks stay locked");

        CHAR_DATA *scout = player("Reed", 20, 3054);
        SET_BIT(back->exit_info, EX_SECRET);
        move_char(scout, DIR_SOUTH);
        assert(scout->in_room == b && linked(scout, 3054, DIR_SOUTH));
        assert(!linked(scout, 3001, DIR_NORTH) && exit_view(scout, b, DIR_NORTH) == WAY_HIDDEN);
        move_char(scout, DIR_NORTH);
        assert(scout->in_room == a && linked(scout, 3001, DIR_NORTH));
        back->exit_info = flags;
        puts("PASS secret return stays hidden until crossed from that side");
}

static void sight(void)
{
        CHAR_DATA *ch = player("Eleanor", 20, 3700);
        SET_BIT(ch->affected_by, AFF_BLIND);
        move_char(ch, DIR_DOWN);
        assert(known(ch, 3701) == EXPL_VISITED && !linked(ch, 3700, DIR_DOWN));
        REMOVE_BIT(ch->affected_by, AFF_BLIND);
        look_into_room(ch, room(3702));
        assert(known(ch, 3701) == EXPL_VISITED && !known(ch, 3702));
        do_look(ch, "");
        assert(known(ch, 3701) == SEEN && !linked(ch, 3700, DIR_DOWN));

        ROOM_INDEX_DATA *dark = room(3702);
        SET_BIT(dark->room_flags, ROOM_DARK);
        dark->light = 0;
        SET_BIT(ch->affected_by, AFF_INFRARED | AFF_FLYING);
        move_char(ch, DIR_DOWN);
        assert(known(ch, 3702) == EXPL_VISITED && !can_observe_room(ch));
        ch->form = FORM_FLY;
        assert(can_observe_room(ch));
        ch->form = 0;
        ch->sub_class = SUB_CLASS_VAMPIRE;
        assert(can_observe_room(ch));
        ch->sub_class = 0;
        SET_BIT(ch->act, PLR_HOLYLIGHT);
        assert(can_observe_room(ch));
        REMOVE_BIT(ch->act, PLR_HOLYLIGHT);
        dark->light = 1;
        exploration_tick();
        assert(known(ch, 3702) == SEEN && !linked(ch, 3701, DIR_DOWN));
        dark->light = 0;
        assert(!can_observe_room(ch) && known(ch, 3702) == SEEN);
        REMOVE_BIT(dark->room_flags, ROOM_DARK);

        ch->position = POS_SLEEPING;
        exploration_move(ch, room(3703), TRIP_TELEPORT, -1);
        assert(known(ch, 3703) == EXPL_VISITED);
        ch->position = POS_STUNNED;
        exploration_tick();
        assert(known(ch, 3703) == EXPL_VISITED);
        DESCRIPTOR_DATA *d = ch->desc;
        ch->desc = NULL;
        ch->position = POS_STANDING;
        exploration_move(ch, room(3704), TRIP_SCRIPT, -1);
        assert(known(ch, 3704) == EXPL_VISITED);
        ch->desc = d;
        exploration_observe(ch);
        assert(known(ch, 3704) == SEEN && known(ch, 3703) == EXPL_VISITED);
        puts("PASS blindness, darkness, forms, sight recovery, sleep, stun, link loss, no invented route");
}

static void transport(void)
{
        CHAR_DATA *ch = player("Falcon", 20, 3700);
        TRAVEL_REASON jumps[] = {TRIP_PORTAL, TRIP_RECALL, TRIP_TELEPORT, TRIP_SOAR,
                                 TRIP_SCRIPT, TRIP_TOURNAMENT, TRIP_RESPAWN, TRIP_CONFUSION};
        for (size_t i = 0; i < sizeof jumps / sizeof *jumps; ++i)
        {
                exploration_move(ch, room(3701), jumps[i], DIR_DOWN);
                assert(known(ch, 3701) == SEEN && !linked(ch, 3700, DIR_DOWN));
                exploration_move(ch, room(3700), TRIP_RECALL, -1);
        }
        assert(exploration_revision(ch) == 2);
        exploration_move(ch, room(3701), TRIP_FALL, DIR_DOWN);
        assert(linked(ch, 3700, DIR_DOWN));
        move_char_reason(ch, DIR_DOWN, TRIP_PUSH);
        assert(linked(ch, 3701, DIR_DOWN));
        char_from_room(ch);
        char_to_room(ch, room(3703));
        do_look(ch, "auto");
        assert(!known(ch, 3703));
        ch->pcdata->switched = TRUE;
        exploration_move(ch, room(3704), TRIP_TELEPORT, -1);
        ch->pcdata->switched = FALSE;
        assert(!known(ch, 3704));
        exploration_move(ch, room(ROOM_VNUM_LIMBO), TRIP_TELEPORT, -1);
        assert(!known(ch, ROOM_VNUM_LIMBO));
        ROOM_INDEX_DATA *abyss = room(7519);
        const MAP_ROOM *layout = room_layout(abyss);
        assert(layout);
        int d = 0;
        while (d < MAX_DIR && (!layout->shuffle[d] || !abyss->exit[d]))
                ++d;
        assert(d < MAX_DIR);
        exploration_move(ch, abyss, TRIP_PORTAL, -1);
        ROOM_INDEX_DATA *to = abyss->exit[d]->to_room;
        exploration_move(ch, to, TRIP_WALK, d);
        assert((exploration_known(ch, to) & EXPL_VISITED) && !exploration_linked(ch, abyss, d));
        puts("PASS destination-only travel, gravity, push, probes, switch, Limbo, shuffled Abyss");
}

static void staff(void)
{
        CHAR_DATA *imm = player("Galen", LEVEL_IMMORTAL, 3700);
        CHAR_DATA *pc = player("Helen", LEVEL_HERO, 3700);
        assert(known(imm, 3700) == SEEN && exploration_revision(imm) == 1);
        interpret(pc, "maptest on");
        assert(!pc->pcdata->test_history);
        interpret(imm, "maptest on");
        assert(imm->pcdata->test_history && known(imm, 3700) == SEEN);
        move_char(imm, DIR_DOWN);
        interpret(imm, "maptest on");
        assert(linked(imm, 3700, DIR_DOWN) && exploration_revision(imm) == 3);
        imm->pcdata->learned[gsn_at] = imm->pcdata->learned[gsn_goto] = 100;
        imm->pcdata->learned[gsn_force] = imm->pcdata->learned[gsn_transfer] = 100;
        SET_BIT(imm->affected_by, AFF_BLIND);
        do_maptest(imm, "reset");
        assert(known(imm, 3701) == EXPL_VISITED);
        do_at(imm, "3702 down");
        REMOVE_BIT(imm->affected_by, AFF_BLIND);
        exploration_tick();
        assert(known(imm, 3701) == SEEN);
        assert(imm->in_room == room(3701) && !known(imm, 3702) && !known(imm, 3703));
        do_goto(imm, "3702");
        do_look(imm, "");
        assert(imm->in_room == room(3702) && !known(imm, 3702));
        do_force(imm, "Helen down");
        assert(pc->in_room == room(3701) && !known(pc, 3701));
        do_transfer(imm, "Helen 3702");
        assert(pc->in_room == room(3702) && !known(pc, 3702));
        assert(exploration_revision(imm) == 2 && exploration_revision(pc) == 1);
        interpret(imm, "maptest reset");
        assert(known(imm, 3702) == SEEN && exploration_revision(imm) == 1);
        assert(!known(imm, 3700) && !linked(imm, 3700, DIR_DOWN));
        interpret(imm, "maptest off");
        assert(!imm->pcdata->test_history && known(imm, 3700) == SEEN && !known(imm, 3702));
        move_char(imm, DIR_DOWN);
        assert(imm->in_room == room(3703) && known(imm, 3703) == SEEN && !linked(imm, 3702, DIR_DOWN));
        pc->level = LEVEL_IMMORTAL;
        do_maptest(pc, "on");
        move_char(pc, DIR_DOWN);
        assert(exploration_revision(pc) == 3);
        do_maptest(pc, "off");
        assert(known(pc, 3700) == SEEN && exploration_revision(pc) == 1);
        puts("PASS immortal threshold, on, repeat, reset, off, existing history, AT, GOTO, FORCE, TRANSFER");
}

static void travel_commands(void)
{
        CHAR_DATA *climber = player("Joan", 20, 3725);
        EXIT_DATA *wall = room(3725)->exit[DIR_EAST];
        int old = wall->exit_info;
        SET_BIT(wall->exit_info, EX_WALL);
        do_climb(climber, "east");
        assert(climber->in_room == room(3725) && !known(climber, 3726));
        climber->pcdata->learned[gsn_climb] = 100;
        do_climb(climber, "east");
        assert(climber->in_room == room(3726) && linked(climber, 3725, DIR_EAST));
        wall->exit_info = old;
        CHAR_DATA *ch = player("Kara", 20, 3700);
        ch->pcdata->current_recall = 1;
        ch->pcdata->recall_points[1] = 3701;
        do_recall(ch, "");
        assert(ch->in_room == room(3700) && !known(ch, 3701));
        REMOVE_BIT(room(3700)->room_flags, ROOM_NO_RECALL);
        do_recall(ch, "");
        SET_BIT(room(3700)->room_flags, ROOM_NO_RECALL);
        assert(ch->in_room == room(3701) && known(ch, 3701) == SEEN);
        assert(!linked(ch, 3700, DIR_DOWN) && !linked(ch, 3701, DIR_UP));
        puts("PASS failed and successful wall climbs, recall to an adjacent room");
}

static bool force_failed_climb;
int __real_number_percent(void);

int __wrap_number_percent(void)
{
        return force_failed_climb ? 100 : __real_number_percent();
}

static void climb_falls(void)
{
        CHAR_DATA *ch = player("Rolan", 40, 3725);
        EXIT_DATA *wall = ch->in_room->exit[DIR_EAST];
        int saved_flags = wall->exit_info;

        SET_BIT(wall->exit_info, EX_WALL);
        ch->pcdata->learned[gsn_climb] = 75;
        force_failed_climb = true;
        do_climb(ch, "east");
        assert(ch->in_room == room(3725) && ch->position == POS_RESTING);
        assert(ch->hit > 0 && ch->hit < ch->max_hit);

        ch->hit = 1;
        ch->position = POS_STANDING;
        do_climb(ch, "east");
        force_failed_climb = false;
        wall->exit_info = saved_flags;
        assert(ch->in_room == room(ROOM_VNUM_PURGATORY_A) && ch->hit == 1);
        assert(ch->position == POS_STANDING);
        puts("PASS a climb fall leaves a survivor resting and a respawned player standing");
}

extern void aggr_update(void);

static void falling(void)
{
        CHAR_DATA *ch = player("Petra", 20, 3700);
        assert(!descriptor_list);
        descriptor_list = ch->desc;
        for (int i = 3700; i <= 3702; i++)
                room(i)->sector_type = SECT_AIR;
        for (int i = 0; i < 30; ++i)
                aggr_update();
        descriptor_list = NULL;
        assert(ch->in_room == room(3702));
        assert(linked(ch, 3700, DIR_DOWN) && linked(ch, 3701, DIR_DOWN));
        assert(exploration_revision(ch) == 5);
        puts("PASS two consecutive gravity drops reveal only the downward links");
}

static void deaths(void)
{
        CHAR_DATA *ch = player("Lilian", 20, 3700);
        raw_kill(ch, ch, FALSE);
        assert(ch->in_room == room(401) && (known(ch, 401) & EXPL_VISITED));
        assert(!known(ch, 2) && !known(ch, 427));
        puts("PASS normal death reaches Purgatory without discovering Limbo");

        ROOM_INDEX_DATA *arena = room(3725);
        SET_BIT(arena->room_flags, ROOM_PLAYER_KILLER);
        REMOVE_BIT(arena->room_flags, ROOM_SAFE);
        CHAR_DATA *victim = player("Mira", 20, 3725);
        victim->hit = 1;
        damage(victim, victim, 150, TYPE_UNDEFINED, FALSE);
        assert(victim->in_room == room(427) && (known(victim, 427) & EXPL_VISITED));
        assert(!known(victim, 2) && !known(victim, 401));
        puts("PASS lethal arena damage reaches graveyard only");

        CHAR_DATA *thief = player("Nico", 100, 3725);
        CHAR_DATA *target = player("Orin", 20, 3725);
        thief->pcdata->learned[gsn_assassinate] = 101;
        thief->pcdata->learned[gsn_backstab] = 101;
        OBJ_DATA *dagger = create_object(get_obj_index(OBJ_VNUM_SCHOOL_DAGGER), 1,
                                         "common", CREATED_NO_RANDOMISER);
        obj_to_char(dagger, thief);
        equip_char(thief, dagger, WEAR_WIELD);
        do_backstab(thief, "Orin");
        assert(target->in_room == room(427) && (known(target, 427) & EXPL_VISITED));
        assert(!known(target, 2) && !known(target, 401));
        puts("PASS arena assassination reaches graveyard only");
}

/* The guard can die or leave while the Fleshmonger is still here. */
static void tower_greeting(void)
{
        CHAR_DATA *ch = player("Nessa", 14, 9418);
        ch->hit = ch->max_hit = 5000;
        do_open(ch, "trapdoor");
        move_char(ch, DIR_UP);
        assert(ch->in_room == room(9419));
        CHAR_DATA *guard = get_char_room(ch, "senior");
        CHAR_DATA *mage = get_char_room(ch, "fleshmonger");
        assert(mage && guard && guard->fighting == ch);
        stop_fighting(ch, TRUE);

        /* A player with the same keyword must never get the orders. */
        CHAR_DATA *other = player("Senior", 14, 9419);
        assert(get_char_room(mage, "senior") == other);
        ch->desc->outtop = 0;
        mprog_greet_trigger(ch);
        assert(!ch->fighting && !other->fighting && !ch->desc->outtop);
        char_from_room(other);
        char_to_room(other, room(9418));

        char_from_room(guard);
        char_to_room(guard, room(9418));
        ch->desc->outtop = 0;
        mprog_greet_trigger(ch);
        assert(!ch->fighting && !ch->desc->outtop);
        puts("PASS tower orders require the visible senior guard");
}

static void stone_urchins(void)
{
        for (int i = 0; i < 2; ++i)
        {
                int start = i ? 29366 : 29363;
                ROOM_INDEX_DATA *dest = room(i ? 29367 : 29364);
                CHAR_DATA *ch = player(i ? "Pella" : "Corin", 80, start);
                CHAR_DATA *other = player(i ? "Pellam" : "Corina", 80, dest->vnum);
                CHAR_DATA *urchin = dest->people;
                while (urchin && (!IS_NPC(urchin) || urchin->pIndexData->vnum != 29221 + i))
                        urchin = urchin->next_in_room;
                assert(urchin && IS_AFFECTED(urchin, AFF_BLIND) && IS_AFFECTED(urchin, AFF_HIDE));
                assert(!HAS_EYES(urchin) && !urchin->fighting);
                MPROG_DATA *prog = urchin->pIndexData->mobprogs;
                while (prog && prog->type != CONTACT_PROG)
                        prog = prog->next;
                assert(prog && !strcmp(prog->arglist, "10"));

                /* Force both outcomes without making the test depend on luck. */
                char *chance = prog->arglist;
                prog->arglist = "0";
                ch->race = RACE_SAHUAGIN;
                ch->hit = ch->max_hit = 25000;
                move_char(ch, DIR_SOUTH);
                assert(ch->in_room == dest && !can_see(urchin, ch) && !urchin->fighting);
                prog->arglist = "100";
                ch->desc->outtop = 0;
                SET_BIT(ch->affected_by, AFF_NON_CORPOREAL);
                mprog_greet_trigger(ch);
                REMOVE_BIT(ch->affected_by, AFF_NON_CORPOREAL);
                assert(!urchin->fighting && !ch->desc->outtop);
                assert(!IS_SET(dest->room_flags, ROOM_SAFE));
                SET_BIT(dest->room_flags, ROOM_SAFE);
                mprog_greet_trigger(ch);
                REMOVE_BIT(dest->room_flags, ROOM_SAFE);
                assert(!urchin->fighting && !ch->desc->outtop);

                char_from_room(ch);
                char_to_room(ch, room(start));
                SET_BIT(ch->affected_by, AFF_INVISIBLE);
                move_char(ch, DIR_SOUTH);
                prog->arglist = chance;
                assert(ch->in_room == dest && urchin->fighting == ch && !other->fighting);
                assert(strstr(ch->desc->outbuf, "You accidentally step on a stone urchin!"));
                assert(!other->desc->outtop || !strstr(other->desc->outbuf, "You accidentally step on a stone urchin!"));
                assert(IS_AFFECTED(urchin, AFF_BLIND) && !HAS_EYES(urchin));
                stop_fighting(ch, TRUE);
        }
        puts("PASS both blind stone urchins warn and attack only the entrant");
}

static void full_world(void)
{
        CHAR_DATA *ch = player("Ivan", 20, 28346);
        move_char(ch, DIR_NORTH);
        assert(ch->in_room == room(28310));
        assert(linked(ch, 28346, DIR_NORTH) && known(ch, 28347) == SEEN);
        assert(known(ch, 28310) == SEEN && !known(ch, 28345));
        assert(linked(ch, 28347, DIR_SOUTH) && exploration_revision(ch) == 5);
        puts("PASS chef greeter, actual kitchen visit, scripted redirect, no NPC-only detour");
}

extern void gmcp_update(void);
extern void msdp_update(void);

/* Exercise the same packet builders used by the game loop. No socket needed. */
static void visibility(void)
{
        CHAR_DATA *ch = player("Hester", 20, 471);
        DESCRIPTOR_DATA *d = ch->desc;
        protocol_t *p = d->pProtocol;
        char **v = p->GMCPVariable;
        descriptor_list = d;
        p->bGMCP = TRUE;
        p->bGMCPSupport[GMCP_SUPPORT_ROOM] = 1;
        assert(exit_view(ch, room(471), DIR_UP) == WAY_HIDDEN);
        assert(!scan_through_exit(ch, room(471), DIR_UP));
        gmcp_update();
        msdp_update();
        assert(!strcmp(v[GMCP_ROOM_VISIBILITY], "visible"));
        assert(!strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"u\""));
        assert(!strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"to\""));
        assert(!strstr(v[GMCP_ROOM_EXIT_DETAILS], "cost"));
        int start = d->outtop;
        do_scan(ch, "up");
        do_look(ch, "up");
        do_exits(ch, "auto");
        assert(strstr(d->outbuf + start, "There is no exit"));
        assert(strstr(d->outbuf + start, "Nothing special there."));
        assert(!strstr(d->outbuf + start, "torch"));
        assert(!v[GMCP_ROOM_EXITS][0]);
        int before = d->outtop;
        SET_BIT(ch->act, PLR_QUESTOR);
        ch->pcdata->questroom = room(473);
        gmcp_update();
        assert(!strcmp(v[GMCP_QUEST_ROOM_NAME], room(473)->name));
        assert(!atoi(v[GMCP_QUEST_ROOM_VNUM]) && !atoi(v[GMCP_QUEST_AREA_ID]));
        ch->pcdata->questroom = room(3722);
        gmcp_update();
        assert(atoi(v[GMCP_QUEST_ROOM_VNUM]) == 3722 && atoi(v[GMCP_QUEST_AREA_ID]));
        REMOVE_BIT(ch->act, PLR_QUESTOR);
        ch->pcdata->questroom = NULL;
        gmcp_update();
        assert(d->outtop == before);
        AFFECT_DATA af = { .type = gsn_clairvoyance, .duration = 1 };
        affect_to_char(ch, &af);
        assert(scan_through_exit(ch, room(471), DIR_UP));
        assert(exit_view(ch, room(471), DIR_UP) == WAY_SENSED);
        gmcp_update();
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"temporary\":true"));
        assert(!strstr(v[GMCP_ROOM_EXIT_DETAILS], "torch"));
        assert(!strstr(v[GMCP_ROOM_EXIT_DETAILS], "473"));
        assert(!v[GMCP_ROOM_EXITS][0]);
        affect_strip(ch, gsn_clairvoyance);
        gmcp_update();
        assert(!strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"u\""));
        assert(!linked(ch, 471, DIR_UP));
        puts("PASS hidden door, idle packets, temporary detection and expiry in place");

        SET_BIT(ch->act, PLR_HOLYLIGHT);
        SET_BIT(ch->affected_by, AFF_BLIND);
        gmcp_update();
        msdp_update();
        assert(!strcmp(v[GMCP_ROOM_VISIBILITY], "hidden"));
        assert(p->pVariables[eMSDP_ROOM_VNUM]->ValueInt == 0);
        for (int i = GMCP_AREA; i < GMCP_ROOM_VISIBILITY; ++i)
                assert(!v[i][0]);
        exploration_move(ch, room(473), TRIP_WALK, DIR_UP);
        REMOVE_BIT(ch->affected_by, AFF_BLIND);
        exploration_observe(ch);
        gmcp_update();
        assert(!strstr(v[GMCP_ROOM_ARRIVAL], "471"));
        assert(!linked(ch, 471, DIR_UP));
        exploration_move(ch, room(471), TRIP_TELEPORT, -1);
        gmcp_update();
        assert(!strstr(v[GMCP_ROOM_ARRIVAL], "walk"));
        assert(exit_view(ch, room(471), DIR_UP) == WAY_HIDDEN);
        exploration_move(ch, room(473), TRIP_WALK, DIR_UP);
        gmcp_update();
        assert(exit_view(ch, room(473), DIR_DOWN) == WAY_HIDDEN);
        assert((strstr(v[GMCP_ROOM_ARRIVAL], "walk") != NULL));
        exploration_move(ch, room(471), TRIP_TELEPORT, -1);
        gmcp_update();
        assert((exit_view(ch, room(471), DIR_UP) == WAY_KNOWN));
        assert((strstr(v[GMCP_ROOM_EXITS], "473") != NULL));
        assert(!linked(ch, 473, DIR_DOWN));
        puts("PASS blind relocation, adjacent teleport, independent endpoints and directed discovery");

        exploration_move(ch, room(39010), TRIP_TELEPORT, -1);
        assert(!IS_SET(room(39010)->exit[DIR_SOUTH]->exit_info, EX_ISDOOR));
        assert(exit_view(ch, room(39010), DIR_SOUTH) == WAY_HIDDEN);
        exploration_move(ch, room(14912), TRIP_TELEPORT, -1);
        gmcp_update();
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "wall"));
        assert(!strstr(v[GMCP_ROOM_EXIT_DETAILS], "14914"));
        assert(!strstr(v[GMCP_ROOM_EXIT_DETAILS], "fly"));
        int offset = d->outtop;
        do_scan(ch, "up");
        assert(strstr(d->outbuf + offset, "wall blocks your view"));
        SET_BIT(ch->affected_by, AFF_FLYING);
        gmcp_update();
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"fly\":true"));
        CHAR_DATA *mount = player("Imogen", 20, 14912);
        ch->mount = mount;
        assert(!can_fly_over_wall(ch));
        SET_BIT(mount->affected_by, AFF_FLYING);
        REMOVE_BIT(ch->affected_by, AFF_FLYING);
        assert(can_fly_over_wall(ch));
        ch->mount = NULL;
        exploration_move(ch, room(7519), TRIP_TELEPORT, -1);
        gmcp_update();
        assert(room(7519)->shuffle[DIR_DOWN]);
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"unstable\":true"));
        exploration_move(ch, ch->in_room->exit[DIR_DOWN]->to_room, TRIP_WALK, DIR_DOWN);
        gmcp_update();
        assert(!linked(ch, 7519, DIR_DOWN));
        assert(!strstr(v[GMCP_ROOM_ARRIVAL], "walk"));
        puts("PASS non-door secret, wall, flight and shuffled crossing");

        exploration_move(ch, room(3722), TRIP_TELEPORT, -1);
        gmcp_update();
        assert(strstr(v[GMCP_ROOM_EXITS], "3723"));
        int flags = room(3722)->exit[DIR_NORTH]->exit_info;
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "locked"));
        /* Test a gate that opens from inside and locks again when closed. */
        EXIT_DATA *gate = room(3722)->exit[DIR_NORTH];
        REMOVE_BIT(gate->exit_info, EX_CLOSED);
        gmcp_update();
        msdp_update();
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"n\":{\"state\":\"open\""));
        assert(strstr(p->pVariables[eMSDP_ROOM_EXITS]->pValueString, "\001n\002O"));
        d->outtop = 0;
        do_exits(ch, "auto");
        assert(strstr(d->outbuf, " north"));
        assert(IS_SET(gate->exit_info, EX_LOCKED));
        SET_BIT(gate->exit_info, EX_CLOSED);
        gmcp_update();
        msdp_update();
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"n\":{\"state\":\"locked\""));
        assert(strstr(p->pVariables[eMSDP_ROOM_EXITS]->pValueString, "\001n\002C"));
        d->outtop = 0;
        do_exits(ch, "auto");
        assert(strstr(d->outbuf, "[north]"));
        REMOVE_BIT(gate->exit_info, EX_LOCKED);
        gmcp_update();
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"n\":{\"state\":\"closed\""));
        REMOVE_BIT(gate->exit_info, EX_CLOSED);
        gmcp_update();
        assert(strstr(v[GMCP_ROOM_EXIT_DETAILS], "\"n\":{\"state\":\"open\""));
        gate->exit_info = flags;
        puts("PASS gate states in text, GMCP and MSDP");
        exploration_move(ch, room(3725), TRIP_PORTAL, -1);
        gmcp_update();
        assert(!strstr(v[GMCP_ROOM_ARRIVAL], "walk"));
        assert(exit_view(ch, room(3725), DIR_DOWN) == WAY_VISIBLE);
        assert(!strstr(v[GMCP_ROOM_EXITS], "\"d\""));
        ch->position = POS_SLEEPING;
        d->outtop = 0;
        gmcp_update();
        assert(!strcmp(v[GMCP_ROOM_VISIBILITY], "camp"));
        assert(strstr(d->outbuf, "Room.Visibility {\"visible\":false,\"camp\":true}"));
        assert(!strstr(d->outbuf, "Room.Info "));
        SET_BIT(ch->affected_by, AFF_MEDITATE);
        gmcp_update();
        assert(!strcmp(v[GMCP_ROOM_VISIBILITY], "camp"));
        SET_BIT(ch->affected_by, AFF_SLEEP);
        d->outtop = 0;
        gmcp_update();
        assert(!strcmp(v[GMCP_ROOM_VISIBILITY], "hidden"));
        assert(strstr(d->outbuf, "Room.Visibility {\"visible\":false}"));
        assert(!strstr(d->outbuf, "\"camp\""));
        REMOVE_BIT(ch->affected_by, AFF_SLEEP | AFF_MEDITATE);
        puts("PASS natural sleep, meditation, magical sleep and no location in the rest packet");
        ch->position = POS_STANDING;
        gmcp_update();
        assert(!strcmp(v[GMCP_ROOM_VISIBILITY], "visible"));
        assert(!strstr(v[GMCP_ROOM_ARRIVAL], "walk"));
        exploration_move(ch, room(3700), TRIP_TELEPORT, -1);
        gmcp_update();
        move_char(ch, DIR_DOWN);
        gmcp_update();
        assert(strstr(v[GMCP_ROOM_ARRIVAL], "walk"));
        assert(strstr(v[GMCP_ROOM_ARRIVAL], "\"from\":3700"));
        assert(strstr(v[GMCP_ROOM_ARRIVAL], "\"direction\":\"d\""));
        descriptor_list = NULL;
        puts("PASS starter doors, changing locks, portal, external exit, sleep and wake");
}

static void movement_causes(void)
{
        static const struct { TRAVEL_REASON reason; const char *cause; } cases[] = {
                { TRIP_WALK, "walk" }, { TRIP_FOLLOW, "follow" }, { TRIP_PUSH, "push" },
                { TRIP_FLEE, "flee" }, { TRIP_FALL, "fall" }, { TRIP_CLIMB, "climb" }
        };
        CHAR_DATA *ch = player("Fenel", 6, 3700);
        DESCRIPTOR_DATA *d = descriptor_list = ch->desc;
        d->pProtocol->bGMCP = TRUE;
        d->pProtocol->bGMCPSupport[GMCP_SUPPORT_ROOM] = 1;
        char **v = d->pProtocol->GMCPVariable;
        gmcp_update();
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        {
                char expected[128];
                exploration_move(ch, room(3701), cases[i].reason, DIR_DOWN);
                gmcp_update();
                snprintf(expected, sizeof expected,
                         "\"from\":3700,\"direction\":\"d\",\"kind\":\"%s\",\"cause\":\"%s\"",
                         cases[i].reason == TRIP_CLIMB ? "climb" : "walk", cases[i].cause);
                assert(!strcmp(v[GMCP_ROOM_ARRIVAL], expected));
                assert(!d->pProtocol->GMCPArrivalCause);
                exploration_move(ch, room(3700), TRIP_TELEPORT, -1);
                gmcp_update();
                assert(!strstr(v[GMCP_ROOM_ARRIVAL], "cause"));
        }
        exploration_move(ch, room(3701), TRIP_PUSH, DIR_DOWN);
        GMCPSetArrival(d, 3701, 3702, -1, "portal");
        exploration_move(ch, room(3702), TRIP_PORTAL, -1);
        gmcp_update();
        assert(!strstr(v[GMCP_ROOM_ARRIVAL], "cause"));
        exploration_move(ch, room(3703), TRIP_WALK, DIR_DOWN);
        ch->position = POS_SLEEPING;
        gmcp_update();
        assert(!*v[GMCP_ROOM_ARRIVAL] && !d->pProtocol->GMCPArrivalCause);
        ch->position = POS_STANDING;
        gmcp_update();
        assert(!strstr(v[GMCP_ROOM_ARRIVAL], "cause"));
        descriptor_list = NULL;
        puts("PASS six directional causes, coalesced transfer, hidden movement and wake");
}

static void check_detail(CHAR_DATA *ch, DO_FUN *command, char *arg, const char *detail)
{
        char expected[128];
        DESCRIPTOR_DATA *d = ch->desc;
        d->outtop = 0;
        command(ch, arg);
        d->outbuf[d->outtop] = '\0';
        snprintf(expected, sizeof expected, "\"detail\":\"%s\"", detail);
        assert(strstr(d->outbuf, "Char.Inspection") && strstr(d->outbuf, expected));
        if (*detail)
                assert(strstr(d->outbuf, "Shared text."));
}

static void mount_labels(void)
{
        CHAR_DATA *viewer = player("Sorrel", 20, 3001);
        CHAR_DATA *other = player("Aster", 20, 3001);
        DESCRIPTOR_DATA *d = viewer->desc;

        SET_BIT(other->act, PLR_TARGETMODE);
        for (int i = 0; i < 2; i++)
        {
                other->position = i ? POS_STANDING : POS_SLEEPING;
                d->outtop = 0;
                do_look(viewer, "");
                assert(strstr(d->outbuf, "Aster"));
                assert(!strstr(d->outbuf, "<Mount>"));
                assert(IS_TARGET_MODE(other));
        }

        CHAR_DATA *horse = create_mobile(get_mob_index(MOB_VNUM_HORSE));
        assert(IS_SET(horse->act, ACT_MOUNTABLE));
        char_to_room(horse, viewer->in_room);
        d->outtop = 0;
        do_look(viewer, "");
        assert(strstr(d->outbuf, "<Mount>"));

        other->mount = horse;
        horse->rider = other;
        d->outtop = 0;
        do_look(viewer, "");
        assert(strstr(d->outbuf, "<Mounted by Aster>"));
        assert(!strstr(d->outbuf, "<Mount>"));
        puts("PASS target mode on sleeping and standing players, free and ridden mounts");
}

static void sunflower(void)
{
        CHAR_DATA *ch = player("Zinnia", 90, 11315);
        ROOM_INDEX_DATA *stalk = room(11404);
        ROOM_INDEX_DATA *top = room(11405);
        assert(IS_SET(stalk->room_flags, ROOM_SOLITARY));
        assert(IS_SET(top->room_flags, ROOM_NO_RECALL));
        assert(exit_view(ch, ch->in_room, DIR_UP) == WAY_HIDDEN);
        ch->pcdata->learned[gsn_climb] = 100;
        move_char(ch, DIR_UP);
        assert(ch->in_room == room(11315));
        do_climb(ch, "sunflower");
        assert(ch->in_room == stalk && linked(ch, 11315, DIR_UP));
        assert(stalk->sector_type != SECT_AIR);

        CHAR_DATA *other = player("Briar", 90, 11315);
        other->pcdata->learned[gsn_climb] = 100;
        do_climb(other, "up");
        assert(other->in_room == room(11315) && !known(other, 11404));
        SET_BIT(other->affected_by, AFF_FLYING);
        move_char(other, DIR_UP);
        assert(other->in_room == room(11315) && !known(other, 11404));

        do_climb(ch, "up");
        assert(ch->in_room == top && linked(ch, 11404, DIR_UP));
        move_char(other, DIR_UP);
        assert(other->in_room == stalk);
        move_char(other, DIR_UP);
        assert(other->in_room == top);
        REMOVE_BIT(other->affected_by, AFF_FLYING);
        for (int i = 0; i < 2; ++i)
        {
                CHAR_DATA *visitor = i ? ch : other;
                visitor->pcdata->learned[gsn_climb] = 0;
                move_char(visitor, DIR_DOWN);
                assert(visitor->in_room == stalk);
                move_char(visitor, DIR_DOWN);
                assert(visitor->in_room == room(11315));
        }
        puts("PASS hidden sunflower, climbing, flight, solitary room and descent after flight ends");
}

static void inspection_details(void)
{
        CHAR_DATA *ch = player("Senna", 50, 3007);
        OBJ_DATA *obj = create_object(get_obj_index(29010), 50, "common", CREATED_NO_RANDOMISER);
        char text[] = "Shared text.";
        EXTRA_DESCR_DATA b = {.keyword = "buckle clasp", .description = text};
        EXTRA_DESCR_DATA a = {.next = &b, .keyword = "strap", .description = text};
        EXTRA_DESCR_DATA c = {.keyword = "strings wires", .description = text};
        EXTRA_DESCR_DATA *old_room = ch->in_room->extra_descr;
        EXTRA_DESCR_DATA *old_index = obj->pIndexData->extra_descr;

        ch->desc->pProtocol->bGMCP = TRUE;
        ch->in_room->extra_descr = &a;
        check_detail(ch, do_look, "clasp", "buckle");
        ch->in_room->extra_descr = old_room;

        /* An instance and its prototype can share text too. */
        obj->extra_descr = &a;
        obj->pIndexData->extra_descr = &c;
        obj_to_char(obj, ch);
        check_detail(ch, do_look, "clasp", "buckle");
        check_detail(ch, do_examine, "wires", "strings");
        check_detail(ch, do_examine, "lute", "");
        obj_from_char(obj);
        obj_to_room(obj, ch->in_room);
        check_detail(ch, do_look, "wires", "strings");
        check_detail(ch, do_examine, "clasp", "buckle");
        obj_from_room(obj);
        obj_to_charvault(obj, ch);
        check_detail(ch, do_inspect, "clasp", "buckle");
        check_detail(ch, do_inspect, "wires", "strings");
        check_detail(ch, do_inspect, "lute", "");
        obj->extra_descr = NULL;
        obj->pIndexData->extra_descr = old_index;
        puts("PASS shared room and item text, aliases, inventory, floor and vault inspection");
}

int main(int argc, char **argv)
{
        assert(argc == 2);
        setbuf(stdout, NULL);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        /* Loader tests exercise the supplied drawings independently of publication. */
        extern AREA_DATA *area_first;
        for (AREA_DATA *a = area_first; a; a = a->next)
                a->layout = a->installed;
        weather_info.sunlight = SUN_LIGHT;
        visibility();
        movement_causes();
        climb_falls();
        returns();
        if (!strcmp(argv[1], "none"))
        {
                CHAR_DATA *ch = player("Ada", 20, 3700);
                move_char(ch, DIR_DOWN);
                assert(ch->in_room == room(3701) && linked(ch, 3700, DIR_DOWN) && known(ch, 3701) == SEEN);
                puts("PASS no layouts, ordinary movement and permanent exploration");
                return 0;
        }
        paths();
        sight();
        transport();
        staff();
        travel_commands();
        falling();
        if (!strcmp(argv[1], "full"))
        {
                full_world();
                tower_greeting();
                stone_urchins();
                deaths();
                inspection_details();
                sunflower();
                mount_labels();
        }
        return 0;
}
