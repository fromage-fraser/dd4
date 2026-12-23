/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku Mud improvments copyright (C) 1992, 1993 by Michael          *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  In order to use any part of this Merc Diku Mud, you must comply with   *
 *  both the original Diku license in 'license.doc' as well the Merc       *
 *  license in 'license.txt'.  In particular, you may not remove either of *
 *  these copyright notices.                                               *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefitting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

/***************************************************************************
 *  The MOBprograms have been contributed by N'Atas-ha.  Any support for   *
 *  these routines should not be expected from Merc Industries.  However,  *
 *  under no circumstances should the blame for bugs, etc be placed on     *
 *  Merc Industries.  They are not guaranteed to work on all systems due   *
 *  to their frequent use of strxxx functions.  They are also not the most *
 *  efficient way to perform their tasks, but hopefully should be in the   *
 *  easiest possible way to install and begin using. Documentation for     *
 *  such installation can be found in INSTALL.  Enjoy........    N'Atas-Ha *
 ***************************************************************************/

#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "merc.h"
#include "exploration.h"

/*
 * Local functions.
 */

char *                  mprog_type_to_name      args( ( int type ) );

/* This routine transfers between alpha and numeric forms of the
 *  mob_prog bitvector types. It allows the words to show up in mpstat to
 *  make it just a hair bit easier to see what a mob should be doing.
 */

char *mprog_type_to_name( int type )
{
    switch ( type )
    {
    case IN_FILE_PROG:          return "in_file_prog";
    case ACT_PROG:              return "act_prog";
    case SPEECH_PROG:           return "speech_prog";
    case RAND_PROG:             return "rand_prog";
    case FIGHT_PROG:            return "fight_prog";
    case HITPRCNT_PROG:         return "hitprcnt_prog";
    case DEATH_PROG:            return "death_prog";
    case ENTRY_PROG:            return "entry_prog";
    case GREET_PROG:            return "greet_prog";
    case ALL_GREET_PROG:        return "all_greet_prog";
    case GIVE_PROG:             return "give_prog";
    case BRIBE_PROG:            return "bribe_prog";
    case MOVE_PROG:             return "move_prog";
    case CONTACT_PROG:          return "contact_prog";
    default:                    return "ERROR_PROG";
    }
}

/* A trivial rehack of do_mstat.  This doesn't show all the data, but just
 * enough to identify the mob and give its basic condition.  It does however,
 * show the MOBprograms which are set.
 */

void do_mpstat( CHAR_DATA *ch, char *argument )
{
    char        buf[ MAX_STRING_LENGTH ];
    char        arg[ MAX_INPUT_LENGTH  ];
    MPROG_DATA *mprg;
    CHAR_DATA  *victim;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    one_argument( argument, arg );

    if ( arg[0] == '\0' )
    {
        send_to_char( "MobProg stat whom?\n\r", ch );
        return;
    }

    if ( ( victim = get_char_world( ch, arg ) ) == NULL )
    {
        send_to_char( "They aren't here.\n\r", ch );
        return;
    }

    if ( !IS_NPC( victim ) )
    {
        send_to_char( "Only Mobiles can have Programs!\n\r", ch);
        return;
    }

    if ( !( victim->pIndexData->progtypes ) )
    {
        send_to_char( "That Mobile has no Programs set.\n\r", ch);
        return;
    }

    sprintf( buf, "Name: %s.  Vnum: %d.\n\r",
        victim->name, victim->pIndexData->vnum );
    send_to_char( buf, ch );

    sprintf( buf, "Short description: %s.\n\rLong  description: %s",
            victim->short_descr,
            victim->long_descr[0] != '\0' ?
            victim->long_descr : "(none).\n\r" );
    send_to_char( buf, ch );

    sprintf( buf, "Hp: %d/%d.  Mana: %d/%d.  Move: %d/%d. \n\r",
        victim->hit,         effective_max_hit(victim),
        victim->mana,        effective_max_mana(victim),
        victim->move,        victim->max_move );
    send_to_char( buf, ch );

    sprintf( buf,
        "Lv: %d.  Class: %d.  Align: %d.  AC: %d.  Gold: %d.  Exp: %d.\n\r",
        victim->level,       victim->class,        victim->alignment,
        GET_AC( victim ),    victim->gold,         victim->exp );
    send_to_char( buf, ch );

    for ( mprg = victim->pIndexData->mobprogs; mprg != NULL;
         mprg = mprg->next )
    {
      sprintf( buf, ">%s %s\n\r%s\n\r",
              mprog_type_to_name( mprg->type ),
              mprg->arglist,
              mprg->comlist );
      send_to_char( buf, ch );
    }

    return;

}

/* prints the argument to all the rooms around the mobile */

void do_mpasound( CHAR_DATA *ch, char *argument )
{

  ROOM_INDEX_DATA *was_in_room;
  int              door;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    if ( argument[0] == '\0' )
    {
        bug( "Mpasound - No argument: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    was_in_room = ch->in_room;
    for ( door = 0; door <= 5; door++ )
    {
      EXIT_DATA       *pexit;

      if ( ( pexit = was_in_room->exit[door] ) != NULL
          &&   pexit->to_room != NULL
          &&   pexit->to_room != was_in_room )
      {
        ch->in_room = pexit->to_room;
        MOBtrigger  = FALSE;
        act( argument, ch, NULL, NULL, TO_ROOM );
      }
    }

  ch->in_room = was_in_room;
  return;

}

/* lets the mobile kill any player or mobile without murder*/

void do_mpkill( CHAR_DATA *ch, char *argument )
{
    char      arg[ MAX_INPUT_LENGTH ];
    CHAR_DATA *victim;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    one_argument( argument, arg );

    if ( arg[0] == '\0' )
    {
        bug( "MpKill - no argument: vnum %d.",
                ch->pIndexData->vnum );
        return;
    }

    if ( ( victim = get_char_room( ch, arg ) ) == NULL )
    {
        bug( "MpKill - Victim not in room: vnum %d.",
            ch->pIndexData->vnum );
        return;
    }

    if ( victim == ch )
    {
        bug( "MpKill - Bad victim to attack: vnum %d.",
            ch->pIndexData->vnum );
        return;
    }

    if ( IS_AFFECTED( ch, AFF_CHARM ) && ch->master == victim )
    {
        bug( "MpKill - Charmed mob attacking master: vnum %d.",
            ch->pIndexData->vnum );
        return;
    }

    if ( ch->position == POS_FIGHTING )
    {
        bug( "MpKill - Already fighting: vnum %d",
            ch->pIndexData->vnum );
        return;
    }

    if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
        return;

    multi_hit( ch, victim, TYPE_UNDEFINED );
    return;
}


/* lets the mobile destroy an object in its inventory
   it can also destroy a worn object and it can destroy
   items using all.xxxxx or just plain all of them */

void do_mpjunk( CHAR_DATA *ch, char *argument )
{
    char      arg[ MAX_INPUT_LENGTH ];
    OBJ_DATA *obj;
    OBJ_DATA *obj_next;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    one_argument( argument, arg );

    if ( arg[0] == '\0')
    {
        bug( "Mpjunk - No argument: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    if ( str_cmp( arg, "all" ) && str_prefix( "all.", arg ) )
    {
      if ( ( obj = get_obj_wear( ch, arg ) ) != NULL )
      {
        unequip_char( ch, obj );
        extract_obj( obj );
        return;
      }
      if ( ( obj = get_obj_carry( ch, arg ) ) == NULL )
        return;
      extract_obj( obj );
    }
    else
      for ( obj = ch->carrying; obj != NULL; obj = obj_next )
      {
        obj_next = obj->next_content;
        if ( arg[3] == '\0' || is_name( &arg[4], obj->name ) )
        {
          if ( obj->wear_loc != WEAR_NONE)
            unequip_char( ch, obj );
          extract_obj( obj );
        }
      }

    return;

}



/* prints the message to everyone in the room other than the mob and victim */

void do_mpechoaround( CHAR_DATA *ch, char *argument )
{
  char       arg[ MAX_INPUT_LENGTH ];
  CHAR_DATA *victim;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
       send_to_char( "Huh?\n\r", ch );
       return;
    }

    argument = one_argument( argument, arg );

    if ( arg[0] == '\0' )
    {
       bug( "Mpechoaround - No argument:  vnum %d.", ch->pIndexData->vnum );
       return;
    }

    if ( !( victim=get_char_room( ch, arg ) ) )
    {
        bug( "Mpechoaround - victim does not exist: vnum %d.",
            ch->pIndexData->vnum );
        return;
    }

    act( argument, ch, NULL, victim, TO_NOTVICT );
    return;
}

/* prints the message to only the victim */

void do_mpechoat( CHAR_DATA *ch, char *argument )
{
  char       arg[ MAX_INPUT_LENGTH ];
  CHAR_DATA *victim;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
       send_to_char( "Huh?\n\r", ch );
       return;
    }

    argument = one_argument( argument, arg );

    if ( arg[0] == '\0' || argument[0] == '\0' )
    {
       bug( "Mpechoat - No argument:  vnum %d.",
           ch->pIndexData->vnum );
       return;
    }

    if ( !( victim = get_char_room( ch, arg ) ) )
    {
        bug( "Mpechoat - victim does not exist: vnum %d.",
            ch->pIndexData->vnum );
        return;
    }

    act( argument, ch, NULL, victim, TO_VICT );
    return;
}

/* prints the message to the room at large */

void do_mpecho( CHAR_DATA *ch, char *argument )
{
        char buf[MAX_STRING_LENGTH];
        char *buf2;

        if ( !IS_NPC(ch) || ch->desc != NULL )
        {
                send_to_char( "Huh?\n\r", ch );
                return;
        }

        if ( argument[0] == '\0' )
        {
                bug( "Mpecho - called w/o argument: vnum %d.",
                    ch->pIndexData->vnum );
                return;
        }

        buf2 = one_argument(argument, buf);
        if (!str_cmp("CHAT", buf))
                do_chat(ch, buf2);
        else
                act( argument, ch, NULL, NULL, TO_ROOM );

        return;
}


/* lets the mobile load an item or mobile.  All items
are loaded into inventory.  you can specify a level with
the load object portion as well. */

void do_mpmload( CHAR_DATA *ch, char *argument )
{
    char            arg[ MAX_INPUT_LENGTH ];
    MOB_INDEX_DATA *pMobIndex;
    CHAR_DATA      *victim;

    if (!ch || ch->deleted || !ch->in_room)
        return;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    if (IS_AFFECTED(ch,AFF_CHARM) ){
        return;
    }


    one_argument( argument, arg );

    if ( arg[0] == '\0' || !is_number(arg) )
    {
        bug( "Mpmload - Bad vnum as arg: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    if ( ( pMobIndex = get_mob_index( atoi( arg ) ) ) == NULL )
    {
        bug( "Mpmload - Bad mob vnum: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    if (!undead_can_spawn_in_room(pMobIndex, ch->in_room))
    {
        bug("Mpmload - Room bars undead mobile %d.", pMobIndex->vnum);
        return;
    }

    victim = create_mobile( pMobIndex );
    char_to_room( victim, ch->in_room );
    return;
}

void do_mpoload( CHAR_DATA *ch, char *argument )
{
    char arg1[ MAX_INPUT_LENGTH ];
    char arg2[ MAX_INPUT_LENGTH ];
    OBJ_INDEX_DATA *pObjIndex;
    OBJ_DATA       *obj;
    int             level;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    if (IS_AFFECTED(ch,AFF_CHARM) ){
        return;
    }


    argument = one_argument( argument, arg1 );
    argument = one_argument( argument, arg2 );

    if ( arg1[0] == '\0' || !is_number( arg1 ) )
    {
        bug( "Mpoload - Bad syntax: vnum %d.",
            ch->pIndexData->vnum );
        return;
    }

    if ( arg2[0] == '\0' )
    {
        level = get_trust( ch );
    }
    else
    {
        /*
         * New feature from Alander.
         */
        if ( !is_number( arg2 ) )
        {
            bug( "Mpoload - Bad syntax: vnum %d.", ch->pIndexData->vnum );
            return;
        }
        level = atoi( arg2 );
        /* Removed trust check, mobs can load whatever level items they like -- Owl 27/8/22 */
        if ( level < 0 )
        {
            bug( "Mpoload - Bad level: vnum %d.", ch->pIndexData->vnum );
            return;
        }
    }

    if ( ( pObjIndex = get_obj_index( atoi( arg1 ) ) ) == NULL )
    {
        bug( "Mpoload - Bad vnum arg: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    obj = create_object( pObjIndex, level, "common", CREATED_NO_RANDOMISER );

    /* Fail silently if object creation failed or dummy returned */

    if ( obj == NULL || obj->deleted == TRUE )
    {
        return;
    }

    if (IS_SET(obj->wear_flags, ITEM_TAKE) )
    {
        obj_to_char( obj, ch );
    }
    else
    {
        obj_to_room( obj, ch->in_room );
    }

    return;
}

/* lets the mobile purge all objects and other NPCs in the room,
   or purge a specified object or mob in the room.  It can purge
   itself, but this had best be the last command in the MOBprogram
   otherwise ugly stuff will happen */

void do_mppurge( CHAR_DATA *ch, char *argument )
{
    char       arg[ MAX_INPUT_LENGTH ];
    CHAR_DATA *victim;
    OBJ_DATA  *obj;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    one_argument( argument, arg );

    if ( arg[0] == '\0' )
    {
        /* 'purge' */
        CHAR_DATA *vnext;
        OBJ_DATA  *obj_next;

        for ( victim = ch->in_room->people; victim != NULL; victim = vnext )
        {
          vnext = victim->next_in_room;
          if ( IS_NPC( victim ) && victim != ch )
            extract_char( victim, TRUE );
        }

        for ( obj = ch->in_room->contents; obj != NULL; obj = obj_next )
        {
          obj_next = obj->next_content;
          extract_obj( obj );
        }

        return;
    }

    if ( !( victim = get_char_room( ch, arg ) ) )
    {
        if ( ( obj = get_obj_here( ch, arg ) ) )
        {
            extract_obj( obj );
        }
        else
        {
            bug( "Mppurge - Bad argument: vnum %d.", ch->pIndexData->vnum );
        }
        return;
    }

    if ( !IS_NPC( victim ) )
    {
        bug( "Mppurge - Purging a PC: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    extract_char( victim, TRUE );
    return;
}


/*
 * Build a travel plan before moving anyone or ending combat.
 */
typedef struct mptravel_entry MPTRAVEL_ENTRY;

struct mptravel_entry
{
        CHAR_DATA *character;
        MPTRAVEL_ENTRY *next;
};

static void mptravel_free_plan(MPTRAVEL_ENTRY *plan)
{
        MPTRAVEL_ENTRY *next;

        while (plan)
        {
                next = plan->next;
                free_mem(plan, sizeof(*plan));
                plan = next;
        }
}

static bool mptravel_add_traveller(MPTRAVEL_ENTRY **plan,
                                     CHAR_DATA *traveller)
{
        MPTRAVEL_ENTRY *entry;
        MPTRAVEL_ENTRY *last = NULL;

        for (entry = *plan; entry; entry = entry->next)
        {
                if (entry->character == traveller)
                        return TRUE;
                last = entry;
        }

        entry = alloc_mem(sizeof(*entry));
        if (!entry)
                return FALSE;

        entry->character = traveller;
        entry->next = NULL;

        if (last)
                last->next = entry;
        else
                *plan = entry;

        return TRUE;
}

/*
 * Make sure this traveller is here and incoming riding links agree.
 */
static bool mptravel_links_match(CHAR_DATA *traveller,
                                  ROOM_INDEX_DATA *source)
{
        CHAR_DATA *rch;
        bool found = FALSE;

        for (rch = source->people; rch; rch = rch->next_in_room)
        {
                if (rch->deleted)
                        continue;

                if (rch == traveller)
                        found = TRUE;

                if ((rch->mount == traveller && traveller->rider != rch)
                ||  (rch->rider == traveller && traveller->mount != rch))
                        return FALSE;
        }

        return found;
}

/*
 * A mount brings its rider too. Check the pair before adding either.
 */
static bool mptravel_collect_pair(MPTRAVEL_ENTRY **plan,
                                     CHAR_DATA *traveller,
                                     ROOM_INDEX_DATA *source,
                                     ROOM_INDEX_DATA *location)
{
        CHAR_DATA *rider;

        if (!traveller || traveller->deleted || traveller->in_room != source)
                return FALSE;

        rider = traveller;
        if (traveller->rider)
        {
                for (rider = source->people; rider; rider = rider->next_in_room)
                {
                        if (rider == traveller->rider)
                                break;
                }

                if (!rider || rider->deleted || rider->mount != traveller)
                        return FALSE;
        }

        if (rider->in_room != source || !mounted_travel_ready(rider))
                return FALSE;

        /* A mount cannot also be riding another mount. */
        if (rider->mount && rider->mount->mount)
                return FALSE;

        /* A missing back-link must not make a mounted character look alone. */
        if (!mptravel_links_match(rider, source)
        ||  (rider->mount && !mptravel_links_match(rider->mount, source)))
                return FALSE;

        /* Refreshing the current room is not a new entry. */
        if (location != source
        &&  (!undead_can_travel_to_room(rider, location)
             || (rider->mount && IS_SET(location->room_flags, ROOM_NO_MOUNT))))
                return FALSE;

        if (!mptravel_add_traveller(plan, rider))
                return FALSE;

        return !rider->mount
            || mptravel_add_traveller(plan, rider->mount);
}

/* Move the mobile and its riding partner after checking the whole pair. */

void do_mpgoto( CHAR_DATA *ch, char *argument )
{
    char             arg[ MAX_INPUT_LENGTH ];
    ROOM_INDEX_DATA *location;
    MPTRAVEL_ENTRY  *plan = NULL;
    MPTRAVEL_ENTRY  *entry;
    CHAR_DATA       *traveller;

    if (!ch || ch->deleted || !ch->in_room)
        return;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    if (IS_AFFECTED(ch, AFF_CHARM))
        return;

    one_argument( argument, arg );
    if ( arg[0] == '\0' )
    {
        bug( "Mpgoto - No argument: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    if ( ( location = find_location( ch, arg ) ) == NULL )
    {
        bug( "Mpgoto - No such location: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    /* A refused trip leaves the pair and their combat alone. */
    if (!mptravel_collect_pair(&plan, ch, ch->in_room, location))
    {
        mptravel_free_plan(plan);
        bug("Mpgoto - Mobile or riding partner cannot enter: vnum %d.",
            ch->pIndexData->vnum);
        return;
    }

    for (entry = plan; entry; entry = entry->next)
    {
        traveller = entry->character;
        stop_fighting(traveller, TRUE);

        GMCPSetArrival(traveller->desc,
                       traveller->in_room->vnum,
                       location->vnum,
                       -1,
                       "forced");

        exploration_move(traveller, location, TRIP_SCRIPT, -1);
    }

    mptravel_free_plan(plan);
    return;
}

/* Let the mobile run a command elsewhere, then bring it back. */

void do_mpat( CHAR_DATA *ch, char *argument )
{
    char             arg[ MAX_INPUT_LENGTH ];
    ROOM_INDEX_DATA *location;
    ROOM_INDEX_DATA *original;
    CHAR_DATA       *wch;

    if (!ch || ch->deleted || !ch->in_room)
        return;

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    argument = one_argument( argument, arg );

    if ( arg[0] == '\0' || argument[0] == '\0' )
    {
        bug( "Mpat - Bad argument: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    if ( ( location = find_location( ch, arg ) ) == NULL )
    {
        bug( "Mpat - No such location: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    original = ch->in_room;

    /* Only the mobile visits; its rider or mount stays behind. */
    if (location != original && !undead_can_enter_room(ch, location))
    {
        bug("Mpat - Room bars undead mobile: vnum %d.",
            ch->pIndexData->vnum);
        return;
    }

    char_from_room( ch );
    char_to_room( ch, location );
    interpret( ch, argument );

    /* The command may have removed the mobile, so find it again first. */
    for ( wch = char_list; wch != NULL; wch = wch->next )
    {
        if ( wch == ch && !wch->deleted && wch->in_room )
        {
            char_from_room( ch );
            /* Returning to the starting room is not a new entry. */
            char_to_room( ch, original );
            break;
        }
    }

    return;
}

/*
 * lets the mobile transfer people.  the 'all' argument transfers
 * everyone in the current room to the specified location
 *
 * Extended by Gezhp
 *
 * mptransfer $n [location]          mount taken also, as below
 * mptransfer all [location]         all in room
 * mptransfer $n group [location]    all in group
 */

void do_mptransfer (CHAR_DATA *ch, char *argument)
{
        char arg1[ MAX_INPUT_LENGTH ];
        char arg2[ MAX_INPUT_LENGTH ];
        char arg3[ MAX_INPUT_LENGTH ];
        ROOM_INDEX_DATA *location;
        CHAR_DATA *victim, *vch;
        ROOM_INDEX_DATA *source;
        MPTRAVEL_ENTRY *plan = NULL;
        MPTRAVEL_ENTRY *entry;
        bool all = FALSE, group = FALSE;
        char buf [MAX_STRING_LENGTH];

        if (!ch || ch->deleted || !ch->in_room)
                return;

        if (!IS_NPC(ch) || ch->desc != NULL )
        {
                send_to_char( "Huh?\n\r", ch );
                return;
        }

        if (IS_AFFECTED(ch, AFF_CHARM))
                return;

        argument = one_argument( argument, arg1 );
        argument = one_argument( argument, arg2 );
        argument = one_argument( argument, arg3 );

        if ( arg1[0] == '\0' )
        {
                bug( "Mptransfer - Bad syntax: vnum %d.", ch->pIndexData->vnum );
                return;
        }

        if (!str_cmp(arg1, "all"))
                all = TRUE;

        else if (!str_cmp(arg2, "group"))
        {
                group = TRUE;
                strcpy(arg2, arg3);
        }

        sprintf(buf, "mptransfer: vnum=%d all=%s group=%s target=%s loc=%s",
                ch->pIndexData->vnum,
                all ? "yes" : "no",
                group ? "yes" : "no",
                arg1,
                arg2);
        log_string(buf);

        /*
         * Thanks to Grodyn for the optional location parameter.
         */
        if (arg2[0] == '\0')
                location = ch->in_room;
        else
        {
                if (!(location = find_location(ch, arg2)))
                {
                        bug( "Mptransfer - No such location: vnum %d.",
                            ch->pIndexData->vnum );
                        return;
                }

                if (room_is_private(location))
                {
                        bug( "Mptransfer - Private room: vnum %d.",
                            ch->pIndexData->vnum );
                        return;
                }
        }

        if (all)
                victim = ch;
        else
        {
                if (!(victim = get_char_world(ch, arg1)))
                {
                        bug( "Mptransfer - No such person: vnum %d.",
                            ch->pIndexData->vnum );
                        return;
                }

                if (!victim->in_room)
                {
                        bug( "Mptransfer - Victim in Limbo: vnum %d.",
                            ch->pIndexData->vnum );
                        return;
                }
        }

        source = victim->in_room;

        /* Finish selecting and checking everyone before the first move. */
        for (vch = source->people; vch; vch = vch->next_in_room)
        {
                if (vch->deleted)
                        continue;

                if (all
                    || vch == victim
                    || vch == victim->mount
                    || (group
                        && (is_same_group(vch, victim)
                            || is_group_members_mount(vch, victim))))
                {
                        if (!mptravel_collect_pair(&plan, vch, source, location))
                        {
                                mptravel_free_plan(plan);
                                bug("Mptransfer - Traveller or mount cannot enter: vnum %d.",
                                    ch->pIndexData->vnum);
                                return;
                        }
                }
        }

        if (!plan)
        {
                bug("Mptransfer - No travellers found: vnum %d.",
                    ch->pIndexData->vnum);
                return;
        }

        for (entry = plan; entry; entry = entry->next)
        {
                vch = entry->character;
                stop_fighting(vch, TRUE);

                GMCPSetArrival(vch->desc,
                               vch->in_room->vnum,
                               location->vnum,
                               -1,
                               "forced");

                exploration_move(vch, location, TRIP_SCRIPT, -1);
        }

        mptravel_free_plan(plan);
}


/* lets the mobile force someone to do something.  must be mortal level
   and the all argument only affects those in the room with the mobile */

void do_mpforce( CHAR_DATA *ch, char *argument )
{
    char arg[ MAX_INPUT_LENGTH ];

    if ( !IS_NPC( ch ) || ch->desc != NULL )
    {
        send_to_char( "Huh?\n\r", ch );
        return;
    }

    if (IS_AFFECTED(ch,AFF_CHARM) ){
        return;
    }


    argument = one_argument( argument, arg );

    if ( arg[0] == '\0' || argument[0] == '\0' )
    {
        bug( "Mpforce - Bad syntax: vnum %d.", ch->pIndexData->vnum );
        return;
    }

    if ( !str_cmp( arg, "all" ) )
    {
        CHAR_DATA *vch;
        CHAR_DATA *vch_next;

        for ( vch = char_list; vch != NULL; vch = vch_next )
        {
            vch_next = vch->next;

            if ( vch->in_room == ch->in_room
                && get_trust( vch ) < get_trust( ch )
                && can_see( ch, vch ) )
            {
                interpret( vch, argument );
            }
        }
    }
    else
    {
        CHAR_DATA *victim;

        if ( ( victim = get_char_room( ch, arg ) ) == NULL )
        {
            bug( "Mpforce - No such victim: vnum %d.",
                ch->pIndexData->vnum );
            return;
        }

        if ( victim == ch )
        {
            bug( "Mpforce - Forcing oneself: vnum %d.",
                ch->pIndexData->vnum );
            return;
        }

        interpret( victim, argument );
    }

    return;
}

void do_mppeace( CHAR_DATA *ch, char *argument )
{
        CHAR_DATA *gch;

        if ( !IS_NPC( ch ) || ch->desc != NULL )
                return;

        for ( gch = ch->in_room->people; gch; gch = gch->next_in_room  )
        {
                if ( gch->fighting )
                        stop_fighting( gch, TRUE );
        }

        send_to_char( "Ok.\n\r", ch );
        return;

}

void do_mpotimer( CHAR_DATA *ch, char *argument )
{
        OBJ_DATA *obj;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        int value;

        if ( !IS_NPC(ch) || ch->desc != NULL )
                return;

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if ( arg1[0] == '\0'
        ||   arg2[0] == '\0'
        ||  !is_number(arg2) )
        {
                bug("Mob: %d bad mpotimer syntax",
                    ch->pIndexData->vnum);
                return;
        }

        value = atoi(arg2);

        if ( value < 0 )
        {
                bug("Mob: %d negative mpotimer value",
                    ch->pIndexData->vnum);
                return;
        }

        for ( obj = ch->carrying; obj; obj = obj->next_content )
        {
                if ( !obj->deleted && is_name(arg1, obj->name) )
                        break;
        }

        if ( !obj && ch->in_room )
        {
                for ( obj = ch->in_room->contents;
                      obj;
                      obj = obj->next_content )
                {
                        if ( !obj->deleted && is_name(arg1, obj->name) )
                                break;
                }
        }

        if ( !obj )
                return;

        obj->timer = value;
        obj->timermax = value;
}

void do_mpcost(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        char arg3[MAX_INPUT_LENGTH];
        int value;

        if (!IS_NPC(ch) || ch->desc != NULL)
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);
        one_argument(argument, arg3);

        if (arg1[0] == '\0'
        ||  str_cmp(arg2, "cost")
        ||  !is_number(arg3))
        {
                bug("Mpcost - syntax: mpcost <object> cost <value>: vnum %d.",
                    ch->pIndexData->vnum);
                return;
        }

        value = atoi(arg3);

        if (value < 0)
        {
                bug("Mpcost - negative cost: vnum %d.",
                    ch->pIndexData->vnum);
                return;
        }

        if (!(obj = get_obj_here(ch, arg1)))
        {
                bug("Mpcost - object not found: vnum %d.",
                    ch->pIndexData->vnum);
                return;
        }

        obj->cost = value;
}
