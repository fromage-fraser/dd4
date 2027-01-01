/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku Mud improvements copyright (C) 1992, 1993 by Michael         *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  Envy Diku Mud improvements copyright (C) 1994 by Michael Quan, David   *
 *  Love, Guilherme 'Willie' Arnold, and Mitchell Tse.                     *
 *                                                                         *
 *  In order to use any part of this Envy Diku Mud, you must comply with   *
 *  the original Diku license in 'license.doc', the Merc license in        *
 *  'license.txt', as well as the Envy license in 'license.nvy'.           *
 *  In particular, you may not remove either of these copyright notices.   *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefiting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

#if defined(macintosh)
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include "merc.h"
#include "exploration.h"
#include "save_files.h"
#include "sound.h"

/*
 * Local functions.
 */
bool is_note_to args((CHAR_DATA * ch, NOTE_DATA *pnote));
void note_attach args((CHAR_DATA * ch));
void note_remove args((CHAR_DATA * ch, NOTE_DATA *pnote));
void talk_channel args((CHAR_DATA * ch, char *argument, int channel, const char *verb));

static CHAR_DATA *comm_identity(CHAR_DATA *ch);
static CHAR_DATA *comm_body(CHAR_DATA *ch);
static bool quit_char(CHAR_DATA *ch, char *deleting_id);

static const char *gmcp_comm_channel_name(int channel);

static void gmcp_send_comm(DESCRIPTOR_DATA *d,
                           CHAR_DATA *speaker,
                           CHAR_DATA *viewer,
                           const char *channel,
                           const char *text);

/*
 * 'Review' command channel buffers; Gez 2001
 */
struct review_data review_buffer_public[REVIEW_CHANNEL_COUNT][REVIEW_BUFFER_LENGTH];
struct review_data review_buffer_clan[MAX_CLAN][REVIEW_BUFFER_LENGTH];

/* Player communication restrictions follow the descriptor into an NPC. */
static CHAR_DATA *comm_identity(CHAR_DATA *ch)
{
        if (ch && ch->desc && ch->desc->original)
                return ch->desc->original;

        return ch;
}

bool is_silenced(CHAR_DATA *ch)
{
        CHAR_DATA *identity;

        /* Ordered speech also retains the responsible player's restrictions. */
        if (get_ordered_player(ch, &identity)
        &&  (!identity || IS_SET(identity->act, PLR_SILENCE)))
                return TRUE;

        identity = comm_identity(ch);
        return identity && !IS_NPC(identity)
                && IS_SET(identity->act, PLR_SILENCE);
}

/* Keep a player's name and settings while reaching their controlled body. */
static CHAR_DATA *comm_body(CHAR_DATA *ch)
{
        DESCRIPTOR_DATA *d;

        if (!ch || ch->deleted)
                return NULL;

        if (IS_NPC(ch) || ch->desc)
                return ch;

        for (d = descriptor_list; d; d = d->next)
        {
                if (d->original == ch)
                        return d->character && !d->character->deleted
                                ? d->character : NULL;
        }

        if (ch->pcdata && ch->pcdata->switched)
                return NULL;

        return ch;
}

int chan(int channel)
{
        int c;

        switch (channel)
        {
        case CHANNEL_DIRTALK:
                c = COLOR_DIRTALK;
                break;
        case CHANNEL_IMMTALK:
                c = COLOR_IMMTALK;
                break;
        case CHANNEL_CHAT:
                c = COLOR_GOSSIP;
                break;
        case CHANNEL_AUCTION:
                c = COLOR_AUCTION;
                break;
        case CHANNEL_INFO:
                c = COLOR_AUCTION;
                break;
        case CHANNEL_CLAN:
                c = COLOR_CLAN;
                break;
        case CHANNEL_SHOUT:
                c = COLOR_SHOUT;
                break;
        case CHANNEL_MUSIC:
                c = COLOR_AUCTION;
                break;
        case CHANNEL_QUESTION:
                c = COLOR_AUCTION;
                break;
        case CHANNEL_YELL:
                c = COLOR_SHOUT;
                break;
        case CHANNEL_SERVER:
                c = COLOR_SERVER;
                break;
        case CHANNEL_ARENA:
                c = COLOR_ARENA;
                break;
        case CHANNEL_NEWBIE:
                c = COLOR_NEWBIE;
                break;

        default:
                bug("Chan: invalid code %d", channel);
                c = 0;
                break;
        }

        return c;
}

/*
 * Stable names placed in Comm.Channel.Text.channel.
 */
static const char *gmcp_comm_channel_name(int channel)
{
        switch (channel)
        {
        case CHANNEL_AUCTION:
                return "auction";

        case CHANNEL_CHAT:
                return "chat";

        case CHANNEL_SERVER:
                return "server";

        case CHANNEL_IMMTALK:
                return "immtalk";

        case CHANNEL_MUSIC:
                return "music";

        case CHANNEL_QUESTION:
                return "question";

        case CHANNEL_SHOUT:
                return "shout";

        case CHANNEL_YELL:
                return "yell";

        /*
         * DD's information/notification channel.
         */
        case CHANNEL_INFO:
                return "info";

        case CHANNEL_CLAN:
                return "clan";

        case CHANNEL_DIRTALK:
                return "dirtalk";

        case CHANNEL_ARENA:
                return "arena";

        case CHANNEL_NEWBIE:
                return "newbie";

        default:
                return "unknown";
        }
}


/*
 * Send one communication to one exact recipient.
 *
 * PERS() is deliberately used for the talker. It returns the speaker's
 * recipient-visible name, or "someone" when the speaker cannot be seen.
 */
static void gmcp_send_comm(DESCRIPTOR_DATA *d,
                           CHAR_DATA *speaker,
                           CHAR_DATA *viewer,
                           const char *channel,
                           const char *text)
{
        const char *talker;

        if (!d
        ||  !viewer
        ||  !channel
        ||  channel[0] == '\0'
        ||  !text)
                return;

        talker = speaker
                ? PERS(speaker, viewer)
                : "";

        GMCPSendCommChannelText(
                d,
                channel,
                talker,
                text);
}

/*
 * Channels represented in Char.Channels.
 *
 * TELL is appended separately because it uses PLR_NO_TELL rather than a
 * CHANNEL_* bit in ch->deaf.
 *
 * SAY and GROUP are not included because DD4 does not provide individual
 * enable/disable settings for them.
 */
static const int gmcp_channel_state_bits[] =
{
        CHANNEL_AUCTION,
        CHANNEL_CHAT,
        CHANNEL_MUSIC,
        CHANNEL_QUESTION,
        CHANNEL_SHOUT,
        CHANNEL_YELL,
        CHANNEL_INFO,
        CHANNEL_CLAN,
        CHANNEL_ARENA,
        CHANNEL_NEWBIE,
        CHANNEL_IMMTALK,
        CHANNEL_DIRTALK,
        CHANNEL_SERVER,
        0
};


/*
 * Return whether the character is currently entitled to receive a channel.
 *
 * These checks follow the actual recipient restrictions in talk_channel()
 * and server_message(), rather than merely copying which channels happen to
 * be printed by the textual CHANNELS command.
 */
static bool gmcp_channel_has_access(CHAR_DATA *ch, int channel)
{
        if (!ch || IS_NPC(ch))
                return FALSE;

        switch (channel)
        {
        case CHANNEL_IMMTALK:
                /*
                 * talk_channel() permits heroes and immortals to receive
                 * immtalk.
                 */
                return IS_HERO(ch);

        case CHANNEL_DIRTALK:
                /*
                 * talk_channel() permits L_SEN and above to receive dirtalk.
                 */
                return get_trust(ch) >= L_SEN;

        case CHANNEL_SERVER:
                /*
                 * server_message() sends only to levels above L_DIR.
                 */
                return ch->level > L_DIR;

        case CHANNEL_CLAN:
                /*
                 * Independent clans are treated as non-clan characters by
                 * do_clantalk().
                 */
                if (!is_clan(ch))
                        return FALSE;

                if (ch->clan < 0 || ch->clan >= MAX_CLAN)
                        return FALSE;

                return !clan_table[ch->clan].independent;

        case CHANNEL_NEWBIE:
                /*
                 * The same condition is used by do_newbie() and
                 * talk_channel().
                 */
                return ch->level <= 4
                    || ch->level >= LEVEL_HERO
                    || IS_SET(ch->act, PLR_GUIDE);

        default:
                return TRUE;
        }
}


/*
 * Publish all configurable channel states for one character.
 *
 * access:
 *     The character is entitled to receive the channel.
 *
 * enabled:
 *     The channel's own mute flag is off. This remains independent of quiet
 *     mode so the client can preserve the player's individual preferences.
 *
 * receiving:
 *     The character will currently receive the channel after applying quiet
 *     mode. Server messages deliberately bypass quiet mode in server_message().
 *
 * silenced:
 *     PLR_SILENCE blocks the character from transmitting most communications,
 *     but does not itself stop incoming channel messages.
 */
void gmcp_send_channel_state(CHAR_DATA *ch)
{
        char json[MAX_STRING_LENGTH];
        int i;
        int channel;
        int used;
        int written;
        bool access;
        bool enabled;
        bool receiving;
        bool quiet;
        bool silenced;

        if (!ch
        ||  IS_NPC(ch)
        ||  !ch->desc
        ||  !ch->desc->pProtocol
        ||  !ch->desc->pProtocol->bGMCP)
        {
                return;
        }

        quiet = ch->silent_mode != 0;
        silenced = IS_SET(ch->act, PLR_SILENCE);

        used = snprintf(
                json,
                sizeof(json),
                "{"
                "\"quiet\":%s,"
                "\"silenced\":%s,"
                "\"channels\":[",
                quiet ? "true" : "false",
                silenced ? "true" : "false");

        if (used < 0 || used >= (int)sizeof(json))
        {
                bug(
                        "Gmcp_send_channel_state: "
                        "unable to start channel-state JSON.",
                        0);
                return;
        }

        for (i = 0; gmcp_channel_state_bits[i] != 0; i++)
        {
                channel = gmcp_channel_state_bits[i];

                access = gmcp_channel_has_access(ch, channel);

                enabled = access
                       && !IS_SET(ch->deaf, channel);

                /*
                 * Every ordinary channel is suppressed by quiet mode.
                 * SERVER is the exception: server_message() does not test
                 * silent_mode.
                 */
                receiving = enabled
                         && (channel == CHANNEL_SERVER || !quiet);

                written = snprintf(
                        json + used,
                        sizeof(json) - used,
                        "%s"
                        "{"
                        "\"name\":\"%s\","
                        "\"access\":%s,"
                        "\"enabled\":%s,"
                        "\"receiving\":%s"
                        "}",
                        i == 0 ? "" : ",",
                        gmcp_comm_channel_name(channel),
                        access ? "true" : "false",
                        enabled ? "true" : "false",
                        receiving ? "true" : "false");

                if (written < 0
                ||  written >= (int)(sizeof(json) - used))
                {
                        bug(
                                "Gmcp_send_channel_state: "
                                "channel-state JSON exceeded buffer.",
                                0);
                        return;
                }

                used += written;
        }

        /*
         * TELL uses PLR_NO_TELL rather than ch->deaf.
         */
        access = TRUE;
        enabled = !IS_SET(ch->act, PLR_NO_TELL);
        receiving = enabled && !quiet;

        written = snprintf(
                json + used,
                sizeof(json) - used,
                ","
                "{"
                "\"name\":\"tell\","
                "\"access\":%s,"
                "\"enabled\":%s,"
                "\"receiving\":%s"
                "}",
                access ? "true" : "false",
                enabled ? "true" : "false",
                receiving ? "true" : "false");

        if (written < 0
        ||  written >= (int)(sizeof(json) - used))
        {
                bug(
                        "Gmcp_send_channel_state: "
                        "tell state exceeded buffer.",
                        0);
                return;
        }

        used += written;

        written = snprintf(
                json + used,
                sizeof(json) - used,
                "]}");

        if (written < 0
        ||  written >= (int)(sizeof(json) - used))
        {
                bug(
                        "Gmcp_send_channel_state: "
                        "unable to terminate channel-state JSON.",
                        0);
                return;
        }

        GMCPSendChannelState(ch->desc, json);
}

/*
 * Generic channel function.
 */
void talk_channel(CHAR_DATA *ch, char *argument, int channel, const char *verb)
{
        DESCRIPTOR_DATA *d;
        char buf[MAX_STRING_LENGTH];
        char buf2[sizeof(buf) + sizeof(color_table_8bit[0].act_code) + sizeof("$R")];
        int position;
        char *verb2;
        bool announcement = channel == CHANNEL_INFO || channel == CHANNEL_ARENA;

        if (!argument || argument[0] == '\0')
        {
                if (announcement)
                        return;
                sprintf(buf, "%s what?\n\r", verb);
                buf[0] = UPPER(buf[0]);
                send_to_char(buf, ch);
                return;
        }

        if (!announcement && is_silenced(ch))
        {
                sprintf(buf, "You can't %s.\n\r", verb);
                send_to_char(buf, ch);
                return;
        }

        if (!announcement && IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        /* Speaking, unlike a system announcement, leaves quiet mode. */
        if (!announcement)
        {
                REMOVE_BIT(ch->deaf, channel);
                ch->silent_mode = 0;
                if (!IS_NPC(ch))
                        gmcp_send_channel_state(ch);
        }

        if (channel == CHANNEL_INFO)
                sprintf(buf, "<<INFO>: $t");

        else if (channel == CHANNEL_ARENA)
                sprintf(buf, "<<Arena> $t");

        else if (channel == CHANNEL_IMMTALK)
        {
                sprintf(buf, "%s$c: $t$R",
                        color_table_8bit[get_colour_index_by_code(ch->colors[chan(channel)])].act_code);

                position = ch->position;
                ch->position = POS_STANDING;
                act(buf, ch, argument, NULL, TO_CHAR);
                ch->position = position;
                sprintf(buf, "$c: $t$R");
        }

        else if (channel == CHANNEL_DIRTALK)
        {
                sprintf(buf, "%s$c-| $t$R",
                        color_table_8bit[get_colour_index_by_code(ch->colors[chan(channel)])].act_code);
                position = ch->position;
                ch->position = POS_STANDING;
                act(buf, ch, argument, NULL, TO_CHAR);
                ch->position = position;
                sprintf(buf, "$c-| $t$R");
        }

        else
        {
                switch (argument[strlen(argument) - 1])
                {
                default:
                        verb2 = "";
                        break;
                case '!':
                        verb2 = " exclaiming";
                        break;
                case '?':
                        verb2 = " asking";
                        break;
                }
                sprintf(buf, "%sYou %s%s '$t'$R",
                        color_table_8bit[get_colour_index_by_code(ch->colors[chan(channel)])].act_code, verb, verb2);
                position = ch->position;
                ch->position = POS_STANDING;
                act(buf, ch, argument, NULL, TO_CHAR);
                ch->position = position;

                sprintf(buf, "$c %ss%s '$t'$R", verb, verb2);
        }

        /*
         * INFO and ARENA do not display a self-message in the existing
         * function. Every other channel has already displayed the sender's
         * own communication above.
         */
        if (channel != CHANNEL_INFO
        &&  channel != CHANNEL_ARENA)
        {
                gmcp_send_comm(
                        ch->desc,
                        ch,
                        ch,
                        gmcp_comm_channel_name(channel),
                        argument);
        }

        for (d = descriptor_list; d; d = d->next)
        {
                CHAR_DATA *och;
                CHAR_DATA *vch;

                och = d->original ? d->original : d->character;
                vch = d->character;

                if (d->connected == CON_PLAYING && vch != ch && !IS_SET(och->deaf, channel) && !och->silent_mode)
                {
                        if (channel == CHANNEL_IMMTALK && !IS_HERO(och))
                                continue;
                        if (channel == CHANNEL_DIRTALK && get_trust(och) < L_SEN)
                                continue;
                        if (channel == CHANNEL_CLAN && !is_same_clan(vch, ch))
                                continue;
                        if ((channel == CHANNEL_YELL || channel == CHANNEL_SHOUT)
                            && !can_hear(vch))
                                continue;
                        if (channel == CHANNEL_YELL && vch->in_room->area != ch->in_room->area)
                                continue;
                        if (channel == CHANNEL_NEWBIE && och->level > 4 && och->level < LEVEL_HERO && !IS_SET(och->act, PLR_GUIDE))
                                continue;

                        position = vch->position;
                        if (channel != CHANNEL_SHOUT && channel != CHANNEL_YELL)
                                vch->position = POS_STANDING;

                        sprintf(buf2, "%s%s$R", color_table_8bit[get_colour_index_by_code(vch->colors[chan(channel)])].act_code, buf);

                        act(buf2, ch, argument, vch, TO_VICT);

                        /*
                         * act() suppresses messages to sleeping recipients.
                         *
                         * Most channels temporarily place vch in
                         * POS_STANDING above. SHOUT and YELL deliberately do
                         * not, so this check preserves their existing hearing
                         * behaviour.
                         */
                        if (IS_AWAKE(vch))
                        {
                                gmcp_send_comm(
                                        d,
                                        (channel == CHANNEL_INFO
                                         || channel == CHANNEL_ARENA)
                                                ? NULL
                                                : ch,
                                        vch,
                                        gmcp_comm_channel_name(channel),
                                        argument);
                        }

                        /*
                         * Play a channel notification sound for the recipient
                         * if their settings allow it.
                         */
                        media_notify_channel(vch, channel);

                        vch->position = position;
                }
        }

        switch (channel)
        {
        case CHANNEL_CHAT:
                add_to_public_review_buffer(ch, REVIEW_CHAT, argument);
                break;
        case CHANNEL_NEWBIE:
                add_to_public_review_buffer(ch, REVIEW_NEWBIE, argument);
                break;
        case CHANNEL_IMMTALK:
                add_to_public_review_buffer(ch, REVIEW_IMMTALK, argument);
                break;
        case CHANNEL_DIRTALK:
                add_to_public_review_buffer(ch, REVIEW_DIRTALK, argument);
                break;
        case CHANNEL_MUSIC:
                add_to_public_review_buffer(ch, REVIEW_MUSIC, argument);
                break;
        case CHANNEL_SHOUT:
                add_to_public_review_buffer(ch, REVIEW_SHOUT, argument);
                break;
        case CHANNEL_CLAN:
                add_to_clan_review_buffer(ch, ch->clan, argument);
                break;
        }

        return;
}

void do_chat(CHAR_DATA *ch, char *argument)
{

        /*        if (ch->level < 5)
                {
                        send_to_char("You must be level 5 to chat, use NEWBIE instead.\n\r", ch);
                        return;
                }
        */

        talk_channel(ch, argument, CHANNEL_CHAT, "chat");
}

void do_newbie(CHAR_DATA *ch, char *argument)
{
        if (ch->level > 4 && ch->level < LEVEL_HERO && !IS_SET(ch->act, PLR_GUIDE))
        {
                send_to_char("You're not a newbie!\n\r", ch);
                return;
        }

        talk_channel(ch, argument, CHANNEL_NEWBIE, "newbie");
}

void do_music(CHAR_DATA *ch, char *argument)
{
        if (ch->level < 5)
        {
                send_to_char("You must be level 5 to music, use NEWBIE instead.\n\r", ch);
                return;
        }

        talk_channel(ch, argument, CHANNEL_MUSIC, "music");
}

void do_question(CHAR_DATA *ch, char *argument)
{
        talk_channel(ch, argument, CHANNEL_QUESTION, "question");
        return;
}

void do_answer(CHAR_DATA *ch, char *argument)
{
        talk_channel(ch, argument, CHANNEL_QUESTION, "answer");
        return;
}

void do_shout(CHAR_DATA *ch, char *argument)
{
        if (ch->level < 5)
        {
                send_to_char("You must be level 5 to shout, use NEWBIE instead.\n\r", ch);
                return;
        }
        talk_channel(ch, argument, CHANNEL_SHOUT, "shout");
}

void do_yell(CHAR_DATA *ch, char *argument)
{
        talk_channel(ch, argument, CHANNEL_YELL, "yell");
        return;
}

void do_clantalk(CHAR_DATA *ch, char *argument)
{
        if (!is_clan(ch) || clan_table[ch->clan].independent)
        {
                send_to_char("You aren't in a clan.\n\r", ch);
                return;
        }

        if (argument[0] == '\0')
        {
                send_to_char("Tell your Clan what?\n\r", ch);
                return;
        }

        talk_channel(ch, argument, CHANNEL_CLAN, "clan-talk");
}

void do_immtalk(CHAR_DATA *ch, char *argument)
{
        if (!IS_NPC(ch) && ch->pcdata->learned[gsn_immtalk] < 100)
        {
                send_to_char("You are not authorized to use this command.\n\r", ch);
                return;
        }

        talk_channel(ch, argument, CHANNEL_IMMTALK, "immtalk");
}

void do_dirtalk(CHAR_DATA *ch, char *argument)
{
        if (!IS_NPC(ch) && ch->pcdata->learned[gsn_dirtalk] < 100)
        {
                send_to_char("You are not authorized to use this command.\n\r", ch);
                return;
        }

        talk_channel(ch, argument, CHANNEL_DIRTALK, "dirtalk");
}

void do_info(CHAR_DATA *ch, char *argument)
{
        talk_channel(ch, argument, CHANNEL_INFO, NULL);
        add_to_public_review_buffer(NULL, REVIEW_INFO, argument);

        if (argument && *argument)
                json_write_events(ch, argument);
}

void tournament_message(char *text, CHAR_DATA *ch)
{
        talk_channel(ch, text, CHANNEL_ARENA, NULL);
        add_to_public_review_buffer(NULL, REVIEW_ARENA, text);

        if (text && *text)
                json_write_events(ch, text);
}

void do_say(CHAR_DATA *ch, char *argument)
{
        char buf[MAX_STRING_LENGTH];
        CHAR_DATA *mob;
        char *verb;

        if (is_silenced(ch))
        {
                send_to_char("You are mute. Sssh.\n\r", ch);
                return;
        }

        if (IS_NPC(ch) && !CAN_SPEAK(ch))
        {
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (argument[0] == '\0')
        {
                send_to_char_bw("Say what?\n\r", ch);
                return;
        }

        switch (argument[strlen(argument) - 1])
        {
        default:
                verb = "say";
                break;
        case '!':
                verb = "exclaim";
                break;
        case '?':
                verb = "ask";
                break;
        }

        sprintf(buf, "%sYou %s '$t'$R", color_table_8bit[get_colour_index_by_code(ch->colors[COLOR_SAY])].act_code, verb);

        if (ch->desc)
        {
                act(buf, ch, argument, NULL, TO_CHAR);

                if (IS_AWAKE(ch))
                {
                        gmcp_send_comm(
                                ch->desc,
                                ch,
                                ch,
                                "say",
                                argument);
                }

                MOBtrigger = FALSE;
        }

        for (mob = ch->in_room->people; mob != NULL; mob = mob->next_in_room)
        {
                sprintf(buf, "%s%s %ss '$t'$R",
                        color_table_8bit[get_colour_index_by_code(mob->colors[COLOR_SAY])].act_code,
                        capitalize_initial(PERS(ch, mob)), verb);

                if (mob != ch && mob->desc != NULL)
                {
                        if (!can_hear(mob))
                        {
                                if (can_see(mob, ch))
                                        act("$n says something, but you can't hear $m.",
                                            ch, NULL, mob, TO_VICT);
                                continue;
                        }
                        act(buf, mob, argument, NULL, TO_CHAR);

                        if (IS_AWAKE(mob))
                        {
                                gmcp_send_comm(
                                        mob->desc,
                                        ch,
                                        mob,
                                        "say",
                                        argument);
                        }

                        MOBtrigger = FALSE;
                }
                if (IS_NPC(ch) && IS_NPC(mob) && mob->pIndexData->vnum == ch->pIndexData->vnum)
                        continue;
        }

        triton_challenge(ch, argument);
        mprog_speech_trigger(argument, ch);
        return;
}

/* Keep the names each player saw. Looking someone up again could unmask them. */
struct tell_entry
{
        time_t when;
        char *peer;
        char *text;
        bool outgoing;
};

struct tell_history
{
        struct tell_entry entries[REVIEW_BUFFER_LENGTH];
        int next;
        int count;
        unsigned int away;
        unsigned int disconnected;
};

void free_tell_history(PC_DATA *pc)
{
        struct tell_history *history = pc->tells;

        if (!history)
                return;

        for (int i = 0; i < history->count; i++)
        {
                free_string(history->entries[i].peer);
                free_string(history->entries[i].text);
        }
        free(history);
        pc->tells = NULL;
}

static void remember_tell(PC_DATA *pc, const char *peer, const char *text, bool outgoing)
{
        struct tell_history *history = pc->tells;
        struct tell_entry *entry = &history->entries[history->next];

        free_string(entry->peer);
        free_string(entry->text);
        entry->when = current_time;
        entry->peer = str_dup(peer);
        entry->text = str_dup(text);
        entry->outgoing = outgoing;
        history->next = (history->next + 1) % REVIEW_BUFFER_LENGTH;
        if (history->count < REVIEW_BUFFER_LENGTH)
                history->count++;
}

void notify_missed_tells(CHAR_DATA *ch, bool reconnected)
{
        struct tell_history *history = ch->pcdata->tells;
        unsigned int *count;
        char buf[256];

        if (!history || !ch->desc)
                return;
        count = reconnected ? &history->disconnected : &history->away;
        if (!*count)
                return;

        snprintf(buf, sizeof(buf), "You received %u tell%s while %s.\n\r"
                 "Type REVIEW TELLS to read %s.\n\r", *count, *count == 1 ? "" : "s",
                 reconnected ? "disconnected" : "you were away",
                 *count == 1 ? "it" : "them");
        send_to_char(buf, ch);
        if (*count > REVIEW_BUFFER_LENGTH)
        {
                snprintf(buf, sizeof(buf), "Only the last %d messages are kept.\n\r",
                         REVIEW_BUFFER_LENGTH);
                send_to_char(buf, ch);
        }
        *count = 0;
}

static const char *tell_colour(CHAR_DATA *ch)
{
        return color_table_8bit[get_colour_index_by_code(ch->colors[COLOR_TELL])].act_code;
}

/* Text, GMCP and reply state must reach the same active recipient. */
static void deliver_tell(CHAR_DATA *ch, CHAR_DATA *speaker,
                         CHAR_DATA *victim, CHAR_DATA *body, char *argument)
{
        CHAR_DATA *settings = comm_identity(body);
        bool players = !IS_NPC(speaker) && !IS_NPC(settings);
        bool disconnected = players && !body->desc;
        const char *to = PERS(victim, ch);
        const char *from = PERS(speaker, body);
        char buf[MAX_STRING_LENGTH];
        char gmcp_channel[MAX_INPUT_LENGTH];
        int position;

        if (players)
        {
                PC_DATA *sender = speaker->pcdata;
                PC_DATA *recipient = settings->pcdata;

                if (!sender->tells)
                        sender->tells = calloc(1, sizeof(*sender->tells));
                if (!recipient->tells)
                        recipient->tells = calloc(1, sizeof(*recipient->tells));
                if (!sender->tells || !recipient->tells)
                {
                        send_to_char("Your message didn't get through.\n\r", ch);
                        return;
                }

                remember_tell(sender, to, argument, TRUE);
                if (sender != recipient)
                {
                        remember_tell(recipient, from, argument, FALSE);
                        if (disconnected)
                                recipient->tells->disconnected++;
                        else if (IS_SET(settings->act, PLR_AFK))
                                recipient->tells->away++;
                }
        }

        /* Pass the whole line as text so a literal $ in a tell stays literal. */
        snprintf(buf, sizeof(buf), "%sYou tell %s '%s'", tell_colour(speaker), to, argument);
        act("$t$R", ch, buf, victim, TO_CHAR);
        if (ch->desc && IS_AWAKE(ch))
        {
                snprintf(gmcp_channel, sizeof(gmcp_channel), "tell %s", to);
                gmcp_send_comm(ch->desc, speaker, ch, gmcp_channel, argument);
        }

        if (!disconnected)
        {
                snprintf(buf, sizeof(buf), "%s%s tells you '%s'", tell_colour(settings),
                         capitalize_initial(from), argument);
                position = body->position;
                body->position = POS_STANDING;
                act("$t$R", body, buf, speaker, TO_CHAR);
                if (body->desc)
                {
                        snprintf(gmcp_channel, sizeof(gmcp_channel), "tell %s", from);
                        GMCPSendCommChannelText(body->desc, gmcp_channel, from, argument);
                }
                body->position = position;
        }

        body->reply = speaker;
        settings->reply = speaker;

        if (disconnected)
        {
                snprintf(buf, sizeof(buf), "%s has lost their connection. Your message has been saved.\n\r",
                         capitalize_initial(to));
                send_to_char(buf, ch);
        }
        else if (players && IS_SET(settings->act, PLR_AFK))
        {
                snprintf(buf, sizeof(buf), "Just so you know, %s is AFK.\n\r", to);
                send_to_char(buf, ch);
        }
}

void do_tell(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *speaker = comm_identity(ch);
        CHAR_DATA *owner;
        CHAR_DATA *victim;
        CHAR_DATA *body;
        CHAR_DATA *settings;
        char arg[MAX_INPUT_LENGTH];

        if (is_silenced(ch)
        ||  (get_ordered_player(ch, &owner)
                && (!owner || IS_SET(owner->act, PLR_NOTELL)))
        ||  (!IS_NPC(speaker)
                && (speaker->silent_mode || IS_SET(speaker->act, PLR_NO_TELL)
                    || IS_SET(speaker->act, PLR_NOTELL))))
        {
                send_to_char("Your message didn't get through.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg);

        if (arg[0] == '\0' || argument[0] == '\0')
        {
                send_to_char("Tell whom what?\n\r", ch);
                return;
        }

        if (!(victim = get_char_world(ch, arg))
        ||  (IS_NPC(victim) && victim->in_room != ch->in_room)
        ||  !(body = comm_body(victim)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        settings = comm_identity(body);
        if (!IS_TRUE_IMMORTAL(speaker)
        &&  (settings->silent_mode || IS_SET(settings->act, PLR_NO_TELL)))
        {
                act("$N's mobile is off or outside the coverage area.", ch, 0, victim, TO_CHAR);
                return;
        }

        if (!IS_IMMORTAL(speaker) && !IS_AWAKE(body))
        {
                act("$E can't hear you.", ch, 0, victim, TO_CHAR);
                return;
        }

        if (!IS_TRUE_IMMORTAL(speaker) && body->fighting)
        {
                act("$N's fighting right now, try again later.", ch, 0, victim, TO_CHAR);
                return;
        }

        deliver_tell(ch, speaker, victim, body, argument);
}

void do_reply(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *speaker = comm_identity(ch);
        CHAR_DATA *victim;
        CHAR_DATA *body;
        CHAR_DATA *settings;

        if (is_silenced(ch))
        {
                send_to_char("Your message didn't get through.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        victim = speaker->reply ? speaker->reply : ch->reply;
        if (!victim || !(body = comm_body(victim)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (argument[0] == '\0')
        {
                send_to_char("Reply what?\n\r", ch);
                return;
        }

        if (!IS_IMMORTAL(speaker) && !IS_AWAKE(body))
        {
                act("$E can't hear you.", ch, 0, victim, TO_CHAR);
                return;
        }

        settings = comm_identity(body);
        if (!IS_TRUE_IMMORTAL(speaker)
        &&  (settings->silent_mode
                || (!IS_NPC(settings) && IS_SET(settings->act, PLR_NO_TELL))))
        {
                act("$N's mobile is off or outside the coverage area.", ch, 0, victim, TO_CHAR);
                return;
        }

        if (!IS_TRUE_IMMORTAL(speaker) && body->fighting)
        {
                act("$N's fighting right now, try again later.", ch, 0, victim, TO_CHAR);
                return;
        }

        deliver_tell(ch, speaker, victim, body, argument);
}

void do_emote(CHAR_DATA *ch, char *argument)
{
        char buf[MAX_STRING_LENGTH];
        char *plast;

        if (is_silenced(ch))
        {
                send_to_char("You are mute. Sssh.\n\r", ch);
                return;
        }

        if (!IS_NPC(ch))
        {
                if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
                {
                        send_to_char("Not in your current form.\n\r", ch);
                        return;
                }

                if (IS_SET(ch->act, PLR_NO_EMOTE))
                {
                        send_to_char("You can't show your emotions.\n\r", ch);
                        return;
                }
        }

        if (argument[0] == '\0')
        {
                send_to_char("Emote what?\n\r", ch);
                return;
        }

        for (plast = argument; *plast != '\0'; plast++)
                ;

        strcpy(buf, argument);
        if (isalpha(plast[-1]))
                strcat(buf, ".");

        act("$n $T", ch, NULL, buf, TO_ROOM);
        MOBtrigger = FALSE;
        act("$n $T", ch, NULL, buf, TO_CHAR);

        return;
}

/*
 * All the posing stuff.
 */
struct pose_table_type
{
        char *message[2 * MAX_CLASS];
};

const struct pose_table_type pose_table[] =
    {
        {{"You sizzle with energy.",
          "$n sizzles with energy.",
          "You feel very holy.",
          "$n looks very holy.",
          "You perform a small card trick.",
          "$n performs a small card trick.",
          "You show your bulging muscles.",
          "$n shows $s bulging muscles.",
          "Stop it with the Ouija board, will ya?",
          "Great, $n is playing with $s Ouija board again.",
          "You show your bulging muscles.",
          "$n shows $s bulging muscles.",
          "You slip into the shadows.",
          "$n slips into the shadows."}},

        {{"You turn into a butterfly, then return to your normal shape.",
          "$n turns into a butterfly, then returns to $s normal shape.",
          "You nonchalantly turn wine into water.",
          "$n nonchalantly turns wine into water.",
          "You wiggle your ears alternately.",
          "$n wiggles $s ears alternately.",
          "You crack nuts between your fingers.",
          "$n cracks nuts between $s fingers.",
          "You read everyone's mind....and shudder with disgust.",
          "$n reads your mind...eww, you pervert!",
          "You wiggle your ears alternately.",
          "$n wiggles $s ears alternately.",
          "You swallow your sword.",
          "$n swallows $s sword."

        }},

        {{"Blue sparks fly from your fingers.",
          "Blue sparks fly from $n's fingers.",
          "A halo appears over your head.",
          "A halo appears over $n's head.",
          "You nimbly tie yourself into a knot.",
          "$n nimbly ties $mself into a knot.",
          "You grizzle your teeth and look mean.",
          "$n grizzles $s teeth and looks mean.",
          "You show everyone your awards for perfect school attendance",
          "You aren't impressed by $n's school attendance awards.  Geek.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You juggle knives",
          "$n juggles 5 knives"}},

        {{"Little red lights dance in your eyes.",
          "Little red lights dance in $n's eyes.",
          "You recite words of wisdom.",
          "$n recites words of wisdom.",
          "You juggle with daggers, apples, and eyeballs.",
          "$n juggles with daggers, apples, and eyeballs.",
          "You hit your head, and your eyes roll.",
          "$n hits $s head, and $s eyes roll.",
          "A will-o-the-wisp arrives with your slippers.",
          "A will-o-the-wisp arrives with $n's slippers.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You juggle with knives.",
          "$n juggles with $n knives."}},

        {{"A slimy green monster appears before you and bows.",
          "A slimy green monster appears before $n and bows.",
          "Deep in prayer, you levitate.",
          "Deep in prayer, $n levitates.",
          "You steal the underwear off every person in the room.",
          "Your underwear is gone!  $n stole it!",
          "Crunch, crunch -- you munch a bottle.",
          "Crunch, crunch -- $n munches a bottle.",
          "What's with the extra leg?",
          "Why did $n sprout an extra leg just now?",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You steal the underwear off every person in the room.",
          "Your underwear is gone!  $n stole it!"}},

        {{"You turn everybody into a little pink elephant.",
          "You are turned into a little pink elephant by $n.",
          "An angel consults you.",
          "An angel consults $n.",
          "The dice roll ... and you win again.",
          "The dice roll ... and $n wins again.",
          "... 98, 99, 100 ... you do push-ups.",
          "... 98, 99, 100 ... $n does push-ups.",
          "The spoons flee as you begin to concentrate.",
          "The spoons flee as $n begins to concentrate.",
          "You pull a rabbit out of your pants.",
          "$n pulls a rabbit from $s pants.",
          "You swiftly move around the room and sweep them off their feet",
          "$n knocks you off your feet!"}},

        {{"A small ball of light dances on your fingertips.",
          "A small ball of light dances on $n's fingertips.",
          "Your body glows with an unearthly light.",
          "$n's body glows with an unearthly light.",
          "You count the money in everyone's pockets.",
          "Check your money, $n is counting it.",
          "Arnold Schwarzenegger admires your physique.",
          "Arnold Schwarzenegger admires $n's physique.",
          "Stop wiggling your brain at people.",
          "Make $n stop wiggling $s brain at you!",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s weapon at you, splitting your hair!"}},

        {{"Smoke and fumes leak from your nostrils.",
          "Smoke and fumes leak from $n's nostrils.",
          "A spotlight hits you.",
          "A spotlight hits $n.",
          "You balance a pocket knife on your tongue.",
          "$n balances a pocket knife on your tongue.",
          "Watch your feet, you are juggling granite boulders.",
          "Watch your feet, $n is juggling granite boulders.",
          "MENSA called...they want your opinion on something.",
          "MENSA just called $n for consultation.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s weapon at you, splitting your hair!"}},

        {{"The light flickers as you rap in magical languages.",
          "The light flickers as $n raps in magical languages.",
          "Everyone levitates as you pray.",
          "You levitate as $n prays.",
          "You produce a coin from everyone's ear.",
          "$n produces a coin from your ear.",
          "Oomph!  You squeeze water out of a granite boulder.",
          "Oomph!  $n squeezes water out of a granite boulder.",
          "Chairs fly around the room at your slightest whim.",
          "Chairs fly around the room at $n's slightest whim.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s weapon at you, splitting your hair!"}},

        {{"Your head disappears.",
          "$n's head disappears.",
          "A cool breeze refreshes you.",
          "A cool breeze refreshes $n.",
          "You step behind your shadow.",
          "$n steps behind $s shadow.",
          "You pick your teeth with a spear.",
          "$n picks $s teeth with a spear.",
          "Oof...maybe you shouldn't summon any more hippopotamuses.",
          "Oof!  Guess $n won't be summoning any more hippos for a while.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s at you, splitting your hair!"}},

        {{"A fire elemental singes your hair.",
          "A fire elemental singes $n's hair.",
          "The sun pierces through the clouds to illuminate you.",
          "The sun pierces through the clouds to illuminate $n.",
          "Your eyes dance with greed.",
          "$n's eyes dance with greed.",
          "Everyone is swept off their foot by your hug.",
          "You are swept off your feet by $n's hug.",
          "Oops...your hair is sizzling from thinking too hard.",
          "Oops...$n's hair is sizzling from thinking too hard.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s at you, splitting your hair!"}},

        {{"The sky changes color to match your eyes.",
          "The sky changes color to match $n's eyes.",
          "The ocean parts before you.",
          "The ocean parts before $n.",
          "You deftly steal everyone's weapon.",
          "$n deftly steals your weapon.",
          "Your karate chop splits a tree.",
          "$n's karate chop splits a tree.",
          "What?  You were too busy concentrating.",
          "What?  Oh, $n was lost in thought...again.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s at you, splitting your hair!"}},

        {{"The stones dance to your command.",
          "The stones dance to $n's command.",
          "A thunder cloud kneels to you.",
          "A thunder cloud kneels to $n.",
          "The Grey Mouser buys you a beer.",
          "The Grey Mouser buys $n a beer.",
          "A strap of your armor breaks over your mighty thews.",
          "A strap of $n's armor breaks over $s mighty thews.",
          "Will you get down here before you get hurt?",
          "Quick, get a stick, $n is doing $s pinata impression again.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s at you, splitting your hair!"}},

        {{"The heavens and grass change colour as you smile.",
          "The heavens and grass change colour as $n smiles.",
          "The Burning Man speaks to you.",
          "The Burning Man speaks to $n.",
          "Everyone's pocket explodes with your fireworks.",
          "Your pocket explodes with $n's fireworks.",
          "A boulder cracks at your frown.",
          "A boulder cracks at $n's frown.",
          "Careful...don't want to disintegrate anyone!",
          "LOOK OUT!  $n is trying to disintegrate something!",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s at you, splitting your hair!"}},

        {{"Everyone's clothes are transparent, and you are laughing.",
          "Your clothes are transparent, and $n is laughing.",
          "An eye in a pyramid winks at you.",
          "An eye in a pyramid winks at $n.",
          "Everyone discovers your dagger a centimetre from their eye.",
          "You discover $n's dagger a centimetre from your eye.",
          "Mercenaries arrive to do your bidding.",
          "Mercenaries arrive to do $n's bidding.",
          "You run off at the mouth about 'mind over matter'.",
          "Yeah, yeah, mind over matter.  Shut up, $n.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s at you, splitting your hair!"}},

        {{"A black hole swallows you.",
          "A black hole swallows $n.",
          "Valentine Michael Smith offers you a glass of water.",
          "Valentine Michael Smith offers $n a glass of water.",
          "Where did you go?",
          "Where did $n go?",
          "Four matched Percherons bring in your chariot.",
          "Four matched Percherons bring in $n's chariot.",
          "Thud.",
          "Thud.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s at you, splitting your hair!"}},

        {{"The world shimmers in time with your whistling.",
          "The world shimmers in time with $n's whistling.",
          "The great god Mota gives you a staff.",
          "The great god Mota gives $n a staff.",
          "Click.",
          "Click.",
          "Atlas asks you to relieve him.",
          "Atlas asks $n to relieve him.",
          "You charm the pants off everyone...and refuse to give them back.",
          "Your pants are charmed off by $n, and $e won't give them back.",
          "You pull a rabbit out of you pants.",
          "$n pulls a rabbit from $s pants.",
          "You throw your katana at everyone.",
          "$n throws $s at you, splitting your hair!"}}};

void do_pose(CHAR_DATA *ch, char *argument)
{
        int level;
        int pose;
        const char *to_char;
        const char *to_room;

        if (IS_NPC(ch))
                return;

        level = UMIN(ch->level, sizeof(pose_table) / sizeof(pose_table[0]) - 1);
        pose = number_range(0, level);

        to_char = pose_table[pose].message[2 * ch->class + 0];
        to_room = pose_table[pose].message[2 * ch->class + 1];

        /* Ranger and Smithy have no class-specific poses in the legacy table. */
        if (to_char == NULL || to_room == NULL)
        {
                to_char = "You strike a confident pose.";
                to_room = "$n strikes a confident pose.";
        }

        act(to_char, ch, NULL, NULL, TO_CHAR);
        act(to_room, ch, NULL, NULL, TO_ROOM);

        return;
}

static void report_to_file(CHAR_DATA *ch, const char *file, const char *text)
{
        if (IS_NPC(ch))
                return;

        while (isspace((unsigned char)*text))
                text++;

        if (!*text)
        {
                send_to_char("Please enter a report.\n\r", ch);
                return;
        }

        if (append_file(ch, file, text))
                send_to_char("Ok.  Thanks.\n\r", ch);
}

void do_bug(CHAR_DATA *ch, char *argument)
{
        report_to_file(ch, BUG_FILE, argument);
}

void do_idea(CHAR_DATA *ch, char *argument)
{
        report_to_file(ch, IDEA_FILE, argument);
}

void do_typo(CHAR_DATA *ch, char *argument)
{
        report_to_file(ch, TYPO_FILE, argument);
}

/* RT code to delete yourself */

void do_delet(CHAR_DATA *ch, char *argument)
{
        send_to_char("You must type the full command to delete yourself.\n\r", ch);
        return;
}

void do_delete(CHAR_DATA *ch, char *argument)
{
        char strsave[MAX_INPUT_LENGTH];
        char id[33];

        if (IS_NPC(ch))
        {
                send_to_char("Mobs can't delete themselves.\n\r", ch);
                return;
        }

        if (ch->pcdata->confirm_delete)
        {
                if (argument[0] != '\0')
                {
                        send_to_char("Delete status removed.\n\r", ch);
                        ch->pcdata->confirm_delete = FALSE;
                        return;
                }
                else
                {
                        int length;
#if !defined(macintosh) && !defined(MSDOS)
                        length = snprintf(strsave, sizeof(strsave), "%s%s/%s", PLAYER_DIR,
                                          initial(ch->name), capitalize(ch->name));
#else
                        length = snprintf(strsave, sizeof(strsave), "%s%s", PLAYER_DIR, capitalize(ch->name));
#endif
                        if (length < 0 || (size_t)length >= sizeof(strsave))
                        {
                                bug("Do_delete: invalid player file path.", 0);
                                return;
                        }

                        if (!quit_char(ch, id))
                                return;

                        if (retire_player_file(strsave))
                                exploration_retire(id);
                        else
                                log_stringf("Unable to remove player files at %s.", strsave);
                        return;
                }
        }

        if (argument[0] != '\0')
        {
                send_to_char("Just type delete. No argument.\n\r", ch);
                return;
        }

        send_to_char("Type delete again to confirm this command.\n\r", ch);
        send_to_char("WARNING: this command is irreversible.\n\r", ch);
        send_to_char("Typing delete with an argument will undo delete status.\n\r", ch);
        ch->pcdata->confirm_delete = TRUE;
}

void do_rent(CHAR_DATA *ch, char *argument)
{
        send_to_char("There is no rent here.  Just save and quit.\n\r", ch);
        return;
}

void do_qui(CHAR_DATA *ch, char *argument)
{
        send_to_char("If you want to QUIT, you have to spell it out.\n\r", ch);
        return;
}

void do_quit(CHAR_DATA *ch, char *argument)
{
        quit_char(ch, NULL);
}

/* Players and their companions have the same gear limits at logout. */
void donate_quit_items(CHAR_DATA *ch)
{
        OBJ_DATA *pobj, *pobj_next;
        for (pobj = ch->carrying; pobj; pobj = pobj_next)
        {
                pobj_next = pobj->next_content;

                if (pobj->deleted)
                        continue;

                if (pobj->item_type == ITEM_CLAN_OBJECT || (ch->level < pobj->level && pobj->item_type != ITEM_KEY))
                {
                        obj_from_char(pobj);
                        obj_to_room(pobj, get_room_index(ROOM_VNUM_DONATION_4));
                }
        }
}

/* Report logout success without accessing the character after extraction. */
static bool quit_char(CHAR_DATA *ch, char *deleting_id)
{
        DESCRIPTOR_DATA *d;
        char buf[MAX_STRING_LENGTH];

        if (IS_NPC(ch))
        {
                send_to_char("Wimping out eh?  Mobs can't quit!\n\r", ch);
                return FALSE;
        }

        if (!ch->in_room)
        {
                bug("Extract_char: NULL.", 0);
                return FALSE;
        }

        if (ch->position == POS_FIGHTING)
        {
                send_to_char("No way! You are fighting.\n\r", ch);
                return FALSE;
        }

        if (ch->position < POS_STUNNED)
        {
                send_to_char("You're not DEAD yet... lie still!\n\r", ch);
                return FALSE;
        }

        if (tournament_status == TOURNAMENT_STATUS_RUNNING
        &&  is_entered_in_tournament(ch) && is_still_alive_in_tournament(ch))
        {
                send_to_char("You can't quit from a tournament!  Recall to leave.\n\r", ch);
                return FALSE;
        }

        /* check for auctioning items.... */
        if (auction->item)
        {
                if (ch == auction->buyer)
                {
                        send_to_char("Wait until you have bought the item on auction.\n\r", ch);
                        return FALSE;
                }
                else if (ch == auction->seller)
                {
                        send_to_char("Wait until you have sold the item on auction.\n\r", ch);
                        return FALSE;
                }
        }

        if (!pet_can_quit(ch))
                return FALSE;

        /* Apply tournament changes only after all refusal checks. */
        if (tournament_status != TOURNAMENT_STATUS_FINISHED
        &&  is_entered_in_tournament(ch))
                remove_from_tournament(ch);

        if (ch == tournament_host && tournament_status != TOURNAMENT_STATUS_NONE)
        {
                if (tournament_status != TOURNAMENT_STATUS_FINISHED)
                        tournament_message("The tournament has been cancelled!", ch);
                tournament_init();
        }

        donate_quit_items(ch);

        /* check for mounted player */
        if (ch->mount)
                do_dismount(ch, "");

        if (ch->level >= 2 && !save_char_obj(ch))
        {
                send_to_char("Your character couldn't be saved. Please try quitting again.\n\r", ch);
                return FALSE;
        }
        if (deleting_id)
                strcpy(deleting_id, ch->pcdata->map_blocked ? "" : ch->pcdata->char_id);

        send_to_char("You bid farewell to the Dragons Domain.\n\r", ch);
        send_to_char("{RDon't worry though, they'll be here, plotting their revenge...\n\r\n\r{x", ch);

        ch->pcdata->has_quit = TRUE; /* To suppress eq aff wearoffs */

        /* modified by geoff so wizinvis gods are not seen departing :)  */
        if (!IS_SET(ch->act, PLR_WIZINVIS))
        {
                act("$n has left the game.", ch, NULL, NULL, TO_ROOM);
                sprintf(buf, "%s has left the Domain of Dragons.", ch->name);
                do_info(ch, buf);
        }

        sprintf(log_buf, "%s has quit.", ch->name);
        log_string(log_buf);

        /* Free note that might be there somehow */
        if (ch->pcdata->in_progress)
                free_note(ch->pcdata->in_progress);

        d = ch->desc;

        /* Nullify descriptor's character pointer before extract_char to prevent
         * webgate from accessing freed memory after interpret() returns */
        if (d)
                d->character = NULL;

        extract_char(ch, TRUE);

        if (d)
                close_socket(d);

        return TRUE;
}

void do_save(CHAR_DATA *ch, char *argument)
{
        if (IS_NPC(ch))
                return;

        if (ch->level < 2)
        {
                send_to_char("You must be at least second level to save.\n\r", ch);
                return;
        }

        if (save_char_obj(ch))
                send_to_char("Ok.\n\r", ch);
        else
                send_to_char("Your character couldn't be saved. Please try again.\n\r", ch);
        return;
}

void do_follow(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Follow whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_CHARM) && ch->master)
        {
                act("But you'd rather follow $N!", ch, NULL, ch->master, TO_CHAR);
                return;
        }

        /* Keep temporary summons tied to their master while in use. */
        if (IS_NPC(ch) && ch->master
        &&  IS_SET(ch->act, ACT_DIE_IF_MASTER_GONE)
        &&  victim != ch->master
        &&  (victim != ch || ch->fighting))
        {
                act("But you'd rather follow $N!", ch, NULL, ch->master, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                if (!ch->master)
                {
                        send_to_char("You already follow yourself.\n\r", ch);
                        return;
                }
                stop_follower(ch);
                return;
        }

        /* Immortals can follow and be followed by whomsoever. -Owl 2/2/08 */

        if ((ch->level - victim->level < -11 || ch->level - victim->level > 11) && (!(ch->level > LEVEL_HERO)) && (!(victim->level > LEVEL_HERO)))
        {
                send_to_char("You are not of the right calibre to follow.\n\r", ch);
                return;
        }

        if (ch->master)
                stop_follower(ch);

        add_follower(ch, victim);
        return;
}

void add_follower(CHAR_DATA *ch, CHAR_DATA *master)
{
        if (ch->master)
        {
                bug("Add_follower: non-null master.", 0);
                return;
        }

        ch->master = master;
        ch->leader = NULL;

        if (can_see(master, ch) && master->mount != ch)
                act("$n now follows you.", ch, NULL, master, TO_VICT);

        act("You now follow $N.", ch, NULL, master, TO_CHAR);

        return;
}

void stop_follower(CHAR_DATA *ch)
{
        CHAR_DATA *gch;
        CHAR_DATA *master;

        if (!ch->master)
        {
                bug("Stop_follower: null master.", 0);
                return;
        }

        /* Spell cleanup can re-enter follower cleanup. Detach first. */
        master = ch->master;
        pet_detach(ch);
        ch->master = NULL;

        if (IS_AFFECTED(ch, AFF_CHARM))
        {
                REMOVE_BIT(ch->affected_by, AFF_CHARM);
                affect_strip(ch, gsn_charm_person);
                affect_strip(ch, gsn_domination);
        }

        if (IS_NPC(ch) && ch->rider)
                strip_mount(ch->rider);

        if (can_see(master, ch))
                act("$n stops following you.", ch, NULL, master, TO_VICT);
        act("You stop following $N.", ch, NULL, master, TO_CHAR);
        ch->leader = NULL;

        if (!IS_NPC(ch))
                ch->pcdata->group_leader = NULL;

        for (gch = char_list; gch; gch = gch->next)
        {
                if (!IS_NPC(gch) && gch->pcdata->group_leader == ch)
                        gch->pcdata->group_leader = NULL;
        }

        return;
}

void die_follower(CHAR_DATA *ch, char *name)
{
        CHAR_DATA *fch;

        if (ch->master)
                stop_follower(ch);

        ch->leader = NULL;

        for (fch = char_list; fch; fch = fch->next)
        {
                if (fch->deleted)
                        continue;
                if (fch->master == ch)
                        stop_follower(fch);
                if (fch->leader == ch)
                        fch->leader = NULL;
                if (!IS_NPC(fch) && fch->pcdata->group_leader == ch)
                        fch->pcdata->group_leader = NULL;
        }

        return;
}

void do_order(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        CHAR_DATA *och;
        CHAR_DATA *och_next;
        char arg[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        bool found;
        bool fAll;
        bool unheard = FALSE;

        argument = one_argument(argument, arg);
        one_argument(argument, arg2);

        if (!str_prefix(arg2, "mpoload") || !str_prefix(arg2, "mptransfer") || !str_prefix(arg2, "mpmload") || !str_prefix(arg2, "mptransfergroup") || !str_prefix(arg2, "mpforce") || !str_prefix(arg2, "mpecho") || !str_prefix(arg2, "mpechoat") || !str_prefix(arg2, "mpechoaround") || !str_prefix(arg2, "mpkill") || !str_prefix(arg2, "mppurge") || !str_prefix(arg2, "mppeace") || !str_prefix(arg2, "mpotimer") || !str_prefix(arg2, "mpcost") || !str_prefix(arg2, "oclanitem") || !str_prefix(arg2, "cast") || !str_prefix(arg2, "murder") || !str_prefix(arg2, "dirt") || !str_prefix(arg2, "flukeslap") || !str_prefix(arg2, "kick"))
        {
                return;
        }

        if (arg[0] == '\0' || argument[0] == '\0')
        {
                send_to_char("Order whom to do what?\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_CHARM))
        {
                send_to_char("You feel like taking, not giving, orders.\n\r", ch);
                return;
        }

        if (!str_cmp(arg, "all"))
        {
                fAll = TRUE;
                victim = NULL;
        }
        else
        {
                fAll = FALSE;
                if (!(victim = get_char_room(ch, arg)))
                {
                        send_to_char("They aren't here.\n\r", ch);
                        return;
                }

                if (victim == ch)
                {
                        send_to_char("Aye aye, right away!\n\r", ch);
                        return;
                }

                if (!IS_NPC(victim) || victim->master != ch)
                {
                        send_to_char("Do it yourself!\n\r", ch);
                        return;
                }
        }

        found = FALSE;

        for (och = ch->in_room->people; och; och = och_next)
        {
                och_next = och->next_in_room;

                if (och->deleted)
                        continue;

                if (!IS_NPC(och))
                        continue;

                if (och->master == ch && (fAll || och == victim))
                {
                        if (!can_hear(och))
                        {
                                act("$N can't hear your order.", ch, NULL, och, TO_CHAR);
                                unheard = TRUE;
                                continue;
                        }
                        found = TRUE;
                        act("$n orders you to '$t'.", ch, argument, och, TO_VICT);
                        if (!och->rider)
                                interpret_ordered(och, argument, ch);
                }
        }

        if (found)
                send_to_char("Ok.\n\r", ch);
        else if (!unheard)
                send_to_char("You have no followers here.\n\r", ch);

        return;
}

void do_group(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        CHAR_DATA *gch;
        char buf[MAX_STRING_LENGTH];
        char buf1[MAX_INPUT_LENGTH];
        char arg[MAX_INPUT_LENGTH];
        int npc_count;

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                CHAR_DATA *leader;

                leader = (ch->leader) ? ch->leader : ch;
                sprintf(buf1, "%s's group:", leader->name);
                sprintf(buf, "{W%-30s{x       Hits       Mana       Move  Exp needed\n\r"
                             "---------------------------------------------------------------------------\n\r",
                        buf1);
                send_to_char(buf, ch);

                for (gch = char_list; gch; gch = gch->next)
                {
                        if (gch->deleted)
                                continue;

                        if (is_same_group(gch, ch))
                        {
                                if (IS_NPC(gch))
                                {
                                        sprintf(buf, "[{W%3d Mob{x] {B%-21s{x {%c%4d{x/%4d  {%c%4d{x/%4d  {%c%4d{x/%4d\n\r",
                                                gch->level,
                                                capitalize_initial(PERS(gch, ch)),
                                                gch->hit < effective_max_hit(gch) / 10 ? 'R' : 'G',
                                                gch->hit, effective_max_hit(gch),
                                                gch->mana < effective_max_mana(gch) / 10 ? 'R' : 'C',
                                                gch->mana, effective_max_mana(gch),
                                                gch->move < gch->max_move / 10 ? 'R' : 'Y',
                                                gch->move, gch->max_move);
                                }
                                else
                                {
                                        sprintf(buf, "[{W%3d %s{x] {C%-12s{x{c%8s{x  {%c%4d{x/%4d  {%c%4d{x/%4d  {%c%4d{x/%4d  %10d\n\r",
                                                gch->level,
                                                IS_NPC(gch) ? "Mob" : gch->sub_class ? sub_class_table[gch->sub_class].who_name
                                                                                     : class_table[gch->class].who_name,
                                                capitalize_initial(PERS(gch, ch)),
                                                (gch->pcdata->group_leader == gch) ? "(leads)" : "",
                                                gch->hit < (aggravated_healing_limit(gch)) / 10 ? 'R' : 'G',
                                                gch->hit, aggravated_healing_limit(gch),
                                                gch->mana < effective_max_mana(gch) / 10 ? 'R' : 'C',
                                                gch->mana, effective_max_mana(gch),
                                                gch->move < gch->max_move / 10 ? 'R' : 'Y',
                                                gch->move, gch->max_move,
                                                (gch->level >= LEVEL_HERO)
                                                    ? 0
                                                    : level_table[gch->level].exp_total - gch->exp);
                                }
                                send_to_char(buf, ch);
                        }
                }
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (ch->master || (ch->leader && ch->leader != ch))
        {
                send_to_char("But you are following someone else!\n\r", ch);
                return;
        }

        if (victim->master != ch && ch != victim)
        {
                act("$N isn't following you.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (is_same_group(victim, ch) && ch != victim)
        {
                victim->leader = NULL;
                /* group leader removal */
                if (!IS_NPC(victim))
                        victim->pcdata->group_leader = NULL;

                for (gch = char_list; gch; gch = gch->next)
                {
                        if (!IS_NPC(gch) && gch->pcdata->group_leader == victim)
                                gch->pcdata->group_leader = NULL;
                }

                act("You remove $N from your group.", ch, NULL, victim, TO_CHAR);
                act("$n removes you from $s group.", ch, NULL, victim, TO_VICT);
                act("$n removes $N from $s group.", ch, NULL, victim, TO_NOTVICT);
                return;
        }

        if (((ch->level - victim->level < -11) || (ch->level - victim->level > 11)) && !(ch->level > LEVEL_HERO) && !(victim->level > LEVEL_HERO))
        {
                act("$N cannot join your group.", ch, NULL, victim, TO_CHAR);
                act("You cannot join $n's group.", ch, NULL, victim, TO_VICT);
                act("$N cannot join $n's group.", ch, NULL, victim, TO_NOTVICT);
                return;
        }

        /*  Limit number of NPCs in group; Gezhp  */
        npc_count = 0;
        for (gch = char_list; gch; gch = gch->next)
        {
                if (gch->deleted)
                        continue;
                if (is_same_group(gch, ch) && IS_NPC(gch))
                        npc_count++;
        }
        if (IS_NPC(victim) && npc_count > 5)
        {
                send_to_char("You can't have any more NPCs in your group.\n\r", ch);
                return;
        }

        victim->leader = ch;

        if (!IS_NPC(victim) && !IS_NPC(ch))
                victim->pcdata->group_leader = ch->pcdata->group_leader;

        act("$N joins your group.", ch, NULL, victim, TO_CHAR);
        act("You join $n's group.", ch, NULL, victim, TO_VICT);
        act("$N joins $n's group.", ch, NULL, victim, TO_NOTVICT);
        return;
}

/*
 * do_group_order
 * Shade August 99
 *
 * This function moves the named person to the front
 * of the group.  Currently there will be only one
 * person at the front and everyone else in the group
 * will be equal.
 */

void do_group_order(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        CHAR_DATA *gch;
        char arg[MAX_INPUT_LENGTH];

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Who should take the lead?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They're not here.\n\r", ch);
                return;
        }

        if (IS_NPC(victim))
        {
                send_to_char("Mobs cannot be group leaders.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
        {
                send_to_char("Groups may not be led by the non-corporeal.\n\r", ch);
                return;
        }

        if (!is_same_group(ch, victim))
        {
                send_to_char("They're not in your group.\n\r", ch);
                return;
        }

        for (gch = char_list; gch; gch = gch->next)
        {
                if (gch->deleted)
                        continue;

                if (is_same_group(gch, ch) && !IS_NPC(gch))
                {
                        gch->pcdata->group_leader = victim;
                        if (gch != victim)
                                act("$N takes the lead.", gch, NULL, victim, TO_CHAR);
                        else
                                send_to_char("You take the lead.\n\r", gch);
                }
        }

        return;
}

/*
 * do_group_leader
 * Returns current group leader
 */
void do_group_leader(CHAR_DATA *ch, char *argument)
{
        char buf[MAX_STRING_LENGTH];

        if (IS_NPC(ch))
                return;

        if (ch->pcdata->group_leader)
        {
                if (ch->pcdata->group_leader == ch)
                        send_to_char("You are, genius!\n\r", ch);
                else
                {
                        sprintf(buf, "%s is leading the group.\n\r",
                                ch->pcdata->group_leader->name);
                        send_to_char(buf, ch);
                }
        }
        else
                send_to_char("You have no group leader.\n\r", ch);
}

void do_tellmode(CHAR_DATA *ch, char *argument)
{
        if (IS_NPC(ch))
                return;

        if (IS_SET(ch->act, PLR_NO_TELL))
        {
                REMOVE_BIT(ch->act, PLR_NO_TELL);
                send_to_char("You will now hear tells again.\n\r", ch);
        }
        else
        {
                SET_BIT(ch->act, PLR_NO_TELL);
                send_to_char("You no longer hear tells.\n\r", ch);
        }

        gmcp_send_channel_state(ch);
}

void do_gag(CHAR_DATA *ch, char *argument)
{
        if (IS_NPC(ch))
                return;

        if (!ch->gag)
        {
                send_to_char("Normal gagging: You're now gagging some combat messages.\n\r", ch);
                ch->gag = 1;
        }
        else if (ch->gag == 1)
        {
                send_to_char("Heavy gagging: You're now gagging many combat messages.\n\r", ch);
                ch->gag = 2;
        }
        else
        {
                send_to_char("Combat message gagging is now off.\n\r", ch);
                ch->gag = 0;
        }
}

/*
 * do_quiet Shade / Gezhp
 */
void do_quiet(CHAR_DATA *ch, char *argument)
{
        if (IS_NPC(ch))
                return;

        if (ch->silent_mode)
        {
                send_to_char("Silent mode off.\n\r", ch);
                ch->silent_mode = 0;
        }
        else
        {
                send_to_char("Silent mode on.\n\r", ch);
                ch->silent_mode = 1;
        }

        gmcp_send_channel_state(ch);
}

/*
 * 'Split' originally by Gnort, God of Chaos.
 */
void do_split(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        int64_t amount;
        char *end;

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Split how much?\n\r", ch);
                return;
        }

        errno = 0;
        amount = strtoll(arg, &end, 10);

        if (errno == ERANGE || end == arg || *end != '\0' || amount < 0)
        {
                send_to_char("Your group wouldn't like that.\n\r", ch);
                return;
        }

        if (amount == 0)
        {
                send_to_char("You hand out zero coins, but no one notices.\n\r", ch);
                return;
        }

        if (total_coins_char(ch) < amount)
        {
                send_to_char("You don't have that many coins.\n\r", ch);
                return;
        }

        split_group_coins(ch, amount, NULL);
}

static bool gets_coin_share(CHAR_DATA *member, CHAR_DATA *ch, bool automatic)
{
        return !member->deleted && (!automatic || !IS_NPC(member))
            && is_same_group(member, ch);
}

/* For AUTOSPLIT the pickup has already succeeded. If anyone's share
 * won't fit, the collector keeps the entire haul. */
void split_group_coins(CHAR_DATA *ch, int64_t amount, const COIN_DATA *before_loot)
{
        CHAR_DATA *gch;
        char buf[MAX_STRING_LENGTH];
        int members;
        bool automatic = before_loot != NULL;
        int64_t share;
        int64_t extra;
        CHAR_DATA after_split;
        struct split_balance
        {
                CHAR_DATA *member;
                COIN_DATA coins;
        } *balances;
        int planned;
        int i;

        if (!ch->in_room || ch->deleted)
                return;

        members = 0;

        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
        {
                if (gets_coin_share(gch, ch, automatic))
                        members++;
        }

        if (members < 2)
        {
                if (!automatic)
                        send_to_char("Just keep it all.\n\r", ch);
                return;
        }

        share = amount / members;
        extra = amount % members;

        if (share == 0)
        {
                if (!automatic)
                        send_to_char("Don't even bother, cheapskate.\n\r", ch);
                return;
        }

        /* Stage the complete split so a later member cannot lose earlier shares. */
        if ((size_t)members > SIZE_MAX / sizeof(*balances)
        ||  !(balances = malloc((size_t)members * sizeof(*balances))))
        {
                send_to_char(automatic ? "Autosplit failed. You keep all the coins.\n\r"
                                       : "Just keep it all.\n\r", ch);
                return;
        }
        planned = 0;
        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
        {
                if (!gets_coin_share(gch, ch, automatic))
                        continue;

                after_split = *gch;
                if (gch == ch && automatic)
                {
                        /* Only make change from the loot. */
                        after_split.plat = before_loot->plat;
                        after_split.gold = before_loot->gold;
                        after_split.silver = before_loot->silver;
                        after_split.copper = before_loot->copper;
                }

                if ((gch == ch && !automatic && !coins_from_char(amount, &after_split))
                ||  !coins_to_char(gch == ch ? share + extra : share, &after_split, COINS_ADD)
                ||  (automatic && (int64_t)after_split.carry_weight + after_split.coin_weight
                                  > can_carry_w(gch)))
                {
                        if (automatic)
                                send_to_char("Someone can't carry their share. You keep all the coins.\n\r", ch);
                        else
                                send_to_char(gch == ch
                                    ? "You cannot carry that many coins.\n\r"
                                    : "They cannot carry that many coins.\n\r", ch);
                        free(balances);
                        return;
                }
                balances[planned].member = gch;
                balances[planned].coins.plat = after_split.plat;
                balances[planned].coins.gold = after_split.gold;
                balances[planned].coins.silver = after_split.silver;
                balances[planned].coins.copper = after_split.copper;
                planned++;
        }

        /* No callbacks occur between the completed plans and their commit. */
        for (i = 0; i < planned; i++)
        {
                gch = balances[i].member;
                gch->plat = balances[i].coins.plat;
                gch->gold = balances[i].coins.gold;
                gch->silver = balances[i].coins.silver;
                gch->copper = balances[i].coins.copper;
                calc_coin_weight(gch);
        }

        sprintf(buf, automatic
                ? "You split the loot worth %lld copper. Your share is %lld copper.\n\r"
                : "You split %lld coppers worth of coins.  Your share is %lld coins.\n\r",
                (long long)amount, (long long)(share + extra));
        send_to_char(buf, ch);

        sprintf(buf, automatic
                ? "$n splits the loot worth %lld copper. Your share is %lld copper."
                : "$n splits %lld coppers worth of coins.  Your share is %lld coins.",
                (long long)amount, (long long)share);

        for (i = 0; i < planned; i++)
        {
                gch = balances[i].member;
                if (gch != ch)
                        act(buf, ch, NULL, gch, TO_VICT);
        }
        free(balances);
        return;
}

void do_gtell(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *gch;
        char buf[MAX_STRING_LENGTH];
        int position;

        if (is_silenced(ch))
        {
                send_to_char("You are mute. Sssh.\n\r", ch);
                return;
        }

        if (argument[0] == '\0')
        {
                send_to_char("Tell your group what?\n\r", ch);
                return;
        }

        /* No dollar signs thanks: problems with act */
        for (position = 0; position < strlen(argument); position++)
                if (argument[position] == '$')
                        argument[position] = '-';

        /* Note use of send_to_char, so gtell works on sleepers */
        for (gch = char_list; gch; gch = gch->next)
        {
                sprintf(buf, "%s%s tells the group '%s'$R",
                        color_table_8bit[get_colour_index_by_code(gch->colors[COLOR_TELL])].act_code, ch->name, argument);
                position = gch->position;
                gch->position = POS_STANDING;

                if (is_same_group(gch, ch))
                {
                        act(buf, gch, NULL, NULL, TO_CHAR);

                        if (gch->desc)
                        {
                                gmcp_send_comm(
                                        gch->desc,
                                        ch,
                                        gch,
                                        "group",
                                        argument);
                        }
                }

                gch->position = position;
        }

        return;
}

bool is_same_group(CHAR_DATA *ach, CHAR_DATA *bch)
{
        if (ach->leader)
                ach = ach->leader;
        if (bch->leader)
                bch = bch->leader;
        return ach == bch;
}

bool is_group_members_mount(CHAR_DATA *mount, CHAR_DATA *ch)
{
        /*
         *  Check if a mob in the room is being mounted by a
         *  member of a character's group.  Gezhp 2000.
         */

        CHAR_DATA *victim;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (is_same_group(ch, victim) && !IS_NPC(victim) && victim->mount == mount)
                        return TRUE;
        }

        return FALSE;
}

void talk_auction(char *argument)
{
        DESCRIPTOR_DATA *d;
        char buf[MAX_STRING_LENGTH];
        char coloured[MAX_STRING_LENGTH];
        CHAR_DATA *original;

        for (d = descriptor_list; d != NULL; d = d->next)
        {
                original = d->original ? d->original : d->character;

                if (d->connected == CON_PLAYING && d->character && original
                &&  !original->silent_mode && !IS_SET(original->deaf, CHANNEL_AUCTION))
                {
                        int colour_index = get_colour_index_by_code(original->colors[COLOR_AUCTION]);

                        if (colour_index < 0 || colour_index >= MAX_8BIT_COLORS)
                                colour_index = 0;

                        if (IS_AWAKE(original))
                        {
                                /* A switched player has no descriptor on their original body. */
                                snprintf(buf, sizeof buf, "%sAUCTION: %s<0>\n\r",
                                         color_table_8bit[colour_index].act_code, argument);
                                colourconv_8bit(coloured, buf, d->character);
                                write_to_buffer(d, coloured, 0);
                                gmcp_send_comm(
                                        d,
                                        NULL,
                                        original,
                                        "auction",
                                        argument);
                        }

                        media_notify_channel(
                                original,
                                CHANNEL_AUCTION);
                }
        }
}

void server_message(const char *text)
{
        char buf[MAX_STRING_LENGTH];
        DESCRIPTOR_DATA *d;
        CHAR_DATA *ch;

        if (!text)
                return;

        for (d = descriptor_list; d; d = d->next)
        {
                ch = d->original ? d->original : d->character;

                if (d->connected == CON_PLAYING && !IS_SET(ch->deaf, CHANNEL_SERVER) && ch->level > L_DIR)
                {
                        sprintf(buf, "%s[Server] $t$R",
                                color_table_8bit[get_colour_index_by_code(ch->colors[COLOR_SERVER])].act_code);
                        act(buf, ch, text, NULL, TO_CHAR);

                        if (IS_AWAKE(ch))
                        {
                                gmcp_send_comm(
                                        d,
                                        NULL,
                                        ch,
                                        "server",
                                        text);
                        }
                }
        }
}

/*
 * 'Review' channel recall command and related functions; Gezhp 2001
 */

static void review_tells(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *owner = comm_identity(ch);
        struct tell_history *history;
        const char *colour;
        const char *usage = "Syntax: review tells [number|name|clear]\n\r";
        char option[MAX_INPUT_LENGTH];
        char line[MAX_STRING_LENGTH];
        char wrapped[MAX_STRING_LENGTH];
        char *page = NULL;
        size_t length = 0, capacity = 0;
        int limit = REVIEW_BUFFER_LENGTH;
        int shown = 0;

        if (IS_NPC(owner) || !ch->desc)
                return;
        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        argument = one_argument(argument, option);
        if (*argument)
        {
                send_to_char(usage, ch);
                return;
        }
        if (!str_cmp(option, "clear"))
        {
                free_tell_history(owner->pcdata);
                send_to_char("You clear your tell history.\n\r", ch);
                return;
        }
        if (*option && !isalpha((unsigned char)option[0]))
        {
                char *end;
                long n = strtol(option, &end, 10);

                if (*end || n < 1 || n > REVIEW_BUFFER_LENGTH)
                {
                        snprintf(line, sizeof(line), "Choose a number from 1 to %d.\n\r",
                                 REVIEW_BUFFER_LENGTH);
                        send_to_char(line, ch);
                        return;
                }
                limit = (int)n;
                option[0] = '\0';
        }

        history = owner->pcdata->tells;
        if (!history || !history->count)
        {
                send_to_char("You have no tells to review.\n\r", ch);
                return;
        }

        if (!append_paged_text(&page, &length, &capacity, "---- Reviewing your tells ----\n\r\n\r"))
                goto failed;

        colour = tell_colour(owner);
        for (int offset = UMIN(history->count, limit); offset > 0; offset--)
        {
                int i = (history->next + REVIEW_BUFFER_LENGTH - offset) % REVIEW_BUFFER_LENGTH;
                const struct tell_entry *entry = &history->entries[i];
                struct tm local;
                char stamp[6];
                int n;

                if (*option && str_cmp(option, entry->peer))
                        continue;

                if (!localtime_r(&entry->when, &local)
                ||  !strftime(stamp, sizeof(stamp), "%H:%M", &local))
                        strcpy(stamp, "--:--");

                if (entry->outgoing)
                        n = snprintf(line, sizeof(line), "<8>[%s]{x %sYou tell {W%s{x%s '%s'{x",
                                     stamp, colour, entry->peer, colour, entry->text);
                else
                        n = snprintf(line, sizeof(line), "<8>[%s]{x {W%s{x%s tells you '%s'{x",
                                     stamp, capitalize_initial(entry->peer), colour, entry->text);

                if (n < 0 || (size_t)n >= sizeof(line)
                ||  !format_paragraph(wrapped, sizeof(wrapped), line, 8)
                ||  !append_paged_text(&page, &length, &capacity, wrapped))
                        goto failed;
                shown++;
        }

        if (!shown)
                send_to_char("No tells match that name.\n\r", ch);
        else
        {
                if (!append_paged_text(&page, &length, &capacity, "\n\r---- Review ends ----\n\r"))
                        goto failed;
                send_to_char_paged(page, ch);
        }
        free(page);
        return;

failed:
        free(page);
        send_to_char("Unable to display your tells right now.\n\r", ch);
}

void do_replay(CHAR_DATA *ch, char *argument)
{
        review_tells(ch, argument);
}

void do_review(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        char buf[MAX_INPUT_LENGTH];
        int i, j;
        char *when;
        bool found = FALSE;

        const char *usage = "Syntax: review <<chat|music|shout|info|arena|immtalk|dirtalk|clan|newbie>\n\r"
                            "        review tells [number|name|clear]\n\r";

        const char *channels[] =
            {
                "chat",
                "music",
                "shout",
                "info",
                "arena",
                "immtalk",
                "dirtalk",
                "newbie"};

        char *rest = one_argument(argument, arg);
        if (!str_cmp(arg, "tell") || !str_cmp(arg, "tells"))
        {
                review_tells(ch, rest);
                return;
        }

        if (IS_NPC(ch))
                return;

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (argument[0] == '\0')
        {
                send_to_char(usage, ch);
                return;
        }

        when = ctime(&current_time);
        when[strlen(when) - 9] = '\0';

        for (i = 0; i < REVIEW_CHANNEL_COUNT; i++)
        {
                if (!is_name(arg, (char *)channels[i]))
                        continue;

                if (i == REVIEW_SHOUT && !can_hear(ch))
                {
                        send_to_char("You can't hear anyone shouting.\n\r", ch);
                        return;
                }
                if ((i == REVIEW_IMMTALK && ch->pcdata->learned[gsn_immtalk] < 100) || (i == REVIEW_DIRTALK && ch->pcdata->learned[gsn_dirtalk] < 100) || (i == REVIEW_NEWBIE && ch->level > 4 && ch->level < 100 && !IS_SET(ch->act, PLR_GUIDE)))
                {
                        send_to_char("You're not authorized to review that channel.\n\r", ch);
                        return;
                }

                for (j = REVIEW_BUFFER_LENGTH - 1; j >= 0; j--)
                {
                        if (review_buffer_public[i][j].buffer[0] == '\0' || review_buffer_public[i][j].timestamp < ch->pcdata->review_stamp)
                                continue;

                        if (!found)
                        {
                                sprintf(buf, "---- Reviewing the %s channel ----\n\r", channels[i]);
                                send_to_char(buf, ch);
                                found = TRUE;
                        }

                        send_paragraph_to_char(review_buffer_public[i][j].buffer, ch, 16);
                }

                if (!found)
                {
                        send_to_char("There is nothing to review for that channel.\n\r", ch);
                        return;
                }

                sprintf(buf, "%s  is the current time\n\r---- Review ends ----\n\r",
                        &when[4]);
                send_to_char(buf, ch);
                return;
        }

        if (is_name(arg, "clan"))
        {
                if (!ch->clan)
                {
                        send_to_char("You are not in a clan.\n\r", ch);
                        return;
                }

                if (review_buffer_clan[ch->clan][0].buffer[0] == '\0')
                {
                        send_to_char("There is nothing to review for that channel.\n\r", ch);
                        return;
                }

                for (j = REVIEW_BUFFER_LENGTH - 1; j >= 0; j--)
                {
                        if (review_buffer_clan[ch->clan][j].buffer[0] == '\0' || review_buffer_clan[ch->clan][j].timestamp < ch->pcdata->review_stamp)
                                continue;

                        if (!found)
                        {
                                sprintf(buf, "---- Reviewing the %s clan channel ----\n\r",
                                        clan_table[ch->clan].who_name);
                                send_to_char(buf, ch);
                                found = TRUE;
                        }

                        send_paragraph_to_char(review_buffer_clan[ch->clan][j].buffer, ch, 16);
                }

                sprintf(buf, "%s  is the current time\n\r---- Review ends ----\n\r",
                        &when[4]);
                send_to_char(buf, ch);
                return;
        }

        send_to_char(usage, ch);
}

static void record_review(struct review_data *history, const char *speaker,
                          const char *text)
{
        const char *when = ctime(&current_time);
        char *entry;
        size_t len, end;

        memmove(&history[1], &history[0],
                (REVIEW_BUFFER_LENGTH - 1) * sizeof(*history));
        entry = history[0].buffer;
        if (speaker)
                snprintf(entry, REVIEW_BUFFER_SIZE - 4, "%.12s  {W%s{x: %s",
                         when ? when + 4 : "", speaker, text);
        else
                snprintf(entry, REVIEW_BUFFER_SIZE - 4, "%.12s  %s",
                         when ? when + 4 : "", text);

        len = strlen(entry);
        /* Do not let a trailing partial brace code consume the reset. */
        end = len;
        if (end > 0 && (entry[end - 1] == '{' || entry[end - 1] == '}'))
        {
                while (end > 0 && entry[end - 1] == entry[len - 1])
                        end--;
                len -= (len - end) % 2;
        }
        memcpy(entry + len, "{x\n\r", sizeof("{x\n\r"));
        history[0].timestamp = current_time;
}

void add_to_public_review_buffer(CHAR_DATA *ch, int channel, char *text)
{
        const char *speaker = NULL;

        if (channel < 0 || channel >= REVIEW_CHANNEL_COUNT || !text || !*text)
                return;

        if (ch)
                speaker = IS_NPC(ch) ? capitalize_initial(ch->short_descr)
                        : IS_SET(ch->act, PLR_WIZINVIS) ? "Someone" : ch->name;

        record_review(review_buffer_public[channel], speaker, text);
}

void add_to_clan_review_buffer(CHAR_DATA *ch, int clan, char *text)
{
        if (IS_NPC(ch) || clan < 1 || clan >= MAX_CLAN || !text || !*text)
                return;

        record_review(review_buffer_clan[clan], ch->name, text);
}

/*
 * Suicide; Gezhp 2001
 */

void do_suicid(CHAR_DATA *ch, char *argument)
{
        if (IS_NPC(ch))
                return;

        send_to_char("You must spell it out if you want to commit suicide.\n\r", ch);
}

void do_suicide(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];

        if (IS_NPC(ch))
                return;

        if (IS_SET(ch->in_room->room_flags, ROOM_PLAYER_KILLER))
        {
                send_to_char("You may not commit suicide in the Arena.\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        if (arg[0] == '\0' || !ch->pcdata->suicide_code)
        {
                ch->pcdata->suicide_code = number_range(10000, 99999);

                sprintf(buf, "{RYou contemplate suicide.{x\n\r"
                             "To end your life, you must type 'SUICIDE %d'.\n\r",
                        ch->pcdata->suicide_code);
                send_to_char(buf, ch);
                return;
        }

        if (!is_number(arg) || atoi(arg) != ch->pcdata->suicide_code)
        {
                sprintf(buf, "To end your life, you must type 'SUICIDE %d'.\n\r",
                        ch->pcdata->suicide_code);
                send_to_char(buf, ch);
                return;
        }

        do_chat(ch, "Goodbye cruel world!");

        act("$n offers his body to the gods of death and they greedily accept!",
            ch, NULL, NULL, TO_ROOM);
        send_to_char("You offer your body to the gods of death and they greedily accept!\n\r", ch);

        sprintf(buf, "%s has committed SUICIDE!", ch->name);
        do_info(ch, buf);

        ch->pcdata->suicide_code = 0;
        check_player_death(ch, ch);
        death_penalty(ch, ch);
        raw_kill(ch, ch, TRUE);
        send_to_char("\n\r", ch);
        do_look(ch, "");
}

/* EOF act_comm.c */
