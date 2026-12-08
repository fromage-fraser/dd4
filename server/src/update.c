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
 *  In order to use any part of this Envy Diku Mud, you must comply with   *
 *  the original Diku license in 'license.doc', the Merc license in        *
 *  'license.txt', as well as the Envy license in 'license.nvy'.           *
 *  In particular, you may not remove either of these copyright notices.   *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefitting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

#if defined(macintosh)
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <limits.h>
#include "merc.h"
#include "webgate.h"
#include "sound.h"
/*
 * Externals
 */
extern bool merc_down;
extern const int movement_loss[SECT_MAX];
extern ROOM_INDEX_DATA *room_index_hash[MAX_KEY_HASH];

/*
 * Globals
 */
bool delete_obj;
bool delete_char;

/*
 * Local functions.
 */
int hit_gain args((CHAR_DATA * ch));
int mana_gain args((CHAR_DATA * ch));
int move_gain args((CHAR_DATA * ch));
int rage_gain args((CHAR_DATA * ch));
int meter_gain args((CHAR_DATA * ch));
int engrave_gain args((CHAR_DATA * ch));
void mobile_update args((void));
void weather_update args((void));
void char_update args((void));
void obj_update args((void));
void aggr_update args((void));
void quest_update args((void)); /* Vassago - quest.c */
void msdp_update args((void));  /* <--- GMCP */
void gmcp_update args((void));  /* <--- GMCP */
void sound_sfx_update args((void)); /* <--- SFX */

/*
 * Advancement stuff.
 */

int check_stat_advance(CHAR_DATA *ch, int stat)
{
        switch (stat)
        {
        case APPLY_STR:
                if (ch->pcdata->perm_str < (21 + race_table[ch->race].str_bonus +
                                            class_table[ch->class].class_stats[0]))
                        return 1;

                break;

        case APPLY_INT:
                if (ch->pcdata->perm_int < (21 + race_table[ch->race].int_bonus +
                                            class_table[ch->class].class_stats[1]))
                        return 1;

                break;

        case APPLY_WIS:
                if (ch->pcdata->perm_wis < (21 + race_table[ch->race].wis_bonus +
                                            class_table[ch->class].class_stats[2]))
                        return 1;

                break;

        case APPLY_DEX:
                if (ch->pcdata->perm_dex < (21 + race_table[ch->race].dex_bonus +
                                            class_table[ch->class].class_stats[3]))
                        return 1;

                break;

        case APPLY_CON:
                if (ch->pcdata->perm_con < (21 + race_table[ch->race].con_bonus +
                                            class_table[ch->class].class_stats[4]))
                        return 1;

                break;
        }

        return 0;
}
static void gmcp_json_escape( char *out, const char *in, int out_size )
{
        int i;
        int j;

        if ( !out || out_size <= 0 )
                return;

        out[0] = '\0';

        if ( !in )
                return;

        j = 0;

        for ( i = 0; in[i] != '\0' && j < out_size - 1; i++ )
        {
                if ( in[i] == '"' || in[i] == '\\' )
                {
                        if ( j < out_size - 2 )
                        {
                                out[j++] = '\\';
                                out[j++] = in[i];
                        }
                }
                else if ( in[i] == '\r' || in[i] == '\n' || in[i] == '\t' )
                {
                        out[j++] = ' ';
                }
                else
                {
                        out[j++] = in[i];
                }
        }

        out[j] = '\0';
}

static void gmcp_flatten_text( char *out, const char *in, int out_size )
{
        int  i;
        int  j;
        bool last_space;

        if ( !out || out_size <= 0 )
                return;

        out[0] = '\0';

        if ( !in )
                return;

        j = 0;
        last_space = TRUE;

        for ( i = 0; in[i] != '\0' && j < out_size - 1; i++ )
        {
                if ( (unsigned char) in[i] <= ' ' )
                {
                        if ( !last_space )
                        {
                                out[j++] = ' ';
                                last_space = TRUE;
                        }
                }
                else
                {
                        out[j++] = in[i];
                        last_space = FALSE;
                }
        }

        out[j] = '\0';
}

static const char *gmcp_direction_short(int direction)
{
        static const char *const short_names[6] =
        {
                "n",
                "e",
                "s",
                "w",
                "u",
                "d"
        };

        if (direction < DIR_NORTH
        ||  direction > DIR_DOWN)
        {
                return NULL;
        }

        return short_names[direction];
}


static const char *gmcp_exit_state(EXIT_DATA *pexit)
{
        if (!pexit)
                return "open";

        if (IS_SET(pexit->exit_info, EX_WALL))
                return "wall";

        if (IS_SET(pexit->exit_info, EX_LOCKED))
                return "locked";

        if (IS_SET(pexit->exit_info, EX_CLOSED))
                return "closed";

        return "open";
}


/*
 * Return the movement points this character would normally lose by taking
 * this exit now.
 *
 * Keep this helper in step with move_char() if DD4's movement-cost rules are
 * changed later.
 */
static int gmcp_exit_cost(CHAR_DATA *ch,
                          ROOM_INDEX_DATA *from_room,
                          ROOM_INDEX_DATA *to_room)
{
        int cost;

        if (!ch || !from_room || !to_room)
                return 1;

        if (IS_IMMORTAL(ch))
                return 0;

        /*
         * move_char() currently charges one movement point while using the
         * mount affect, irrespective of the terrain calculation.
         */
        if (is_affected(ch, gsn_mount))
                return 1;

        cost =
                movement_loss[
                        UMIN(SECT_MAX - 1, from_room->sector_type)]
                +
                movement_loss[
                        UMIN(SECT_MAX - 1, to_room->sector_type)];

        /*
         * This mirrors the effective current move_char() behaviour.
         */
        if ((IS_AFFECTED(ch, AFF_NON_CORPOREAL)
        ||   IS_AFFECTED(ch, AFF_FLYING))
        &&  ((to_room->sector_type != SECT_UNDERWATER
        &&    to_room->sector_type != SECT_UNDERWATER_GROUND)
        ||   ch->form == FORM_SNAKE))
        {
                cost /= 3;
                cost = UMAX(cost, 1);
        }

        if ((to_room->sector_type == SECT_WATER_NOSWIM
        ||   to_room->sector_type == SECT_WATER_SWIM
        ||   to_room->sector_type == SECT_SWAMP
        ||   to_room->sector_type == SECT_UNDERWATER
        ||   to_room->sector_type == SECT_UNDERWATER_GROUND)
        &&  (ch->race == RACE_SAHUAGIN
        ||   ch->race == RACE_GRUNG
        ||  (to_room->sector_type != SECT_WATER_NOSWIM
        &&   IS_AFFECTED(ch, AFF_SWIM))))
        {
                cost /= 3;
                cost = UMAX(cost, 1);
        }

        if (IS_AFFECTED(ch, AFF_SLOW))
        {
                cost *= 3;
                cost = UMAX(cost, 1);
        }

        return UMAX(cost, 1);
}


static void gmcp_build_exit_details(CHAR_DATA *ch,
                                    ROOM_INDEX_DATA *room,
                                    char *out,
                                    int out_size)
{
        EXIT_DATA *pexit;
        const char *direction;
        const char *state;
        char door_escaped[MAX_INPUT_LENGTH * 2];
        int used;
        int written;
        int door;
        bool first;

        if (!out || out_size <= 0)
                return;

        out[0] = '\0';

        if (!ch || !room)
                return;

        used = 0;
        first = TRUE;

        for (door = DIR_NORTH;
             door <= DIR_DOWN;
             door++)
        {
                pexit = room->exit[door];

                if (!pexit || !pexit->to_room)
                        continue;

                direction = gmcp_direction_short(door);
                state = gmcp_exit_state(pexit);

                gmcp_json_escape(
                        door_escaped,
                        pexit->keyword
                                ? pexit->keyword
                                : "",
                        sizeof(door_escaped));

                written = snprintf(
                        out + used,
                        out_size - used,
                        "%s"
                        "\"%s\":{"
                        "\"to\":%d,"
                        "\"state\":\"%s\","
                        "\"door\":\"%s\","
                        "\"cost\":%d"
                        "}",
                        first ? "" : ",",
                        direction,
                        pexit->to_room->vnum,
                        state,
                        door_escaped,
                        gmcp_exit_cost(ch,
                                       room,
                                       pexit->to_room));

                if (written < 0
                ||  written >= out_size - used)
                {
                        bug("Gmcp_build_exit_details: "
                            "exit JSON was truncated.",
                            0);
                        break;
                }

                used += written;
                first = FALSE;
        }
}


static bool gmcp_append_room_tag(char *out,
                                 int out_size,
                                 int *used,
                                 bool *first,
                                 const char *tag)
{
        int written;

        if (!out || !used || !first || !tag)
                return FALSE;

        written = snprintf(out + *used,
                           out_size - *used,
                           "%s\"%s\"",
                           *first ? "" : ",",
                           tag);

        if (written < 0
        ||  written >= out_size - *used)
        {
                bug("Gmcp_append_room_tag: "
                    "tag JSON was truncated.",
                    0);
                return FALSE;
        }

        *used += written;
        *first = FALSE;
        return TRUE;
}


static void gmcp_build_room_tags(CHAR_DATA *ch,
                                 ROOM_INDEX_DATA *room,
                                 char *out,
                                 int out_size)
{
        CHAR_DATA *mob;
        int used;
        bool first;
        bool shop;
        bool bank;
        bool trainer;
        bool healer;
        bool questmaster;
        bool aggressive;
        bool danger;

        if (!out || out_size <= 0)
                return;

        out[0] = '\0';

        if (!ch || !room)
                return;

        shop = IS_SET(room->room_flags, ROOM_PET_SHOP);
        bank = FALSE;
        trainer = FALSE;
        healer = IS_SET(room->room_flags, ROOM_HEALING);
        questmaster = FALSE;
        aggressive = FALSE;

        for (mob = room->people;
             mob;
             mob = mob->next_in_room)
        {
                if (mob->deleted
                ||  !IS_NPC(mob)
                ||  !can_see(ch, mob))
                {
                        continue;
                }

                if (mob->pIndexData
                &&  mob->pIndexData->pShop)
                {
                        shop = TRUE;
                }

                if (IS_SET(mob->act, ACT_BANKER))
                        bank = TRUE;

                if (IS_SET(mob->act, ACT_PRACTICE)
                ||  (mob->pIndexData
                     && mob->pIndexData->skills))
                {
                        trainer = TRUE;
                }

                if (IS_SET(mob->act, ACT_IS_HEALER))
                        healer = TRUE;

                if (IS_SET(mob->act, ACT_QUESTMASTER))
                        questmaster = TRUE;

                if (IS_SET(mob->act, ACT_AGGRESSIVE))
                        aggressive = TRUE;
        }

        danger =
                IS_SET(room->room_flags, ROOM_FREEZING)
                || IS_SET(room->room_flags, ROOM_BURNING)
                || IS_SET(room->room_flags, ROOM_TOXIC)
                || (aggressive
                    && !IS_SET(room->room_flags, ROOM_SAFE));

        used = 0;
        first = TRUE;

        if (shop
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "shop"))
                return;

        if (bank
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "bank"))
                return;

        if (trainer
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "trainer"))
                return;

        if (healer
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "healer"))
                return;

        if (questmaster
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "questmaster"))
                return;

        if (IS_SET(room->room_flags, ROOM_SAFE)
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "safe"))
                return;

        if (IS_SET(room->room_flags, ROOM_PLAYER_KILLER)
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "arena"))
                return;

        if (IS_SET(room->room_flags, ROOM_VAULT)
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "vault"))
                return;

        if (IS_SET(room->room_flags, ROOM_CRAFT)
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "craft"))
                return;

        if (IS_SET(room->room_flags, ROOM_SPELLCRAFT)
        &&  !gmcp_append_room_tag(out, out_size,
                                  &used, &first, "spellcraft"))
                return;

        if (danger)
                gmcp_append_room_tag(out, out_size,
                                     &used, &first, "danger");
}


static int gmcp_area_id(ROOM_INDEX_DATA *room)
{
        if (!room || !room->area)
                return 0;

        /*
         * DD4 allocates stable room-vnum ranges per area. The area's lowest
         * room vnum therefore survives an area-title change and is a better
         * mapper key than the display name.
         */
        if (room->area->low_r_vnum > 0)
                return room->area->low_r_vnum;

        /*
         * Defensive fallback for an area whose range was not populated.
         */
        return room->vnum;
}


static void gmcp_clear_pending_arrival(protocol_t *protocol)
{
        if (!protocol)
                return;

        protocol->GMCPArrivalPending = false;
        protocol->GMCPArrivalFrom = 0;
        protocol->GMCPArrivalTo = 0;
        protocol->GMCPArrivalDirection = -1;
        protocol->GMCPArrivalKind[0] = '\0';
}


static void gmcp_update_room_arrival(DESCRIPTOR_DATA *d,
                                     ROOM_INDEX_DATA *room)
{
        protocol_t *protocol;
        ROOM_INDEX_DATA *from_room;
        EXIT_DATA *pexit;
        const char *direction_name;
        const char *kind;
        char arrival[MAX_INPUT_LENGTH];
        int old_vnum;
        int from_vnum;
        int direction;
        int door;

        if (!d || !d->pProtocol || !room)
                return;

        protocol = d->pProtocol;
        old_vnum = atoi(protocol->GMCPVariable[GMCP_ROOM_VNUM]);

        if (old_vnum == room->vnum)
        {
                /*
                 * Discard an annotation for a transition which ultimately
                 * left the character in the same room.
                 */
                if (protocol->GMCPArrivalPending
                &&  protocol->GMCPArrivalTo == room->vnum)
                {
                        gmcp_clear_pending_arrival(protocol);
                }

                return;
        }

        from_vnum = old_vnum;
        direction = -1;
        kind = old_vnum > 0
                ? "other"
                : "login";

        if (protocol->GMCPArrivalPending
        &&  protocol->GMCPArrivalTo == room->vnum)
        {
                from_vnum = protocol->GMCPArrivalFrom;
                direction = protocol->GMCPArrivalDirection;
                kind = protocol->GMCPArrivalKind[0] != '\0'
                        ? protocol->GMCPArrivalKind
                        : "other";
        }
        else if (old_vnum > 0)
        {
                /*
                 * Fallback for any ordinary move which has not been
                 * explicitly annotated. This scans the old room's outbound
                 * exits, so one-way exits are handled correctly.
                 */
                from_room = get_room_index(old_vnum);

                if (from_room)
                {
                        for (door = DIR_NORTH;
                             door <= DIR_DOWN;
                             door++)
                        {
                                pexit = from_room->exit[door];

                                if (!pexit || !pexit->to_room)
                                        continue;

                                if (pexit->to_room->vnum
                                ==  room->vnum)
                                {
                                        direction = door;
                                        kind = "walk";
                                        break;
                                }
                        }
                }
        }

        direction_name =
                gmcp_direction_short(direction);

        if (direction_name)
        {
                snprintf(
                        arrival,
                        sizeof(arrival),
                        "\"from\":%d,"
                        "\"direction\":\"%s\","
                        "\"kind\":\"%s\"",
                        from_vnum,
                        direction_name,
                        kind);
        }
        else
        {
                snprintf(
                        arrival,
                        sizeof(arrival),
                        "\"from\":%d,"
                        "\"direction\":null,"
                        "\"kind\":\"%s\"",
                        from_vnum,
                        kind);
        }

        UpdateGMCPString(d,
                         GMCP_ROOM_ARRIVAL,
                         arrival);

        gmcp_clear_pending_arrival(protocol);
}

/*
 * Stable GMCP names for DD4's equipment slots.
 *
 * The order must match WEAR_LIGHT through WEAR_RANGED_WEAPON.
 */
static const char *const gmcp_wear_slot_names[MAX_WEAR] =
{
        "light",
        "finger_l",
        "finger_r",
        "neck_1",
        "neck_2",
        "body",
        "head",
        "legs",
        "feet",
        "hands",
        "arms",
        "shield",
        "about",
        "waist",
        "wrist_l",
        "wrist_r",
        "wield",
        "hold",
        "dual",
        "float",
        "pouch",
        "ranged_weapon"
};


/*
 * Build the contents of a Char.Worn JSON array.
 *
 * Do not put the outer '[' and ']' in this buffer. WriteGMCP() supplies them
 * because GMCP_WORN_ITEMS is declared as GMCP_ARRAY.
 */
static void gmcp_build_worn_equipment(CHAR_DATA *ch,
                                      char *out,
                                      int out_size)
{
        OBJ_DATA *obj;
        char      entry[MAX_STRING_LENGTH];
        char      name_escaped[MAX_INPUT_LENGTH * 2];
        char      keywords_escaped[MAX_INPUT_LENGTH * 2];
        char      material_escaped[MAX_INPUT_LENGTH * 2];
        int       wear_loc;
        int       used;
        int       written;
        bool      first;

        if (!out || out_size <= 0)
                return;

        out[0] = '\0';

        if (!ch)
                return;

        used = 0;
        first = TRUE;

        for (wear_loc = WEAR_LIGHT;
             wear_loc < MAX_WEAR;
             wear_loc++)
        {
                obj = get_eq_char(ch, wear_loc);

                if (!obj || obj->deleted)
                        continue;

                GMCPJSONEscape(
                        name_escaped,
                        obj->short_descr ? obj->short_descr : "",
                        sizeof(name_escaped));

                GMCPJSONEscape(
                        keywords_escaped,
                        obj->name ? obj->name : "",
                        sizeof(keywords_escaped));

                GMCPJSONEscape(
                        material_escaped,
                        obj->material ? obj->material : "",
                        sizeof(material_escaped));

                written = snprintf(
                        entry,
                        sizeof(entry),
                        "%s"
                        "{"
                        "\"slot\":\"%s\","
                        "\"wear_loc\":%d,"
                        "\"instance_id\":\"%llu\","
                        "\"vnum\":%d,"
                        "\"name\":\"%s\","
                        "\"keywords\":\"%s\","
                        "\"item_type\":%d,"
                        "\"level\":%d,"
                        "\"weight\":%d,"
                        "\"identified\":%s,"
                        "\"material\":\"%s\""
                        "}",
                        first ? "" : ",",
                        gmcp_wear_slot_names[wear_loc],
                        wear_loc,
                        (unsigned long long)obj->target_id,
                        obj->pIndexData
                                ? obj->pIndexData->vnum
                                : 0,
                        name_escaped,
                        keywords_escaped,
                        obj->item_type,
                        obj->level,
                        obj->weight,
                        obj->identified
                                ? "true"
                                : "false",
                        material_escaped);

                if (written < 0
                ||  written >= (int)sizeof(entry)
                ||  used + written >= out_size)
                {
                        bug(
                                "Gmcp_build_worn_equipment: "
                                "equipment JSON was truncated.",
                                0);
                        break;
                }

                memcpy(out + used, entry, written);

                used += written;
                out[used] = '\0';
                first = FALSE;
        }

        /*
         * GMCP variables start as empty strings. Store one whitespace
         * character for an empty equipment list so the initial empty array
         * differs from the initial cache and is sent to the client.
         *
         * WriteGMCP() will produce:
         *
         *     Char.Worn [   ]
         *
         * which is valid empty-array JSON.
         */
        if (first && out_size > 1)
        {
                out[0] = ' ';
                out[1] = '\0';
        }
}

int next_stat_to_advance(CHAR_DATA *ch)
{
        const int candidates[] = {
                ch->pcdata->stat_train, class_table[ch->class].attr_prime,
                APPLY_WIS, APPLY_CON, APPLY_STR, APPLY_INT, APPLY_DEX
        };
        size_t i;

        for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++)
        {
                if (check_stat_advance(ch, candidates[i]))
                        return candidates[i];
        }

        return APPLY_NONE;
}

void advance_stat(CHAR_DATA *ch)
{
        int type;

        if (ch->level % 2)
                return;

        type = next_stat_to_advance(ch);

        switch (type)
        {
        case APPLY_STR:
                ch->pcdata->perm_str += 1;
                send_to_char("{WYou feel stronger", ch);

                if (!check_stat_advance(ch, APPLY_STR))
                        send_to_char("; your strength is at maximum", ch);

                send_to_char(".{x\n\r", ch);

                break;

        case APPLY_INT:
                ch->pcdata->perm_int += 1;
                send_to_char("{WYou feel smarter", ch);

                if (!check_stat_advance(ch, APPLY_INT))
                        send_to_char("; your intelligence is at maximum", ch);

                send_to_char(".{x\n\r", ch);

                break;

        case APPLY_WIS:
                ch->pcdata->perm_wis += 1;
                send_to_char("{WYou feel wiser", ch);

                if (!check_stat_advance(ch, APPLY_WIS))
                        send_to_char("; your wisdom is at maximum", ch);

                send_to_char(".{x\n\r", ch);

                break;

        case APPLY_DEX:
                ch->pcdata->perm_dex += 1;
                send_to_char("{WYou feel more dexterous", ch);

                if (!check_stat_advance(ch, APPLY_DEX))
                        send_to_char("; your dexterity is at maximum", ch);

                send_to_char(".{x\n\r", ch);

                break;

        case APPLY_CON:
                ch->pcdata->perm_con += 1;
                send_to_char("{WYou feel fitter", ch);

                if (!check_stat_advance(ch, APPLY_CON))
                        send_to_char("; your constitution is at maximum", ch);

                send_to_char(".{x\n\r", ch);

                break;
        }
}

void advance_base(CHAR_DATA *ch)
{
        if (ch->sub_class)
                ch->pcdata->learned[LAST_BASE_CLASS_INDEX + ch->sub_class]++;
        else
                ch->pcdata->learned[gsn_mage_base + ch->class]++;
}

void advance_level(CHAR_DATA *ch)
{
        char buf[MAX_STRING_LENGTH];
        int add_hp;
        int add_mana;
        int add_move;
        int add_rage;
        int add_phys_prac;
        int add_int_prac;
        int i;
        double tmp;

        advance_stat(ch);
        advance_base(ch);

        add_hp = con_app[get_curr_con(ch)].hitp + number_range(class_table[ch->class].hp_min, class_table[ch->class].hp_max);

        add_mana = number_range(1, 10) + ((2 * get_curr_int(ch) + get_curr_wis(ch)) / 3);

        if (!class_table[ch->class].fMana && !sub_class_table[ch->sub_class].bMana)
                add_mana /= 3;

        add_move = number_range(5, (get_curr_con(ch) + get_curr_dex(ch)) / 4);

        /* add pracs - physical = str/dex/wis avg andbonus if prime >= 27 */
        /*           - intellect = pure int/ (wis * 2)                    */

        tmp = ((double)get_curr_wis(ch) + (double)get_curr_str(ch) + (double)get_curr_dex(ch)) / 3;

        add_phys_prac = 1;
        if (tmp > 15)
        {
                add_phys_prac++;
        }
        if (tmp > 20)
        {
                add_phys_prac++;
        }
        if (tmp > 25)
        {
                add_phys_prac++;
        }

        tmp = (2 * (double)get_curr_wis(ch) + (double)get_curr_int(ch)) / 3;

        add_int_prac = 1;
        if (class_table[ch->class].fMana)
        {
                add_int_prac++;
        }
        if (ch->sub_class == SUB_CLASS_MONK || ch->sub_class == SUB_CLASS_BARD)
        {
                add_int_prac++;
        }
        if (tmp > 15)
        {
                add_int_prac++;
        }
        if (tmp > 20)
        {
                add_int_prac++;
        }
        if (tmp > 25)
        {
                add_int_prac++;
        }

        switch ((ch->sub_class == 0)
                    ? class_table[ch->class].attr_prime
                    : sub_class_table[ch->sub_class].attr_bonus)
        {
        case APPLY_STR:
                if (get_curr_str(ch) > 26)
                        add_phys_prac++;
                break;

        case APPLY_INT:
                if (get_curr_int(ch) > 26)
                        add_int_prac++;
                break;

        case APPLY_WIS:
                if (get_curr_wis(ch) > 26)
                        add_int_prac++;
                break;

        case APPLY_DEX:
                if (get_curr_dex(ch) > 26)
                        add_phys_prac++;
                break;

        case APPLY_CON:
                if (get_curr_con(ch) > 26)
                        add_phys_prac++;
                break;
        }

        sprintf(buf, "PC levels: %s.  Level: %d.  Stats: %d %d %d %d %d.  Pracs: %d Phys, %d Int.",
                ch->name,
                ch->level,
                get_curr_str(ch),
                get_curr_int(ch),
                get_curr_wis(ch),
                get_curr_dex(ch),
                get_curr_con(ch),
                add_phys_prac,
                add_int_prac);
        log_string(buf);

        add_int_prac = UMIN(5, add_int_prac);

        add_hp = UMAX(1, add_hp);
        add_mana = UMAX(1, add_mana);
        add_move = UMAX(10, add_move);
        add_rage = number_range(1, 3);

        ch->max_hit += add_hp;
        ch->max_mana += add_mana;
        ch->max_move += add_move;

        if (ch->sub_class == SUB_CLASS_VAMPIRE)
                ch->max_rage += add_rage;

        ch->pcdata->level_xp_loss = 0;

        ch->max_hit += ch->pcdata->str_prac;
        ch->max_mana += ch->pcdata->int_prac;

        if (!IS_NPC(ch))
                REMOVE_BIT(ch->act, PLR_BOUGHT_PET);

        sprintf(buf, "You gain {G%d hitpoints{x, {C%d mana{x and {Y%d movement{x.\n\r"
                     "You gain {W%d{x physical and {W%d{x intellectual practice points.\n\r",
                add_hp + ch->pcdata->str_prac,
                add_mana + ch->pcdata->int_prac,
                add_move,
                add_phys_prac,
                add_int_prac);

        send_to_char(buf, ch);

        ch->pcdata->str_prac = add_phys_prac;
        ch->pcdata->int_prac = add_int_prac;

        for (i = 0; i < DEITY_NUMBER_TYPES; i++)
                SET_DEITY_TYPE_TIMER(ch, i, UMIN(-240, 0 - (ch->pcdata->deity_type_timer[i] / 2)));

        for (i = 0; i < DEITY_NUMBER_PERSONALITIES; i++)
                SET_DEITY_PERSONALITY_TIMER(ch, i, UMIN(-120, 0 - (ch->pcdata->deity_personality_timer[i] / 2)));
}

void gain_exp(CHAR_DATA *ch, int gain)
{
        char buf[MAX_STRING_LENGTH];
        int tmp;

        if (IS_NPC(ch) || ch->level >= LEVEL_HERO)
                return;

        /* This is the new quest points required for level - Shade Sept 99 */
        /* It's this hacky on purpose because we don't want the player to */
        /* get the xp until we've checked they can advance! */

        tmp = ch->exp + gain;
        if (tmp >= (level_table[ch->level].exp_total))
        {
                if (!check_questpoints_allow_level_gain(ch, TRUE))
                {
                        ch->exp = level_table[ch->level].exp_total - 1;
                        return;
                }

                /* Check to see if level lock is on */
                if (!(IS_SET(ch->act, PLR_AUTOLEVEL)))
                {
                        ch->exp = level_table[ch->level].exp_total - 10;
                        send_to_char("You cannot level while {WAUTOLEVEL{x is set to {RNO{x.\n\r", ch);
                        return;
                }

                if (ch->pcdata->fame < 0)
                {
                        ch->exp = level_table[ch->level].exp_total - 1;
                        send_to_char("You cannot level while your fame is negative!\n\r", ch);
                        return;
                }
        }

        /*
         *  ch->exp = UMAX( 1000, ch->exp + gain );
         *
         *  Don't want people slipping back into previous level's exp range
         *  through fleeing, etc; Gezhp
         */

        ch->exp = UMAX((ch->level < 2) ? 1000 : level_table[ch->level - 1].exp_total,
                       ch->exp + gain);

        while (ch->level < LEVEL_HERO && ch->exp >= (level_table[ch->level].exp_total))
        {
                if (!check_questpoints_allow_level_gain(ch, TRUE))
                {
                        ch->exp = level_table[ch->level].exp_total - 1;
                        return;
                }

                send_to_char("\n\rYou raise a level!!  ", ch);
                ch->level += 1;
                advance_level(ch);

                if (ch->level == 75 || ch->level == 85 || ch->level == 95 || ch->level == LEVEL_HERO)
                {
                        send_to_char("You also gain a {r[{RBONUS ACTION{x{r]{x.\n\r\n\r", ch);
                        ch->pcdata->bonus++;
                        ch->pcdata->max_bonus++;
                }
                else
                {
                        send_to_char("\n\r", ch);
                }
                if (ch->level == LEVEL_HERO)
                {
                        sprintf(buf, "-=>>  A time of celebration arrives as %s reaches the ultimate level of HERO!  <<<<=-", ch->name);
                        do_info(ch, buf);
                        sprintf(buf, "-=>>  The name of %s has been recorded for all time in the Hall of Heroes!  <<<<=-\n\r", ch->name);
                        do_info(ch, buf);
                        media_notify_levelup(ch);
                        ch->pcdata->condition[COND_FULL] = 0;
                        ch->pcdata->condition[COND_THIRST] = 0;
                        ch->pcdata->condition[COND_DRUNK] = 0;
                        add_hero(ch);
                }
                else
                {
                        sprintf(buf, "-=>>%s has made it to level %d<<<<=-\n\r", ch->name, ch->level);
                        do_info(ch, buf);
                        media_notify_levelup(ch);
                }
        }
}

/* Positive regeneration cannot cross the aggravated healing ceiling. */
static int capped_hit_gain(CHAR_DATA *ch, int gain)
{
        long long room;

        if (gain <= 0)
                return gain;

        room = (long long)aggravated_healing_limit(ch) - ch->hit;
        return (int)UMIN((long long)gain, UMAX(0LL, room));
}

/* A native injury cycle belongs to an NPC instance, not an area or ACT flag. */
static void clear_native_regeneration(CHAR_DATA *ch)
{
        ch->native_regen_ready = 0;
        ch->native_regen_next = 0;
        ch->native_regen_updated = 0;
        ch->native_regen_trauma_seconds = 0;
}

static bool native_regeneration_trauma(CHAR_DATA *ch)
{
        return IS_AFFECTED(ch, AFF_EYE_TRAUMA | AFF_HEAD_TRAUMA | AFF_ARM_TRAUMA
            | AFF_LEG_TRAUMA | AFF_HEART_TRAUMA | AFF_TAIL_TRAUMA | AFF_TORSO_TRAUMA) != 0;
}

static void begin_native_regeneration(CHAR_DATA *ch)
{
        int delay = UMAX(0, creature_trait_value(ch, CREATURE_TRAIT_NATIVE_REGEN_DELAY));

        ch->native_regen_ready = current_time + delay;
        ch->native_regen_next = ch->native_regen_ready;
        ch->native_regen_updated = current_time;
        ch->native_regen_trauma_seconds = 0;
}

void notify_native_regeneration_damage(CHAR_DATA *victim, int actual_damage,
                                       unsigned long int res_types)
{
        if (!victim || actual_damage <= 0 || !IS_NPC(victim)
        ||  creature_trait_value(victim, CREATURE_TRAIT_NATIVE_REGEN_MIN_HP) <= 0)
                return;

        if (victim->deleted || victim->position == POS_DEAD || victim->hit <= 0)
        {
                clear_native_regeneration(victim);
                return;
        }

        /* A new wound after full healing gets a new delay, even between pulses. */
        if ((long long)victim->hit + actual_damage >= victim->max_hit
        &&  !native_regeneration_trauma(victim))
                clear_native_regeneration(victim);

        if (victim->native_regen_next == 0)
                begin_native_regeneration(victim);

        /* Only actual fire/acid harm restarts the pause and trauma progress. */
        if (IS_SET(res_types, RES_FIRE | RES_ACID)
        &&  get_resistance_result(victim, res_types & (RES_FIRE | RES_ACID)) != RES_RESULT_IMMUNE)
        {
                int pause = UMAX(0, creature_trait_value(victim,
                    CREATURE_TRAIT_NATIVE_REGEN_SUPPRESSION));
                victim->native_regen_ready = current_time + pause;
                victim->native_regen_next = victim->native_regen_ready;
                victim->native_regen_updated = current_time;
                victim->native_regen_trauma_seconds = 0;
        }
}

/* Some creatures need water for their native healing to work. */
static bool native_regeneration_has_water(CHAR_DATA *ch)
{
        if (creature_trait_value(ch, CREATURE_TRAIT_NATIVE_REGEN_REQUIRES_WATER) <= 0)
                return TRUE;
        if (!ch->in_room)
                return FALSE;
        switch (ch->in_room->sector_type)
        {
        case SECT_UNDERWATER:
        case SECT_UNDERWATER_GROUND:
                return TRUE;
        case SECT_WATER_SWIM:
        case SECT_WATER_NOSWIM:
                return !IS_AFFECTED(ch, AFF_FLYING);
        default:
                return FALSE;
        }
}

void update_native_regeneration(void)
{
        CHAR_DATA *ch;

        for (ch = char_list; ch; ch = ch->next)
        {
                time_t previous, active_seconds;
                int gain, interval, divisor, trauma_interval;
                bool trauma;

                /* Sleep, combat and hold do not suspend living physiology. */
                if (!IS_NPC(ch)
                ||  creature_trait_value(ch, CREATURE_TRAIT_NATIVE_REGEN_MIN_HP) <= 0)
                {
                        clear_native_regeneration(ch);
                        continue;
                }
                if (ch->deleted || ch->position == POS_DEAD || ch->hit <= 0)
                {
                        clear_native_regeneration(ch);
                        continue;
                }

                if (!native_regeneration_has_water(ch))
                {
                        /* Dry time earns no healing, but fire/acid pauses still stand. */
                        interval = UMAX(1, creature_trait_value(ch,
                            CREATURE_TRAIT_NATIVE_REGEN_INTERVAL));
                        ch->native_regen_updated = current_time;
                        ch->native_regen_trauma_seconds = 0;
                        if (ch->native_regen_next != 0)
                                ch->native_regen_next = UMAX(ch->native_regen_next,
                                    current_time + interval);
                        continue;
                }

                trauma = native_regeneration_trauma(ch);
                if (ch->hit >= ch->max_hit && !trauma)
                {
                        clear_native_regeneration(ch);
                        continue;
                }
                if (ch->native_regen_next == 0)
                {
                        /* Covers already injured loaded/test NPCs without a damage call. */
                        begin_native_regeneration(ch);
                        continue;
                }
                if (current_time < ch->native_regen_updated)
                {
                        /* A backwards wall clock earns no healing or stored progress. */
                        begin_native_regeneration(ch);
                        continue;
                }
                if (current_time == ch->native_regen_updated)
                        continue;

                previous = ch->native_regen_updated;
                ch->native_regen_updated = current_time;
                if (current_time < ch->native_regen_ready)
                        continue;

                interval = UMAX(1, creature_trait_value(ch,
                    CREATURE_TRAIT_NATIVE_REGEN_INTERVAL));
                divisor = UMAX(1, creature_trait_value(ch,
                    CREATURE_TRAIT_NATIVE_REGEN_LEVEL_DIVISOR));
                gain = UMAX(creature_trait_value(ch, CREATURE_TRAIT_NATIVE_REGEN_MIN_HP),
                    ch->level / divisor);
                if (IS_AFFECTED(ch, AFF_POISON | AFF_PRAYER_PLAGUE))
                        gain /= 4;
                if (IS_AFFECTED(ch, AFF_SLOW))
                        gain /= 2;
                if (IS_SET(ch->act, ACT_NO_HEAL))
                        gain = 0;

                /* Only eligible elapsed seconds count; pauses and stalls bank nothing. */
                active_seconds = current_time - UMAX(previous, ch->native_regen_ready);
                trauma_interval = creature_trait_value(ch,
                    CREATURE_TRAIT_NATIVE_REGEN_TRAUMA_INTERVAL);
                if (!trauma)
                        ch->native_regen_trauma_seconds = 0;
                else if (gain > 0 && trauma_interval > 0)
                {
                        ch->native_regen_trauma_seconds += (int)UMIN(
                            (time_t)interval, active_seconds);
                        if (ch->native_regen_trauma_seconds >= trauma_interval)
                        {
                                repair_regeneration_trauma(ch, 1);
                                ch->native_regen_trauma_seconds = 0;
                        }
                }

                if (current_time >= ch->native_regen_next)
                {
                        /* One pulse now, never a loop catching up missed healing. */
                        ch->native_regen_next = current_time + interval;
                        gain = capped_hit_gain(ch, gain);
                        if (gain > 0)
                        {
                                ch->hit += gain;
                                update_pos(ch);
                        }
                }
                if (ch->hit >= ch->max_hit && !native_regeneration_trauma(ch))
                        clear_native_regeneration(ch);
        }
}

int hit_gain(CHAR_DATA *ch)
{
        CHAR_DATA *gch;
        OBJ_DATA *obj;
        int gain;
        int amt;
        int count;
        int regen_mult = 1;

        if (IS_NPC(ch))
        {
                /* Native physiology replaces this positive tick stream completely. */
                if (creature_trait_value(ch, CREATURE_TRAIT_NATIVE_REGEN_MIN_HP) > 0)
                        return 0;

                gain = ch->level * 3 / 2;

                if (IS_SET(ch->act, ACT_REGENERATOR))
                {
                        regen_mult = (ch->level / 10) + 2;
                        gain *= regen_mult;
                }

                if (IS_AFFECTED(ch, AFF_POISON) || IS_AFFECTED(ch, AFF_PRAYER_PLAGUE))
                        gain /= 4;

                if (IS_AFFECTED(ch, AFF_SLOW))
                        gain /= 2;

                if (IS_SET(ch->act, ACT_NO_HEAL))
                {
                        gain = 0;
                }

                return capped_hit_gain(ch, gain);
        }

        gain = UMAX(5, ch->level / 2);

        switch (ch->position)
        {
        case POS_SLEEPING:
                gain += 2 * get_curr_con(ch);
                break;

        case POS_RESTING:
                gain += get_curr_con(ch);
                break;
        }

        gain += gain * ch->pcdata->learned[gsn_fast_healing] / 100;

        if (ch->form == FORM_DEMON)
                gain += gain * ch->pcdata->learned[gsn_form_demon] / 100;

        if (ch->level < LEVEL_HERO && ch->sub_class != SUB_CLASS_VAMPIRE)
        {
                if (ch->pcdata->condition[COND_FULL] <= 0)
                        gain /= 2;

                if (ch->pcdata->condition[COND_THIRST] <= 0)
                        gain /= 2;
        }

        if (IS_AFFECTED(ch, AFF_MEDITATE))
                gain += get_curr_int(ch);

        if (IS_AFFECTED(ch, AFF_POISON) || IS_AFFECTED(ch, AFF_PRAYER_PLAGUE))
                gain /= 4;

        if (IS_AFFECTED(ch, AFF_SLOW))
                gain /= 2;

        if ((ch->sub_class == SUB_CLASS_VAMPIRE && ch->rage < ch->max_rage / 10) || (ch->sub_class == SUB_CLASS_WEREWOLF && ch->rage > 90))
                gain -= gain / 3;

        gain += (gain * race_table[ch->race].hp_regen / 100);

        if (IS_SET(ch->in_room->room_flags, ROOM_HEALING))
                gain *= 2;

        if (IS_SET(ch->in_room->room_flags, ROOM_TOXIC))
        {
                int random;
                random = number_range(0, 100);

                if (random <= 4)
                {
                        send_to_char("<165>This environment is toxic. You should not linger here.<0>\n\r", ch);

                        if (number_percent() < ch->pcdata->learned[gsn_resist_toxin] || is_affected(ch, gsn_bonus_exotic))
                        {
                                sound_combat_resist_toxin_sfx( ch );
                                send_to_char("<46>Yo<47>u r<48>es<49>is<48>t t<47>he <46>po<47>is<48>on <49>su<48>rg<47>in<46>g t<47>hr<48>ou<49>gh <48>yo<47>ur <46>ve<47>in<48>s.<0>\n\r", ch);
                        }
                        else
                        {
                                spell_nausea(gsn_nausea, ch->level, ch, ch);
                        }
                }
                gain /= 2;
        }

        if (ch->in_room->vnum == clan_table[ch->clan].heal_room)
        {
                count = 1;

                for (obj = ch->in_room->contents; obj; obj = obj->next_content)
                        if (obj->item_type == ITEM_CLAN_OBJECT)
                                count++;

                gain *= count;
        }

        /* Small terrain healing bonuses for various classes and races --Owl 20/9/22 */

        if (ch->sub_class == SUB_CLASS_WITCH && (ch->in_room->sector_type == SECT_SWAMP || ch->in_room->sector_type == SECT_FOREST))
        {
                gain += (get_curr_con(ch) / 3);
        }

        if (((ch->class == CLASS_RANGER) && (ch->sub_class == SUB_CLASS_NONE)) && (ch->in_room->sector_type == SECT_HILLS || ch->in_room->sector_type == SECT_FOREST))
        {
                gain += (get_curr_con(ch) / 3);
        }

        if ((ch->race == RACE_HUMAN && ch->in_room->sector_type == SECT_CITY) || (ch->race == RACE_FAE && ch->in_room->sector_type == SECT_AIR) || (ch->race == RACE_WILD_ELF && ch->in_room->sector_type == SECT_FOREST) || (ch->race == RACE_SATYR && ch->in_room->sector_type == SECT_FOREST) || (ch->race == RACE_HALF_DRAGON && ch->in_room->sector_type == SECT_MOUNTAIN) || (ch->race == RACE_DWARF && ch->in_room->sector_type == SECT_MOUNTAIN) || (ch->race == RACE_OGRE && ch->in_room->sector_type == SECT_HILLS) || (ch->race == RACE_HALFLING && ch->in_room->sector_type == SECT_FIELD) || (ch->race == RACE_DWARF && ch->in_room->sector_type == SECT_MOUNTAIN) || (ch->race == RACE_TROLL && ch->in_room->sector_type == SECT_SWAMP) || (ch->race == RACE_YUAN_TI && ch->in_room->sector_type == SECT_DESERT) || (ch->race == RACE_DUERGAR && ch->in_room->sector_type == SECT_MOUNTAIN))
        {
                gain += (get_curr_con(ch) / 4);
        }

        /*
         * The room ward burns in char_update, so don't charge sunlight twice.
         */
        if (ch->sub_class == SUB_CLASS_VAMPIRE
        &&  !room_blocks_undead(ch->in_room)
        &&  IS_OUTSIDE(ch)
        &&  !IS_SET(ch->in_room->room_flags, ROOM_DARK)
        &&  ch->in_room->sector_type != SECT_UNDERWATER
        &&  ch->in_room->sector_type != SECT_UNDERWATER_GROUND
        &&  weather_info.sky < SKY_RAINING
        &&  time_info.hour >= 6
        &&  time_info.hour <= 18
        &&  !is_affected(ch, gsn_mist_walk)
        &&  !IS_SET(ch->in_room->room_flags, ROOM_NO_WEATHER))
        {
                send_to_char("Your skin burns as the {Ysunlight{x hits it!\n\r", ch);
                act("$n's skin starts to burn!", ch, NULL, NULL, TO_ROOM);
                gain = -number_range(30, 60);

                if (ch->hit + gain <= 0)
                        gain = 1 - ch->hit;
        }

        /* Being in watery rooms rehydrates and somewhat speeds healing for Sahuagin & Grung */

        if ((ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG) && ((ch->in_room->sector_type == SECT_UNDERWATER) || (ch->in_room->sector_type == SECT_UNDERWATER_GROUND) || (ch->in_room->sector_type == SECT_WATER_SWIM) || (ch->in_room->sector_type == SECT_SWAMP) || (ch->in_room->sector_type == SECT_WATER_NOSWIM)))
        {
                ch->pcdata->condition[COND_THIRST] = MAX_DRINK;
                gain += (get_curr_con(ch) / 4);
        }

        /*
         *  Burning and freezing rooms; Gez 2000
         */

        if (!IS_NPC(ch) && ch->level <= LEVEL_HERO && !IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                if (IS_SET(ch->in_room->room_flags, ROOM_BURNING) && !has_elemental_resistance(ch, gsn_resist_heat))
                {
                        send_to_char("{RThe intense heat is too much to bear!{x\n\r", ch);
                        damage(ch, ch, number_range(5, 15), TYPE_UNDEFINED, FALSE);
                        return 0;
                }

                if (IS_SET(ch->in_room->room_flags, ROOM_FREEZING) && !has_elemental_resistance(ch, gsn_resist_cold))
                {
                        send_to_char("{WThe freezing temperature drains your energy!{x\n\r", ch);
                        damage(ch, ch, number_range(5, 15), TYPE_UNDEFINED, FALSE);
                        return 0;
                }

                                /*
                 * Strip ordinary swimming when the environment makes it
                 * inappropriate.
                 *
                 * Raw/intrinsic AFF_SWIM is deliberately removable here,
                 * preserving the behaviour of the old raw-bit code.  Explicit
                 * AFFECT_DATA providers such as forms, equipment and sets
                 * remain independently owned.
                 */

                if ((((IS_AFFECTED(ch, AFF_SWIM))
                ||    is_affected(ch, gsn_swim))
                &&   ch->form != FORM_SNAKE)
                &&  ch->in_room->sector_type != SECT_UNDERWATER
                &&  ch->in_room->sector_type != SECT_UNDERWATER_GROUND
                &&  ch->in_room->sector_type != SECT_WATER_SWIM
                &&  ch->in_room->sector_type != SECT_WATER_NOSWIM)
                {
                        affect_strip(ch, gsn_swim);

                        affect_strip_raw_bit(
                            ch,
                            AFF_SWIM);

                        if (!IS_AFFECTED(ch, AFF_SWIM))
                        {
                                send_to_char(
                                    "{cNo longer in the water, you stop swimming.{w\n\r",
                                    ch);
                        }
                }

                if (((IS_AFFECTED(ch, AFF_SWIM))
                ||   is_affected(ch, gsn_swim))
                &&  ch->in_room->sector_type == SECT_WATER_NOSWIM)
                {
                        affect_strip(ch, gsn_swim);

                        affect_strip_raw_bit(
                            ch,
                            AFF_SWIM);

                        if (!IS_AFFECTED(ch, AFF_SWIM))
                        {
                                send_to_char(
                                    "{cThis water is not suitable for swimming in.{x\n\r",
                                    ch);
                        }
                }

                /* Gravity code was here */
        }

        if (!IS_NPC(ch) && !ch->fighting && is_affected(ch, gsn_coil))
        {
                affect_strip(ch, gsn_coil);

                if (IS_AFFECTED(ch, AFF_HOLD))
                {
                        REMOVE_BIT(ch->affected_by, AFF_HOLD);
                }
        }

        if (is_affected(ch, gsn_song_of_rejuvenation))
        {
                amt = (int)UMIN((long long)INT_MAX,
                    (long long)UMAX(0, ch->pcdata->learned[gsn_song_of_rejuvenation])
                    * UMAX(0, ch->level) / 100);
                if (amt > 0)
                        repair_aggravated_damage(ch, UMAX(1, amt / 10));
                gain = (int)UMIN((long long)INT_MAX, (long long)gain + amt);
                send_to_char("{YYour song fills you with warmth; you feel rejuvenated.\n\r{x", ch);

                for (gch = char_list; gch; gch = gch->next)
                {
                        if (gch->deleted)
                                continue;

                        if (ch == gch)
                                continue;

                        if ((is_same_group(gch, ch)) && (ch->in_room == gch->in_room)
                        &&  !(IS_NPC(gch) && IS_SET(gch->act, ACT_NO_HEAL)))
                        {
                                int repaired = amt > 0
                                    ? repair_aggravated_damage(gch, UMAX(1, amt / 10)) : 0;
                                int healed = heal_hit_points(gch, amt);

                                if (healed > 0 || repaired > 0)
                                {
                                        act("{Y$N's song fills you with warmth; you feel rejuvenated.{x", gch, NULL, ch,
                                            TO_CHAR);
                                        update_pos(gch);
                                }
                        }
                }
        }

        if (!IS_NPC(ch) && ch->level >= 75)
        {
                recharge_bonuses(ch);
        }

        if (IS_AFFECTED(ch, AFF_HEART_TRAUMA))
                gain /= 2;

        return capped_hit_gain(ch, gain);
}

int mana_gain(CHAR_DATA *ch)
{
        CHAR_DATA *gch;
        OBJ_DATA *obj;
        int gain;
        int amt;
        int count;

        if (IS_NPC(ch))
        {
                gain = ch->level * 3 / 2;
                return UMIN(gain, effective_max_mana(ch) - ch->mana);
        }

        gain = UMAX(5, ch->level);

        switch (ch->position)
        {
        case POS_SLEEPING:
                gain += get_curr_int(ch) * 2;
                break;

        case POS_RESTING:
                gain += get_curr_int(ch);
                break;
        }

        if (ch->level < LEVEL_HERO && ch->sub_class != SUB_CLASS_VAMPIRE)
        {
                if (ch->pcdata->condition[COND_FULL] <= 0)
                        gain /= 2;

                if (ch->pcdata->condition[COND_THIRST] <= 0)
                        gain /= 2;
        }

        if (IS_AFFECTED(ch, AFF_MEDITATE))
                gain *= 2;

        /* To help pure shifters with all the mana-draining stuff they have to do */

        if ((ch->class == CLASS_SHAPE_SHIFTER) && (ch->sub_class == SUB_CLASS_NONE))
                gain *= 2;

        if (IS_AFFECTED(ch, AFF_POISON) || IS_AFFECTED(ch, AFF_PRAYER_PLAGUE))
                gain /= 4;

        if (IS_AFFECTED(ch, AFF_SLOW))
                gain /= 2;

        gain += gain * race_table[ch->race].mana_regen / 100;

        if (IS_SET(ch->in_room->room_flags, ROOM_HEALING))
                gain *= 2;

        if (IS_SET(ch->in_room->room_flags, ROOM_TOXIC))
                gain /= 2;

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                gain /= 2;

        if (ch->in_room->vnum == clan_table[ch->clan].heal_room)
        {
                count = 1;

                for (obj = ch->in_room->contents; obj; obj = obj->next_content)
                        if (obj->item_type == ITEM_CLAN_OBJECT)
                                count++;

                gain = gain * count;
        }

        /* Small terrain mana healing bonuses for various classes and races --Owl 20/9/22 */

        if (ch->sub_class == SUB_CLASS_WITCH && (ch->in_room->sector_type == SECT_SWAMP || ch->in_room->sector_type == SECT_FOREST))
        {
                gain += ((get_curr_int(ch) / 6) + (get_curr_wis(ch) / 6));
        }

        if (((ch->class == CLASS_RANGER) && (ch->sub_class == SUB_CLASS_NONE)) && (ch->in_room->sector_type == SECT_HILLS || ch->in_room->sector_type == SECT_FOREST))
        {
                gain += ((get_curr_int(ch) / 6) + (get_curr_wis(ch) / 6));
        }

        if ((ch->race == RACE_HUMAN && ch->in_room->sector_type == SECT_CITY) || (ch->race == RACE_FAE && ch->in_room->sector_type == SECT_AIR) || (ch->race == RACE_WILD_ELF && ch->in_room->sector_type == SECT_FOREST) || (ch->race == RACE_SATYR && ch->in_room->sector_type == SECT_FOREST) || (ch->race == RACE_HALF_DRAGON && ch->in_room->sector_type == SECT_MOUNTAIN) || (ch->race == RACE_DWARF && ch->in_room->sector_type == SECT_MOUNTAIN) || (ch->race == RACE_OGRE && ch->in_room->sector_type == SECT_HILLS) || (ch->race == RACE_HALFLING && ch->in_room->sector_type == SECT_FIELD) || (ch->race == RACE_DWARF && ch->in_room->sector_type == SECT_MOUNTAIN) || (ch->race == RACE_TROLL && ch->in_room->sector_type == SECT_SWAMP) || (ch->race == RACE_YUAN_TI && ch->in_room->sector_type == SECT_DESERT) || (ch->race == RACE_DUERGAR && ch->in_room->sector_type == SECT_MOUNTAIN))
        {
                gain += ((get_curr_int(ch) / 8) + (get_curr_wis(ch) / 8));
                ;
        }

        if (is_affected(ch, gsn_song_of_rejuvenation))
        {
                amt = ch->pcdata->learned[gsn_song_of_rejuvenation] * ch->level / 100;
                gain += amt;

                for (gch = char_list; gch; gch = gch->next)
                {
                        if (gch->deleted)
                                continue;

                        if (ch == gch)
                                continue;

                        if (is_same_group(gch, ch) && ch->in_room == gch->in_room)
                        {
                                if (gch->mana < effective_max_mana(gch))
                                {
                                        gch->mana += amt;
                                        if (gch->mana > effective_max_mana(gch))
                                                gch->mana = effective_max_mana(gch);
                                }
                        }
                }
        }

        if (ch->mana > effective_max_mana(ch))
                return 0;

        return UMIN(gain, effective_max_mana(ch) - ch->mana);
}

int move_gain(CHAR_DATA *ch)
{
        int gain;
        int count;
        OBJ_DATA *obj;

        if (IS_NPC(ch))
        {
                gain = ch->level;
                return UMIN(gain, ch->max_move - ch->move);
        }

        gain = UMAX(15, 2 * ch->level);

        switch (ch->position)
        {
        case POS_SLEEPING:
                gain += get_curr_dex(ch);
                break;

        case POS_RESTING:
                gain += get_curr_dex(ch) / 2;
                break;
        }

        if (ch->level < LEVEL_HERO && ch->sub_class != SUB_CLASS_VAMPIRE)
        {
                if (ch->pcdata->condition[COND_FULL] <= 0)
                        gain /= 2;

                if (ch->pcdata->condition[COND_THIRST] <= 0)
                        gain /= 2;
        }

        if (IS_AFFECTED(ch, AFF_POISON) || IS_AFFECTED(ch, AFF_PRAYER_PLAGUE))
                gain /= 4;

        if (IS_AFFECTED(ch, AFF_SLOW))
                gain /= 2;

        gain += gain * race_table[ch->race].move_regen / 100;

        if (IS_SET(ch->in_room->room_flags, ROOM_HEALING))
                gain *= 2;

        if (IS_SET(ch->in_room->room_flags, ROOM_TOXIC))
                gain /= 2;

        if (IS_AFFECTED(ch, AFF_LEG_TRAUMA))
                gain /= 2;

        if (ch->in_room->vnum == clan_table[ch->clan].heal_room)
        {
                count = 1;

                for (obj = ch->in_room->contents; obj; obj = obj->next_content)
                        if (obj->item_type == ITEM_CLAN_OBJECT)
                                count++;

                gain = gain * count;
        }

        return UMIN(gain, ch->max_move - ch->move);
}

/* empower meter loss */
int meter_gain(CHAR_DATA *ch)
{
        int gain = -20;
        if (IS_NPC(ch))
                return 0;

        if (ch->pcdata->meter < 20)
        {
                gain = ch->pcdata->meter;
                return -gain;
        }
        else
                return gain;
}
/* engrave loss */
int engrave_gain(CHAR_DATA *ch)
{
        int gain = -20;
        if (IS_NPC(ch))
                return 0;

        if (ch->pcdata->dam_meter < 20)
        {
                gain = ch->pcdata->dam_meter;
                return -gain;
        }
        else
                return gain;
}

/*
 *  Update blood and rage
 */
int rage_gain(CHAR_DATA *ch)
{
        int gain = -2;

        if (IS_NPC(ch) || !(ch->sub_class == SUB_CLASS_VAMPIRE || ch->sub_class == SUB_CLASS_WEREWOLF) || IS_AFFECTED(ch, AFF_NON_CORPOREAL))
                return 0;

        if (ch->sub_class == SUB_CLASS_VAMPIRE)
        {
                if (ch->rage < ch->max_rage / 10)
                        send_to_char("You feel weak - you crave {Rblood!{x\n\r", ch);
                else if (ch->rage < ch->max_rage / 4)
                        send_to_char("You feel weakened - the power of your {Rlunge{x is reduced!\n\r", ch);

                if (ch->rage < (ch->level / 10) && is_affected(ch, gsn_quicken))
                {
                        affect_strip(ch, gsn_quicken);
                        send_to_char("You are too blood-starved to maintain your speed--you slow down.", ch);
                }

                if (ch->rage < (ch->level / 10) && ch->form == FORM_BAT)
                {
                        send_to_char("<88><556><558>You are too blood-starved to remain in bat form.<559><557><0>", ch);
                        do_morph(ch, "normal");
                }

                if (!ch->pcdata->condition[COND_THIRST] && ch->level < LEVEL_HERO)
                        gain *= 2;

                if (ch->position == POS_SLEEPING)
                        gain /= 2;

                return UMAX(gain, -ch->rage);
        }

        /* else werewolf */

        if (ch->rage > 90)
                send_to_char("You feel enraged - you must {Rkill!{x\n\r", ch);

        if (ch->rage < (ch->level / 10) && is_affected(ch, gsn_quicken))
        {
                affect_strip(ch, gsn_quicken);
                send_to_char("You lack the rage to maintain your speed--you slow down.", ch);
        }

        if (ch->form == FORM_WOLF || ch->form == FORM_DIREWOLF)
                return UMIN(2, ch->max_rage - ch->rage);
        else if (ch->rage > 0)
                return -1;
        else
                return 0;
}

void gain_condition(CHAR_DATA *ch, int iCond, int value)
{
        int condition;
        int gain;

        if (IS_NPC(ch) || ch->level >= LEVEL_HERO || ch->level < 2 || ch->sub_class == SUB_CLASS_VAMPIRE || IS_AFFECTED(ch, AFF_NON_CORPOREAL))
                return;

        condition = ch->pcdata->condition[iCond];
        if (iCond == COND_DRUNK)
                ch->pcdata->condition[iCond] = URANGE(0, UMAX(0, condition) + value, MAX_FOOD);
        else
                ch->pcdata->condition[iCond] = URANGE(-10, condition + value, MAX_FOOD);

        /* These short notices must not replace the text a player is paging. */
        if (value < 0 && ch->pcdata->condition[iCond] <= -8)
        {
                switch (iCond)
                {
                case COND_FULL:
                        send_to_char_bw("You're dying of hunger!\n\r", ch);
                        gain = -number_range(2, 5) * ch->level;

                        if (ch->hit + gain <= 0)
                                gain = 0;

                        ch->hit += gain;
                        update_pos(ch);
                        break;

                case COND_THIRST:
                        if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                        {
                                send_to_char_bw("You're dying of dehydration!  You NEED water!\n\r", ch);
                        }
                        else
                        {
                                send_to_char_bw("You're dying of thirst!\n\r", ch);
                        }
                        gain = -number_range(15, 30);

                        if (ch->hit + gain <= 0)
                                gain = 0;

                        ch->hit += gain;
                        update_pos(ch);
                        break;
                }
                return;
        }

        if (value < 0 && ch->pcdata->condition[iCond] <= -4)
        {
                switch (iCond)
                {
                case COND_FULL:
                        send_to_char_bw("You begin to feel weak due to lack of food.\n\r", ch);
                        gain = -number_range(5, 10);

                        if (ch->hit + gain <= 0)
                                gain = 0;

                        ch->hit += gain;
                        update_pos(ch);
                        break;

                case COND_THIRST:
                        if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                        {
                                send_to_char_bw("You're drying out; you badly need water.\n\r", ch);
                        }
                        else
                        {
                                send_to_char_bw("Your throat is parched; you cry out for liquid.\n\r", ch);
                        }
                        gain = -number_range(1, 2) * ch->level;

                        if (ch->hit + gain <= 0)
                                gain = 0;

                        ch->hit += gain;
                        update_pos(ch);
                        break;
                }
                return;
        }

        if (!ch->pcdata->condition[iCond])
        {
                switch (iCond)
                {
                case COND_FULL:
                        send_to_char_bw("You are hungry.\n\r", ch);
                        break;

                case COND_THIRST:
                        if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                        {
                                send_to_char_bw("Your body is starting to lose its moisture.\n\r", ch);
                        }
                        else
                        {
                                send_to_char_bw("You are thirsty.\n\r", ch);
                        }
                        break;
                }
        }
}

/*
 * Mob autonomous action.
 * This function takes 25% of ALL Merc cpu time.
 * -- Furey
 */
void mobile_update(void)
{
        char buf[MAX_STRING_LENGTH];
        CHAR_DATA *ch;
        EXIT_DATA *pexit;
        int door;

        for (ch = char_list; ch; ch = ch->next)
        {
                if (ch->deleted)
                        continue;

                if (!IS_NPC(ch) || !ch->in_room)
                        continue;

                /* Changing daylight also reaches idle, held or charmed spirits. */
                update_creature_sunlight(ch);

                /*
                 * Some summoned mobs should disappear when their master is absent.
                 * Gezhp
                 */
                if (IS_SET(ch->act, ACT_DIE_IF_MASTER_GONE) && (!ch->master || ch->master->in_room != ch->in_room) && !ch->fighting)
                {
                        send_to_char("With your master gone, you go too.\n\r", ch);
                        act("$c shimmers and disappears from view.", ch, NULL, NULL, TO_ROOM);
                        extract_char(ch, TRUE);
                        continue;
                }

                if (undead_ward_repel_mobile(ch))
                        continue;

                if (ch->mount || ch->rider || IS_AFFECTED(ch, AFF_CHARM))
                        continue;

                /* Take care of swallowed mobs and tournament Bots. */
                if (IS_NPC(ch))
                {
                        if (IS_AFFECTED(ch, AFF_SWALLOWED) && (!ch->inside || ch->inside->in_room != ch->in_room))
                        {
                                strip_swallow(ch);
                                continue;
                        }

                        if (ch->pIndexData->vnum == BOT_VNUM)
                        {
                                if (tournament_status == TOURNAMENT_STATUS_NONE || tournament_status == TOURNAMENT_STATUS_FINISHED || !IS_SET(ch->in_room->room_flags, ROOM_PLAYER_KILLER))
                                {
                                        if (is_still_alive_in_tournament(ch) && tournament_status == TOURNAMENT_STATUS_RUNNING)
                                        {
                                                disqualify_tournament_entrant(ch, "left the Arena");
                                                check_for_tournament_winner();
                                        }

                                        sprintf(buf, "[Bot] destroying bot '%s' (location %d)",
                                                ch->short_descr,
                                                ch->in_room->vnum);
                                        log_string(buf);

                                        act("$c shimmers and disappears from view.",
                                            ch, NULL, NULL, TO_ROOM);

                                        extract_char(ch, TRUE);
                                }

                                else if (mob_has_specials(ch))
                                        run_mob_special(ch);

                                continue;
                        }
                }

                /*
                 * Select at most one configured special at this existing
                 * opportunity. A handled, deleted or moved mobile stops
                 * processing for this update.
                 */
                if (mob_has_specials(ch) && run_mob_special(ch))
                        continue;

                if (ch->in_room->area->nplayer > 0)
                        mprog_random_trigger(ch);

                if (ch->position < POS_STANDING)
                        continue;

                if (ch->rider && ch->in_room != ch->rider->in_room)
                        strip_mount(ch->rider);

                if (IS_SET(ch->act, ACT_SCAVENGER) && ch->in_room->contents && !number_bits(2))
                {
                        OBJ_DATA *obj;
                        OBJ_DATA *obj_best = NULL;
                        int max = 1;

                        for (obj = ch->in_room->contents; obj; obj = obj->next_content)
                        {
                                if (IS_SET(obj->wear_flags, ITEM_TAKE) && obj->item_type != ITEM_FURNITURE && obj->item_type != ITEM_CORPSE_PC && obj->item_type != ITEM_CORPSE_NPC && obj->item_type != ITEM_REMAINS && obj->item_type != ITEM_FOUNTAIN && obj->item_type != ITEM_MOB && obj->item_type != ITEM_ANVIL && obj->item_type != ITEM_CLAN_OBJECT && obj->item_type != ITEM_PORTAL && obj->item_type != ITEM_TURRET && obj->cost > max && obj->owner[0] == '\0' && can_see_obj(ch, obj))
                                {
                                        obj_best = obj;
                                        max = obj->cost;
                                }
                        }

                        if (obj_best)
                        {
                                obj_from_room(obj_best);
                                obj_to_char(obj_best, ch);
                                act("$n gets $p.", ch, obj_best, NULL, TO_ROOM);
                        }
                }

                /*
                 * Wander
                 */
                if ( !IS_SET(ch->act, ACT_SENTINEL)
                &&   (door = number_bits(5)) <= 5
                &&   ( !IS_AFFECTED(ch, AFF_SLOW) || number_percent() <= 25 )
                &&   (pexit = ch->in_room->exit[door])
                &&   pexit->to_room
                &&   !IS_SET(pexit->exit_info, EX_CLOSED)
                &&   !IS_SET(pexit->to_room->room_flags, ROOM_NO_MOB)
                &&   !IS_SET(ch->act, ACT_DIE_IF_MASTER_GONE)
                &&   ( !IS_SET(ch->act, ACT_STAY_AREA)
                ||     pexit->to_room->area == ch->in_room->area ) )
                {
                        move_char(ch, door);

                        if (ch->position < POS_STANDING)
                                continue;
                }

                /*
                 * Flee
                 */
                if (ch->hit < (effective_max_hit(ch) / 2) && !IS_SET(ch->act, ACT_SENTINEL) && (door = number_bits(3)) <= 5 && (pexit = ch->in_room->exit[door]) && pexit->to_room && !IS_SET(ch->act, ACT_DIE_IF_MASTER_GONE) && (!IS_SET(ch->act, ACT_STAY_AREA) || pexit->to_room->area == ch->in_room->area) && !IS_SET(pexit->exit_info, EX_CLOSED) && !IS_SET(pexit->to_room->room_flags, ROOM_NO_MOB))
                {
                        move_char(ch, door);
                }
        }
}

/*
 * Update the weather.
 */
void day_weather_update()
{
        DESCRIPTOR_DATA *d;
        char buf[MAX_STRING_LENGTH];

        switch (time_info.day)
        {
        case 5:
                weather_info.moonlight = MOON_WAXING_CRESCENT;
                strcpy(buf, "The waxing crescent {Wmoon{x appears in the sky.\n\r");
                break;

        case 9:
                weather_info.moonlight = MOON_FIRST_QUARTER;
                strcpy(buf, "The {Wmoon{x enters its first quarter.\n\r");
                break;

        case 12:
                weather_info.moonlight = MOON_WAXING_GIBBOUS;
                strcpy(buf, "The {Wmoon{x enters its waxing gibbous phase.\n\r");
                break;

        case 16:
                weather_info.moonlight = MOON_FULL;
                strcpy(buf, "A {Wfull moon{x rises in the sky.\n\r");
                break;

        case 21:
                weather_info.moonlight = MOON_WANING_GIBBOUS;
                strcpy(buf, "The {Wmoon{x enters its waning gibbous phase.\n\r");
                break;

        case 25:
                weather_info.moonlight = MOON_LAST_QUARTER;
                strcpy(buf, "The {Wmoon{x enters its last quarter.\n\r");
                break;

        case 30:
                weather_info.moonlight = MOON_WANING_CRESCENT;
                strcpy(buf, "The waning crescent {Wmoon{x rises in the sky.\n\r");
                break;

        case 35:
                weather_info.moonlight = MOON_NEW;
                strcpy(buf, "The {Wmoon{x has disappeared from view.\n\r");
                time_info.day = 0;
                time_info.month++;

                if (time_info.month >= 17)
                {
                        time_info.month = 0;
                        time_info.year++;
                }
                break;

        default:
                return;
        }

        for (d = descriptor_list; d; d = d->next)
        {
                if (d->connected == CON_PLAYING && IS_OUTSIDE(d->character) && (d->character->in_room->sector_type != SECT_UNDERWATER) && (d->character->in_room->sector_type != SECT_UNDERWATER_GROUND) && IS_AWAKE(d->character) && !IS_SET(d->character->in_room->room_flags, ROOM_NO_WEATHER) )
                        send_to_char(buf, d->character);
        }
}

void weather_update()
{
        DESCRIPTOR_DATA *d;
        char buf[MAX_STRING_LENGTH];
        int diff;

        buf[0] = '\0';

        switch (++time_info.hour)
        {
        case 5:
                weather_info.sunlight = SUN_RISE;
                strcat(buf, "<229>The day has begun.<0>\n\r");
                break;

        case 6:
                weather_info.sunlight = SUN_LIGHT;
                strcat(buf, "The <226>sun<0> rises in the east.\n\r");
                break;

        case 19:
                weather_info.sunlight = SUN_SET;
                strcat(buf, "The <202>sun<0> slowly disappears in the west.\n\r");
                break;

        case 20:
                weather_info.sunlight = SUN_DARK;
                strcat(buf, "<20>The night has begun.<0>\n\r");
                break;

        case 24:
                time_info.hour = 0;
                time_info.day++;
                day_weather_update();
                break;
        }

        /*
         * Weather change.
         */
        if (time_info.month >= 9 && time_info.month <= 16)
                diff = weather_info.mmhg > 985 ? -2 : 2;
        else
                diff = weather_info.mmhg > 1015 ? -2 : 2;

        weather_info.change += diff * dice(1, 4) + dice(2, 6) - dice(2, 6);
        weather_info.change = URANGE(-12, weather_info.change, 12);

        weather_info.mmhg += weather_info.change;
        weather_info.mmhg = URANGE(960, weather_info.mmhg, 1040);

        switch (weather_info.sky)
        {
        default:
                bug("Weather_update: bad sky %d.", weather_info.sky);
                weather_info.sky = SKY_CLOUDLESS;
                break;

        case SKY_CLOUDLESS:
                if (weather_info.mmhg < 990 || (weather_info.mmhg < 1010 && !number_bits(2)))
                {
                        strcat(buf, "<240>The sky is getting cloudy.<0>\n\r");
                        weather_info.sky = SKY_CLOUDY;
                }
                break;

        case SKY_CLOUDY:
                if (weather_info.mmhg < 970 || (weather_info.mmhg < 990 && !number_bits(2)))
                {
                        strcat(buf, "<67>It starts to rain.<0>\n\r");
                        weather_info.sky = SKY_RAINING;
                }

                if (weather_info.mmhg > 1030 && !number_bits(2))
                {
                        strcat(buf, "<87>The clouds disappear.<0>\n\r");
                        weather_info.sky = SKY_CLOUDLESS;
                }
                break;

        case SKY_RAINING:
                if (weather_info.mmhg < 970 && !number_bits(2))
                {
                        strcat(buf, "<15>Lightning flashes in the sky.<0>\n\r");
                        weather_info.sky = SKY_LIGHTNING;
                }

                if (weather_info.mmhg > 1030 || (weather_info.mmhg > 1010 && !number_bits(2)))
                {
                        strcat(buf, "<189>The rain stopped.<0>\n\r");
                        weather_info.sky = SKY_CLOUDY;
                }
                break;

        case SKY_LIGHTNING:
                if (weather_info.mmhg > 1010 || (weather_info.mmhg > 990 && !number_bits(2)))
                {
                        strcat(buf, "<241>The lightning has stopped.<0>\n\r");
                        weather_info.sky = SKY_RAINING;
                }
                break;
        }

        for (d = descriptor_list; d; d = d->next)
        {
                CHAR_DATA *ch;

                if (d->connected != CON_PLAYING)
                        continue;

                ch = d->character;

                if (!ch || !ch->in_room)
                        continue;

                if (buf[0] != '\0'
                &&  IS_OUTSIDE(ch)
                &&  ch->in_room->sector_type != SECT_UNDERWATER
                &&  ch->in_room->sector_type != SECT_UNDERWATER_GROUND
                &&  IS_AWAKE(ch)
                &&  !IS_SET(ch->in_room->room_flags, ROOM_NO_WEATHER))
                {
                        send_to_char(buf, ch);
                }

                if (time_info.hour == 20
                &&  ch->sub_class == SUB_CLASS_WEREWOLF
                &&  weather_info.moonlight == MOON_FULL
                &&  ch->position > POS_STUNNED)
                {
                        if (ch->position != POS_FIGHTING)
                                ch->position = POS_STANDING;

                        send_to_char(
                                "<230>The full moon inspires a glorious "
                                "<88>bloodlust<0><230> in you!<0>\n\r",
                                ch);

                        if (ch->form != FORM_WOLF
                        &&  ch->form != FORM_DIREWOLF)
                        {
                                do_morph(ch, "wolf");
                        }

                        act("$n bays at the <230>moon<0>!",
                            ch, NULL, NULL, TO_ROOM);
                }

                if (time_info.hour == 5
                &&  (ch->sub_class == SUB_CLASS_VAMPIRE
                ||   ch->sub_class == SUB_CLASS_WEREWOLF))
                {
                        send_to_char(
                                "You sense the <226>sun<0> rising...\n\r",
                                ch);
                }

                if (time_info.hour == 19
                &&  (ch->sub_class == SUB_CLASS_VAMPIRE
                ||   ch->sub_class == SUB_CLASS_WEREWOLF))
                {
                        send_to_char(
                                "You sense the <202>sun<0> setting...\n\r",
                                ch);
                }
        }

        /* Refresh weather ambience for all playing PCs. */
        for (d = descriptor_list; d; d = d->next)
        {
                if (d->connected != CON_PLAYING)
                        continue;

                if (!d->character || IS_NPC(d->character))
                        continue;

                update_weather_for_char(d->character);
        }
}

/*
 * Update all chars, including mobs.
 * This function is performance sensitive.
 */
void char_update(void)
{
        CHAR_DATA *gch;
        CHAR_DATA *ch;
        CHAR_DATA *ch_save = NULL;
        CHAR_DATA *ch_quit = NULL;
        EXIT_DATA *pexit;
        time_t save_time = current_time;
        int pre_gain_drunk;
        int door;

        for (ch = char_list; ch; ch = ch->next)
        {
                AFFECT_DATA *paf;

                if (ch->deleted)
                        continue;

                /* Give idle undead a legal way out before this tick's ward burn. */
                if (IS_NPC(ch))
                {
                        undead_ward_repel_mobile(ch);
                        if (ch->deleted || !ch->in_room)
                                continue;
                }

                if (ch->defensive_stench_ticks > 0)
                        ch->defensive_stench_ticks--;

                if (ch->backstab > 0)
                        ch->backstab--;


                /*
                 * Find dude with oldest save time.
                 */
                if (!IS_NPC(ch) && (!ch->desc || ch->desc->connected == CON_PLAYING) && ch->level >= 2 && ch->save_time < save_time)
                {
                        ch_save = ch;
                        save_time = ch->save_time;
                }

                if (ch->position >= POS_STUNNED)
                {
                        int burn = creature_sunlight_burn_damage(ch);
                        int hit_change;

                        /* Burning replaces regeneration, including at full health. */
                        if (burn > 0)
                        {
                                act("$n burns in the sunlight!", ch, NULL, NULL, TO_ROOM);
                                damage(ch, ch, burn, TYPE_UNDEFINED, FALSE);
                                if (ch->deleted || !ch->in_room || ch->position == POS_DEAD)
                                        continue;
                                hit_change = 0;
                        }
                        else
                                hit_change = hit_gain(ch);

                        if (ch->deleted)
                                continue;

                        if (IS_UNDEAD(ch)
                        &&  ch->in_room
                        &&  ((!IS_NPC(ch) && room_blocks_undead(ch->in_room))
                             || (IS_NPC(ch) && room_has_undead_ward(ch->in_room))))
                        {
                                int ward_burn = number_range(30, 60);

                                send_to_char(
                                    "The room's ward burns you!\n\r",
                                    ch);
                                act(
                                    "$n burns in the room's ward!",
                                    ch, NULL, NULL, TO_ROOM);

                                /*
                                 * Replace this tick's healing with a sunlight-sized
                                 * burn. It cannot kill or heal an injured undead creature.
                                 */
                                hit_change = -UMIN(
                                    ward_burn,
                                    UMAX(0, ch->hit - 1));
                        }

                        if (hit_change > 0)
                                heal_hit_points(ch, hit_change);
                        else
                                ch->hit += hit_change;

                        if (ch->aggro_dam > 0)
                                ch->aggro_dam -= UMIN(ch->level / 8, ch->aggro_dam);

                        ch->mana += mana_gain(ch);

                        if (ch->move < ch->max_move)
                                ch->move += move_gain(ch);

                        ch->rage += rage_gain(ch);

                        if (!IS_NPC(ch))
                                ch->pcdata->meter += meter_gain(ch);
                        if (!IS_NPC(ch))
                                ch->pcdata->dam_meter += engrave_gain(ch);
                }

                if (ch->position == POS_STUNNED)
                        update_pos(ch);

                if (!IS_NPC(ch) && (ch->level < LEVEL_IMMORTAL || (!ch->desc && !IS_SWITCHED(ch))))
                {
                        OBJ_DATA *obj;

                        if ((obj = get_eq_char(ch, WEAR_LIGHT)) && obj->item_type == ITEM_LIGHT && obj->value[2] > 0)
                        {
                                if (--obj->value[2] == 0 && ch->in_room)
                                {
                                        --ch->in_room->light;
                                        act("$p goes out.", ch, obj, NULL, TO_ROOM);
                                        act("$p goes out.", ch, obj, NULL, TO_CHAR);
                                        sound_condition_sfx( ch, "sfx.condition.light_out" );
                                        extract_obj(obj);
                                }
                        }

                        if (++ch->timer >= 10)
                        {
                                if (!ch->was_in_room && ch->in_room)
                                {
                                        ch->was_in_room = ch->in_room;

                                        if (ch->fighting)
                                                stop_fighting(ch, TRUE);

                                        send_to_char("You disappear into the void.\n\r", ch);
                                        act("$n disappears into the void.", ch, NULL, NULL, TO_ROOM);
                                        sound_condition_sfx( ch, "sfx.condition.void" );

                                        save_char_obj(ch);
                                        char_from_room(ch);
                                        char_to_room(ch, get_room_index(ROOM_VNUM_LIMBO));
                                }
                        }

                        if (ch->timer > 20 && !IS_SWITCHED(ch))
                                ch_quit = ch;

                        pre_gain_drunk = ch->pcdata->condition[COND_DRUNK];
                        gain_condition(ch, COND_DRUNK, -1);

                        if ((ch->pcdata->condition[COND_DRUNK] == 0) && (pre_gain_drunk > 0))
                                send_to_char("You sober up.\n\r", ch);

                        if (pre_gain_drunk > 13 && ch->pcdata->condition[COND_DRUNK] == 13)
                                send_to_char("You are no longer inebriated.\n\r", ch);

                        if (pre_gain_drunk > 26 && ch->pcdata->condition[COND_DRUNK] == 26)
                                send_to_char("You are no longer dangerously drunk.\n\r", ch);

                        if (pre_gain_drunk > 39 && ch->pcdata->condition[COND_DRUNK] == 39)
                                send_to_char("You are no longer completely blind drunk.\n\r", ch);

                        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
                        {
                                if (ch->sub_class != SUB_CLASS_VAMPIRE
                                &&  !IS_NPC(gch) && is_same_group(gch, ch) && is_affected(gch, gsn_song_of_sustenance))
                                {
                                        send_to_char("{BThe song of sustenance restores you.\n\r{x", ch);
                                        ch->pcdata->condition[COND_FULL] =
                                            UMIN(ch->pcdata->condition[COND_FULL] + 4, MAX_FOOD);
                                        ch->pcdata->condition[COND_THIRST] =
                                            UMIN(ch->pcdata->condition[COND_THIRST] + 4, MAX_DRINK);
                                }
                        }

                        gain_condition(ch, COND_FULL, -1);
                        gain_condition(ch, COND_THIRST, -1);
                }

                for (paf = ch->affected; paf; paf = paf->next)
                {
                        if (paf->deleted)
                                continue;

                        /* Body wraps expire on combat pulses, not long ticks. */
                        if (paf == ch->body_wrap_affect)
                                continue;

                        /* This duration is maintained on combat pulses. */
                        if (is_contact_paralysis(paf))
                                continue;

                        /* These durations are maintained by state_update(). */
                        if (paf->bitvector == AFF_DAZED
                        ||  paf->bitvector == AFF_PRONE)
                                continue;

                        if (paf->duration < 0)
                                continue;

                        /* This bounded drain expires on its fourth tick. */
                        if (paf->type == gsn_strength_drain && paf->duration > 0)
                        {
                                if (--paf->duration == 0)
                                {
                                        send_to_char("Your stolen strength returns.\n\r", ch);
                                        affect_remove(ch, paf);
                                }
                                continue;
                        }
                        if (paf->duration > 0)
                        {
                                paf->duration--;
                                /* These native effects last exactly the stated ticks. */
                                if (paf->duration > 0
                                || (paf->type != gsn_mimic_glue && paf->type != gsn_lamia_touch))
                                        continue;
                        }

                        if (!paf->next || paf->next->type != paf->type || paf->next->duration > 0)
                        {
                                if (paf->type > 0 && skill_table[paf->type].msg_off)
                                {
                                        sound_spell_sfx( ch, paf->type, "wearoff" );
                                        send_to_char(skill_table[paf->type].msg_off, ch);
                                        send_to_char("\n\r", ch);
                                }
                        }

                        affect_remove(ch, paf);
                }

                /*
                 *   Careful with the damages here,
                 *   MUST NOT refer to ch after damage taken,
                 *   as it may be lethal damage (on NPC).
                 */
                if (ch->position == POS_MORTAL)
                {
                        damage(ch, ch, 2, TYPE_UNDEFINED, FALSE);
                }
                else if (ch->position == POS_INCAP)
                {
                        damage(ch, ch, 1, TYPE_UNDEFINED, FALSE);
                }
                else
                {
                        if ((IS_AFFECTED(ch, AFF_CONFUSION)) && (!is_affected(ch, gsn_confusion)))
                        {
                                REMOVE_BIT(ch->affected_by, AFF_CONFUSION);
                        }

                        /*
                            Allows for permanently "slowed" mobiles.  Tortoises, slugs, who knows?
                           --Owl 18/8/24
                        */

                        if (!IS_NPC(ch))
                        {
                                if ((IS_AFFECTED(ch, AFF_SLOW)) && (!is_affected(ch, gsn_slow)))
                                {
                                        REMOVE_BIT(ch->affected_by, AFF_SLOW);
                                }
                        }

                        if (IS_AFFECTED(ch, AFF_CONFUSION) && (door = number_bits(5)) <= 5 && (pexit = ch->in_room->exit[door]) && pexit->to_room && !IS_SET(pexit->exit_info, EX_CLOSED))
                        {
                                if (ch->position == POS_SLEEPING)
                                {
                                        send_to_char("Your mind swirls in a fog of confusion.\n\r", ch);
                                        do_wake(ch, "");
                                }
                                if (IS_AWAKE(ch))
                                {
                                        send_to_char("You stumble about clumsily.\n\r\n\r", ch);
                                        act("$c staggers about in confusion.", ch, NULL, NULL, TO_ROOM);
                                        move_char(ch, door);
                                        act("$c looks very confused and uncertain.", ch, NULL, NULL, TO_ROOM);
                                }

                                /*if (ch->position < POS_STANDING)
                                        continue;*/
                        }

                        if (is_affected(ch, gsn_nausea) && IS_AFFECTED(ch, AFF_POISON))
                        {
                                /* dehydrating and hunger-making effect */

                                if (!IS_NPC(ch) && ch->level < LEVEL_HERO && ch->level > 2 && ch->sub_class != SUB_CLASS_VAMPIRE && !IS_AFFECTED(ch, AFF_NON_CORPOREAL))
                                {
                                        if (ch->pcdata->condition[COND_FULL] > 0)
                                        {
                                                ch->pcdata->condition[COND_FULL]--;
                                        }
                                        if (ch->pcdata->condition[COND_THIRST] > 0)
                                        {
                                                ch->pcdata->condition[COND_THIRST]--;
                                        }
                                }

                                if (IS_AFFECTED(ch, AFF_MEDITATE))
                                        REMOVE_BIT(ch->affected_by, AFF_MEDITATE);

                                send_to_char("You sweat and retch.\n\r", ch);
                                act("$n sweats and retches.", ch, NULL, NULL, TO_ROOM);
                                sound_condition_sfx( ch, "sfx.condition.nausea" );
                                damage(ch, ch, number_range(3, 5), gsn_nausea, FALSE);
                        }

                        if ((is_affected(ch, gsn_poison) && IS_AFFECTED(ch, AFF_POISON)) || IS_AFFECTED(ch, AFF_PRAYER_PLAGUE))
                        {
                                if (IS_AFFECTED(ch, AFF_MEDITATE))
                                        REMOVE_BIT(ch->affected_by, AFF_MEDITATE);

                                send_to_char("You shiver and suffer.\n\r", ch);
                                act("$n shivers and suffers.", ch, NULL, NULL, TO_ROOM);
                                sound_condition_sfx( ch, "sfx.condition.poison" );
                                damage(ch, ch, number_range(2, 4), gsn_poison, FALSE);
                        }

                        if (!ch->deleted
                        &&  ch->position != POS_DEAD
                        &&  gsn_mummy_rot >= 0
                        &&  is_affected(ch, gsn_mummy_rot))
                        {
                                int low;
                                int high;

                                low = UMAX(2, ch->level / 10);
                                high = UMAX(low, ch->level / 5);

                                if (IS_AFFECTED(ch, AFF_MEDITATE))
                                        REMOVE_BIT(ch->affected_by, AFF_MEDITATE);

                                send_to_char(
                                    "{dThe mummy rot eats deeper into your flesh.{x\n\r",
                                    ch);

                                act(
                                    "{d$n shudders as black decay spreads "
                                    "beneath $s skin.{x",
                                    ch, NULL, NULL, TO_ROOM);

                                damage_with_resistance_types(
                                    ch,
                                    ch,
                                    number_range(low, high),
                                    gsn_mummy_rot,
                                    FALSE,
                                    0);

                                if (ch->deleted
                                ||  ch->position == POS_DEAD)
                                {
                                        continue;
                                }
                        }

                        if (((IS_AFFECTED(ch, AFF_DOT)) && (!IS_AFFECTED(ch, AFF_NON_CORPOREAL))) || (IS_AFFECTED(ch, AFF_DOT) && ch->form == FORM_FLY))
                        {
                                for (paf = ch->affected; paf; paf = paf->next)
                                {
                                        if (paf->deleted)
                                                continue;

                                        if (paf->bitvector && paf->bitvector == AFF_DOT)
                                        {
                                                if (number_percent() < DOT_FREQ)
                                                {
                                                        if (paf->type >= 0
                                                        &&  !str_cmp(skill_table[paf->type].name, "sonic blast"))
                                                        {
                                                                sound_condition_sfx( ch, "sfx.condition.tinnitus" );
                                                                send_to_char("<39>Your ears ring agonisingly as the lingering sonic vibrations tear through you.<0>\n\r", ch);
                                                                act("<39>$n winces as lingering sonic vibrations tear through $m.<0>", ch, NULL, NULL, TO_ROOM);
                                                                damage(ch, ch, paf->modifier, TYPE_UNDEFINED, FALSE);
                                                        }
                                                        else
                                                        {
                                                                damage(ch, ch, paf->modifier, paf->type, FALSE);
                                                        }
                                                }
                                        }
                                }
                        }

                        /* Drowning? */
                        if (!IS_NPC(ch) && !is_noncorporeal_player(ch) && ch->level <= LEVEL_HERO && ch->position > POS_INCAP && ch->form != FORM_SNAKE && ch->form != FORM_HYDRA && ch->form != FORM_DEMON && ch->race != RACE_SAHUAGIN && ch->race != RACE_GRUNG && ch->sub_class != SUB_CLASS_VAMPIRE && !is_affected(ch, gsn_mist_walk) && !is_affected(ch, gsn_astral_sidestep) && ((ch->in_room->sector_type == SECT_UNDERWATER) || (ch->in_room->sector_type == SECT_UNDERWATER_GROUND)) && !is_affected(ch, gsn_breathe_water))
                        {
                                if (--ch->pcdata->air_supply > 0)
                                {
                                        send_to_char("{BYou hold your breath under the water...{x\n\r", ch);
                                        sound_condition_sfx( ch, "sfx.condition.hold_breath" );
                                        continue;
                                }
                                else
                                {
                                        send_to_char("{BYou gasp desperately for breath: you're drowning!{x\n\r", ch);
                                        act("$n is drowning!", ch, NULL, NULL, TO_ROOM);
                                        sound_condition_sfx( ch, "sfx.condition.drowning" );
                                        damage(ch, ch, number_range(ch->level * 3, ch->level * 5),
                                               TYPE_UNDEFINED, FALSE);

                                        if (ch->position == POS_SLEEPING)
                                        {
                                                send_to_char("You decide that drowning is no fun and try to wake yourself up.\n\r", ch);
                                                do_wake(ch, "");
                                        }
                                }
                        }
                }
        }

        /*
         * Autosave and autoquit.
         * Check that these chars still exist.
         */
        if (ch_save || ch_quit)
        {
                for (ch = char_list; ch; ch = ch->next)
                {
                        if (ch->deleted)
                                continue;

                        if (ch == ch_save)
                                save_char_obj(ch);

                        if (ch == ch_quit)
                                do_quit(ch, "");
                }
        }

        return;
}

/*
 * Update all objs.
 * This function is performance sensitive.
 */
void obj_update()
{
        OBJ_DATA *obj;
        OBJ_DATA *obj_next;
        CHAR_DATA *rch;
        char *message;

        for (obj = object_list; obj; obj = obj_next)
        {
                obj_next = obj->next;

                if (obj->deleted)
                        continue;

                if (obj->timer < -1)
                        obj->timer = -1;

                if (--obj->timer == 0)
                {
                        switch (obj->item_type)
                        {
                        default:
                                message = "$p vanishes.";
                                break;

                        case ITEM_FOUNTAIN:
                                message = "$p dries up.";
                                break;

                        case ITEM_HOARD:
                                message = "";
                                break;

                        case ITEM_PORTAL:
                                message = "$p shimmers out of existence.";
                                break;
                        case ITEM_CORPSE_NPC:
                        case ITEM_CORPSE_PC:
                                message = "$p decays into dust.";
                                break;
                        case ITEM_REMAINS:
                                message = "$p crumble into dust.";
                                break;

                        case ITEM_FOOD:
                                message = "$p decomposes.";
                                break;
                        }

                        if (obj->carried_by)
                                act(message, obj->carried_by, obj, NULL, TO_CHAR);

                        else if (obj->in_room && (rch = obj->in_room->people))
                        {
                                act(message, rch, obj, NULL, TO_ROOM);
                                act(message, rch, obj, NULL, TO_CHAR);
                        }

                        if (obj->item_type == ITEM_HOARD && obj->in_room)
                        {
                                ROOM_INDEX_DATA *rm = obj->in_room;
                                if (!room_has_other_buried_hoard(rm, obj))
                                        remove_hoard_hint(rm);
                        }

                        extract_obj(obj);

                        if (obj == object_list)
                        {
                                obj_next = object_list;
                        }
                        else
                        {
                                OBJ_DATA *previous;

                                for (previous = object_list; previous; previous = previous->next)
                                        if (previous->next == obj)
                                                break;

                                obj_next = previous->next;
                        }
                }

                /* Hoards should slowly recover damage ("fill in") if left alone */

                if (obj->item_type == ITEM_HOARD)
                {
                        int current_hp = obj->value[2];
                        int max_hp = obj->value[3];

                        if (current_hp < max_hp)
                        {
                                int missing = max_hp - current_hp;
                                int to_heal = (missing / HOARD_RECOVERY_DIVISOR) + HOARD_RECOVERY_MIN;

                                obj->value[2] = UMIN(current_hp + to_heal, max_hp);
                        }
                }

                if (obj->timer == TIMER_DAMAGED && obj->carried_by)
                {
                        if (obj->item_type == ITEM_WEAPON && IS_OBJ_STAT(obj, ITEM_POISONED))
                        {
                                act("Poison is beginning to seriously damage $p.",
                                    obj->carried_by, obj, NULL, TO_CHAR);
                        }

                        else if (obj->item_type == ITEM_WEAPON && (IS_OBJ_STAT(obj, ITEM_SHARP) || IS_OBJ_STAT(obj, ITEM_BLADE_THIRST)))
                        {
                                act("$p is beginning to deteriorate.",
                                    obj->carried_by, obj, NULL, TO_CHAR);
                        }

                        else if (obj->item_type == ITEM_ARMOR && IS_OBJ_STAT(obj, ITEM_FORGED))
                        {
                                act("$p's metal looks to be in poor condition.",
                                    obj->carried_by, obj, NULL, TO_CHAR);
                        }
                }
        }
}

/*
 * Gravity already dismounts riders before entering NO_MOUNT rooms.
 * Check just the rider then; otherwise check the whole mounted pair.
 */
static bool gravity_destination_allowed(CHAR_DATA *ch,
                                        ROOM_INDEX_DATA *room)
{
        if (!room || !mounted_travel_ready(ch))
                return FALSE;

        if (ch->mount && IS_SET(room->room_flags, ROOM_NO_MOUNT))
                return undead_can_enter_room(ch, room);

        return undead_can_travel_to_room(ch, room);
}

/*
 * Aggress.
 *
 * for each mortal PC
 *     for each mob in room
 *         aggress on some random PC
 *
 */
void aggr_update()
{
        CHAR_DATA *ch;
        CHAR_DATA *mch;
        CHAR_DATA *vch;
        CHAR_DATA *victim;
        DESCRIPTOR_DATA *d;
        extern DESCRIPTOR_DATA *d_next;
        ACT_PROG_DATA *apdtmp;

        /* Gravity */
        CHAR_DATA *fch;
        CHAR_DATA *fch_next;
        ROOM_INDEX_DATA *in_room;
        ROOM_INDEX_DATA *to_room;
        static int gravity_count = 0;
        bool gravity_due;
        /* End gravity */

        static int bloodlust_count = 0;
        int cursed_utterance = 0;
        int tmp;

        /* char buf [MAX_STRING_LENGTH]; */

        while ((apdtmp = mob_act_list))
        {
                MPROG_ACT_LIST *tmp_act;

                mch = apdtmp->vo;
                /* Scripts may queue more work for this or another mob. */
                mob_act_list = apdtmp->next;

                while ((tmp_act = mch->mpact))
                {
                        mch->mpact = tmp_act->next;
                        mch->mpactnum--;
                        if (!mch->deleted)
                        {
                                if (tmp_act->obj && tmp_act->obj->deleted)
                                        tmp_act->obj = NULL;
                                if (tmp_act->ch && !tmp_act->ch->deleted)
                                        mprog_wordlist_check(tmp_act->buf, mch, tmp_act->ch,
                                                             tmp_act->obj, tmp_act->vo, ACT_PROG);
                        }
                        free_string(tmp_act->buf);
                        tmp_act->buf = NULL;
                        free_mem(tmp_act, sizeof(MPROG_ACT_LIST));
                }
                mch->mpactnum = 0;
                free_mem(apdtmp, sizeof(ACT_PROG_DATA));
        }

        gravity_due = (++gravity_count > 14);
        if (gravity_due)
                gravity_count = 0;

        for (d = descriptor_list; d; d = d_next)
        {
                d_next = d->next;
                ch = d->character;

                if (d->connected != CON_PLAYING || !ch || ch->deleted || !ch->in_room)
                        continue;

                /*
                 * Bloodlust ego items might cause players to attack any NPC
                 * target; check once per 20 pulses (5 secs); Gezhp 2001
                 */
                if (++bloodlust_count > 19 && has_ego_item_effect(ch, EGO_ITEM_BLOODLUST) && IS_AWAKE(ch) && !ch->fighting && !(IS_SET(ch->in_room->room_flags, ROOM_SAFE) || IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE)) && !IS_AFFECTED(ch, AFF_NON_CORPOREAL) && (ch->level > LEVEL_HERO || !ch->wait))
                {
                        bloodlust_count = 0;

                        for (mch = ch->in_room->people; mch; mch = mch->next_in_room)
                        {
                                if (IS_NPC(mch) && !mch->rider && !IS_SET(mch->act, ACT_CLAN_GUARD) && !number_bits(2))
                                {
                                        act("{YLust for battle overwhelms you!  $C must DIE!{x",
                                            ch, NULL, mch, TO_CHAR);
                                        act("A strange gleam appears in $n's eyes...",
                                            ch, NULL, NULL, TO_ROOM);
                                        multi_hit(ch, mch, TYPE_UNDEFINED);
                                        break;
                                }
                        }
                }

                if (gravity_due)
                {
                        /*
                         *  Gravity; Owl 20/3/22
                         */

                        /*
                         * Below check goes here in case an imm transfers a player while they're falling, or they teleport or whatever.
                         * Makes sure the PLR_FALLING gets stripped and doesn't do crash damage.
                         */

                        if (ch->in_room->sector_type != SECT_AIR
                        ||  IS_AFFECTED(ch, AFF_FLYING)
                        ||  (ch->fall_source_id && ch->fall_room_vnum != ch->in_room->vnum))
                                clear_fall_source(ch);

                        if (IS_SET(ch->act, PLR_FALLING) && ch->in_room->sector_type != SECT_AIR)
                        {
                                REMOVE_BIT(ch->act, PLR_FALLING);
                        }

                        if ((ch->in_room->sector_type == SECT_AIR) && (!IS_AFFECTED(ch, AFF_FLYING)))
                        {
                                /* Don't set below until we're sure there's an open exit down */

                                in_room = ch->in_room;

                                /* Unresolved exits cannot provide a safe landing room. */
                                if (in_room->exit[5] && in_room->exit[5]->to_room)
                                {
                                        to_room = in_room->exit[5]->to_room;
                                        /* Can we fall into it tho? headache coming */

                                        if (room_is_private(to_room))
                                        {
                                                clear_fall_source(ch);
                                                continue;
                                        }

                                        /* You -can- fall into a SECT_WATER_NOSWIM room you need a boat to enter, just bad luck. */

                                        /* Don't fall into level-restricted rooms. */
                                        if ((ch->level < to_room->area->low_enforced || ch->level > to_room->area->high_enforced) && ch->level <= LEVEL_HERO)
                                        {
                                                clear_fall_source(ch);
                                                continue;
                                        }

                                        if (to_room->area->low_level == -4 && to_room->area->high_level == -4 && !IS_NPC(ch) && !ch->clan && !IS_SET(ch->status, PLR_RONIN) && ch->level <= LEVEL_HERO)
                                        {
                                                clear_fall_source(ch);
                                                continue;
                                        }

                                        /* Check entry before a fall or forced dismount changes anything. */
                                        if (!gravity_destination_allowed(ch, to_room))
                                        {
                                                clear_fall_source(ch);
                                                continue;
                                        }

                                        /* Mount checks */

                                        if (ch->mount)
                                        {
                                                if (IS_SET(to_room->room_flags, ROOM_SOLITARY) || IS_SET(to_room->room_flags, ROOM_PRIVATE))
                                                {
                                                        clear_fall_source(ch);
                                                        continue;
                                                }

                                                if (IS_AFFECTED(ch->mount, AFF_FLYING))
                                                {
                                                        /* Don't fall if mount is flying */
                                                        clear_fall_source(ch);
                                                        continue;
                                                }

                                                if (IS_SET(to_room->room_flags, ROOM_NO_MOUNT))
                                                {
                                                        act("$c falls from $s mount.", ch, NULL, NULL, TO_ROOM);
                                                        strip_mount(ch);
                                                }
                                        }

                                        /* If we passed above mount checks you can both fall.  Check to damage mount. */
                                        /* Push char into room and add PLR_FALLING bit */

                                        SET_BIT(ch->act, PLR_FALLING);

                                        if (!IS_IMMORTAL(ch))
                                        {
                                                WAIT_STATE(ch, 1);
                                        }

                                        send_to_char("<14>Unable to stay aloft, you fall through the air!<0>\n\r\n\r", ch);

                                        if (ch->mount && !IS_NPC(ch) && !IS_SET(ch->act, PLR_WIZINVIS))
                                        {
                                                act_move("$n and $N freefall downwards, quickly vanishing from sight.", ch, NULL, ch->mount, TO_ROOM);
                                        }
                                        else if (!ch->rider && (IS_NPC(ch) || !IS_SET(ch->act, PLR_WIZINVIS)))
                                        {
                                                act("$n freefalls downwards, quickly vanishing from sight.", ch, NULL, NULL, TO_ROOM);
                                        }

                                        {
                                                uint64_t source = ch->fall_source_id;
                                                char_from_room(ch);
                                                char_to_room(ch, to_room);
                                                ch->fall_source_id = source;
                                                if (source)
                                                        ch->fall_room_vnum = ch->in_room->vnum;
                                        }

                                        if (ch->position == POS_STANDING)
                                        {
                                                do_look(ch, "auto");
                                        }

                                        if (ch->mount && !IS_NPC(ch) && !IS_SET(ch->act, PLR_WIZINVIS))
                                        {
                                                act_move("$n and $N hurtle down from above.", ch, NULL, ch->mount, TO_ROOM);
                                        }
                                        else if (!ch->rider && (IS_NPC(ch) || !IS_SET(ch->act, PLR_WIZINVIS)))
                                        {
                                                act_move("$n hurtles down from above.", ch, NULL, NULL, TO_ROOM);
                                        }

                                        for (fch = in_room->people; fch; fch = fch_next)
                                        {
                                                fch_next = fch->next_in_room;

                                                if (ch->deleted || ch->in_room != to_room)
                                                        break;
                                                if (fch->deleted || fch->in_room != in_room)
                                                        continue;

                                                if (fch->rider == ch && fch->position == POS_STANDING && ch->in_room != fch->in_room)
                                                        move_char(fch, 5);

                                                else if (fch->master == ch && fch->position == POS_STANDING && ch->in_room != fch->in_room)
                                                {
                                                        act("You follow $N.\n\r", fch, NULL, ch, TO_CHAR);
                                                        move_char(fch, 5);
                                                }
                                        }

                                        if (ch->deleted || ch->in_room != to_room)
                                                continue;

                                        if (ch->mount && ch->in_room != ch->mount->in_room)
                                        {
                                                send_to_char("\n\rYou seem to have lost your mount!\n\r", ch);
                                                strip_mount(ch);
                                                ch->position = POS_STANDING;
                                        }

                                        if (IS_SET(ch->act, PLR_FALLING) && ch->in_room->sector_type != SECT_AIR)
                                        {
                                                bool survived;
                                                REMOVE_BIT(ch->act, PLR_FALLING);
                                                if (ch->in_room->sector_type == SECT_WATER_NOSWIM || ch->in_room->sector_type == SECT_WATER_SWIM || ch->in_room->sector_type == SECT_SWAMP || ch->in_room->sector_type == SECT_UNDERWATER_GROUND || ch->in_room->sector_type == SECT_UNDERWATER)
                                                {
                                                        send_to_char("<12>You splashdown into water!<0>\n\r", ch);

                                                        if (ch->mount && !IS_NPC(ch) && !IS_SET(ch->act, PLR_WIZINVIS))
                                                        {
                                                                act_move("$n and $N splashdown into the water!", ch, NULL, ch->mount, TO_ROOM);
                                                        }
                                                        else if (!ch->rider && (IS_NPC(ch) || !IS_SET(ch->act, PLR_WIZINVIS)))
                                                        {
                                                                act_move("$n splashes down into the water.", ch, NULL, NULL, TO_ROOM);
                                                        }
                                                        survived = forced_fall_damage(ch, ch->hit / 4);
                                                }
                                                else
                                                {
                                                        send_to_char("<3>You crash down onto the ground! OOOF!<0>\n\r", ch);

                                                        if (ch->mount && !IS_NPC(ch) && !IS_SET(ch->act, PLR_WIZINVIS))
                                                        {
                                                                act_move("$n and $N crash into the ground!", ch, NULL, ch->mount, TO_ROOM);
                                                        }
                                                        else if (!ch->rider && (IS_NPC(ch) || !IS_SET(ch->act, PLR_WIZINVIS)))
                                                        {
                                                                act_move("$n crashes into the ground!", ch, NULL, NULL, TO_ROOM);
                                                        }
                                                        survived = forced_fall_damage(ch, ch->hit / 3);
                                                }

                                                if (!survived)
                                                        continue;

                                                if (IS_NPC(ch))
                                                        mprog_entry_trigger(ch);
                                                else
                                                        mprog_greet_trigger(ch);
                                                continue;
                                        }

                                        if (IS_NPC(ch))
                                                mprog_entry_trigger(ch);
                                        else
                                                mprog_greet_trigger(ch);
                                }
                                else
                                {
                                        /* No down exit */
                                        clear_fall_source(ch);
                                        continue;
                                }
                        }
                }
                /* End gravity */

                if (ch->deleted || !ch->in_room)
                        continue;

                for (mch = ch->in_room->people; mch; mch = mch->next_in_room)
                {
                        int count;
                        bool curse_aggression = FALSE;

                        /* Trauma stuff */
                        if (IS_AFFECTED(mch, AFF_EYE_TRAUMA))
                        {
                                SET_BIT(mch->affected_by, AFF_BLIND);
                        }

                        if (IS_AFFECTED(ch, AFF_EYE_TRAUMA))
                        {
                                SET_BIT(ch->affected_by, AFF_BLIND);
                        }

                        /*
                         * Mobs with DETECT_CURSE will aggro PCs who are cursed by a spell or who are carrying a cursed
                         * object. Check is_cursed() to see exactly what qualifies them.  Speaking NPCs will also yell out to
                         * explain why they are attacking if their HP is at max, which produces usually-correct behaviour.
                         * -- Owl 9/8/22
                         */

                        if ((IS_AFFECTED(mch, AFF_DETECT_CURSE) && is_cursed(ch)) && (mch != ch) && (IS_NPC(mch) && !IS_NPC(ch)) && (ch->level < LEVEL_IMMORTAL))
                        {
                                curse_aggression = TRUE;
                                cursed_utterance = 1;
                                goto fightloop;
                        }

                        if (!IS_NPC(mch) || !IS_SET(mch->act, ACT_AGGRESSIVE) || !can_see(mch, ch) || !IS_AWAKE(mch) || mch->fighting || (IS_AFFECTED(ch, AFF_DETER) && !IS_SET(mch->act, ACT_CLAN_GUARD)) || IS_SET(mch->in_room->room_flags, ROOM_SAFE) || IS_SET(mch->in_room->area->area_flags, AREA_FLAG_SAFE) || IS_AFFECTED(mch, AFF_CHARM) || IS_AFFECTED(ch, AFF_NON_CORPOREAL) || (IS_SET(mch->act, ACT_WIMPY) && IS_AWAKE(ch)) || ch->level > LEVEL_HERO || mch->rider || mch->deleted || (ch->level > mch->level + 10))
                                continue;

                fightloop:

                        /* If in a clan headquarters, don't attack anyone */
                        if (mch->in_room->area->low_level == -4 && mch->in_room->area->high_level == -4)
                                continue;

                        /*
                         * Ok we have a 'ch' player character and a 'mch' npc aggressor.
                         * Now make the aggressor fight a RANDOM pc victim in the room,
                         * giving each 'vch' an equal chance of selection.
                         */

                        count = 0;
                        victim = NULL;

                        for (vch = mch->in_room->people;
                             vch;
                             vch = vch->next_in_room)
                        {
                                if (IS_NPC(vch)
                                ||  vch->deleted
                                ||  IS_AFFECTED(vch, AFF_NON_CORPOREAL)
                                ||  vch->level >= LEVEL_IMMORTAL)
                                {
                                        continue;
                                }

                                if (undead_protection_blocks_aggression(
                                        mch, vch))
                                {
                                        continue;
                                }

                                if ((!IS_SET(mch->act, ACT_WIMPY)
                                  || !IS_AWAKE(vch))
                                &&  can_see(mch, vch))
                                {
                                        if (!number_range(0, count))
                                        {
                                                if (vch->pcdata->group_leader
                                                &&  !vch->pcdata->group_leader->deleted
                                                &&  is_same_group(
                                                        vch,
                                                        vch->pcdata->group_leader)
                                                &&  !IS_AFFECTED(
                                                        vch->pcdata->group_leader,
                                                        AFF_NON_CORPOREAL)
                                                &&  (!IS_SET(mch->act, ACT_WIMPY)
                                                  || !IS_AWAKE(
                                                         vch->pcdata->group_leader))
                                                &&  can_see(
                                                        mch,
                                                        vch->pcdata->group_leader)
                                                &&  vch->pcdata->group_leader->in_room
                                                        == mch->in_room
                                                &&  !undead_protection_blocks_aggression(
                                                        mch,
                                                        vch->pcdata->group_leader))
                                                {
                                                        victim =
                                                            vch->pcdata->group_leader;
                                                }
                                                else
                                                {
                                                        victim = vch;
                                                }
                                        }

                                        count++;
                                }
                        }

                        if (!victim)
                                continue;

                        /* Check deterrence after random selection and leader redirection. */
                        if (!curse_aggression
                        &&  IS_AFFECTED(victim, AFF_DETER)
                        &&  !IS_SET(mch->act, ACT_CLAN_GUARD))
                                continue;

                        /* Roll once for the final target, after leader redirection.
                         * Curse hunters retain their existing song bypass. */
                        if (!curse_aggression && has_tranquility(victim))
                                continue;

                        if (CAN_SPEAK(mch) && (cursed_utterance == 1) && (mch->hit == effective_max_hit(mch)))
                        {
                                cursed_utterance = 0;
                                tmp = number_percent();
                                if (tmp < 25)
                                {
                                        act("{R$c screams 'The cursed must be DESTROYED!'{x", mch, NULL, victim, TO_NOTVICT);
                                        act("{R$c screams 'The cursed must be DESTROYED!'{x", mch, NULL, victim, TO_VICT);
                                }
                                else if (tmp < 50)
                                {
                                        act("{R$c screams 'DIE, foul cursed creature!'{x", mch, NULL, victim, TO_NOTVICT);
                                        act("{R$c screams 'DIE, foul cursed creature!'{x", mch, NULL, victim, TO_VICT);
                                }
                                else if (tmp < 75)
                                {
                                        act("{R$c screeches 'I must eliminate every cursed being!'{x", mch, NULL, victim, TO_NOTVICT);
                                        act("{R$c screeches 'I will eliminate every cursed being!'{x", mch, NULL, victim, TO_VICT);
                                }
                                else
                                {
                                        act("{R$c yells 'Prepare for DEATH, accursed one!'{x", mch, NULL, victim, TO_NOTVICT);
                                        act("{R$c yells 'Prepare for DEATH, accursed one!'{x", mch, NULL, victim, TO_VICT);
                                }
                        }
                        multi_hit(mch, victim, TYPE_UNDEFINED);
                } /* mch loop */
        } /* descriptor loop */
}

/* Update the check on time for autoshutdown */
void time_update()
{
        FILE *fp;
        char *curr_time;
        char buf[MAX_STRING_LENGTH];

        if (down_time[0] == '*')
                return;

        curr_time = ctime(&current_time);
        if (!str_infix(warning1, curr_time))
        {
                sprintf(buf, "First Warning!\n\rShutdown at %s system time\n\r", down_time);
                send_to_all_char(buf);
                free_string(warning1);
                warning1 = str_dup("*");
        }

        if (!str_infix(warning2, curr_time))
        {
                sprintf(buf, "Second Warning!\n\rShutdown at %s system time\n\r", down_time);
                send_to_all_char(buf);
                free_string(warning2);
                warning2 = str_dup("*");
        }

        if (!str_infix(down_time, curr_time))
        {
                send_to_all_char("Shutdown by system.\n\r");
                log_string("Shutdown by system.");
                end_of_game();
                fclose(fpReserve);

                if (!(fp = fopen(SHUTDOWN_FILE, "a")))
                {
                        perror(SHUTDOWN_FILE);
                        bug("Could not open the Shutdown file!", 0);
                }
                else
                {
                        fprintf(fp, "Shutdown by System\n");
                        fclose(fp);
                }
                fpReserve = fopen(NULL_FILE, "r");
                merc_down = TRUE;
        }
}

/*
 * Remove deleted EXTRA_DESCR_DATA from objects.
 * Remove deleted AFFECT_DATA from chars and objects.
 * Remove deleted CHAR_DATA and OBJ_DATA from char_list and object_list.
 */
void list_update()
{
        CHAR_DATA *ch;
        CHAR_DATA *ch_next;
        CHAR_DATA *ch_prev;
        OBJ_DATA *obj;
        OBJ_DATA *obj_next;
        OBJ_DATA *obj_prev;
        AFFECT_DATA *paf;
        AFFECT_DATA *paf_next;
        AFFECT_DATA *paf_prev;
        EXTRA_DESCR_DATA *ed;
        EXTRA_DESCR_DATA *ed_next;
        extern bool delete_obj;
        extern bool delete_char;
        char buf[MAX_STRING_LENGTH];

        sprintf(last_function, "entering list_update");

        if (delete_char)
        {
                sprintf(last_function, "list_update: char_list");

                for (ch = char_list; ch; ch = ch_next)
                {
                        ch_next = ch->next;

                        for (paf = ch->affected; paf; paf = paf_next)
                        {
                                paf_next = paf->next;

                                if (paf->deleted || ch->deleted)
                                {
                                        if (ch->affected == paf)
                                                ch->affected = paf->next;
                                        else
                                        {
                                                for (paf_prev = ch->affected; paf_prev; paf_prev = paf_prev->next)
                                                {
                                                        if (paf_prev->next == paf)
                                                        {
                                                                paf_prev->next = paf->next;
                                                                break;
                                                        }
                                                }

                                                if (!paf_prev)
                                                {
                                                        bug("List_update: cannot find paf on ch.", 0);
                                                        continue;
                                                }
                                        }

                                        paf->next = affect_free;
                                        affect_free = paf;
                                }
                        }

                        if (ch->deleted)
                        {
                                if (ch == char_list)
                                        char_list = ch->next;
                                else
                                {
                                        for (ch_prev = char_list; ch_prev; ch_prev = ch_prev->next)
                                        {
                                                if (ch_prev->next == ch)
                                                {
                                                        ch_prev->next = ch->next;
                                                        break;
                                                }
                                        }

                                        if (!ch_prev)
                                        {
                                                sprintf(buf, "List_update: char %s not found.",
                                                        ch->name);
                                                bug(buf, 0);
                                                continue;
                                        }
                                }

                                free_char(ch);
                        }
                }
        }

        sprintf(last_function, "list_update: obj_list");

        if (delete_obj)
        {
                for (obj = object_list; obj; obj = obj_next)
                {
                        obj_next = obj->next;

                        if (!obj->deleted)
                                continue;

                        sprintf(last_function, "list_update: delete_obj: extra_descr");

                        for (ed = obj->extra_descr; ed; ed = ed_next)
                        {
                                ed_next = ed->next;

                                if (obj->deleted)
                                {
                                        free_string(ed->description);
                                        free_string(ed->keyword);
                                        ed->next = extra_descr_free;
                                        extra_descr_free = ed;
                                }
                        }

                        sprintf(last_function, "list_update: delete_obj: effects");

                        for (paf = obj->affected; paf; paf = paf_next)
                        {
                                paf_next = paf->next;

                                if (obj->deleted)
                                {
                                        if (obj->affected == paf)
                                                obj->affected = paf->next;
                                        else
                                        {
                                                for (paf_prev = obj->affected; paf_prev; paf_prev = paf_prev->next)
                                                {
                                                        if (paf_prev->next == paf)
                                                        {
                                                                paf_prev->next = paf->next;
                                                                break;
                                                        }
                                                }

                                                if (!paf_prev)
                                                {
                                                        bug("List_update: cannot find paf on obj.", 0);
                                                        continue;
                                                }
                                        }

                                        paf->next = affect_free;
                                        affect_free = paf;
                                }
                        }

                        sprintf(last_function, "list_update: delete_obj: list");

                        if (obj->deleted)
                        {
                                if (obj == object_list)
                                        object_list = obj->next;
                                else
                                {
                                        for (obj_prev = object_list; obj_prev; obj_prev = obj_prev->next)
                                        {
                                                if (obj_prev->next == obj)
                                                {
                                                        obj_prev->next = obj->next;
                                                        break;
                                                }
                                        }

                                        if (!obj_prev)
                                        {
                                                bug("List_update: obj %d not found.",
                                                    obj->pIndexData->vnum);
                                                continue;
                                        }
                                }

                                sprintf(last_function, "list_update: delete_obj: free_string, "
                                                       "object name is '%s'",
                                        obj->name);

                                free_string(obj->name);
                                free_string(obj->description);
                                free_string(obj->short_descr);
                                --obj->pIndexData->count;
                                obj->next = obj_free;
                                obj_free = obj;
                        }
                }
        }

        delete_obj = FALSE;
        delete_char = FALSE;

        sprintf(last_function, "leaving list_update");
}

/*
 * Room wards keep ticking even when nobody is here. They do not touch the
 * builder's permanent flags, so expiry cannot undo NO_UNDEAD.
 */
static void undead_room_ward_update(void)
{
        ROOM_INDEX_DATA *room;
        CHAR_DATA *rch;
        int iHash;

        for (iHash = 0; iHash < MAX_KEY_HASH; iHash++)
        {
                for (room = room_index_hash[iHash]; room; room = room->next)
                {
                        if (room->undead_ward_ticks <= 0)
                                continue;

                        if (--room->undead_ward_ticks > 0)
                                continue;

                        for (rch = room->people; rch; rch = rch->next_in_room)
                        {
                                if (!rch->deleted && rch->in_room == room)
                                        send_to_char(
                                            "The ward against undead fades from the room.\n\r",
                                            rch);
                        }
                }
        }
}

/*
 * Handle all kinds of updates.
 * Called once per pulse from game loop.
 * Random times to defeat tick-timing clients and players.
 */
void update_handler()
{
        static int pulse_area;
        static int pulse_mobile;
        static int pulse_violence;
        static int pulse_point;
        static int pulse_state; /* for prone and dazed state initially - Brutus */
        static int pulse_msdp;  /* <--- GCMP */
        static int pulse_drained;
        static int json_tick = 0;

        sprintf(last_function, "entering update_hander");

        if (--pulse_area <= 0)
        {
                pulse_area = number_range(PULSE_AREA / 2, 3 * PULSE_AREA / 2);
                sprintf(last_function, "update_hander: calling area_update");
                area_update();
                sprintf(last_function, "update_hander: calling quest_update");
                quest_update();
        }

        if (--pulse_violence <= 0)
        {
                pulse_violence = PULSE_VIOLENCE;
                sprintf(last_function, "update_hander: calling violence_update");
                violence_update();
        }

        if (--pulse_state <= 0)
        {
                pulse_state = PULSE_STATE;
                sprintf(last_function, "update_hander: calling state_update");
                state_update();
        }

        if (--pulse_mobile <= 0)
        {
                pulse_mobile = PULSE_MOBILE;
                sprintf(last_function, "update_hander: calling mobile_update");
                mobile_update();
                do_tournament_countdown();
        }

        if (--pulse_point <= 0)
        {
                pulse_point = number_range(PULSE_TICK / 2, 3 * PULSE_TICK / 2);
                sprintf(last_function, "update_hander: calling weather_update");
                weather_update();
                sprintf(last_function, "update_hander: calling char_update");
                char_update();
                sprintf(last_function, "update_hander: calling undead_room_ward_update");
                undead_room_ward_update();
                sprintf(last_function, "update_hander: calling obj_update");
                obj_update();
                sprintf(last_function, "update_hander: calling list_update");
                list_update();
                sprintf(last_function, "update_hander: calling deity_update");
                deity_update();
        }

        if (++json_tick >= 60)
        {
                json_write_status();
                json_write_who();
                json_write_areas();
                json_write_changes("helpfile.are", "../api/changes.json");
                json_tick = 0;
        }

        if (--pulse_drained <= 0)
        {
                CHAR_DATA *wch;

                pulse_drained = PULSE_PER_SECOND;
                for (wch = char_list; wch; wch = wch->next)
                        update_drained_condition(wch, current_time, FALSE);
        }

        if (--pulse_msdp <= 0)
        {
                pulse_msdp = PULSE_PER_SECOND;
                msdp_update();
        }

        sound_sfx_update();

        sprintf(last_function, "calling gmcp_update");
        gmcp_update(); /* Comment this out to disable for troubleshooting */

        /* <---- GMCP */

        sprintf(last_function, "calling time_update");
        time_update();

        sprintf(last_function, "calling auction_update");
        auction_update();

        sprintf(last_function, "calling bot_update");
        bot_update();

        sprintf(last_function, "calling aggr_update");
        aggr_update();

        sprintf(last_function, "leaving update_handler");
        tail_chain();
        return;
}

/*
 * save morphed items - Shade
 */
void add_morph_list(CHAR_DATA *ch, int iWear)
{
        OBJ_DATA *theObj;

        if (!(theObj = get_eq_char(ch, iWear)))
                return;

        unequip_char(ch, theObj);
        ch->pcdata->morph_list[iWear] = theObj;
}

void rem_morph_list(CHAR_DATA *ch, int iWear)
{
        OBJ_DATA *theObj = ch->pcdata->morph_list[iWear];

        ch->pcdata->morph_list[iWear] = NULL;

        if (theObj && !theObj->deleted && theObj->carried_by == ch
            && theObj->wear_loc == WEAR_NONE)
                equip_char(ch, theObj, iWear);
}

bool remove_obj(CHAR_DATA *ch, int iWear, bool fReplace);

void form_equipment_update(CHAR_DATA *ch)
{
        OBJ_DATA *obj;
        int iter;
        int jter;

        for (iter = 0; iter < MAX_WEAR; iter++)
        {
                jter = eq_slot_to_wear_bit[iter];

                obj = get_eq_char(ch, iter);

                /*
                 * no object currently worn - reapply what was there
                 */

                if (!obj)
                {
                        if (form_wear_table[ch->form].can_wear[jter])
                                rem_morph_list(ch, iter);
                }

                else
                {
                        /*
                         * there is an object there
                         */

                        if (IS_SET(obj->extra_flags, ITEM_BODY_PART))
                        {
                                unequip_char(ch, obj);
                                extract_obj(obj);
                                /* Keep saved gear until the destination can wear it. */
                                if (form_wear_table[ch->form].can_wear[jter])
                                        rem_morph_list(ch, iter);
                        }

                        else if (!form_wear_table[ch->form].can_wear[jter])
                                add_morph_list(ch, iter);
                }
        }
}

/*
 * the auction update - another very important part
 */
/*
 * Return escrow to its original sources when possible. If either share
 * cannot fit, try the whole refund in one place before dropping it.
 * Clear escrow before messages so repeated cleanup cannot pay it twice.
 */
bool refund_auction_bid(void)
{
        CHAR_DATA *buyer;
        enum { REFUND_BANK, REFUND_PURSE, REFUND_ROOM, REFUND_SPLIT } destination;
        int64_t amount, bank_share, purse_share;
        bool bank_fits;
        bool purse_fits;
        OBJ_DATA *money;

        if (!auction || auction->bet == 0)
                return TRUE;

        buyer = auction->buyer;
        if (auction->bet < 0 || auction->bet > 1000000
            || auction->bank_bet < 0 || auction->bank_bet > auction->bet
            || !buyer || buyer->deleted || IS_NPC(buyer) || !buyer->pcdata)
        {
                bug("Refund_auction_bid: invalid escrow or buyer.", 0);
                return FALSE;
        }

        amount = (int64_t)auction->bet * COIN_PLAT;
        bank_share = (int64_t)auction->bank_bet * COIN_PLAT;
        purse_share = amount - bank_share;
        bank_fits = (int64_t)buyer->pcdata->bank + amount <= INT_MAX;
        purse_fits = can_receive_coins(amount, buyer);

        if (bank_share && purse_share
        &&  (int64_t)buyer->pcdata->bank + bank_share <= INT_MAX
        &&  can_receive_coins(purse_share, buyer))
                destination = REFUND_SPLIT;
        else if (bank_share)
                destination = bank_fits ? REFUND_BANK
                            : purse_fits ? REFUND_PURSE : REFUND_ROOM;
        else
                destination = purse_fits ? REFUND_PURSE
                            : bank_fits ? REFUND_BANK : REFUND_ROOM;

        if (destination == REFUND_ROOM && !buyer->in_room)
        {
                /* Leave escrow intact if an invalid lifecycle removed its room. */
                bug("Refund_auction_bid: buyer has no room for refund.", 0);
                return FALSE;
        }

        if (destination == REFUND_BANK)
                buyer->pcdata->bank += (int)amount;
        else if (destination == REFUND_PURSE)
        {
                if (!coins_to_char(amount, buyer, COINS_ADD))
                        return FALSE;
        }
        else if (destination == REFUND_SPLIT)
        {
                if (!coins_to_char(purse_share, buyer, COINS_ADD))
                        return FALSE;
                buyer->pcdata->bank += (int)bank_share;
        }
        else
        {
                money = create_money(auction->bet, 0, 0, 0);
                if (!money)
                {
                        bug("Refund_auction_bid: unable to create refund coins.", 0);
                        return FALSE;
                }
                obj_to_room(money, buyer->in_room);
        }

        auction->buyer = NULL;
        auction->bet = 0;
        auction->bank_bet = 0;

        if (destination == REFUND_BANK)
                send_to_char("Your auction money has been refunded to your bank account.\n\r", buyer);
        else if (destination == REFUND_PURSE)
                send_to_char("Your auction money has been refunded to your purse.\n\r", buyer);
        else if (destination == REFUND_SPLIT)
                send_to_char("Your auction money has been refunded to your bank account and purse.\n\r", buyer);
        else
        {
                send_to_char("Your auction refund will not fit in your purse or bank account.\n\r"
                             "The auctioneer has placed your coins on the ground here.\n\r", buyer);
                act("The auctioneer places $n's refunded coins on the ground.",
                    buyer, NULL, NULL, TO_ROOM);
        }
        return TRUE;
}

/* End all auction references while the item and participants are still valid. */
bool cancel_auction(const char *reason, bool return_item, CHAR_DATA *leaving)
{
        OBJ_DATA *item;
        CHAR_DATA *seller;
        char buf[MAX_STRING_LENGTH];

        if (!auction || !auction->item)
                return TRUE;

        item = auction->item;
        seller = auction->seller;
        if (return_item && (!seller || seller->deleted
                            || (seller == leaving && !seller->in_room)))
        {
                bug("Cancel_auction: invalid seller for returned item.", 0);
                return FALSE;
        }
        if (!refund_auction_bid())
                return FALSE;

        memset(auction, 0, sizeof(*auction));
        sprintf(buf, "%s: auction cancelled because %s.", item->short_descr, reason);
        talk_auction(buf);

        if (return_item && !item->deleted)
        {
                if (seller == leaving)
                {
                        obj_to_room(item, seller->in_room);
                        act("The auctioneer places $p on the ground as your sale is cancelled.",
                            seller, item, NULL, TO_CHAR);
                }
                else
                {
                        obj_to_char(item, seller);
                        act("The auctioneer returns $p to you as your sale is cancelled.",
                            seller, item, NULL, TO_CHAR);
                }
        }
        return TRUE;
}

void auction_update()
{
        char buf[MAX_STRING_LENGTH];

        if (auction->item && auction->item->deleted)
        {
                cancel_auction("the item is no longer available", FALSE, NULL);
                return;
        }

        if (auction->item && --auction->pulse <= 0)
        {
                auction->pulse = PULSE_AUCTION;

                switch (++auction->going)
                {
                case 1:
                case 2:
                        if (auction->bet > 0)
                        {
                                sprintf(buf, "%s: going %s for %d platinum...",
                                        auction->item->short_descr,
                                        ((auction->going == 1) ? "once" : "twice"), auction->bet);
                        }
                        else
                        {
                                sprintf(buf, "%s: going %s (no bid received yet).",
                                        auction->item->short_descr,
                                        ((auction->going == 1) ? "once" : "twice"));
                        }

                        talk_auction(buf);
                        break;

                case 3:
                        if (auction->bet > 0)
                        {
                                if ((int64_t)auction->seller->pcdata->bank
                                    + (int64_t)auction->bet * COIN_PLAT > INT_MAX)
                                {
                                        cancel_auction("the seller's bank cannot hold the payment",
                                                       TRUE, NULL);
                                        break;
                                }

                                sprintf(buf, "%s has been sold to %s for %d platinum.",
                                        auction->item->short_descr,
                                        auction->buyer->name,
                                        auction->bet);
                                talk_auction(buf);

                                obj_to_char(auction->item, auction->buyer);

                                act("The auctioneer appears before you in a puff of smoke and hands you $p.",
                                    auction->buyer, auction->item, NULL, TO_CHAR);
                                act("The auctioneer appears before $n, and hands $m $p.",
                                    auction->buyer, auction->item, NULL, TO_ROOM);

                                auction->seller->pcdata->bank =
                                    (int)((int64_t)auction->seller->pcdata->bank
                                          + (int64_t)auction->bet * COIN_PLAT);
                                sprintf(buf, "%d platinum has been placed in your bank account.\n\r",
                                        auction->bet);
                                send_to_char(buf, auction->seller);

                                memset(auction, 0, sizeof(*auction));
                        }
                        else
                        {
                                sprintf(buf, "No bids were received for %s: this item has been removed from auction.",
                                        auction->item->short_descr);
                                talk_auction(buf);

                                act("The auctioneer appears before you to return $p to you.",
                                    auction->seller, auction->item, NULL, TO_CHAR);
                                act("The auctioneer appears before $n to return $p to $m.",
                                    auction->seller, auction->item, NULL, TO_ROOM);

                                obj_to_char(auction->item, auction->seller);
                                memset(auction, 0, sizeof(*auction));
                        }
                }
        }

        sprintf(last_function, "leaving auction_update");
}

void recharge_bonuses(CHAR_DATA *ch)
{
        if (IS_NPC(ch))
                return;

        PC_DATA *pcdata = ch->pcdata;
        if (!pcdata)
                return;

        long current_lhour = (current_time - 650336715) / (PULSE_TICK / PULSE_PER_SECOND);
        long current_lday = current_lhour / 24;

        long last_lhour = (pcdata->last_recharge - 650336715) / (PULSE_TICK / PULSE_PER_SECOND);
        long last_lday = last_lhour / 24;

        if ((current_lday - last_lday) < 1)
        {
                /* send_to_char("Not enough time has passed to recharge your bonuses.\r\n", ch); */
                return;
        }

        if (!pcdata->slept)
        {
                /* send_to_char("You have not slept since your last recharge.\r\n", ch); */
                return;
        }

        pcdata->bonus = pcdata->max_bonus;
        pcdata->slept = false;
        pcdata->last_recharge = current_time;

        send_to_char("<45>You feel refreshed and your bonus actions are fully recharged.\r\n<0>", ch);
}

int questpoints_required_for_advance(int level)
{
        switch (level)
        {
            case 29:
                return 1;

            case 49:
                return 200;

            case 79:
                return 500;

            case 99:
                return 1000;
        }

        return 0;
}

bool check_questpoints_allow_level_gain(CHAR_DATA *ch, bool verbose)
{
        int qp;
        char buf[MAX_STRING_LENGTH];

        if (IS_NPC(ch))
                return FALSE;

        qp = questpoints_required_for_advance(ch->level);

        if (qp == 0)
                return TRUE;

        if (ch->pcdata->totalqp < qp)
        {
                if (verbose)
                {
                        sprintf(buf,
                                "You need at least %d quest point%s to advance to level %d.\n\r",
                                qp,
                                (qp == 1) ? "" : "s",
                                ch->level + 1);
                        send_to_char(buf, ch);
                }
                return FALSE;
        }

        return TRUE;
}

void msdp_update(void)
{
        DESCRIPTOR_DATA *d;
        int PlayerCount = 0;

        for (d = descriptor_list; d != NULL; d = d->next)
        {
                if (d->character && d->connected == CON_PLAYING && !IS_NPC(d->character))
                {
                        char buf[MAX_STRING_LENGTH];
                        /*char buf2[MAX_STRING_LENGTH];*/
                        CHAR_DATA *pOpponent = d->character->fighting;
                        ROOM_INDEX_DATA *pRoom = d->character->in_room;
                        AFFECT_DATA *paf;
                        /*int temphitroll;*/

                        ++PlayerCount;

                        MSDPSetString(d, eMSDP_CHARACTER_NAME, d->character->name);
                        MSDPSetNumber(d, eMSDP_ALIGNMENT, d->character->alignment);
                        MSDPSetNumber(d, eMSDP_EXPERIENCE, d->character->exp);
                        /*
                                    MSDPSetNumber( d, eMSDP_EXPERIENCE_MAX, TBD );
                                    MSDPSetNumber( d, eMSDP_EXPERIENCE_TNL, TBD );
                        */
                        MSDPSetNumber(d, eMSDP_HEALTH, d->character->hit);
                        MSDPSetNumber(d, eMSDP_HEALTH_MAX, effective_max_hit(d->character));
                        MSDPSetNumber(d, eMSDP_LEVEL, d->character->level);
                        /*
                                    MSDPSetString( d, eMSDP_RACE, TBD );
                        */
                        MSDPSetString(d, eMSDP_CLASS, class_table[d->character->class].who_name);
                        MSDPSetString(d, eMSDP_SUBCLASS, sub_class_table[d->character->sub_class].who_name);
                        MSDPSetNumber(d, eMSDP_MANA, d->character->mana);
                        MSDPSetNumber(d, eMSDP_MANA_MAX, effective_max_mana(d->character));
                        MSDPSetNumber(d, eMSDP_WIMPY, d->character->wimpy);
                        /* MSDPSetNumber( d, eMSDP_PRACTICE, d->character->practice ); */
                        MSDPSetNumber(d, eMSDP_MONEY, d->character->gold);
                        MSDPSetNumber(d, eMSDP_MOVEMENT, d->character->move);
                        MSDPSetNumber(d, eMSDP_MOVEMENT_MAX, d->character->max_move);
                        MSDPSetNumber(d, eMSDP_HITROLL, GET_HITROLL(d->character));
                        /*temphitroll =  GET_HITROLL(d->character);
                        sprintf(buf2, "Hitroll in update.c is %d \r\n", temphitroll);
                        log_string(buf2);*/
                        MSDPSetNumber(d, eMSDP_DAMROLL, GET_DAMROLL(d->character));
                        MSDPSetNumber(d, eMSDP_AC, GET_AC(d->character));
                        MSDPSetNumber(d, eMSDP_STR, get_curr_str(d->character));
                        MSDPSetNumber(d, eMSDP_INT, get_curr_int(d->character));
                        MSDPSetNumber(d, eMSDP_WIS, get_curr_wis(d->character));
                        MSDPSetNumber(d, eMSDP_DEX, get_curr_dex(d->character));
                        MSDPSetNumber(d, eMSDP_CON, get_curr_con(d->character));
                        MSDPSetNumber(d, eMSDP_STR_PERM, d->character->pcdata->perm_str);
                        MSDPSetNumber(d, eMSDP_INT_PERM, d->character->pcdata->perm_int);
                        MSDPSetNumber(d, eMSDP_WIS_PERM, d->character->pcdata->perm_wis);
                        MSDPSetNumber(d, eMSDP_DEX_PERM, d->character->pcdata->perm_dex);
                        MSDPSetNumber(d, eMSDP_CON_PERM, d->character->pcdata->perm_con);

                        /* This would be better moved elsewhere */
                        if (pOpponent != NULL)
                        {
                                int hit_points = (pOpponent->hit * 100) / effective_max_hit(pOpponent);
                                MSDPSetNumber(d, eMSDP_OPPONENT_HEALTH, hit_points);
                                MSDPSetNumber(d, eMSDP_OPPONENT_HEALTH_MAX, 100);
                                MSDPSetNumber(d, eMSDP_OPPONENT_LEVEL, pOpponent->level);
                                MSDPSetString(d, eMSDP_OPPONENT_NAME, pOpponent->name);
                        }
                        else /* Clear the values */
                        {
                                MSDPSetNumber(d, eMSDP_OPPONENT_HEALTH, 0);
                                MSDPSetNumber(d, eMSDP_OPPONENT_LEVEL, 0);
                                MSDPSetString(d, eMSDP_OPPONENT_NAME, "");
                        }

                        /* Only update room stuff if they've changed room */
                        if (pRoom && pRoom->vnum != d->pProtocol->pVariables[eMSDP_ROOM_VNUM]->ValueInt)
                        {
                                int i; /* Loop counter */
                                buf[0] = '\0';

                                for (i = DIR_NORTH; i <= DIR_DOWN; ++i)
                                {
                                        if (pRoom->exit[i] != NULL)
                                        {
                                                const char MsdpVar[] = {(char)MSDP_VAR, '\0'};
                                                const char MsdpVal[] = {(char)MSDP_VAL, '\0'};
                                                /*     extern char *const dir_name[]; */

                                                strcat(buf, MsdpVar);
                                                /*strcat( buf, dir_name[i] ); */
                                                strcat(buf, MsdpVal);

                                                if (IS_SET(pRoom->exit[i]->exit_info, EX_CLOSED))
                                                        strcat(buf, "C");
                                                else /* The exit is open */
                                                        strcat(buf, "O");
                                        }
                                }

                                if (pRoom->area != NULL)
                                        MSDPSetString(d, eMSDP_AREA_NAME, pRoom->area->name);

                                MSDPSetString(d, eMSDP_ROOM_NAME, pRoom->name);
                                MSDPSetTable(d, eMSDP_ROOM_EXITS, buf);
                                MSDPSetNumber(d, eMSDP_ROOM_VNUM, pRoom->vnum);
                        }
                        /*
                                    MSDPSetNumber( d, eMSDP_WORLD_TIME, d->character-> );
                        */

                        buf[0] = '\0';
                        for (paf = d->character->affected; paf; paf = paf->next)
                        {
                                char skill_buf[MAX_STRING_LENGTH];
                                sprintf(skill_buf, "%c%s%c%d",
                                        (char)MSDP_VAR, skill_table[paf->type].name,
                                        (char)MSDP_VAL, paf->duration);
                                strcat(buf, skill_buf);
                        }
                        MSDPSetTable(d, eMSDP_AFFECTS, buf);

                        MSDPUpdate(d);
                }
        }

        /* Ideally this should be called once at startup, and again whenever
         * someone leaves or joins the mud.  But this works, and it keeps the
         * snippet simple.  Optimise as you see fit.
         */
        MSSPSetPlayers(PlayerCount);
}

/***************************************************************************
 * GMCP ADDON
 * File: update.c
 *
 * Add a new gmcp_update() function.
 ***************************************************************************/

static void gmcp_update_quest(DESCRIPTOR_DATA *d)
{
        CHAR_DATA       *ch;
        MOB_INDEX_DATA  *giver;
        ROOM_INDEX_DATA *questroom;
        AREA_DATA       *questarea;
        MOB_INDEX_DATA  *mob_index;
        OBJ_INDEX_DATA  *obj_index;
        const char      *status;
        const char      *type;
        const char      *giver_name;
        const char      *target_name;
        const char      *room_name;
        const char      *area_name;
        int              active;
        int              complete;
        int              mob_vnum;
        int              object_vnum;
        int              giver_vnum;
        int              room_vnum;
        int              required;
        int              shortfall;
        int              area_id;

        if (!d || !d->character || IS_NPC(d->character)
        ||  !d->character->pcdata)
        {
                return;
        }

        ch = d->character;
        active = IS_SET(ch->act, PLR_QUESTOR) ? 1 : 0;

        giver_vnum = active ? ch->pcdata->quest_giver_vnum : 0;
        giver = giver_vnum > 0 ? get_mob_index(giver_vnum) : NULL;
        questroom = active ? ch->pcdata->questroom : NULL;
        questarea = active ? ch->pcdata->questarea : NULL;
        mob_index = NULL;
        obj_index = NULL;

        mob_vnum = active ? ch->pcdata->questmob : 0;
        object_vnum = active ? ch->pcdata->questobj : 0;
        complete = 0;
        room_vnum = questroom ? questroom->vnum : 0;

        status = "available";
        type = "none";
        giver_name = "";
        target_name = "";
        room_name = questroom && questroom->name
                ? questroom->name
                : "";

        if (!questarea && questroom)
                questarea = questroom->area;

        area_name = questarea && questarea->name
                ? questarea->name
                : "";

        area_id = questarea
        ? (questarea->low_r_vnum > 0
            ? questarea->low_r_vnum
            : room_vnum)
        : 0;

        if (giver && giver->short_descr)
                giver_name = giver->short_descr;
        else
                giver_vnum = 0;

        if (active && mob_vnum != 0)
        {
                type = "kill";

                if (mob_vnum == -1)
                {
                        complete = 1;
                }
                else
                {
                        mob_index = get_mob_index(mob_vnum);

                        if (mob_index && mob_index->short_descr)
                                target_name = mob_index->short_descr;
                }
        }
        else if (active && object_vnum > 0)
        {
                type = "retrieve";
                obj_index = get_obj_index(object_vnum);

                if (obj_index && obj_index->short_descr)
                        target_name = obj_index->short_descr;

                if (get_quest_object(ch))
                        complete = 1;
        }

        if (active)
                status = complete ? "return" : "active";
        else if (ch->pcdata->nextquest > 0)
                status = "cooldown";

        required = questpoints_required_for_advance(ch->level);
        shortfall = UMAX(0, required - ch->pcdata->totalqp);

        UpdateGMCPNumber(d, GMCP_QUEST_ACTIVE, active);
        UpdateGMCPString(d, GMCP_QUEST_STATUS, status);
        UpdateGMCPString(d, GMCP_QUEST_TYPE, type);
        UpdateGMCPNumber(d, GMCP_QUEST_COMPLETE, complete);
        UpdateGMCPNumber(d, GMCP_QUEST_COUNTDOWN,
                         ch->pcdata->countdown);
        UpdateGMCPNumber(d, GMCP_QUEST_NEXT,
                         ch->pcdata->nextquest);
        UpdateGMCPNumber(d, GMCP_QUEST_POINTS,
                         ch->pcdata->questpoints);
        UpdateGMCPNumber(d, GMCP_QUEST_TOTAL_POINTS,
                         ch->pcdata->totalqp);
        UpdateGMCPNumber(d, GMCP_QUEST_MOB,
                         mob_vnum);
        UpdateGMCPNumber(d, GMCP_QUEST_OBJECT,
                         object_vnum);
        UpdateGMCPNumber(d, GMCP_QUEST_GIVER_VNUM,
                         giver_vnum);
        UpdateGMCPString(d, GMCP_QUEST_GIVER_NAME,
                         giver_name ? giver_name : "");
        UpdateGMCPString(d, GMCP_QUEST_TARGET_NAME,
                         target_name ? target_name : "");
        UpdateGMCPNumber(d, GMCP_QUEST_ROOM_VNUM,
                         room_vnum);
        UpdateGMCPString(d, GMCP_QUEST_ROOM_NAME,
                         room_name);
        UpdateGMCPString(d, GMCP_QUEST_AREA_NAME,
                         area_name);
        UpdateGMCPNumber(d, GMCP_QUEST_AREA_ID,
                         area_id);
        UpdateGMCPNumber(d, GMCP_QUEST_LEVEL_QP_REQUIRED,
                         required);
        UpdateGMCPNumber(d, GMCP_QUEST_LEVEL_QP_SHORTFALL,
                         shortfall);
}

void gmcp_update(void)
{
        DESCRIPTOR_DATA *d;

        for (d = descriptor_list; d != NULL; d = d->next)
        {
                if (d->character && d->connected == CON_PLAYING && !IS_NPC(d->character))
                {
                        ROOM_INDEX_DATA *room = d->character->in_room;
                        CHAR_DATA *enemy = d->character->fighting;
                        AFFECT_DATA *paf;
                        OBJ_DATA *obj;
                        char buf[MAX_STRING_LENGTH];
                        char buf2[MAX_STRING_LENGTH];
                        char buf3[MAX_STRING_LENGTH];
                        char buf4[MAX_STRING_LENGTH];
                        char exit_details[MAX_STRING_LENGTH];
                        char room_tags[MAX_INPUT_LENGTH];
                        char **prgpstrShow;
                        char *pstrShow;
                        int *prgnShow;
                        int obj_count;
                        int nShow;
                        int iShow;
                        int rNext;
                        int rSetcount;

                        bool fShort;
                        bool fShowNothing;
                        bool fCombine;

                        obj_count = 0;
                        nShow = 0;
                        rNext = 0;
                        rSetcount = 0;
                        fShort = TRUE;
                        fShowNothing = TRUE;

                        /*
                         * Recalculate access and effective channel state.
                         * GMCPSendChannelState() emits only when the JSON body
                         * differs from the last body sent to this descriptor.
                         */
                        gmcp_send_channel_state(d->character);

                        UpdateGMCPString(d, GMCP_NAME, d->character->name);
                        UpdateGMCPString(d, GMCP_RACE, race_table[d->character->race].race_name);
                        UpdateGMCPString(d, GMCP_CLASS, full_class_name(d->character->class));
                        UpdateGMCPString(d, GMCP_SUBCLASS, full_sub_class_name(d->character->sub_class));
                        UpdateGMCPNumber(d, GMCP_SEX, d->character->sex);

                        UpdateGMCPNumber(d, GMCP_HP, d->character->hit);
                        UpdateGMCPNumber(d, GMCP_MANA, d->character->mana);
                        UpdateGMCPNumber(d, GMCP_MOVE, d->character->move);
                        UpdateGMCPNumber(d, GMCP_MAX_HP, effective_max_hit(d->character));
                        UpdateGMCPNumber(d, GMCP_MAX_MANA, effective_max_mana(d->character));
                        UpdateGMCPNumber(d, GMCP_MAX_MOVE, d->character->max_move);
                        UpdateGMCPNumber(d, GMCP_POSITION, d->character->position);
                        UpdateGMCPString(
                                d,
                                GMCP_FORM,
                                extra_form_name(d->character->form));
                        UpdateGMCPNumber(d, GMCP_RAGE, d->character->rage);
                        UpdateGMCPNumber(
                                d,
                                GMCP_MAX_RAGE,
                                d->character->max_rage);

                        UpdateGMCPNumber(
                                d,
                                GMCP_HUNGER,
                                d->character->pcdata->condition[COND_FULL]);

                        UpdateGMCPNumber(
                                d,
                                GMCP_MAX_HUNGER,
                                MAX_FOOD);

                        UpdateGMCPNumber(
                                d,
                                GMCP_THIRST,
                                d->character->pcdata->condition[COND_THIRST]);

                        UpdateGMCPNumber(
                                d,
                                GMCP_MAX_THIRST,
                                MAX_DRINK);

                        UpdateGMCPNumber(
                                d,
                                GMCP_DRUNK,
                                d->character->pcdata->condition[COND_DRUNK]);

                        UpdateGMCPNumber(
                                d,
                                GMCP_MAX_DRUNK,
                                MAX_DRUNK);

                        UpdateGMCPNumber(d, GMCP_STR, d->character->pcdata->perm_str);
                        UpdateGMCPNumber(d, GMCP_INT, d->character->pcdata->perm_int);
                        UpdateGMCPNumber(d, GMCP_WIS, d->character->pcdata->perm_wis);
                        UpdateGMCPNumber(d, GMCP_DEX, d->character->pcdata->perm_dex);
                        UpdateGMCPNumber(d, GMCP_CON, d->character->pcdata->perm_con);

                        UpdateGMCPNumber(d, GMCP_STR_MOD, (get_curr_str(d->character)));
                        UpdateGMCPNumber(d, GMCP_INT_MOD, (get_curr_int(d->character)));
                        UpdateGMCPNumber(d, GMCP_WIS_MOD, (get_curr_wis(d->character)));
                        UpdateGMCPNumber(d, GMCP_DEX_MOD, (get_curr_dex(d->character)));
                        UpdateGMCPNumber(d, GMCP_CON_MOD, (get_curr_con(d->character)));

                        if (d->character->level >= 15)
                        {
                                UpdateGMCPNumber(d, GMCP_HITROLL, GET_HITROLL(d->character));
                        }
                        else
                        {
                                /* Send a ridiculous false number so GUI knows to conceal it, same # for other lvl-restricted stats */
                                UpdateGMCPNumber(d, GMCP_HITROLL, 50000);
                        }

                        if (d->character->level >= 15)
                        {
                                UpdateGMCPNumber(d, GMCP_DAMROLL, GET_DAMROLL(d->character));
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_DAMROLL, 50000);
                        }

                        UpdateGMCPNumber(d, GMCP_WIMPY, d->character->wimpy);
                        UpdateGMCPNumber(d, GMCP_CARRY_NUMBER, d->character->carry_number);
                        UpdateGMCPNumber(d, GMCP_CARRY_MAXNUM, (can_carry_n(d->character)));
                        UpdateGMCPNumber(d, GMCP_CARRY_WEIGHT, (d->character->carry_weight + d->character->coin_weight));
                        UpdateGMCPNumber(d, GMCP_CARRY_MAXWEIGHT, (can_carry_w(d->character)));

                        if (d->character->level >= 20)
                        {
                                UpdateGMCPNumber(d, GMCP_AC, GET_AC(d->character));
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_AC, 50000);
                        }

                        UpdateGMCPNumber(d, GMCP_FAME, d->character->pcdata->fame);

                        if (d->character->level >= 20)
                        {
                                UpdateGMCPNumber(d, GMCP_SAVE_VS, d->character->saving_throw);
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_SAVE_VS, 50000);
                        }

                        if (d->character->level >= 15)
                        {
                                UpdateGMCPNumber(d, GMCP_CRITICAL, GET_CRIT(d->character));
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_CRITICAL, 50000);
                        }

                        if (d->character->level >= 15)
                        {
                                UpdateGMCPNumber(d, GMCP_SWIFTNESS, GET_SWIFT(d->character));
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_SWIFTNESS, 50000);
                        }

                        if (d->character->level >= 15)
                        {
                                UpdateGMCPNumber(d, GMCP_RESIST_ACID, d->character->resist_acid);
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_RESIST_ACID, 50000);
                        }

                        if (d->character->level >= 15)
                        {
                                UpdateGMCPNumber(d, GMCP_RESIST_LIGHTNING, d->character->resist_lightning);
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_RESIST_LIGHTNING, 50000);
                        }

                        if (d->character->level >= 15)
                        {
                                UpdateGMCPNumber(d, GMCP_RESIST_HEAT, d->character->resist_heat);
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_RESIST_HEAT, 50000);
                        }

                        if (d->character->level >= 15)
                        {
                                UpdateGMCPNumber(d, GMCP_RESIST_COLD, d->character->resist_cold);
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_RESIST_COLD, 50000);
                        }

                        if (d->character->level >= 10)
                        {
                                UpdateGMCPNumber(d, GMCP_ALIGNMENT, d->character->alignment);
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_ALIGNMENT, 50000);
                        }

                        UpdateGMCPNumber(d, GMCP_LEVEL, d->character->level);
                        UpdateGMCPNumber(d, GMCP_XP, d->character->exp);
                        if (d->character->level >= LEVEL_HERO)
                        {
                                UpdateGMCPNumber(d, GMCP_XP_MAX, d->character->exp);
                                UpdateGMCPNumber(d, GMCP_XP_TNL, 0);
                                UpdateGMCPNumber(d, GMCP_XP_CURLEVEL, 0);
                        }
                        else
                        {
                                UpdateGMCPNumber(d, GMCP_XP_MAX, (level_table[d->character->level].exp_total));
                                UpdateGMCPNumber(d, GMCP_XP_TNL, (level_table[d->character->level].exp_total) - d->character->exp);
                                UpdateGMCPNumber(d, GMCP_XP_CURLEVEL, (level_table[d->character->level].exp_level));
                        }
                        UpdateGMCPNumber(d, GMCP_PRACTICE, d->character->pcdata->str_prac);
                        UpdateGMCPNumber(d, GMCP_PLATINUM, d->character->plat);
                        UpdateGMCPNumber(d, GMCP_GOLD, d->character->gold);
                        UpdateGMCPNumber(d, GMCP_SILVER, d->character->silver);
                        UpdateGMCPNumber(d, GMCP_COPPER, d->character->copper);
                        UpdateGMCPNumber(d, GMCP_STEEL, d->character->smelted_steel);
                        UpdateGMCPNumber(d, GMCP_TITANIUM, d->character->smelted_titanium);
                        UpdateGMCPNumber(d, GMCP_ADAMANTITE, d->character->smelted_adamantite);
                        UpdateGMCPNumber(d, GMCP_ELECTRUM, d->character->smelted_electrum);
                        UpdateGMCPNumber(d, GMCP_STARMETAL, d->character->smelted_starmetal);
                        gmcp_update_quest(d);
                        gmcp_update_room_arrival(d, room);

                        UpdateGMCPString(
                                d,
                                GMCP_AREA,
                                room->area->name);

                        UpdateGMCPNumber(
                                d,
                                GMCP_AREA_ID,
                                gmcp_area_id(room));

                        UpdateGMCPString(
                                d,
                                GMCP_ROOM_NAME,
                                room->name);

                        UpdateGMCPNumber(d, GMCP_ROOM_SECT, d->character->in_room->sector_type);
                        UpdateGMCPString(d, GMCP_ROOM_SECT_TXT, sector_name( d->character->in_room->sector_type ));
                        char room_desc_flat [ MAX_STRING_LENGTH ];

                        /* Room descriptions follow LOOK's visual restrictions. */
                        room_desc_flat[0] = '\0';
                        if (d->character->position > POS_SLEEPING
                        &&  !IS_AFFECTED(d->character, AFF_BLIND)
                        &&  (IS_SET(d->character->act, PLR_HOLYLIGHT)
                            || d->character->sub_class == SUB_CLASS_VAMPIRE
                            || d->character->form == FORM_FLY
                            || !room_is_dark(room)))
                        {
                                gmcp_flatten_text( room_desc_flat,
                                                   room->description,
                                                   MAX_STRING_LENGTH );
                        }

                        UpdateGMCPString( d, GMCP_ROOM_DESC, room_desc_flat );
                        UpdateGMCPNumber(d, GMCP_ROOM_FLAGS, d->character->in_room->room_flags);
                        UpdateGMCPNumber(d, GMCP_ROOM_VNUM, d->character->in_room->vnum);

                        buf4[0] = '\0';
                        if (d->character->in_room->room_flags)
                        {
                                for (rNext = 1; rNext > 0 && rNext <= BIT_25; rNext *= 2)
                                {
                                        if (IS_SET(d->character->in_room->room_flags, rNext))
                                        {
                                                rSetcount++;

                                                if (rSetcount != 1)
                                                        strcat(buf4, " ");

                                                strcat(buf4, room_flag_name(rNext));
                                        }
                                }
                        }
                        rSetcount = 0;

                        UpdateGMCPString(d, GMCP_ROOM_FLAGS, buf4);
                        gmcp_build_room_tags(
                                d->character,
                                room,
                                room_tags,
                                sizeof(room_tags));

                        UpdateGMCPString(
                                d,
                                GMCP_ROOM_TAGS,
                                room_tags);

                        sprintf(buf, "%d", d->character->in_room->vnum);

                        if (room && !strcmp(buf, d->pProtocol->GMCPVariable[GMCP_ROOM_VNUM]))
                        {
                                static const char *exit[] = {"n", "e", "s", "w", "u", "d"};
                                int i;
                                /*UpdateGMCPString( d, GMCP_AREA, d->character->in_room->area->name );
                                UpdateGMCPString( d, GMCP_ROOM_NAME, d->character->in_room->name );
                                UpdateGMCPNumber( d, GMCP_ROOM_VNUM, d->character->in_room->vnum );*/
                                buf[0] = '\0';
                                buf2[0] = '\0';

                                for (i = DIR_NORTH; i <= DIR_DOWN; i++)
                                {
                                        if (!room->exit[i])
                                                continue;

                                        if (!room->exit[i]->to_room)
                                                continue;

                                        if (buf[0] == '\0')
                                        {
#ifndef COLOR_CODE_FIX

                                                sprintf(buf, "\"%s\": \"%d\"", exit[i], room->exit[i]->to_room->vnum);
#else
                                                sprintf(buf, "\"%s\": \"%d\"", exit[i], room->exit[i]->to_room->vnum);
#endif
                                        }
                                        else
                                        {
                                                sprintf(buf2, ", \"%s\": \"%d\"", exit[i], room->exit[i]->to_room->vnum);
                                                strcat(buf, buf2);
                                        }
                                }

                                UpdateGMCPString(d, GMCP_ROOM_EXITS, buf);
                                gmcp_build_exit_details(
                                        d->character,
                                        room,
                                        exit_details,
                                        sizeof(exit_details));

                                UpdateGMCPString(
                                        d,
                                        GMCP_ROOM_EXIT_DETAILS,
                                        exit_details);
                        }

                        if (enemy)
                        {
                                CHAR_DATA *ch;
                                buf[0] = '\0';
                                buf2[0] = '\0';

                                for (ch = room->people; ch; ch = ch->next_in_room)
                                {
                                        /* Don't check current ch as this will double up enemies. */
                                        if (ch == d->character)
                                                continue;

                                        /* isnpc value is 0 if enemy is a PC, otherwise it is the VNUM of the mobile. */
                                        if (enemy == ch->fighting || ch->fighting == d->character)
                                        {
#ifndef COLOR_CODE_FIX
                                                char enemy_long_desc [ MAX_STRING_LENGTH ];
                                                char enemy_look_desc [ MAX_STRING_LENGTH ];

                                                gmcp_json_escape( enemy_long_desc,
                                                                IS_NPC(enemy) ? enemy->long_descr : "",
                                                                MAX_STRING_LENGTH );

                                                gmcp_json_escape( enemy_look_desc,
                                                                IS_NPC(enemy) ? enemy->description : "",
                                                                MAX_STRING_LENGTH );

                                                if (buf[0] == '\0')
                                                {
                                                        sprintf( buf, "[ { \"name\": \"%s\", \"level\": \"%d\", \"hp\": \"%d\", \"maxhp\": \"%d\", \"isnpc\": \"%d\", \"long_desc\": \"%s\", \"look_desc\": \"%s\" }",
                                                                (IS_NPC(enemy) ? enemy->short_descr : enemy->name),
                                                                enemy->level,
                                                                enemy->hit,
                                                                effective_max_hit(enemy),
                                                                (IS_NPC(enemy) ? enemy->pIndexData->vnum : 0),
                                                                (IS_NPC(enemy) ? enemy_long_desc : ""),
                                                                (IS_NPC(enemy) ? enemy_look_desc : ""));
                                                }
                                                else
                                                {
                                                        sprintf( buf2, ", { \"name\": \"%s\", \"level\": \"%d\", \"hp\": \"%d\", \"maxhp\": \"%d\", \"isnpc\": \"%d\", \"long_desc\": \"%s\", \"look_desc\": \"%s\" }",
                                                                (IS_NPC(enemy) ? enemy->short_descr : enemy->name),
                                                                enemy->level,
                                                                enemy->hit,
                                                                effective_max_hit(enemy),
                                                                (IS_NPC(enemy) ? enemy->pIndexData->vnum : 0),
                                                                (IS_NPC(enemy) ? enemy_long_desc : ""),
                                                                (IS_NPC(enemy) ? enemy_look_desc : ""));
                                                        strcat(buf, buf2);
                                                }
#else
                                                if (buf[0] == '\0')
                                                        sprintf(buf, "[ {{ \"name\": \"%s\", \"level\": \"%d\", \"hp\": \"%d\", \"maxhp\": \"%d\" }", enemy->name, enemy->level, enemy->hit, effective_max_hit(enemy));
                                                else
                                                {
                                                        sprintf(buf2, ", {{ \"name\": \"%s\", \"level\": \"%d\", \"hp\": \"%d\", \"maxhp\": \"%d\" }", enemy->name, enemy->level, enemy->hit, effective_max_hit(enemy));
                                                        strcat(buf, buf2);
                                                }
#endif
                                        }
                                }

                                strcat(buf, " ]");
                                UpdateGMCPString(d, GMCP_ENEMY, buf);
                        }
                        else
                        {
                                UpdateGMCPString(d, GMCP_ENEMY, "");
                        }

                        /* Send enemy status to web clients */
                        webgate_send_char_enemies_for_desc(d);

                        buf4[0] = '\0';

                        buf[0] = '\0';
                        buf2[0] = '\0';
                        for (paf = d->character->affected; paf; paf = paf->next)
                        {

#ifndef COLOR_CODE_FIX

                                if (paf->deleted != 1)
                                {
                                        if (buf[0] == '\0')
                                        {
                                                sprintf(buf, "[ { \"name\": \"%s\", \"gives\": \"%s\", \"modifies\": \"%s\", \"mod_amount\": \"%d\", \"duration\": \"%d\" }",
                                                        skill_table[paf->type].name,
                                                        affect_bit_name_nice(
                                                            affect_effective_bits(d->character, paf)),
                                                        affect_loc_name(paf->location),
                                                        paf->modifier,
                                                        paf->duration);
                                        }
                                        else
                                        {
                                                sprintf(buf2, ", { \"name\": \"%s\", \"gives\": \"%s\", \"modifies\": \"%s\", \"mod_amount\": \"%d\", \"duration\": \"%d\" }",
                                                        skill_table[paf->type].name,
                                                        affect_bit_name_nice(
                                                            affect_effective_bits(d->character, paf)),
                                                        affect_loc_name(paf->location),
                                                        paf->modifier,
                                                        paf->duration);

                                                strcat(buf, buf2);
                                        }
                                }
#else
                                if (buf[0] == '\0')
                                        sprintf(buf, "[ {{ \"name\": \"%s\", \"duration\": \"%d\" }", skill_table[paf->type].name, paf->duration);
                                else
                                {
                                        sprintf(buf2, ", {{ \"name\": \"%s\", \"duration\": \"%d\" }", skill_table[paf->type].name, paf->duration);
                                        strcat(buf, buf2);
                                }
#endif
                        }

                        if (buf[0] == '\0')
                                sprintf(buf, "[]");
                        else
                                strcat(buf, " ]");

                        UpdateGMCPString(d, GMCP_AFFECT, buf);

                        /*
                         * Worn equipment.
                         *
                         * UpdateGMCPString() compares this deterministic JSON
                         * with the previous value, so Char.Worn is only sent
                         * when the equipment actually changes.
                         */
                        gmcp_build_worn_equipment(
                                d->character,
                                buf,
                                sizeof(buf));

                        UpdateGMCPString(
                                d,
                                GMCP_WORN_ITEMS,
                                buf);

                        /* Inventory */

                        buf[0] = '\0';
                        buf2[0] = '\0';
                        buf3[0] = '\0';

                        /*
                         * Allocate space for output lines.
                         */

                        for (obj = d->character->carrying; obj; obj = obj->next_content)
                        {
                                if (!obj->deleted)
                                        obj_count++;
                        }

                        prgpstrShow = alloc_mem(obj_count * sizeof(char *));
                        prgnShow = alloc_mem(obj_count * sizeof(int));

                        for (obj = d->character->carrying; obj; obj = obj->next_content)
                        {
                                /*
                                 * Objects with empty descriptions are intended to be hidden.
                                 * Suppress blanks lines that can appear in room descriptions: these can tip off players.
                                 */

                                if (!fShort && !strcmp(obj->description, ""))
                                {
                                        continue;
                                }

                                if (obj->wear_loc == WEAR_NONE && can_see_obj(d->character, obj))
                                {
                                        pstrShow = format_obj_to_char(obj, d->character, fShort);
                                        fCombine = FALSE;

                                        if (IS_SET(d->character->act, PLR_COMBINE))
                                        {
                                                /*
                                                 * Look for duplicates, case sensitive.
                                                 * Matches tend to be near end so run loop backwards.
                                                 */
                                                for (iShow = nShow - 1; iShow >= 0; iShow--)
                                                {
                                                        if (!strcmp(prgpstrShow[iShow], pstrShow))
                                                        {
                                                                prgnShow[iShow]++;
                                                                fCombine = TRUE;
                                                                break;
                                                        }
                                                }
                                        }

                                        /*
                                         * Couldn't combine, or didn't want to.
                                         */
                                        if (!fCombine)
                                        {
                                                prgpstrShow[nShow] = str_dup(pstrShow);
                                                prgnShow[nShow] = 1;
                                                nShow++;
                                        }
                                }
                        }

                        /*
                         * Create the JSON
                         */

                        if ((fShowNothing == 1) && (nShow == 0))
                        {
                                sprintf(buf, "[ []");
                                UpdateGMCPString(d, GMCP_INVENTORY, buf);
                                goto updated;
                        }

                        for (iShow = 0; iShow < nShow; iShow++)
                        {

                                if (IS_SET(d->character->act, PLR_COMBINE))
                                {
                                        if (prgnShow[iShow] != 1)
                                        {
                                                colourconv_8bit(buf3, prgpstrShow[iShow], d->character);

                                                if (buf[0] == '\0')
                                                {
                                                        sprintf(buf, "[ { \"quan\": \"%d\", \"short_desc\": \"%s\" }",
                                                                prgnShow[iShow],
                                                                buf3);
                                                }
                                                else
                                                {
                                                        sprintf(buf2, ", { \"quan\": \"%d\", \"short_desc\": \"%s\" }",
                                                                prgnShow[iShow],
                                                                buf3);

                                                        strcat(buf, buf2);
                                                }
                                                buf3[0] = '\0';
                                        }
                                }
                                if (!IS_SET(d->character->act, PLR_COMBINE) || prgnShow[iShow] == 1)
                                {
                                        if (buf[0] == '\0')
                                        {
                                                colourconv_8bit(buf3, prgpstrShow[iShow], d->character);
                                                sprintf(buf, "[ { \"quan\": \"%d\", \"short_desc\": \"%s\" }",
                                                        1,
                                                        buf3);
                                                buf3[0] = '\0';
                                        }
                                        else
                                        {
                                                colourconv_8bit(buf3, prgpstrShow[iShow], d->character);
                                                sprintf(buf2, ", { \"quan\": \"%d\", \"short_desc\": \"%s\" }",
                                                        1,
                                                        buf3);
                                                strcat(buf, buf2);
                                                buf3[0] = '\0';
                                        }
                                }
                                free_string(prgpstrShow[iShow]);
                        }

                /*
                 * Clean up.
                 */
                updated:
                        free_mem(prgpstrShow, obj_count * sizeof(char *));
                        free_mem(prgnShow, obj_count * sizeof(int));

                        if (buf[0] == '\0')
                                sprintf(buf, "[]");
                        else
                                strcat(buf, " ]");

                        UpdateGMCPString(d, GMCP_INVENTORY, buf);
                }
                SendUpdatedGMCP(d);

                /* Notify web clients of GMCP updates */
                webgate_notify_gmcp_update(d);
        }
        return;
}

/* EOF update.c */
