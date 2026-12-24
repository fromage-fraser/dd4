/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku Mud improvments copyright (C) 1992, 1993 by Michael          *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  Envy Diku Mud improvements copyright (C) 1994 by Michael Quan, David   *
 *  Love, Guilherme 'Willie' Arnold, and Mitchell Tse.                     *
 *                                                                         *
 *  EnvyMud 2.0 improvements copyright (C) 1995 by Michael Quan and        *
 *  Mitchell Tse.                                                          *
 *                                                                         *
 *  EnvyMud 2.2 improvements copyright (C) 1996, 1997 by Michael Quan.     *
 *                                                                         *
 *  In order to use any part of this Envy Diku Mud, you must comply with   *
 *  the original Diku license in 'license.doc', the Merc license in        *
 *  'license.txt', as well as the Envy license in 'license.nvy'.           *
 *  In particular, you may not remove either of these copyright notices.   *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefitting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

/*
    This code was written by Maniac to support the #GAMES section in the
    Envy2.0 area format... it was discribed in the area.txt but the code
    was not implemented... so i wrote my own... -- Maniac --
    This stuff is (C) 1996 The Maniac from Mythran Mud
    snippets can be found at my snippets page:
    	http://www.hhs.nl/~v942346/snippets/snippets.html
    Well... so much for the legal bullshit... now the code...
    Games: Version 2.0, now has support for cheating and bankrolls
	Written by The Maniac from Mythran Mud
    Radically changed game data structures in memory, OLC code and
    introduced several other enhancements including new style
    bankrolls. Older bankrolls used croupier->gold, and that wasn't
    Thelonius's idea from what i can see. Basically, 95% or so of
    dice game code is finished now, except multiplayer games. I don't
    want to waste time on that now since the interface needs to work
    for all games, including card games, etc. And these are yet to
    be done. -- Zen --
*/

#if defined( macintosh )
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"

#define BET_LIMIT		"5000"
#define GAME_CHEAT		TRUE

/*
 * The following game functions are available.
 */
DECLARE_GAME_FUN( game_u_l_t     );
DECLARE_GAME_FUN( game_high_dice );
DECLARE_GAME_FUN( game_seven     );

/*
 * Game function commands.  Maniac
 */
const	struct	game_type	game_table	[ ]	=
{
    { "game_u_l_t",		    game_u_l_t		},
    { "game_high_dice",		game_high_dice	},
    { "game_seven",		    game_seven		},
    { "",                   0		    	}
};


GAME_FUN *game_lookup( const char *name )
{
    int cmd;

    for ( cmd = 0; *game_table[cmd].game_name; cmd++ )
	if ( !str_cmp( name, game_table[cmd].game_name ) )
            return game_table[cmd].game_fun;

    return 0;
}


char *game_string( GAME_FUN *fun )
{
    int cmd;

    for ( cmd = 0; *game_table[cmd].game_fun; cmd++ )
        if ( fun == game_table[cmd].game_fun )
            return game_table[cmd].game_name;

    return 0;
}


/*
 *  Menu for all game functions.
 *  Thelonius (Monk)  5/94
 *  Modified for use with Maniac's game system by Maniac from Mythran
 *  Radically changed by Zen
 */
static int game_parse_amount(const char *text)
{
        const char *p = text;
        int precision;

        if (!isdigit((unsigned char)*p))
                return 0;
        while (isdigit((unsigned char)*p))
                p++;
        if (!*p)
                return advatoi(text);

        if (*p == 'k' || *p == 'K')
                precision = 3;
        else if (*p == 'm' || *p == 'M')
                precision = 6;
        else
                return 0;

        for (p++; isdigit((unsigned char)*p); p++)
                if (precision-- == 0)
                        return 0;

        return *p == '\0' ? advatoi(text) : 0;
}

void do_bet( CHAR_DATA *ch, char *argument )
{
    CHAR_DATA *	croupier;
    char wager  [ MAX_INPUT_LENGTH  ];
    char denomination[MAX_INPUT_LENGTH];
    char *remaining;
    int64_t value;
    int unit = COIN_GOLD;
    int		amount;
    int		cheat = FALSE;
    GAME_DATA * pGameIndex;

    if ( !CAN_SPEAK( ch )
        || IS_SET( ch->in_room->room_flags, ROOM_CONE_OF_SILENCE ) )
    {
        send_to_char( "Your lips move but no sound comes out.\n\r", ch );
        return;
    }

    /*
     *  The following searches for a valid croupier.  It allows existing
     *  croupier mobs to attempt to gamble with other croupiers, but
     *  will not allow them to gamble with themselves (i.e., switched
     *  imms).  This takes care of ch == croupier in later act()'s
     */
    for( croupier = ch->in_room->people; croupier;
	croupier = croupier->next_in_room )
    {
	if ( croupier->deleted )
	    continue;

	if ( IS_NPC( croupier )
	    && croupier->pIndexData->pGame
            && croupier->pIndexData->pGame->game_fun != 0
	    && CAN_SPEAK( croupier )
	    && croupier != ch )
	    break;
    }

    if ( !croupier )
    {
	send_to_char( "You can't gamble here.\n\r", ch );
	return;
    }

    if ( croupier->fighting )
    {
        act( "$n tells you 'Can't you see I'm busy fighting?'",
            croupier, NULL, ch, TO_VICT );
        ch->reply = croupier;
	return;
    }

    pGameIndex = croupier->pIndexData->pGame;

    argument = one_argument( argument, wager );

    if ( wager[0] == '\0' )
    {
	send_to_char( "How much would you like to bet?\n\r", ch );
	return;
    }

    if (!strcmp(wager, "limit"))
        value = (int64_t)atoi(BET_LIMIT) * COIN_GOLD;
    else
    {
        remaining = one_argument(argument, denomination);
        if (!str_cmp(denomination, "platinum") || !str_cmp(denomination, "plat"))
            unit = COIN_PLAT;
        else if (!str_cmp(denomination, "gold"))
            unit = COIN_GOLD;
        else if (!str_cmp(denomination, "silver"))
            unit = COIN_SILVER;
        else if (!str_cmp(denomination, "copper"))
            unit = COIN_COPPER;

        if (unit != COIN_GOLD || !str_cmp(denomination, "gold"))
            argument = remaining;

        value = (int64_t)game_parse_amount(wager) * unit;
    }

    if (value <= 0)
    {
        send_to_char("You must wager a positive amount of coins.\n\r", ch);
        return;
    }

    if (value > total_coins_char(ch))
    {
        send_to_char("You don't have enough coins for that wager!\n\r", ch);
        return;
    }

    if ( pGameIndex->bankroll <= 0 )
    {
        act( "$n tells you 'The bank is broke! Come play again later.'",
            croupier, NULL, ch, TO_VICT );
        ch->reply = croupier;
	return;
    }

    if ( value > pGameIndex->bankroll )
    {
        act( "$n tells you 'Sorry, The bank doesn't have that much money.'",
            croupier, NULL, ch, TO_VICT );
        ch->reply = croupier;
        return;
    }

    if ( value > (int64_t)atoi(BET_LIMIT) * COIN_GOLD )
    {
	act( "$n tells you 'Sorry, the house limit is $t.'",
	    croupier, BET_LIMIT, ch, TO_VICT );
	ch->reply = croupier;
	return;
    }

    amount = (int)value;
    cheat = pGameIndex->cheat;

    ( *pGameIndex->game_fun ) ( ch, croupier, amount, cheat, argument );
    calc_coin_weight( ch );

    if ( pGameIndex->bankroll <= 0 )
    {
        act( "$n tells you 'You broke the bank!'",
            croupier, NULL, ch, TO_VICT );
        ch->reply = croupier;
	return;
    }

    return;
}

/*
 * The saved wallet and house bankroll must represent every possible outcome
 * before a wager is taken. Keep the existing gold payouts and house odds.
 */
/* Preserve the existing gold denominations of whole-gold payouts. */
static bool game_credit_possible(CHAR_DATA *ch, int amount)
{
        return (int64_t)ch->gold + amount / COIN_GOLD <= INT_MAX
            && (int64_t)ch->silver + amount % COIN_GOLD / COIN_SILVER <= INT_MAX
            && (int64_t)ch->copper + amount % COIN_SILVER <= INT_MAX;
}

static void game_credit(CHAR_DATA *ch, int amount)
{
        ch->gold += amount / COIN_GOLD;
        ch->silver += amount % COIN_GOLD / COIN_SILVER;
        ch->copper += amount % COIN_SILVER;
}

static void game_format_amount(char *buf, int amount)
{
        if (amount % COIN_GOLD)
                sprintf(buf, "%d.%02d", amount / COIN_GOLD, amount % COIN_GOLD);
        else
                sprintf(buf, "%d", amount / COIN_GOLD);
}

static bool game_payment_possible(CHAR_DATA *ch, CHAR_DATA *croupier,
                                  int amount, int multiplier)
{
        CHAR_DATA after_bet = *ch;

        if (croupier->pIndexData->pGame->bankroll + amount
            > (int64_t)INT_MAX * COIN_GOLD)
        {
                send_to_char("The house cannot accept that wager.\n\r", ch);
                return FALSE;
        }

        if (!coins_from_char(amount, &after_bet)
            || !game_credit_possible(&after_bet, amount * multiplier))
        {
                send_to_char("You cannot carry that many coins.\n\r", ch);
                return FALSE;
        }

        return TRUE;
}

/*
 * Upper-Lower-Triple
 * Game idea by Partan
 * Coded by Thelonius
 */
void game_u_l_t( CHAR_DATA *ch, CHAR_DATA *croupier,
	int amount, int cheat, char *argument )
{
    GAME_DATA * pGameIndex;
    char msg    [ MAX_STRING_LENGTH ];
    char buf    [ MAX_STRING_LENGTH ];
    char wager  [ MAX_INPUT_LENGTH  ];
    char choice [ MAX_INPUT_LENGTH  ];
    int  ichoice;
    int  die1;
    int  die2;
    int  die3;
    int  total;

    pGameIndex = croupier->pIndexData->pGame;
    game_format_amount(wager, amount);
    one_argument( argument, choice );

/*
 *  At the moment, the winnings (and losses) do not actually go through
 *  the croupier.  They could do so, if each croupier is loaded with a
 *  certain bankroll.  Unfortunately, they would probably be popular
 *  (and rich) targets.
 */

         if ( !str_cmp( choice, "lower"  ) ) ichoice = 1;
    else if ( !str_cmp( choice, "upper"  ) ) ichoice = 2;
    else if ( !str_cmp( choice, "triple" ) ) ichoice = 3;
    else
    {
	send_to_char( "What do you wish to bet: {WUpper{x, {WLower{x, or {WTriple{x?\n\r",
		     ch );
	return;
    }
    if (!game_payment_possible(ch, croupier, amount,
                               ichoice == 3 ? 37 : 2))
        return;

/*
 *  Now we have a wagering amount, and a choice.
 *  Let's place the bets and roll the dice, shall we?
 */
    if (!coins_from_char(amount, ch))
        return;

    act( "You place {Y$t gold{x worth of coins on the table, and bet {W$T{x.",
	ch, wager, choice,   TO_CHAR    );
    act( "$n places a bet with you.",
	ch, NULL,  croupier, TO_VICT    );
    act( "$n plays a dice game.",
	ch, NULL,  croupier, TO_NOTVICT );
    pGameIndex->bankroll += amount;

    die1 = number_range( 1, 6 );
    die2 = number_range( 1, 6 );
    die3 = number_range( 1, 6 );
    total = die1 + die2 + die3;

    sprintf( msg, "$n rolls the dice: they come up {G%d{x, {G%d{x, and {G%d{x",
	    die1, die2, die3 );

    if( die1 == die2 && die2 == die3 )
    {
	strcat( msg, "." );
	act( msg, croupier, NULL, ch, TO_VICT );

	if ( ichoice == 3 )
	{
	    char haul [ MAX_STRING_LENGTH ];

	    amount *= 37;
	    game_format_amount(haul, amount);
	    act( "It's a {WTRIPLE{x!  You win {Y$t gold{x worth of coins!",
		ch, haul, NULL, TO_CHAR );
	    game_credit(ch, amount);
	    pGameIndex->bankroll -= amount;
	}
	else
	    send_to_char( "It's a {RTRIPLE{x!  You lose!\n\r", ch );

	return;
    }

    sprintf( buf, ", totalling {G%d{x.", total );
    strcat( msg, buf );
    act( msg, croupier, NULL, ch, TO_VICT );

    if (   ( ( total <= 10 ) && ( ichoice == 1 ) )
	|| ( ( total >= 11 ) && ( ichoice == 2 ) ) )
    {
	char haul [ MAX_STRING_LENGTH ];

	amount *= 2;
	game_format_amount(haul, amount);
	act( "You win {Y$t gold{x worth of coins!", ch, haul, NULL, TO_CHAR );
	game_credit(ch, amount);
	pGameIndex->bankroll -= amount;
    }
    else
	send_to_char( "{WSorry, better luck next time!{x\n\r", ch );

    return;
}

/*
 * High-Dice
 * Game idea by The Maniac!
 * Coded by The Maniac (based on code from Thelonius for u_l_t)
 *
 * The croupier roll's 2 dice for the player, then he roll's 2 dice
 * for himself. If the player's total is higher he wins his money*2
 * if the player's total is equal to or lower than the croupier's total
 * the bank wins... and the player loses his money
 */
void game_high_dice( CHAR_DATA *ch, CHAR_DATA *croupier,
	int amount, int cheat, char *argument )
{
    GAME_DATA * pGameIndex;
    char msg    [ MAX_STRING_LENGTH ];
    char buf    [ MAX_STRING_LENGTH ];
    char wager  [ MAX_INPUT_LENGTH  ];
    int  die1;
    int  die2;
    int  die3;
    int  die4;
    int  total1;
    int  total2;

    pGameIndex = croupier->pIndexData->pGame;
    game_format_amount(wager, amount);

    if (argument[0] != '\0')
    {
        send_to_char("Syntax: bet <<amount> [platinum|gold|silver|copper]\n\r", ch);
        return;
    }

    if (!game_payment_possible(ch, croupier, amount, 2))
        return;

/*
 *  Now we have a wagering amount...
 *  Let's place the bets and roll the dice, shall we?
 */
    switch ( number_range( 1, 5 ) )
    {
	case 1:
	   strcpy ( msg, "Roll some dice!" );
	   break;
	case 2:
	   strcpy ( msg, "Let's see those dice!" );
	   break;
	case 3:
	   strcpy ( msg, "You'd better let me win!" );
	   break;
	case 4:
	   strcpy ( msg, "Here's my cash--now roll'em!" );
	   break;
	case 5:
 	   strcpy ( msg, "Today's my lucky day..." );
	   break;
    }
    if (!coins_from_char(amount, ch))
        return;

    act( "You place {Y$t gold{x worth of coins on the table and say,{W\"$T\"{x",
        ch, wager, msg, TO_CHAR    );
    act( "$n places a bet with you.",
        ch, NULL,  croupier, TO_VICT    );
    act( "$n plays a dice game.",
        ch, NULL,  croupier, TO_NOTVICT );
    pGameIndex->bankroll += amount;

    die1 = number_range( 1, 6 );
    die2 = number_range( 1, 6 );
    die3 = number_range( 1, 6 );
    die4 = number_range( 1, 6 );

    if ( cheat )
    {
	if ( die3 == 1 )	/* cheating mobs never throw one's */
		die3++;
	if ( die4 == 1 )
		die4++;
	/* and half of the time cheat a bit... */
	if ( ( die3 < 6 ) && number_range( 0, 1 ) )
		die3++;
	if ( ( die4 < 6 ) && number_range( 0, 1 ) )
		die4++;
    }

    total1 = die1 + die2;
    total2 = die3 + die4;

    sprintf( msg, "$n rolls your dice: they come up {G%d{x and {G%d{x",
            die1, die2 );

    sprintf( buf, ", totalling {G%d{x.", total1 );
    strcat( msg, buf );
    act( msg, croupier, NULL, ch, TO_VICT );

    sprintf( msg, "$n rolls his dice: they come up {G%d{x and {G%d{x",
            die3, die4 );

    sprintf( buf, ", totalling {G%d{x.", total2 );
    strcat( msg, buf );
    act( msg, croupier, NULL, ch, TO_VICT );


    if ( total1 > total2 )
    {
        char haul [ MAX_STRING_LENGTH ];

        amount *= 2;
        game_format_amount(haul, amount);
        act( "You win {Y$t gold{x worth of coins!", ch, haul, NULL, TO_CHAR );
        game_credit(ch, amount);
	pGameIndex->bankroll -= amount;
    }
    else
        send_to_char( "{WSorry, better luck next time!{x\n\r", ch );
    return;
}

/*
 * Under and Over Seven
 * Game idea by Maniac
 * Coded by Maniac (with bits from Thelonius)
 *
 * This is a very simple and easy dice game... and the nice thing is...
 * the operator never goes broke (he practically always wins)
 * (better not tell the players...)
 * The player can choose to bet on: Under 7, Seven or Over 7
 * The croupier rolls 2d6 and pays double if the player chose under or
 * over 7 and was correct and the croupier pay's 5x the amount if the player
 * chose SEVEN and was right.
 */
void game_seven( CHAR_DATA *ch, CHAR_DATA *croupier,
	int amount, int cheat, char *argument )
{
    GAME_DATA * pGameIndex;
    char msg    [ MAX_STRING_LENGTH ];
    char buf    [ MAX_STRING_LENGTH ];
    char wager  [ MAX_INPUT_LENGTH  ];
    char choice [ MAX_INPUT_LENGTH  ];
    int  ichoice;
    int  die1;
    int  die2;
    int  total;

    pGameIndex = croupier->pIndexData->pGame;
    game_format_amount(wager, amount);
    one_argument( argument, choice );

         if ( !str_cmp   ( choice, "under" ) ) ichoice = 1;
    else if ( !str_cmp   ( choice, "over"  ) ) ichoice = 2;
    else if ( !str_cmp   ( choice, "seven" ) ) ichoice = 3;
    else
    {
        send_to_char( "What do you wish to bet: {WUnder{x, {WOver{x, or {WSeven{x?\n\r", ch );
        return;
    }

    if (!game_payment_possible(ch, croupier, amount,
                               ichoice == 3 ? 5 : 2))
        return;

/*
 *  Now we have a wagering amount, and a choice.
 *  Let's place the bets and roll the dice, shall we?
 */
    if (!coins_from_char(amount, ch))
        return;

    act( "You place {Y$t gold{x worth of coins on the table, and bet '{W$T{x'.",
        ch, wager, choice,   TO_CHAR    );
    act( "$n places a bet with you.",
        ch, NULL,  croupier, TO_VICT    );
    act( "$n plays a dice game.",
        ch, NULL,  croupier, TO_NOTVICT );
    pGameIndex->bankroll += amount;

    die1 = number_range( 1, 6 );
    die2 = number_range( 1, 6 );
    total = die1 + die2;

    sprintf( msg, "$n rolls the dice: they come up {G%d{x and {G%d{x",
            die1, die2 );

    if( total == 7 )
    {
        strcat( msg, "." );
        act( msg, croupier, NULL, ch, TO_VICT );

        if ( ichoice == 3 )
        {
            char haul [ MAX_STRING_LENGTH ];

            amount *= 5;
            game_format_amount(haul, amount);
            act( "It's a {WSEVEN{x!  You win {Y$t gold{x worth of coins!",
                ch, haul, NULL, TO_CHAR );
            game_credit(ch, amount);
	    pGameIndex->bankroll -= amount;
        }
        else
            send_to_char( "It's a {RSEVEN{x!  You lose!\n\r", ch );

        return;
    }

    sprintf( buf, ", totalling {G%d{x.", total );
    strcat( msg, buf );
    act( msg, croupier, NULL, ch, TO_VICT );

    if (   ( ( total < 7 ) && ( ichoice == 1 ) )
        || ( ( total > 7 ) && ( ichoice == 2 ) ) )
    {
        char haul [ MAX_STRING_LENGTH ];

        amount *= 2;
        game_format_amount(haul, amount);
        act( "You win {Y$t gold{x worth of coins!", ch, haul, NULL, TO_CHAR );
        game_credit(ch, amount);
	pGameIndex->bankroll -= amount;
    }
    else
        send_to_char( "{WSorry, better luck next time!{x\n\r", ch );

    return;
}
