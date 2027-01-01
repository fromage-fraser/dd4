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
#include <ctype.h>
#include <errno.h>
#include <time.h>
#include "merc.h"
#include "exploration.h"
#include "webgate.h"
#include "sound.h"

/*
 * Local functions.
 */
void get_obj args((CHAR_DATA * ch, OBJ_DATA *obj, OBJ_DATA *container));
bool remove_obj args((CHAR_DATA * ch, int iWear, bool fReplace));
void wear_obj args((CHAR_DATA * ch, OBJ_DATA *obj, bool fReplace));
CHAR_DATA *find_keeper args((CHAR_DATA * ch));
int get_cost args((CHAR_DATA * keeper, OBJ_DATA *obj, bool fBuy));
void create_or_update_dirt_pile args((ROOM_INDEX_DATA * room));
int modify_dig_wait_state args((CHAR_DATA * ch, int base_wait, int dig_mode, OBJ_DATA *dig_tool));
int modify_dig_move_cost args((CHAR_DATA * ch, int base_move, int dig_mode, OBJ_DATA *dig_tool));
int modify_dig_damage args((CHAR_DATA * ch, int base_dmg, int dig_mode, OBJ_DATA *dig_tool));
static void holy_water_drink_effect args((CHAR_DATA *ch, int liquid));
static bool parse_bank_amount args((char *argument, int *amount));
static bool liquid_splash_poison_target
        args((CHAR_DATA *victim));

static bool liquid_splash_is_hostile
        args((OBJ_DATA *container, int liquid, CHAR_DATA *victim));

static void liquid_splash_poison_effect
        args((CHAR_DATA *ch, CHAR_DATA *victim, int amount));

static void liquid_splash_effect
        args((CHAR_DATA *ch, CHAR_DATA *victim,
              OBJ_DATA *container, int liquid, int amount));

/*
 * Corpse keywords retain the deceased's identity across display changes and
 * object saves. Group access uses the deceased's current live player, without
 * visibility or room restrictions. Each corpse ancestor protects its contents;
 * individual item ownership remains a separate restriction.
 */
static bool can_access_player_corpse(CHAR_DATA *ch, OBJ_DATA *obj)
{
        CHAR_DATA *deceased;
        char kind[MAX_INPUT_LENGTH];
        char name[MAX_INPUT_LENGTH];
        char extra[MAX_INPUT_LENGTH];
        char *argument;

        for (; obj; obj = obj->in_obj)
        {
                if (obj->item_type != ITEM_CORPSE_PC)
                        continue;
                if (IS_NPC(ch))
                        return FALSE;
                if (ch->level > LEVEL_HERO)
                        continue;
                if (!obj->name || strlen(obj->name) >= MAX_INPUT_LENGTH)
                        return FALSE;

                argument = one_argument(obj->name, kind);
                argument = one_argument(argument, name);
                one_argument(argument, extra);
                if (str_cmp(kind, "corpse") || name[0] == '\0'
                    || extra[0] != '\0')
                        return FALSE;

                if (!str_cmp(name, ch->name))
                        continue;
                for (deceased = char_list; deceased; deceased = deceased->next)
                {
                        if (!deceased->deleted && !IS_NPC(deceased)
                            && !str_cmp(name, deceased->name))
                                break;
                }
                if (!deceased || !is_same_group(ch, deceased))
                        return FALSE;
        }
        return TRUE;
}

/* Some containers, including the Undersea conch, use the corpse type too. */
static bool is_mob_loot_container(const OBJ_DATA *container)
{
        if (!container || !container->pIndexData)
                return FALSE;

        return (container->item_type == ITEM_CORPSE_NPC
                && container->pIndexData->vnum == OBJ_VNUM_CORPSE_NPC)
            || (container->item_type == ITEM_REMAINS
                && container->pIndexData->vnum == OBJ_VNUM_REMAINS);
}

static void get_obj_internal(CHAR_DATA *ch, OBJ_DATA *obj, OBJ_DATA *container,
                             bool retracting)
{
        OBJ_DATA *carrier_container;
        char buf[MAX_STRING_LENGTH];

        if (!can_access_player_corpse(ch, obj)
            || !can_access_player_corpse(ch, container))
        {
                send_to_char("You can't do that.\n\r", ch);
                return;
        }

        if (!IS_SET(obj->wear_flags, ITEM_TAKE) || obj->item_type == ITEM_PORTAL)
        {
                send_to_char("You can't take that.\n\r", ch);
                return;
        }

        if (!is_obj_owner(obj, ch))
        {
                sprintf(buf, "You can't take %s: it belongs to %s.\n\r",
                        obj->short_descr,
                        capitalize(get_obj_owner(obj)));
                send_to_char(buf, ch);
                return;
        }

        if (!retracting && IS_SET(obj->extra_flags, ITEM_DEPLOYED))
        {
                send_to_char("The turret is deployed, try RETRACTING it.\n\r", ch);
                return;
        }

        if (obj->item_type == ITEM_CLAN_OBJECT)
        {
                ROOM_INDEX_DATA *room, *home;

                if (ch->fighting)
                {
                        send_to_char("You can't get that while you are fighting!\n\r", ch);
                        return;
                }

                if (IS_NPC(ch) || (!ch->clan && ch->level <= LEVEL_HERO))
                {
                        send_to_char("You can't take that.\n\r", ch);
                        return;
                }

                if (ch->level <= LEVEL_HERO)
                {
                        home = get_room_index(clan_table[ch->clan].heal_room);

                        if (ch->in_room->vnum == clan_table[ch->clan].heal_room || !home)
                        {
                                send_to_char("You can't take that.\n\r", ch);
                                return;
                        }

                        act("You get $p, which disappears in a flash of light.",
                            ch, obj, NULL, TO_CHAR);
                        act("$n gets $p, which disappears in a flash of light.",
                            ch, obj, NULL, TO_ROOM);

                        obj_from_room(obj);
                        obj_to_room(obj, home);
                        room = ch->in_room;
                        char_from_room(ch);
                        char_to_room(ch, home);

                        act("$p appears from thin air, filling the room with a soft orange glow.",
                            ch, obj, NULL, TO_ROOM);

                        char_from_room(ch);
                        char_to_room(ch, room);
                        return;
                }
        }

        /* for traps */
        if (checkgetput(ch, obj))
                return;

        if (obj->item_type != ITEM_MONEY
            && ch->carry_number + get_obj_number(obj) > can_carry_n(ch))
        {
                act("$d: you can't carry that many items.", ch, NULL, obj->name, TO_CHAR);
                return;
        }

        /* Moving something off a disc puts its weight back on the player. */
        for (carrier_container = container; carrier_container && carrier_container->in_obj;
             carrier_container = carrier_container->in_obj)
                ;
        if (is_floating_disc(carrier_container))
                carrier_container = NULL;

        if (obj->item_type == ITEM_MONEY)
        {
                if (ch->plat < 0 || ch->gold < 0
                ||  ch->silver < 0 || ch->copper < 0
                ||  obj->value[0] < 0 || obj->value[1] < 0
                ||  obj->value[2] < 0 || obj->value[3] < 0
                ||  (int64_t)ch->copper + obj->value[0] > INT_MAX
                ||  (int64_t)ch->silver + obj->value[1] > INT_MAX
                ||  (int64_t)ch->gold + obj->value[2] > INT_MAX
                ||  (int64_t)ch->plat + obj->value[3] > INT_MAX)
                {
                        send_to_char("You cannot carry that many coins.\n\r", ch);
                        return;
                }

                long long coin_count = (long long)ch->copper + ch->silver
                                     + ch->gold + ch->plat
                                     + obj->value[0] + obj->value[1]
                                     + obj->value[2] + obj->value[3];
                long long projected_weight = (long long)ch->carry_weight + coin_count / 10;

                if (carrier_container && !carrier_container->deleted
                    && carrier_container->carried_by == ch)
                        projected_weight -= get_obj_weight(obj);

                if (projected_weight > can_carry_w(ch))
                {
                        act("$d: you can't carry that much weight.", ch, NULL, obj->name, TO_CHAR);
                        return;
                }
        }
        else if ((!carrier_container || carrier_container->deleted
                  || carrier_container->carried_by != ch)
                 && (int64_t)ch->carry_weight + ch->coin_weight
                    + get_obj_weight(obj) > can_carry_w(ch))
        {
                act("$d: you can't carry that much weight.", ch, NULL, obj->name, TO_CHAR);
                return;
        }

        if (container)
        {
                act("You get $p from $P.", ch, obj, container, TO_CHAR);
                act("$n gets $p from $P.", ch, obj, container, TO_ROOM);
                obj_from_obj(obj);
        }
        else
        {
                if (retracting)
                {
                        REMOVE_BIT(obj->extra_flags, ITEM_DEPLOYED);
                        act("You retract your $p.", ch, obj, NULL, TO_CHAR);
                        act("$n retracts their $p.", ch, obj, NULL, TO_ROOM);
                }
                else
                {
                        act("You get $p.", ch, obj, NULL, TO_CHAR);
                        act("$n gets $p.", ch, obj, NULL, TO_ROOM);
                }
                obj_from_room(obj);
        }

        if (obj->item_type == ITEM_MONEY)
        {
                char buf[MAX_STRING_LENGTH], tmp[256];
                const char *coin[] = {"copper", "silver", "gold", "platinum"};
                bool found = FALSE;
                int i;
                bool autosplit = !IS_NPC(ch) && IS_SET(ch->act, PLR_AUTOSPLIT)
                    && is_mob_loot_container(container);
                COIN_DATA before = {ch->plat, ch->gold, ch->silver, ch->copper};
                int64_t previous = total_coins_char(ch);

                ch->copper += obj->value[0];
                ch->silver += obj->value[1];
                ch->gold += obj->value[2];
                ch->plat += obj->value[3];

                strcpy(buf, "You count");
                for (i = 3; i >= 0; i--)
                {
                        if (obj->value[i] > 0)
                        {
                                if (found)
                                        strcat(buf, ",");
                                found = TRUE;
                                sprintf(tmp, " %d %s coin%s",
                                        obj->value[i],
                                        coin[i],
                                        (obj->value[i] == 1) ? "" : "s");
                                strcat(buf, tmp);
                        }
                }
                if (found)
                {
                        strcat(buf, ".\n\r");
                        send_to_char(buf, ch);
                }

                calc_coin_weight(ch);
                extract_obj(obj);
                if (autosplit)
                        split_group_coins(ch, total_coins_char(ch) - previous, &before);
        }
        else
                obj_to_char(obj, ch);

        /* Notify web clients of inventory update */
        if (!IS_NPC(ch) && ch->desc)
        {
                extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                webgate_send_char_inventory_for_desc(ch->desc);
        }

        /* Notify web clients in the room that contents changed (loot, get, etc) */
        if (ch->in_room)
        {
                webgate_notify_room_update(ch->in_room);
        }
        return;
}

void get_obj(CHAR_DATA *ch, OBJ_DATA *obj, OBJ_DATA *container)
{
        get_obj_internal(ch, obj, container, FALSE);
}

/* Retrieve objects from a player's vault */

void get_obj_vault(CHAR_DATA *ch, OBJ_DATA *obj, OBJ_DATA *container)
{
        char buf[MAX_STRING_LENGTH];

        if (!can_access_player_corpse(ch, obj)
            || !can_access_player_corpse(ch, container))
        {
                send_to_char("You can't do that.\n\r", ch);
                return;
        }

        if (!IS_SET(obj->wear_flags, ITEM_TAKE) || obj->item_type == ITEM_PORTAL)
        {
                send_to_char("You can't claim that.\n\r", ch);
                return;
        }

        if (!is_obj_owner(obj, ch))
        {
                sprintf(buf, "You can't claim %s: it belongs to %s.\n\r",
                        obj->short_descr,
                        capitalize(get_obj_owner(obj)));
                send_to_char(buf, ch);
                return;
        }

        /* for traps */
        if (checkgetput(ch, obj))
                return;

        if (ch->carry_number + get_obj_number(obj) > can_carry_n(ch))
        {
                act("$d: you can't carry that many items.", ch, NULL, obj->name, TO_CHAR);
                return;
        }

        if ((ch->carry_weight + ch->coin_weight) + get_obj_weight(obj) > can_carry_w(ch))
        {
                act("$d: you can't carry that much weight.", ch, NULL, obj->name, TO_CHAR);
                return;
        }

        if (container)
        {
                act("You get $p from $P in your vault.", ch, obj, container, TO_CHAR);
                act("$n gets $p from $P in your vault.", ch, obj, container, TO_ROOM);
                obj_from_objvault(obj);
                ch->pcdata->vault_number++;
        }
        else
        {
                act("You get $p from your vault.", ch, obj, container, TO_CHAR);
                act("$n gets $p from your vault.", ch, obj, container, TO_ROOM);
                obj_from_charvault(obj);
        }

        obj_to_charfromvault(obj, ch);

        return;
}

void do_dig(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *dig_tool = NULL;
        bool tool_too_high = FALSE;
        int dig_mode = DIG_NONE;
        int move_cost;
        int wait;
        int dig_dmg;
        OBJ_DATA *hoard = NULL;

        if ((ch->position < POS_STANDING))
        {
                send_to_char("You're in no position to do any digging right now.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_SWALLOWED))
        {
                send_to_char("You can't dig, you've been SWALLOWED!\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current state.\n\r", ch);
                return;
        }

        if (ch->fighting)
        {
                send_to_char("While you're fighting?  No.\n\r", ch);
                return;
        }

        if (ch->mount)
        {
                send_to_char("Dismount first.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
        {
                send_to_char("Your arms are too badly damaged to dig.\n\r", ch);
                return;
        }

        if (ch->in_room->sector_type == SECT_UNDERWATER || ch->in_room->sector_type == SECT_WATER_SWIM || ch->in_room->sector_type == SECT_WATER_NOSWIM || ch->in_room->sector_type == SECT_AIR)
        {
                send_to_char("You can't dig in this sort of terrain.\n\r", ch);
                return;
        }

        /* either 0 (can't dig) 1 (Can dig, uses first ITEM_DIGGER in inventory),
           2 (Can dig, uses bear form or wolf/dire wolf/werewolf form) 3 (Can dig uses weapon doing
           scoop, claw, or rake damage) 1, 2 ,3 are in order of preference, will return the first it hits.
           */

        for (obj = ch->carrying; obj != NULL; obj = obj->next_content)
        {
                if (obj->deleted || obj->item_type == ITEM_CONTAINER)
                        continue;

                if (obj->item_type == ITEM_DIGGER)
                {
                        if (obj->level > ch->level)
                        {
                                tool_too_high = TRUE;
                                continue;
                        }
                        dig_tool = obj;
                        dig_mode = DIG_TOOL;
                        break;
                }
        }

        if (dig_mode == DIG_NONE)
        {
                int i;
                for (i = 0; i < MAX_WEAR; i++) // Assuming MAX_WEAR is defined (e.g., 20)
                {
                        obj = get_eq_char(ch, i);
                        if (obj && obj->item_type == ITEM_DIGGER)
                        {
                                if (obj->level > ch->level)
                                {
                                        tool_too_high = TRUE;
                                        continue;
                                }
                                dig_tool = obj;
                                dig_mode = DIG_TOOL;
                                break;
                        }
                }
        }

        if (dig_mode == DIG_NONE)
        {
                if (ch->sub_class == SUB_CLASS_WEREWOLF)
                        dig_mode = DIG_FORM;
                else if (ch->form == FORM_BEAR)
                        dig_mode = DIG_FORM;
                else if (ch->form == FORM_WOLF)
                        dig_mode = DIG_FORM;
                else if (ch->form == FORM_DIREWOLF)
                        dig_mode = DIG_FORM;
        }

        if (dig_mode == DIG_NONE)
        {
                OBJ_DATA *wield = get_eq_char(ch, WEAR_WIELD);
                OBJ_DATA *dual = get_eq_char(ch, WEAR_DUAL);

                if (wield && (wield->value[3] == 5 ||
                              wield->value[3] == 14 ||
                              wield->value[3] == 17))
                {
                        dig_tool = wield;
                        dig_mode = DIG_WEAPON;
                }
                else if (dual && (dual->value[3] == 5 ||
                                  dual->value[3] == 14 ||
                                  dual->value[3] == 17))
                {
                        dig_tool = dual;
                        dig_mode = DIG_WEAPON;
                }
        }
        /* bug("\nDig mode is: %d\r\n", dig_mode); */

        if (dig_mode == DIG_NONE)
        {
                if (tool_too_high)
                        send_to_char("You're too inexperienced to use that digging implement effectively.\n\r", ch);
                else
                        send_to_char("You have no way of doing that.\n\r", ch);
                return;
        }

        /*  bug("Dig mode is: %d", dig_mode); */

        /* Okay we're going to dig! Figure out default values for digging mode */

        if (dig_mode == DIG_TOOL && dig_tool != NULL)
        {
                move_cost = number_fuzzy(dig_tool->value[3]);
                wait = number_fuzzy(dig_tool->value[0]);
                dig_dmg = number_range(dig_tool->value[1], dig_tool->value[2]);
        }

        if (dig_mode == DIG_FORM && dig_tool == NULL)
        {
                move_cost = number_fuzzy(160 - ch->level);

                if (move_cost < 50)
                        move_cost = 50;

                wait = number_fuzzy(36 - (24 * (ch->level / 100)));

                if (wait < 12)
                        wait = 12;

                dig_dmg = number_fuzzy(number_range(((ch->level / 4) + 1), (ch->level * 2)));
        }

        if (dig_mode == DIG_WEAPON && dig_tool != NULL)
        {
                move_cost = number_fuzzy(200 - ch->level);

                if (move_cost < 80)
                        move_cost = 80;

                wait = number_fuzzy(44 - (24 * (ch->level / 100)));

                if (wait < 20)
                        wait = 20;

                dig_dmg = number_range((dig_tool->value[1]), (dig_tool->value[2]));
        }

        wait = modify_dig_wait_state(ch, wait, dig_mode, dig_tool);
        move_cost = modify_dig_move_cost(ch, move_cost, dig_mode, dig_tool);
        dig_dmg = modify_dig_damage(ch, dig_dmg, dig_mode, dig_tool);

        if (ch->move < move_cost)
        {
                send_to_char("You're too exhausted to dig.\n\r", ch);
                return;
        }

        ch->move -= move_cost;

        WAIT_STATE(ch, wait);

        // Try to find an ITEM_HOARD in the room
        for (hoard = ch->in_room->contents; hoard != NULL; hoard = hoard->next_content)
        {
                /* if (hoard->item_type == ITEM_HOARD && !(hoard->value[1] == 2) )  // not already unearthed
                    break; */
                if (hoard->item_type == ITEM_HOARD)
                        break;
        }

        if (hoard)
        {
                hoard->value[2] -= dig_dmg;

                if (hoard->value[2] <= 0)
                {
                        hoard->value[2] = 0;
                        hoard->value[1] = 2; /* Mark as unearthed */

                        /* Clear the hint at the state change, even if a trap interrupts. */

                        if (hoard->pIndexData && hoard->pIndexData->vnum == QUEST_HOARD && ch->in_room)
                        {
                                if (!room_has_other_buried_hoard(ch->in_room, hoard))
                                        remove_hoard_hint(ch->in_room);
                        }

                        if (checkopen(ch, hoard))
                                return;

                        switch (dig_mode)
                        {
                        case DIG_FORM:
                                act("With a final powerful rake, $n unearths something!", ch, NULL, NULL, TO_ROOM);
                                act("With a final powerful rake of claw and tooth, you unearth something!", ch, NULL, NULL, TO_CHAR);
                                break;
                        case DIG_WEAPON:
                                act("With a final violent hack of $s weapon, $n unearths something!", ch, NULL, NULL, TO_ROOM);
                                act("With a final violent hack of your weapon, you unearth something!", ch, NULL, NULL, TO_CHAR);
                                break;
                        case DIG_TOOL:
                        default:
                                act("With a final effortful thrust, $n unearths something!", ch, NULL, NULL, TO_ROOM);
                                act("With a final effortful thrust, you unearth something!", ch, NULL, NULL, TO_CHAR);
                                break;
                        }

                        /* Disgorge contents (or indicate the hoard was empty) */
                        if (hoard->contains == NULL)
                        {
                                /* No items were hidden here */
                                act("{WAlas, this hoard has already been looted--nothing remains but dirt and stones.{x",
                                    ch, NULL, NULL, TO_CHAR);
                                act("$n unearths an empty hoard, revealing nothing but dirt and stones.",
                                    ch, NULL, NULL, TO_ROOM);
                        }
                        else
                        {
                                OBJ_DATA *obj_next;
                                for (obj = hoard->contains; obj != NULL; obj = obj_next)
                                {
                                        obj_next = obj->next_content;
                                        obj_from_obj(obj);
                                        obj_to_room(obj, ch->in_room);
                                }
                        }

                        obj_from_room(hoard);

                        extract_obj(hoard);
                }
                else
                {
                        switch (dig_mode)
                        {
                        case DIG_FORM:
                                act("You rake the earth with your claws and teeth...", ch, NULL, NULL, TO_CHAR);
                                act("$n rakes the earth with $s claws and teeth.", ch, NULL, NULL, TO_ROOM);
                                break;
                        case DIG_WEAPON:
                                act("You gouge the earth with your weapon...", ch, NULL, NULL, TO_CHAR);
                                act("$n gouges the ground with $s weapon.", ch, NULL, NULL, TO_ROOM);
                                break;
                        case DIG_TOOL:
                        default:
                                act("You dig into the earth with {W$p{x...", ch, dig_tool, NULL, TO_CHAR);
                                act("$n digs into the ground with great effort.", ch, NULL, NULL, TO_ROOM);
                                break;
                        }
                }
        }
        else
        {
                /* Determine chance of insight into futility of digging where there is no ITEM_HOARD */
                int insight = get_curr_int(ch) + get_curr_wis(ch);
                int threshold = 20;
                int ichance;

                if (!IS_NPC(ch) &&
                    (ch->race == RACE_DWARF || ch->race == RACE_DUERGAR))
                {
                        insight += 20;
                }

                ichance = (insight - threshold);
                if (ichance < 5)
                        ichance = 5;

                /* bug("ichance is %d", ichance); */

                bool feels_futile = number_percent() < ichance;

                switch (dig_mode)
                {
                case DIG_FORM:
                        if (feels_futile)
                        {
                                act("You rake the earth... but a nagging voice tells you there's nothing here.", ch, NULL, NULL, TO_CHAR);
                                act("$n rakes the ground, seeming suddenly more hesitant.", ch, NULL, NULL, TO_ROOM);
                        }
                        else
                        {
                                act("You rake the earth with your claws and teeth...", ch, NULL, NULL, TO_CHAR);
                                act("$n rakes the earth with $s claws and teeth.", ch, NULL, NULL, TO_ROOM);
                        }
                        break;

                case DIG_WEAPON:
                        if (feels_futile)
                        {
                                act("You gouge the earth with your weapon... but doubt gnaws at you.", ch, NULL, NULL, TO_CHAR);
                                act("$n gouges at the earth, looking uncertain.", ch, NULL, NULL, TO_ROOM);
                        }
                        else
                        {
                                act("You gouge the earth with your weapon...", ch, NULL, NULL, TO_CHAR);
                                act("$n gouges the ground with $s weapon.", ch, NULL, NULL, TO_ROOM);
                        }
                        break;

                case DIG_TOOL:
                default:
                        if (feels_futile)
                        {
                                act("You dig into the earth... but get the feeling you're wasting your time.", ch, NULL, NULL, TO_CHAR);
                                act("$n digs into the ground, $s expression doubtful.", ch, NULL, NULL, TO_ROOM);
                        }
                        else
                        {
                                act("You dig into the earth with {W$p{x...", ch, dig_tool, NULL, TO_CHAR);
                                act("$n digs into the ground with great effort.", ch, NULL, NULL, TO_ROOM);
                        }
                        break;
                }
        }

        create_or_update_dirt_pile(ch->in_room);

        return;
}

int modify_dig_damage(CHAR_DATA *ch, int base_dmg, int dig_mode, OBJ_DATA *dig_tool)
{
        float mod_dmg = (float)base_dmg;

        /* DEBUGF("Base dig damage is %.2f", mod_dmg); */

        /* Apply terrain modifier */
        mod_dmg += (mod_dmg * digmod_terrain_list[ch->in_room->sector_type].damage_mod) / 100.0f;
        /* DEBUGF("Post terrain mod is %.2f", mod_dmg); */

        /* Strength modifier */
        int str = get_curr_str(ch);
        mod_dmg += str / 3.0f;
        /* DEBUGF("Post STR mod is %.2f", mod_dmg); */

        /* Racial bonus (dwarves & duergar) */
        if (!IS_NPC(ch) &&
            (ch->race == RACE_DWARF || ch->race == RACE_DUERGAR))
        {
                mod_dmg *= 1.25f;
                /* DEBUGF("Post racial bonus is %.2f", mod_dmg); */
        }

        /* Form bonus if digging with claws/paws */
        if (dig_mode == DIG_FORM)
        {
                if (ch->form == FORM_BEAR)
                        mod_dmg *= 1.30f;
                else if (ch->form == FORM_DIREWOLF)
                        mod_dmg *= 1.40f;
                else if (ch->form == FORM_WOLF)
                        mod_dmg *= 1.30f;
                else if (ch->sub_class == SUB_CLASS_WEREWOLF)
                        mod_dmg *= 1.10f;

                /* DEBUGF("Post form bonus is %.2f", mod_dmg); */
        }

        /* Weapon-based digging bonuses (well, penalties) */
        if (dig_mode == DIG_WEAPON && dig_tool != NULL)
        {
                int dam_type = dig_tool->value[3];

                if (dam_type == 5) /* scoop */
                        mod_dmg *= 0.40f;
                else if (dam_type == 14) /* claw */
                        mod_dmg *= 0.35f;
                else if (dam_type == 17) /* rake */
                        mod_dmg *= 0.35f;

                /* DEBUGF("Post weapon modifier is %.2f", mod_dmg); */
        }

        /* Floor and rounding */
        int final_dmg = (int)(mod_dmg + 0.5f);
        if (final_dmg < 1)
                final_dmg = 1;

        /* DEBUGF("Final dig damage (rounded) is %d\n", final_dmg); */
        return final_dmg;
}

int modify_dig_move_cost(CHAR_DATA *ch, int base_move, int dig_mode, OBJ_DATA *dig_tool)
{
        float mod_move = (float)base_move;

        /* DEBUGF("Base move is %.2f", mod_move); */

        /* Terrain modifier */
        mod_move += (mod_move * digmod_terrain_list[ch->in_room->sector_type].mvcost_mod) / 100.0f;
        /* DEBUGF("Post terrain mod is %.2f", mod_move); */

        /* Constitution modifier */
        int con = get_curr_con(ch);
        mod_move = fmaxf(mod_move - con / 2.0f, 1.0f);
        /* DEBUGF("Post CON mod is %.2f", mod_move); */

        /* Racial bonus for dwarves and duergar */
        if (!IS_NPC(ch) &&
            (ch->race == RACE_DWARF || ch->race == RACE_DUERGAR))
        {
                mod_move = fmaxf(mod_move * 0.75f, 1.0f);
                /*  DEBUGF("Post racial mod is %.2f", mod_move); */
        }

        int final_move = (int)(mod_move + 0.5f);
        /* DEBUGF("Final movement cost (rounded) is %d\n", final_move); */

        return final_move;
}

int modify_dig_wait_state(CHAR_DATA *ch, int base_wait, int dig_mode, OBJ_DATA *dig_tool)
{
        float mod_wait = (float)base_wait;

        /* DEBUGF("Base wait is %.2f", mod_wait); */

        mod_wait += (mod_wait * digmod_terrain_list[ch->in_room->sector_type].waitstate_mod) / 100.0f;
        /* DEBUGF("Post terrain mod is %.2f", mod_wait); */

        int dex = get_curr_dex(ch);
        mod_wait = fmaxf(mod_wait - dex / 6.0f, 1.0f);
        /* DEBUGF("Post dex mod is %.2f", mod_wait); */

        float swiftness = (float)(ch->swiftness + dex_app[dex].toswift);
        /* DEBUGF("Ch swiftness is %.2f", swiftness); */

        mod_wait = fmaxf(mod_wait -= swiftness / 20.0f, 1.0f);
        /* DEBUGF("Post swiftness mod is %.2f", mod_wait); */

        if (is_affected(ch, gsn_haste))
        {
                mod_wait = fmaxf(mod_wait *= 0.80f, 1.0f);
                /* DEBUGF("Post haste mod is %.2f", mod_wait); */
        }

        if (is_affected(ch, gsn_quicken))
        {
                mod_wait = fmaxf(mod_wait *= 0.80f, 1.0f);
                /* DEBUGF("Post quicken mod is %.2f", mod_wait); */
        }

        if (is_affected(ch, gsn_bonus_attack))
        {
                mod_wait = fmaxf(mod_wait *= 0.90f, 1.0f);
                /* DEBUGF("Post bonus attack mod is %.2f", mod_wait); */
        }

        if (IS_AFFECTED(ch, AFF_BLIND)
        ||  IS_AFFECTED(ch, AFF_EYE_TRAUMA))
        {
                mod_wait = fmaxf(mod_wait *= 1.20f, 1.0f);
                /* DEBUGF("Post blind check mod is %.2f", mod_wait); */
        }

        if (!IS_NPC(ch) &&
            (ch->race == RACE_DWARF || ch->race == RACE_DUERGAR))
        {
                mod_wait = fmaxf(mod_wait *= 0.50f, 1.0f);
                /* DEBUGF("Post race check mod is %.2f", mod_wait); */
        }

        if (is_affected(ch, gsn_slow))
        {
                mod_wait = fmaxf(mod_wait *= 3.00f, 1.0f);
                /*  DEBUGF("Post slow check mod is %.2f", mod_wait); */
        }

        int final_wait = (int)(mod_wait + 0.5f);
        /* DEBUGF("Final wait state (rounded) is %d\n", final_wait); */

        return final_wait;
}

void create_or_update_dirt_pile(ROOM_INDEX_DATA *room)
{
        OBJ_DATA *obj;
        static const char *descs[] = {
            "<215>A small pile of loose dirt is here.<0>",
            "<58>A mound of churned earth is heaped on the ground.<0>",
            "<94>You see a significant heap of soil and stones.<0>",
            "<556><94>An enormous pile of dirt, clods, and rubble dominates the space.<557><0>"};

        for (obj = room->contents; obj != NULL; obj = obj->next_content)
        {
                if (obj->item_type == ITEM_TRASH && obj->pIndexData->vnum == OBJ_VNUM_DIRT_PILE)
                {
                        break;
                }
        }

        if (obj == NULL)
        {
                obj = create_object(get_obj_index(OBJ_VNUM_DIRT_PILE), 0, "common", CREATED_NO_RANDOMISER);
                obj->item_type = ITEM_TRASH;
                obj->timer = 6;
                obj->weight = number_fuzzy(30);
                obj->value[0] = 1;
                obj->description = str_dup(descs[0]);
                obj_to_room(obj, room);
        }
        else
        {
                obj->value[0]++;
                obj->timer = 6;

                int tier = obj->value[0] / 4;
                if (tier > 3)
                        tier = 3;

                free_string(obj->description);
                obj->description = str_dup(descs[tier]);
                obj->weight = obj->weight + number_fuzzy(10);
        }
}

void do_bury(CHAR_DATA *ch, char *argument)
{
        return;
}

void do_get(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *pobj;
        OBJ_DATA *container;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        bool found;
        ROOM_INDEX_DATA *room = ch->in_room;
        int killed = IS_NPC(ch) ? 0 : ch->pcdata->killed;

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (arg1[0] == '\0')
        {
                send_to_char("Get what?\n\r", ch);
                return;
        }

        if (arg2[0] == '\0')
        {
                if (str_cmp(arg1, "all") && str_prefix("all.", arg1))
                {
                        /* 'get obj' */
                        obj = get_obj_list(ch, arg1, ch->in_room->contents);
                        if (!obj || (obj->item_type == ITEM_HOARD && obj->value[1] != 2))
                        {
                                act("I see no $T here.", ch, NULL, arg1, TO_CHAR);
                                return;
                        }

                        if (obj->item_type == ITEM_HOARD && obj->value[1] == 2)
                        {
                                send_to_char("You can't do that, it's still partially buried.\n\r", ch);
                                return;
                        }

                        get_obj(ch, obj, NULL);

                        /* Do we get the object?? */
                        for (pobj = ch->carrying; pobj; pobj = pobj->next_content)
                        {
                                if (pobj == obj)
                                        break;
                        }

                        if (!pobj)
                                return;

                        /* Auto wield if in combat */
                        if (obj->item_type == ITEM_WEAPON && ch->position == POS_FIGHTING && IS_SET(ch->act, PLR_AUTOWIELD))
                        {
                                int class = 0;

                                /*
                                 * Check if current form can wield the weapon;
                                 * Have had problem with shifters losing weapon in normal
                                 * form, morphing, getting weapons and then equipping.
                                 * Gezhp 2000
                                 */
                                if (ch->class == CLASS_SHAPE_SHIFTER)
                                {
                                        if (ch->sub_class)
                                                class = ch->sub_class + MAX_CLASS - 1;
                                        else
                                                class = ch->class;
                                }

                                if (!get_eq_char(ch, WEAR_WIELD) || (!get_eq_char(ch, WEAR_DUAL) && CAN_DO(ch, gsn_dual)))
                                {
                                        if (!class || CAN_WEAR(class, ch->form, obj, ITEM_WIELD, BIT_WIELD))
                                        {
                                                wear_obj(ch, obj, TRUE);
                                                /* Send GMCP equipment update after auto-wield */
                                                if (ch->desc)
                                                {
                                                        extern void webgate_send_char_equipment_for_desc(DESCRIPTOR_DATA * d);
                                                        webgate_send_char_equipment_for_desc(ch->desc);
                                                }
                                        }
                                }
                        }
                }
                else
                {
                        /* 'get all' or 'get all.obj' */
                        OBJ_DATA *obj_next;
                        found = FALSE;

                        for (obj = ch->in_room->contents; obj; obj = obj_next)
                        {
                                obj_next = obj->next_content;

                                if ((arg1[3] == '\0' || is_name(&arg1[4], obj->name)) && can_see_obj(ch, obj))
                                {

                                        if (obj->item_type == ITEM_HOARD)
                                                continue;

                                        found = TRUE;
                                        get_obj(ch, obj, NULL);

                                        /* Stop if a trap interrupted this looting command. */
                                        if (ch->deleted || ch->in_room != room || !IS_AWAKE(ch)
                                            || (!IS_NPC(ch) && ch->pcdata->killed != killed))
                                                return;
                                }
                        }

                        if (!found)
                        {
                                if (arg1[3] == '\0')
                                        send_to_char("You see nothing here.\n\r", ch);
                                else
                                        act("I see no $T here.", ch, NULL, &arg1[4], TO_CHAR);
                        }
                }
        }
        else
        {
                /* 'get ... container' */
                if (ch->position == POS_FIGHTING)
                {
                        send_to_char("You cannot arrange your inventory while fighting.\n\r", ch);
                        return;
                }

                if (!str_cmp(arg2, "all") || !str_prefix("all.", arg2))
                {
                        send_to_char("You can't do that.\n\r", ch);
                        return;
                }

                if (!(container = get_obj_here(ch, arg2)))
                {
                        act("I see no $T here.", ch, NULL, arg2, TO_CHAR);
                        return;
                }

                if (!can_access_player_corpse(ch, container))
                {
                        send_to_char("You can't do that.\n\r", ch);
                        return;
                }

                switch (container->item_type)
                {
                default:
                        send_to_char("That's not a container.\n\r", ch);
                        return;

                case ITEM_CONTAINER:
                case ITEM_TURRET:
                case ITEM_CORPSE_NPC:
                case ITEM_REMAINS:
                case ITEM_CORPSE_PC:
                        break;
                }

                if (IS_SET(container->value[1], CONT_CLOSED))
                {
                        act("The $d is closed.", ch, NULL, container->name, TO_CHAR);
                        return;
                }

                if (str_cmp(arg1, "all") && str_prefix("all.", arg1))
                {
                        /* 'get obj container' */
                        obj = get_obj_list(ch, arg1, container->contains);
                        if (!obj)
                        {
                                act("You see nothing like that in the $T.",
                                    ch, NULL, arg2, TO_CHAR);
                                return;
                        }
                        get_obj(ch, obj, container);
                }
                else
                {
                        /* 'get all container' or 'get all.obj container' */
                        OBJ_DATA *obj_next;

                        found = FALSE;
                        for (obj = container->contains; obj; obj = obj_next)
                        {
                                obj_next = obj->next_content;
                                /* detect curse prevents autolooting of cursed and noremove/nodrop items */
                                if (IS_AFFECTED(ch, AFF_DETECT_CURSE) && obj_is_cursed(obj))
                                {
                                        send_to_char("{WYou are reluctant to acquire a cursed item.{x\n\r", ch);
                                        continue;
                                }

                                if ((arg1[3] == '\0' || is_name(&arg1[4], obj->name)) && can_see_obj(ch, obj))
                                {
                                        found = TRUE;
                                        get_obj(ch, obj, container);

                                        /* Stop if a trap interrupted this looting command. */
                                        if (ch->deleted || ch->in_room != room || !IS_AWAKE(ch)
                                            || (!IS_NPC(ch) && ch->pcdata->killed != killed)
                                            || container->deleted)
                                                return;
                                }
                        }

                        if (!found)
                        {
                                /* if (arg1[3] == '\0' && !IS_AFFECTED( ch, AFF_DETECT_CURSE ))
                                         act("You see nothing in the $T.",
                                             ch, NULL, arg2, TO_CHAR);
                                 else if (arg1[3] == '\0' && IS_AFFECTED( ch, AFF_DETECT_CURSE ))
                                         act("You see nothing desirable in the $T.",
                                             ch, NULL, arg2, TO_CHAR);
                                 else
                                         act("You see nothing like that in the $T.",
                                             ch, NULL, arg2, TO_CHAR);*/
                                if (arg1[3] == '\0' && !IS_AFFECTED(ch, AFF_DETECT_CURSE))
                                        act("You see nothing in $P.",
                                            ch, NULL, container, TO_CHAR);
                                else if (arg1[3] == '\0' && IS_AFFECTED(ch, AFF_DETECT_CURSE))
                                        act("You see nothing desirable in $P.",
                                            ch, NULL, container, TO_CHAR);
                                else
                                        act("You see nothing like that in $P.",
                                            ch, NULL, container, TO_CHAR);
                        }
                }
        }

        return;
}

/* Get objects from vault into inventory.  --Owl 23/2/23 */

void do_claim(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *pobj;
        OBJ_DATA *container;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];
        bool found;
        ROOM_INDEX_DATA *room;
        int deaths;

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (IS_NPC(ch))
        {
                return;
        }

        if (!IS_SET(ch->in_room->room_flags, ROOM_VAULT))
        {
                send_to_char("You cannot access your vault from this location.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("You can't claim items from your vault in your current form.\n\r", ch);
                return;
        }

        if (arg1[0] == '\0')
        {
                send_to_char("Claim what?\n\r", ch);
                return;
        }

        room = ch->in_room;
        deaths = action_deaths(ch);

        if (arg2[0] == '\0')
        {
                if (str_cmp(arg1, "all") && str_prefix("all.", arg1))
                {
                        /* 'claim obj' */
                        obj = get_obj_list(ch, arg1, ch->pcdata->vault);
                        if (!obj)
                        {
                                act("There is no \"$T\" in your vault.", ch, NULL, arg1, TO_CHAR);
                                return;
                        }
                        get_obj_vault(ch, obj, NULL);

                        /* Do we claim the object?? */
                        for (pobj = ch->pcdata->vault; pobj; pobj = pobj->next_content)
                        {
                                if (pobj == obj)
                                        break;
                        }

                        if (!pobj)
                                return;
                }
                else
                {
                        /* 'claim all' or 'claim all.obj' */
                        OBJ_DATA *obj_next;
                        found = FALSE;

                        for (obj = ch->pcdata->vault; obj; obj = obj_next)
                        {
                                obj_next = obj->next_content;

                                if ((arg1[3] == '\0' || is_name(&arg1[4], obj->name)) && can_see_obj(ch, obj))
                                {
                                        found = TRUE;
                                        get_obj_vault(ch, obj, NULL);
                                        if (!action_character_in_room(ch, room, deaths)
                                        ||  !IS_AWAKE(ch)
                                        ||  IS_AFFECTED(ch, AFF_NON_CORPOREAL))
                                                return;
                                }
                        }

                        if (!found)
                        {
                                if (arg1[3] == '\0')
                                        send_to_char("You don't see that in your vault.\n\r", ch);
                                else
                                        act("There is no \"$T\" in your vault.", ch, NULL, &arg1[4], TO_CHAR);
                        }
                }
        }
        else
        {
                /* 'claim ... container' */
                if (ch->position == POS_FIGHTING)
                {
                        send_to_char("You can't claim items from your vault while fighting.\n\r", ch);
                        return;
                }

                if (!str_cmp(arg2, "all") || !str_prefix("all.", arg2))
                {
                        send_to_char("You can't do that.\n\r", ch);
                        return;
                }

                if (!(container = get_obj_herevault(ch, arg2)))
                {
                        act("There is no \"$T\" in your vault.", ch, NULL, arg2, TO_CHAR);
                        return;
                }

                if (!can_access_player_corpse(ch, container))
                {
                        send_to_char("You can't do that.\n\r", ch);
                        return;
                }

                switch (container->item_type)
                {
                default:
                        send_to_char("That's not a container.\n\r", ch);
                        return;

                case ITEM_CONTAINER:
                case ITEM_TURRET:
                case ITEM_CORPSE_NPC:
                case ITEM_REMAINS:
                case ITEM_CORPSE_PC:
                        break;
                }

                if (IS_SET(container->value[1], CONT_CLOSED))
                {
                        act("The $d is closed.", ch, NULL, container->name, TO_CHAR);
                        return;
                }

                if (str_cmp(arg1, "all") && str_prefix("all.", arg1))
                {
                        /* 'claim obj container' */
                        obj = get_obj_list(ch, arg1, container->contains);
                        if (!obj)
                        {
                                act("You see nothing like that in the $T.",
                                    ch, NULL, arg2, TO_CHAR);
                                return;
                        }
                        get_obj_vault(ch, obj, container);
                }
                else
                {
                        /* 'claim all container' or 'claim all.obj container' */
                        OBJ_DATA *obj_next;

                        found = FALSE;
                        for (obj = container->contains; obj; obj = obj_next)
                        {
                                obj_next = obj->next_content;

                                if ((arg1[3] == '\0' || is_name(&arg1[4], obj->name)) && can_see_obj(ch, obj))
                                {
                                        found = TRUE;
                                        get_obj_vault(ch, obj, container);
                                        if (!action_character_in_room(ch, room, deaths)
                                        ||  !IS_AWAKE(ch)
                                        ||  IS_AFFECTED(ch, AFF_NON_CORPOREAL))
                                                return;
                                        if (container->deleted)
                                                return;
                                }
                        }

                        if (!found)
                        {
                                sprintf(buf, "You don't see anything like that in %s.\r\n", container->short_descr);
                                send_to_char(buf, ch);
                                return;
                        }
                }
        }

        return;
}

/* PUT and LODGE use the same rule, even when moving a whole batch. */
static bool pouch_accepts(const OBJ_DATA *obj)
{
        return obj->item_type == ITEM_POTION || obj->item_type == ITEM_PILL
            || obj->item_type == ITEM_PAINT || obj->item_type == ITEM_DRINK_CON;
}

/* A packed bag counts as one load. Check its contents too. */
static bool fits_container(OBJ_DATA *obj, OBJ_DATA *container)
{
        int weight = get_obj_weight(obj);
        if (is_floating_disc(container) && weight > container->value[3])
                return FALSE;
        return (int64_t)weight + get_obj_weight(container) <= container->value[0];
}

void do_put(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *container;
        OBJ_DATA *obj;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (ch->position == POS_FIGHTING)
        {
                send_to_char("You cannot arrange your inventory while fighting.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("You cannot do that in your current form.\n\r", ch);
                return;
        }

        if (arg1[0] == '\0' || arg2[0] == '\0')
        {
                send_to_char("Put what in what?\n\r", ch);
                return;
        }

        if (!str_cmp(arg2, "all") || !str_prefix("all.", arg2))
        {
                send_to_char("You can't do that.\n\r", ch);
                return;
        }

        if (!(container = get_obj_here(ch, arg2)))
        {
                act("I see no $T here.", ch, NULL, arg2, TO_CHAR);
                return;
        }

        if (is_portkey(container))
        {
                send_to_char("The portkey must stay empty.\n\r", ch);
                return;
        }

        if (container->item_type != ITEM_CONTAINER)
        {
                if (container->item_type != ITEM_TURRET)
                {
                        send_to_char("That's not a container.\n\r", ch);
                        return;
                }
        }

        if (IS_SET(container->value[1], CONT_CLOSED))
        {
                act("The $d is closed.", ch, NULL, container->name, TO_CHAR);
                return;
        }

        /* for traps */
        if (checkgetput(ch, container))
                return;

        if (str_cmp(arg1, "all") && str_prefix("all.", arg1))
        {
                /* 'put obj container' */
                if (!(obj = get_obj_carry(ch, arg1)))
                {
                        send_to_char("You do not have that item.\n\r", ch);
                        return;
                }

                if (obj == container)
                {
                        send_to_char("You can't fold it into itself.\n\r", ch);
                        return;
                }

                if (!can_drop_obj(ch, obj))
                {
                        send_to_char("You can't let go of it.\n\r", ch);
                        return;
                }

                if (IS_SET(container->wear_flags, ITEM_WEAR_POUCH) && !pouch_accepts(obj))
                {
                        send_to_char("Your pouch only holds potions, pills, paints and drink containers.\n\r", ch);
                        return;
                }

                if ((IS_SET(container->ego_flags, EGO_ITEM_TURRET)) && (!IS_SET(obj->ego_flags, EGO_ITEM_TURRET_MODULE)))
                {
                        send_to_char("You can only put modules into the turret slots.\n\r", ch);
                        return;
                };

                if (IS_SET(container->ego_flags, EGO_ITEM_TURRET))
                {
                        if (((ch->pcdata->learned[gsn_turret] < 60) && (get_container_count(container) >= 1)) || ((ch->pcdata->learned[gsn_turret] < 85) && (get_container_count(container) >= 2)) || ((ch->pcdata->learned[gsn_turret] < 95) && (get_container_count(container) >= 3)))
                        {
                                send_to_char("You will need to improve your knowledge of turrets.\n\r", ch);
                                return;
                        }
                }

                if (!fits_container(obj, container))
                {
                        send_to_char("It won't fit.\n\r", ch);
                        return;
                }

                if (obj->level > ch->level)
                {
                        act("$p is too high level to be put in there.", ch, obj, NULL, TO_CHAR);
                        return;
                }

                obj_from_char(obj);
                obj_to_obj(obj, container);
                act("You put $p in $P.", ch, obj, container, TO_CHAR);
                act("$n puts $p in $P.", ch, obj, container, TO_ROOM);
        }
        else
        {
                /* 'put all container' or 'put all.obj container' */
                OBJ_DATA *obj_next;

                for (obj = ch->carrying; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;

                        if ((arg1[3] == '\0' || is_name(&arg1[4], obj->name)) && can_see_obj(ch, obj) && obj->wear_loc == WEAR_NONE && obj != container && can_drop_obj(ch, obj) && ch->level >= obj->level && fits_container(obj, container))
                        {
                                if (IS_SET(container->wear_flags, ITEM_WEAR_POUCH) && !pouch_accepts(obj))
                                        continue;

                                if (IS_SET(container->ego_flags, EGO_ITEM_TURRET)
                                    && (!IS_SET(obj->ego_flags, EGO_ITEM_TURRET_MODULE)
                                        || IS_NPC(ch)
                                        || (ch->pcdata->learned[gsn_turret] < 60 && get_container_count(container) >= 1)
                                        || (ch->pcdata->learned[gsn_turret] < 85 && get_container_count(container) >= 2)
                                        || (ch->pcdata->learned[gsn_turret] < 95 && get_container_count(container) >= 3)))
                                        continue;

                                obj_from_char(obj);
                                obj_to_obj(obj, container);
                                act("You put $p in $P.", ch, obj, container, TO_CHAR);
                                act("$n puts $p in $P.", ch, obj, container, TO_ROOM);
                        }
                }
        }

        return;
}

void do_lodge(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *container;
        OBJ_DATA *obj;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        bool found;
        int maxlevel;

        if (IS_NPC(ch) || !ch->pcdata)
        {
                return;
        }

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (!IS_SET(ch->in_room->room_flags, ROOM_VAULT))
        {
                send_to_char("You cannot access your vault from this location.\n\r", ch);
                return;
        }

        if (ch->position == POS_FIGHTING)
        {
                send_to_char("You can't lodge items in your vault while fighting.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("You can't lodge items in your vault in your current form.\n\r", ch);
                return;
        }

        if (arg1[0] == '\0')
        {
                send_to_char("Which item do you wish to lodge in your vault?\n\r", ch);
                return;
        }

        /* Without a second argument, the item goes straight into the vault. */
        container = arg2[0] != '\0' ? get_obj_vaulted(ch, arg2) : NULL;
        if (container == NULL && arg2[0] != '\0')
        {
                act("I see no \"$T\" in your vault.", ch, NULL, arg2, TO_CHAR);
                return;
        }

        if (container && container->item_type != ITEM_CONTAINER
            && container->item_type != ITEM_TURRET)
        {
                send_to_char("That's not a container.\n\r", ch);
                return;
        }

        /* If you're not trying to put an item in a container and not an "all command" */
        if ((arg2[0] == '\0') && str_cmp(arg1, "all") && str_prefix("all.", arg1))
        {
                if (!(obj = get_obj_carry(ch, arg1)))
                {
                        send_to_char("You do not have that item.\n\r", ch);
                        return;
                }

                if (!can_drop_obj(ch, obj))
                {
                        send_to_char("You can't let go of it.\n\r", ch);
                        return;
                }

                if ((get_obj_weight(obj) + ch->pcdata->vault_weight) > can_vault_w(ch))
                {
                        send_to_char("You can't put that much weight into your vault.\n\r", ch);
                        return;
                }

                if (((ch->pcdata->vault_number + get_obj_number(obj)) > can_vault_n(ch)))
                {
                        send_to_char("You can't fit that many items into your vault.\n\r", ch);
                        return;
                }

                if (obj->level > (ch->level + VAULT_LEVEL_BUFFER))
                {
                        act("$p is too high level to be put in your vault.", ch, obj, NULL, TO_CHAR);
                        return;
                }

                maxlevel = max_obj_in_obj_level(obj);

                if (maxlevel > (ch->level + VAULT_LEVEL_BUFFER))
                {
                        act("$p contains an item or items too high level to go in your vault.", ch, obj, NULL, TO_CHAR);
                        return;
                }

                obj_from_char(obj);
                obj_to_charvault(obj, ch);
                act("You lodge $p in your vault.", ch, obj, NULL, TO_CHAR);
                act("$n lodges $p in $S vault.", ch, obj, ch, TO_ROOM);
                return;
        }

        /* If you are trying to put an item in a container and not an "all command" */
        if ((arg2[0] != '\0') && str_cmp(arg1, "all") && str_prefix("all.", arg1) && (container != NULL))
        {
                if (IS_SET(container->value[1], CONT_CLOSED))
                {
                        act("The $d is closed.", ch, NULL, container->name, TO_CHAR);
                        return;
                }

                if (!(obj = get_obj_carry(ch, arg1)))
                {
                        send_to_char("You don't have that item on you.\n\r", ch);
                        return;
                }

                if (!can_drop_obj(ch, obj))
                {
                        send_to_char("You can't let go of it.\n\r", ch);
                        return;
                }

                if (IS_SET(container->wear_flags, ITEM_WEAR_POUCH) && !pouch_accepts(obj))
                {
                        send_to_char("Your pouch only holds potions, pills, paints and drink containers.\n\r", ch);
                        return;
                }

                if ((IS_SET(container->ego_flags, EGO_ITEM_TURRET)) && (!IS_SET(obj->ego_flags, EGO_ITEM_TURRET_MODULE)))
                {
                        send_to_char("You can only put modules into the turret slots.\n\r", ch);
                        return;
                };

                if (IS_SET(container->ego_flags, EGO_ITEM_TURRET))
                {
                        if (((ch->pcdata->learned[gsn_turret] < 60) && (get_container_count(container) >= 1)) || ((ch->pcdata->learned[gsn_turret] < 85) && (get_container_count(container) >= 2)) || ((ch->pcdata->learned[gsn_turret] < 95) && (get_container_count(container) >= 3)))
                        {
                                send_to_char("You will need to improve your knowledge of turrets.\n\r", ch);
                                return;
                        }
                }

                if (get_obj_weight(obj) + get_obj_weight(container) > container->value[0])
                {
                        send_to_char("It won't fit.\n\r", ch);
                        return;
                }

                if (obj->level > (ch->level + VAULT_LEVEL_BUFFER))
                {
                        act("$p is too high level to be put in there.", ch, obj, NULL, TO_CHAR);
                        return;
                }

                maxlevel = max_obj_in_obj_level(obj);

                if (maxlevel > (ch->level + VAULT_LEVEL_BUFFER))
                {
                        act("$p contains an item or items too high level to go in your vault.", ch, obj, NULL, TO_CHAR);
                        return;
                }

                if ((int64_t)get_obj_weight(obj)
                    + ch->pcdata->vault_weight > can_vault_w(ch))
                {
                        send_to_char(
                            "You can't put that much weight into your vault.\n\r",
                            ch);
                        return;
                }

                obj_from_char(obj);
                obj_to_objvault(obj, container);
                act("You put $p in $P in your vault.", ch, obj, container, TO_CHAR);
                act("$n puts $p in $P in $S vault.", ch, obj, container, TO_ROOM);

                return;
        }

        /* lodge all or lodge all.object */
        if ((!str_cmp(arg1, "all") || !str_prefix("all.", arg1)) && (arg2[0] == '\0'))
        {
                OBJ_DATA *obj_next;
                found = FALSE;
                for (obj = ch->carrying; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;

                        if ((arg1[3] == '\0' || is_name(&arg1[4], obj->name)) && can_see_obj(ch, obj) && obj->wear_loc == WEAR_NONE && can_drop_obj(ch, obj) && (ch->level + VAULT_LEVEL_BUFFER) >= obj->level && (!obj->deleted) && ((get_obj_number(obj) + ch->pcdata->vault_number) <= can_vault_n(ch)) && ((get_obj_weight(obj) + ch->pcdata->vault_weight) <= can_vault_w(ch)))
                        {
                                if (max_obj_in_obj_level(obj) > ch->level + VAULT_LEVEL_BUFFER)
                                        continue;

                                found = TRUE;
                                obj_from_char(obj);
                                obj_to_charvault(obj, ch);
                                act("You lodge $p in your vault.", ch, obj, NULL, TO_CHAR);
                                act("$n lodges $p in $S vault.", ch, obj, ch, TO_ROOM);
                        }
                }

                if (!found)
                {
                        if (!ch->carrying)
                        {
                                send_to_char("You don't have anything to put in your vault.", ch);
                                return;
                        }
                        else
                        {
                                send_to_char("You can't do that.", ch);
                                return;
                        }
                }
        }
        /* sprintf(log_buf,"value of container weight is %d\r\n", container->value[0]);
        log_string(log_buf); */
        /* lodge all container or lodge all.object container */
        if ((!str_cmp(arg1, "all") || !str_prefix("all.", arg1)) && (container != NULL))
        {
                OBJ_DATA *obj_next;

                found = FALSE;

                if (IS_SET(container->value[1], CONT_CLOSED))
                {
                        act("The $d is closed.", ch, NULL, container->name, TO_CHAR);
                        return;
                }

                for (obj = ch->carrying; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;

                        if ((arg1[3] == '\0' || is_name(&arg1[4], obj->name)) && can_see_obj(ch, obj) && obj->wear_loc == WEAR_NONE && can_drop_obj(ch, obj) && (!obj->deleted) && (ch->level + VAULT_LEVEL_BUFFER) >= obj->level && ((get_obj_weight(obj) + get_obj_weight(container)) <= container->value[0]) && ((get_obj_weight(obj) + ch->pcdata->vault_weight) <= can_vault_w(ch)))
                        {
                                if (max_obj_in_obj_level(obj) > ch->level + VAULT_LEVEL_BUFFER)
                                        continue;

                                if (IS_SET(container->wear_flags, ITEM_WEAR_POUCH) && !pouch_accepts(obj))
                                        continue;

                                if (IS_SET(container->ego_flags, EGO_ITEM_TURRET)
                                    && (!IS_SET(obj->ego_flags, EGO_ITEM_TURRET_MODULE)
                                        || IS_NPC(ch)
                                        || (ch->pcdata->learned[gsn_turret] < 60 && get_container_count(container) >= 1)
                                        || (ch->pcdata->learned[gsn_turret] < 85 && get_container_count(container) >= 2)
                                        || (ch->pcdata->learned[gsn_turret] < 95 && get_container_count(container) >= 3)))
                                        continue;

                                found = TRUE;
                                obj_from_char(obj);
                                obj_to_objvault(obj, container);
                                act("You lodge $p in $P in your vault.", ch, obj, container, TO_CHAR);
                                act("$n lodges $p in $P in $S vault.", ch, obj, container, TO_ROOM);
                        }
                }

                if (!found)
                {
                        if (!ch->carrying)
                        {
                                send_to_char("You don't have anything to put in your vault.", ch);
                                return;
                        }
                        else
                        {
                                send_to_char("You can't do that.", ch);
                                return;
                        }
                }
        }

        return;
}

void do_deploy(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Deploy what?\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
        {
                send_to_char("<39>A powerful enchantment prevents you from deploying anything here.<0>\n\r", ch);
                return;
        }

        if (str_cmp(arg, "all") && str_prefix("all.", arg))
        {
                /* 'drop obj' */
                if (!(obj = get_obj_carry(ch, arg)))
                {
                        send_to_char("You do not have that item.\n\r", ch);
                        return;
                }

                if (obj->item_type != ITEM_TURRET)
                {
                        send_to_char("You can only deploy a turret.\n\r", ch);
                        return;
                }

                if (!can_drop_obj(ch, obj))
                {
                        send_to_char("You can't let go of it.\n\r", ch);
                        return;
                }

                obj_from_char(obj);
                obj_to_room(obj, ch->in_room);
                SET_BIT(obj->extra_flags, ITEM_DEPLOYED);
                act("You deploy your $p.", ch, obj, NULL, TO_CHAR);
                act("$n deploys their $p.", ch, obj, NULL, TO_ROOM);
        }
        else
        {
                act("One deployment at a time please.", ch, NULL, NULL, TO_CHAR);
                return;
        }
}

void do_retract(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Retract what?\n\r", ch);
                return;
        }

        if (str_cmp(arg, "all") && str_prefix("all.", arg))
        {

                /* 'get obj' */
                obj = get_obj_list(ch, arg, ch->in_room->contents);
                if (!obj)
                {
                        act("I see no $T here.", ch, NULL, arg, TO_CHAR);
                        return;
                }

                if (obj->item_type != ITEM_TURRET
                ||  !IS_SET(obj->extra_flags, ITEM_DEPLOYED))
                {
                        send_to_char("That is not a deployed turret.\n\r", ch);
                        return;
                }

                get_obj_internal(ch, obj, NULL, TRUE);
        }
        else
        {
                act("One object at a time please.", ch, NULL, NULL, TO_CHAR);
                return;
        }
}

/* Empty contents of containers in rooms. --Owl 9/12/23 */

void do_empty(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *container;
        ROOM_INDEX_DATA *room = ch->in_room;
        char arg[MAX_INPUT_LENGTH];
        bool found;
        bool first;

        argument = one_argument(argument, arg);

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (ch->position == POS_FIGHTING)
        {
                send_to_char("Not while you're fighting!\n\r", ch);
                return;
        }

        if (arg[0] == '\0')
        {
                send_to_char("Empty what?\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
        {
                send_to_char("<39>A powerful enchantment prevents you from emptying anything here.<0>\n\r", ch);
                return;
        }

        if (str_cmp(arg, "all") && str_prefix("all.", arg))
        {
                /* 'empty obj' */

                if (!(container = get_obj_here(ch, arg)))
                {
                        act("I see no $T here.", ch, NULL, arg, TO_CHAR);
                        return;
                }

                if (!can_access_player_corpse(ch, container))
                {
                        send_to_char("You can't do that.\n\r", ch);
                        return;
                }

                switch (container->item_type)
                {
                default:
                        send_to_char("You can't empty that.\n\r", ch);
                        return;

                case ITEM_CONTAINER:
                case ITEM_CORPSE_NPC:
                case ITEM_REMAINS:
                        break;

                case ITEM_DRINK_CON:
                {
                        if (container->value[1] == 0)
                        {
                                send_to_char("It's already empty.\n\r", ch);
                                return;
                        }

                        act("You empty $p.", ch, container, NULL, TO_CHAR);
                        act("$n empties $p.", ch, container, NULL, TO_ROOM);
                        container->value[1] = 0;
                        return;
                }

                case ITEM_FOUNTAIN:
                        send_to_char("You can't empty that--its contents are inexhaustible!\n\r", ch);
                        return;

                case ITEM_CORPSE_PC:
                {
                        /* Keep item bindings and retrieval checks before each drop. */
                        OBJ_DATA *obj_next;
                        found = FALSE;
                        first = FALSE;

                        for (obj = container->contains; obj; obj = obj_next)
                        {
                                obj_next = obj->next_content;

                                if (can_see_obj(ch, obj))
                                {
                                        found = TRUE;

                                        if (!can_drop_obj(ch, obj))
                                        {
                                                act("You can't drop $p; it stays in $P.", ch, obj, container, TO_CHAR);
                                                continue;
                                        }

                                        if (ch->carry_number + get_obj_number(obj) > can_carry_n(ch))
                                        {
                                                act("Your hands are too full to get items from $p.", ch, container, NULL, TO_CHAR);
                                                return;
                                        }

                                        if (first == FALSE)
                                        {
                                                first = TRUE;
                                                act("{WYou remove items from $p.{x", ch, container, NULL, TO_CHAR);
                                                act("{W$n removes items from $p.{x", ch, container, NULL, TO_ROOM);
                                        }
                                        get_obj(ch, obj, container);

                                        /* Stop if a trap has interrupted the command. */
                                        if (ch->deleted || ch->in_room != room
                                            || !IS_AWAKE(ch) || ch->fighting || container->deleted)
                                                return;

                                        /* Getting coins consumes their object. */
                                        if (obj->deleted)
                                        {
                                                if (obj->item_type == ITEM_MONEY)
                                                        continue;
                                                return;
                                        }

                                        if (obj->carried_by != ch)
                                                return;

                                        obj_from_char(obj);
                                        obj_to_room(obj, room);
                                        act("You drop $p.", ch, obj, NULL, TO_CHAR);
                                        act("$n drops $p.", ch, obj, NULL, TO_ROOM);
                                }
                        }

                        if (!found)
                        {
                                /* Means there was nothing in the corpse */
                                send_to_char("You can't see anything in it.\n\r", ch);
                                return;
                        }

                        return;
                }
                }

                if (IS_SET(container->value[1], CONT_CLOSED))
                {
                        act("$P is closed.", ch, NULL, container, TO_CHAR);
                        return;
                }

                OBJ_DATA *obj_next;
                found = FALSE;
                first = FALSE;

                for (obj = container->contains; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;

                        if (can_see_obj(ch, obj))
                        {
                                found = TRUE;

                                if (!can_drop_obj(ch, obj))
                                {
                                        act("You can't drop $p; it stays in $P.", ch, obj, container, TO_CHAR);
                                        continue;
                                }

                                if (ch->carry_number + get_obj_number(obj) > can_carry_n(ch))
                                {
                                        act("Your hands are too full to empty $p.", ch, container, NULL, TO_CHAR);
                                        return;
                                }

                                if (first == FALSE)
                                {
                                        first = TRUE;
                                        act("{WYou empty $p.{x", ch, container, NULL, TO_CHAR);
                                        act("{W$n empties $p.{x", ch, container, NULL, TO_ROOM);
                                }
                                get_obj(ch, obj, container);

                                /* Stop if a trap has interrupted the command. */
                                if (ch->deleted || ch->in_room != room
                                    || !IS_AWAKE(ch) || ch->fighting || container->deleted)
                                        return;

                                /* Getting coins consumes their object. */
                                if (obj->deleted)
                                {
                                        if (obj->item_type == ITEM_MONEY)
                                                continue;
                                        return;
                                }

                                if (obj->carried_by != ch)
                                        return;

                                obj_from_char(obj);
                                obj_to_room(obj, room);
                                act("You drop $p.", ch, obj, NULL, TO_CHAR);
                                act("$n drops $p.", ch, obj, NULL, TO_ROOM);
                        }
                }

                if (!found)
                {
                        /* Means there was nothing in the container */
                        send_to_char("It's already empty.\n\r", ch);
                        return;
                }
                return;
        }
        else
        {
                send_to_char("What are you, a juggler?  One thing at a time.\n\r", ch);
                return;
        }
}

void do_drop(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        bool found;

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Drop what?\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
        {
                send_to_char("<39>A powerful enchantment prevents you from dropping anything here.<0>\n\r", ch);
                return;
        }

        if (is_number(arg))
        {
                /* 'drop NNNN coins' */
                OBJ_DATA *obj_next;
                char buf[MAX_STRING_LENGTH];
                int amount, plat, gold, silver, copper;
                bool dropok;

                if (!parse_bank_amount(arg, &amount))
                {
                        send_to_char("You can't drop that coin amount.\n\r", ch);
                        return;
                }
                argument = one_argument(argument, arg);

                if (arg[0] == '\0')
                {
                        send_to_char("Specify platinum, gold, silver or copper.\n\r", ch);
                        return;
                }

                if (amount <= 0)
                {
                        send_to_char("You can't drop negative coin amounts.\n\r", ch);
                        return;
                }

                dropok = FALSE;
                /* Zero out coins first */
                plat = gold = silver = copper = 0;

                if (!str_prefix(arg, "platinum"))
                {
                        if (ch->plat <= 0)
                        {
                                sprintf(buf, "%s, you have no platinum coins to drop.\n\r", ch->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (amount > ch->plat)
                        {
                                sprintf(buf, "%s, you do not have %d platinum coins to drop.\n\r", ch->name, amount);
                                send_to_char(buf, ch);
                                return;
                        }
                        ch->plat -= amount;
                        plat = amount;
                        dropok = TRUE;
                }

                if (!str_prefix(arg, "gold"))
                {
                        if (ch->gold <= 0)
                        {
                                sprintf(buf, "%s, you have no gold coins to drop.\n\r", ch->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (amount > ch->gold)
                        {
                                sprintf(buf, "%s, you do not have %d gold coins to drop.\n\r", ch->name, amount);
                                send_to_char(buf, ch);
                                return;
                        }
                        ch->gold -= amount;
                        gold = amount;
                        dropok = TRUE;
                }

                if (!str_prefix(arg, "silver"))
                {
                        if (ch->silver <= 0)
                        {
                                sprintf(buf, "%s, you have no silver coins to drop.\n\r", ch->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (amount > ch->silver)
                        {
                                sprintf(buf, "%s, you do not have %d silver coins to drop.\n\r", ch->name, amount);
                                send_to_char(buf, ch);
                                return;
                        }
                        ch->silver -= amount;
                        silver = amount;
                        dropok = TRUE;
                }

                if (!str_prefix(arg, "copper"))
                {
                        if (ch->copper <= 0)
                        {
                                sprintf(buf, "%s, you have no copper coins to drop.\n\r", ch->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (amount > ch->copper)
                        {
                                sprintf(buf, "%s, you do not have %d copper coins to drop.\n\r", ch->name, amount);
                                send_to_char(buf, ch);
                                return;
                        }
                        ch->copper -= amount;
                        copper = amount;
                        dropok = TRUE;
                }

                if (!dropok)
                {
                        sprintf(buf, "%s is not a valid coin of the realm.\n\r", arg);
                        send_to_char(buf, ch);
                        return;
                }

                calc_coin_weight(ch);

                for (obj = ch->in_room->contents; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;

                        if (obj->deleted)
                                continue;

                        switch (obj->pIndexData->vnum)
                        {
                        case OBJ_VNUM_MONEY_ONE:
                        case OBJ_VNUM_MONEY_SOME:
                                /* Keep piles separate when saved counts cannot merge. */
                                if (obj->value[0] < 0 || obj->value[1] < 0
                                ||  obj->value[2] < 0 || obj->value[3] < 0
                                ||  (int64_t)copper + obj->value[0] > INT_MAX
                                ||  (int64_t)silver + obj->value[1] > INT_MAX
                                ||  (int64_t)gold + obj->value[2] > INT_MAX
                                ||  (int64_t)plat + obj->value[3] > INT_MAX)
                                        break;

                                copper += obj->value[0];
                                silver += obj->value[1];
                                gold += obj->value[2];
                                plat += obj->value[3];
                                extract_obj(obj);
                                break;
                        }
                }

                obj_to_room(create_money(plat, gold, silver, copper), ch->in_room);
                /* Notify web clients in the room that contents changed (loot, get, etc) */
                if (ch->in_room)
                {
                        webgate_notify_room_update(ch->in_room);
                }
                send_to_char("Ok.\n\r", ch);
                act("$n drops some coins.", ch, NULL, NULL, TO_ROOM);
                return;
        }

        if (str_cmp(arg, "all") && str_prefix("all.", arg))
        {
                /* 'drop obj' */
                if (!(obj = get_obj_carry(ch, arg)))
                {
                        send_to_char("You do not have that item.\n\r", ch);
                        return;
                }

                if (!can_drop_obj(ch, obj))
                {
                        send_to_char("You can't let go of it.\n\r", ch);
                        return;
                }

                obj_from_char(obj);
                obj_to_room(obj, ch->in_room);

                act("You drop $p.", ch, obj, NULL, TO_CHAR);
                act("$n drops $p.", ch, obj, NULL, TO_ROOM);

                if (obj->item_type == ITEM_CLAN_OBJECT && ch->in_room->vnum == clan_table[ch->clan].heal_room)
                {
                        act("A orange glow emanates from $p as it is dropped, filling the room with warmth.", ch, obj, NULL, TO_CHAR);
                        act("A orange glow emanates from $p as it is dropped, filling the room with warmth.", ch, obj, NULL, TO_ROOM);
                }
        }
        else
        {
                /* 'drop all' or 'drop all.obj' */
                OBJ_DATA *obj_next;

                found = FALSE;
                for (obj = ch->carrying; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;

                        if ((arg[3] == '\0' || is_name(&arg[4], obj->name)) && can_see_obj(ch, obj) && obj->wear_loc == WEAR_NONE && can_drop_obj(ch, obj))
                        {
                                found = TRUE;
                                obj_from_char(obj);
                                obj_to_room(obj, ch->in_room);
                                act("You drop $p.", ch, obj, NULL, TO_CHAR);
                                act("$n drops $p.", ch, obj, NULL, TO_ROOM);

                                if (obj->item_type == ITEM_CLAN_OBJECT && ch->in_room->vnum == clan_table[ch->clan].heal_room)
                                {
                                        act("A orange glow emanates from $p as it is dropped, filling the room with warmth.", ch, obj, NULL, TO_CHAR);
                                        act("A orange glow emanates from $p as it is dropped, filling the room with warmth.", ch, obj, NULL, TO_ROOM);
                                }
                        }
                }
                /* Notify web clients in the room that contents changed (loot, get, etc) */
                if (ch->in_room)
                {
                        webgate_notify_room_update(ch->in_room);
                }
                if (!found)
                {
                        if (arg[3] == '\0')
                                send_to_char("You are not carrying anything.", ch);
                        else
                                act("You are not carrying any $T.",
                                    ch, NULL, &arg[4], TO_CHAR);
                }
        }

        /* Notify web clients of inventory update */
        if (!IS_NPC(ch) && ch->desc)
        {
                extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                webgate_send_char_inventory_for_desc(ch->desc);
                webgate_notify_room_update(ch->in_room);
        }
}

/* A hand-in is identified by its prototype, never by a player-supplied name.
 * A mistaken gift goes straight back, even if another player just finished. */
static bool triton_commission(CHAR_DATA *ch, CHAR_DATA *mob, OBJ_DATA *gift)
{
        const struct triton_order *order;

        if (!IS_NPC(mob) || IS_NPC(ch) || gift->deleted || gift->carried_by != mob)
                return FALSE;
        for (order = triton_orders; order->keeper; order++)
        {
                if (order->keeper != mob->pIndexData->vnum)
                        continue;
                OBJ_INDEX_DATA *index = get_obj_index(order->prize);
                if (IS_AWAKE(mob) && !mob->fighting && !IS_AFFECTED(mob, AFF_CHARM)
                && index && gift->pIndexData->vnum == order->item && !gift->contains)
                {
                        OBJ_DATA *reward = create_object(index, 70, "common", CREATED_NO_RANDOMISER);
                        if (reward)
                        {
                                extract_obj(gift);
                                obj_to_char(reward, ch);
                                act("$n hands you $p.", mob, reward, ch, TO_VICT);
                                for (size_t i = 0; i < sizeof order->thanks / sizeof order->thanks[0]; i++)
                                {
                                        if (!order->thanks[i] || mob->deleted || !mob->in_room)
                                                break;
                                        do_say(mob, (char *)order->thanks[i]);
                                }
                                return TRUE;
                        }
                }
                obj_from_char(gift);
                obj_to_char(gift, ch);
                act("$n gently presses your gift back into your hands.", mob, gift, ch, TO_VICT);
                return TRUE;
        }
        return FALSE;
}

void do_give(CHAR_DATA *ch, char *argument)
{
        /*
         * Edited so it uses the correct reference for mob names (victim->short_descr) when
         * money is being given to them. - Owl 19/2/22
         */

        CHAR_DATA *victim;
        OBJ_DATA *obj;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("You cannot do that in your current form.\n\r", ch);
                return;
        }

        if (ch->fighting)
        {
                send_to_char("You're a bit busy for that!\n\r", ch);
                return;
        }

        if (arg1[0] == '\0' || arg2[0] == '\0')
        {
                send_to_char("Give what to whom?\n\r", ch);
                return;
        }

        if (is_number(arg1))
        {
                /* 'give NNNN coins victim' */
                int amount;
                int64_t bribe_amount;
                char buf[MAX_STRING_LENGTH];
                bool giveok;

                if (!parse_bank_amount(arg1, &amount))
                {
                        send_to_char("Sorry, you can't do that.\n\r", ch);
                        return;
                }

                argument = one_argument(argument, arg1);
                if (arg1[0] == '\0')
                {
                        send_to_char("Give what to whom?\n\r", ch);
                        return;
                }

                if (!(victim = get_char_room(ch, arg1)))
                {
                        send_to_char("They aren't here.\n\r", ch);
                        return;
                }

                if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
                {
                        send_to_char("Not in their current form.\n\r", ch);
                        return;
                }

                if (victim != ch && (victim->plat < 0 || victim->gold < 0
                ||  victim->silver < 0 || victim->copper < 0))
                {
                        send_to_char("They cannot carry that many coins.\n\r", ch);
                        return;
                }

                /*
                 * Bribe scripts can give rewards or services to a named payer.
                 * Do not take payment when the mob cannot address the player.
                 */
                if (!IS_NPC(ch) && IS_NPC(victim)
                &&  (victim->pIndexData->progtypes & BRIBE_PROG)
                &&  !can_see(victim, ch))
                {
                        send_to_char("They won't take a bribe from someone they can't see.\n\r", ch);
                        return;
                }

                bribe_amount = amount;
                giveok = FALSE;

                if (!str_prefix(arg2, "platinum"))
                {
                        if (ch->plat <= 0)
                        {
                                sprintf(buf, "You have no platinum coins to give to %s.\n\r",
                                        IS_NPC(victim) ? victim->short_descr : victim->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (amount > ch->plat)
                        {
                                sprintf(buf, "You do not have %d platinum coins to give to %s.\n\r", amount,
                                        IS_NPC(victim) ? victim->short_descr : victim->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (victim != ch
                        &&  (victim->plat < 0
                        ||   (int64_t)victim->plat + amount > INT_MAX))
                        {
                                send_to_char("They cannot carry that many coins.\n\r", ch);
                                return;
                        }
                        ch->plat -= amount;
                        victim->plat += amount;
                        bribe_amount = (int64_t)amount * COIN_PLAT;
                        giveok = TRUE;
                }

                if (!str_prefix(arg2, "gold"))
                {
                        if (ch->gold <= 0)
                        {
                                sprintf(buf, "You have no gold coins to give to %s.\n\r",
                                        IS_NPC(victim) ? victim->short_descr : victim->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (amount > ch->gold)
                        {
                                sprintf(buf, "You do not have %d gold coins to give to %s.\n\r", amount,
                                        IS_NPC(victim) ? victim->short_descr : victim->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (victim != ch
                        &&  (victim->gold < 0
                        ||   (int64_t)victim->gold + amount > INT_MAX))
                        {
                                send_to_char("They cannot carry that many coins.\n\r", ch);
                                return;
                        }
                        ch->gold -= amount;
                        victim->gold += amount;
                        bribe_amount = (int64_t)amount * COIN_GOLD;
                        giveok = TRUE;
                }

                if (!str_prefix(arg2, "silver"))
                {
                        if (ch->silver <= 0)
                        {
                                sprintf(buf, "You have no silver coins to give to %s.\n\r",
                                        IS_NPC(victim) ? victim->short_descr : victim->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (amount > ch->silver)
                        {
                                sprintf(buf, "You do not have %d silver coins to give to %s.\n\r", amount,
                                        IS_NPC(victim) ? victim->short_descr : victim->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (victim != ch
                        &&  (victim->silver < 0
                        ||   (int64_t)victim->silver + amount > INT_MAX))
                        {
                                send_to_char("They cannot carry that many coins.\n\r", ch);
                                return;
                        }
                        ch->silver -= amount;
                        victim->silver += amount;
                        bribe_amount = (int64_t)amount * COIN_SILVER;
                        giveok = TRUE;
                }

                if (!str_prefix(arg2, "copper"))
                {
                        if (ch->copper <= 0)
                        {
                                sprintf(buf, "You have no copper coins to give to %s.\n\r",
                                        IS_NPC(victim) ? victim->short_descr : victim->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (amount > ch->copper)
                        {
                                sprintf(buf, "You do not have %d copper coins to give to %s.\n\r", amount,
                                        IS_NPC(victim) ? victim->short_descr : victim->name);
                                send_to_char(buf, ch);
                                return;
                        }
                        if (victim != ch
                        &&  (victim->copper < 0
                        ||   (int64_t)victim->copper + amount > INT_MAX))
                        {
                                send_to_char("They cannot carry that many coins.\n\r", ch);
                                return;
                        }
                        ch->copper -= amount;
                        victim->copper += amount;
                        giveok = TRUE;
                }

                if (!giveok)
                {
                        sprintf(buf, "%s is not a valid coin of the realm.\n\r", arg2);
                        send_to_char(buf, ch);
                        return;
                }

                calc_coin_weight(ch);
                calc_coin_weight(victim);

                if (bribe_amount == 1)
                {
                        act("You give $N a coin.", ch, NULL, victim, TO_CHAR);
                        act("$n gives you a coin.", ch, NULL, victim, TO_VICT);
                        act("$n gives $N a coin.", ch, NULL, victim, TO_NOTVICT);
                }
                else
                {
                        act("You give $N some coins.", ch, NULL, victim, TO_CHAR);
                        act("$n gives you some coins.", ch, NULL, victim, TO_VICT);
                        act("$n gives $N some coins.", ch, NULL, victim, TO_NOTVICT);
                }

                mprog_bribe_trigger(victim, ch, bribe_amount);

                return;
        }

        if (!(obj = get_obj_carry(ch, arg1)))
        {
                send_to_char("You do not have that item.\n\r", ch);
                return;
        }

        if (obj->wear_loc != WEAR_NONE)
        {
                send_to_char("You must remove it first.\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg2)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (!can_drop_obj(ch, obj))
        {
                send_to_char("You can't let go of it.\n\r", ch);
                return;
        }

        if (victim->carry_number + get_obj_number(obj) > can_carry_n(victim))
        {
                act("$N has $S hands full.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim->carry_weight + victim->coin_weight + get_obj_weight(obj) > can_carry_w(victim))
        {
                act("$N can't carry that much weight.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (!can_see_obj(victim, obj))
        {
                act("$N can't see it.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (!is_obj_owner(obj, victim))
        {
                act("$p doesn't belong to $N.", ch, obj, victim, TO_CHAR);
                return;
        }

        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in their current form.\n\r", ch);
                return;
        }

        obj_from_char(obj);
        obj_to_char(obj, victim);
        act("You give $p to $N.", ch, obj, victim, TO_CHAR);
        act("$n gives you $p.", ch, obj, victim, TO_VICT);
        act("$n gives $p to $N.", ch, obj, victim, TO_NOTVICT);
        if (triton_commission(ch, victim, obj))
                return;
        mprog_give_trigger(victim, ch, obj); /* for mob progs - Brutus */
}

void do_fill(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *fountain;
        char arg[MAX_INPUT_LENGTH];
        bool found;
        int liquid;

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Fill what?\n\r", ch);
                return;
        }

        if (!(obj = get_obj_carry(ch, arg)))
        {
                send_to_char("You do not have that item.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        found = FALSE;

        for (fountain = ch->in_room->contents; fountain;
             fountain = fountain->next_content)
        {
                if (fountain->item_type == ITEM_FOUNTAIN)
                {
                        found = TRUE;
                        break;
                }
        }

        if (!found)
        {
                send_to_char("There is no fountain here!\n\r", ch);
                return;
        }

        if (obj->item_type != ITEM_DRINK_CON)
        {
                send_to_char("You can't fill that.\n\r", ch);
                return;
        }

        liquid = liquid_id_or_water(fountain->value[2]);
        if (obj->value[1] != 0 && liquid_id_or_water(obj->value[2]) != liquid)
        {
                send_to_char("There is already another liquid in it.\n\r", ch);
                return;
        }

        if (obj->value[1] >= obj->value[0])
        {
                send_to_char("Your container is full.\n\r", ch);
                return;
        }

        sound_foley_sfx( ch, "sfx.foley.fill" );
        act("You fill $p with $T.", ch, obj, liq_table[liquid].liq_name, TO_CHAR);
        act("$n fills $p with $T.", ch, obj, liq_table[liquid].liq_name, TO_ROOM);

        if (obj->value[1] == 0 || fountain->value[3] != 0)
                obj->value[3] = fountain->value[3];

        obj->value[2] = liquid;
        obj->value[1] = obj->value[0];
        return;
}

/*
 * Drinking holy water is intrinsically harmful to undead.
 *
 * This is holy damage, not generic magical damage. It therefore uses
 * RES_HOLY only and passes through the ordinary damage/death machinery.
 *
 * Sahuagin/grung use do_drink() to bathe/cover themselves rather than
 * actually drinking, so that contact is deliberately left for the
 * later splash/contact implementation.
 */
static void holy_water_drink_effect(CHAR_DATA *ch, int liquid)
{
        int dam;

        if (!ch || ch->deleted)
                return;

        if (liquid != LIQ_HOLY_WATER || !IS_UNDEAD(ch))
                return;

        dam = UMAX(10, effective_max_hit(ch) / 4);

        send_to_char(
            "{WThe holy water burns through your undead essence!{x\n\r",
            ch);
        act(
            "{W$n recoils as the holy water burns through $s undead form!{x",
            ch, NULL, NULL, TO_ROOM);

        damage_with_resistance_types(
            ch,
            ch,
            dam,
            TYPE_UNDEFINED,
            FALSE,
            RES_HOLY);
}

/*
 * Ingested poison uses the existing player toxin protections. Bonus Exotic
 * guarantees protection; gag settings suppress only the success feedback.
 */
static bool resists_ingested_poison(CHAR_DATA *ch)
{
        if (!can_be_poisoned(ch))
                return TRUE;

        if (IS_NPC(ch))
                return FALSE;

        if (is_affected(ch, gsn_bonus_exotic)
        ||  number_percent() < ch->pcdata->learned[gsn_resist_toxin])
        {
                if (ch->gag < 2)
                {
                        sound_combat_resist_toxin_sfx(ch);
                        send_to_char(
                            "<46>Yo<47>u r<48>es<49>is<48>t t<47>he "
                            "<46>po<47>is<48>on <49>su<48>rg<47>in<46>g "
                            "t<47>hr<48>ou<49>gh <48>yo<47>ur "
                            "<46>ve<47>in<48>s.<0>\n\r",
                            ch);
                }
                return TRUE;
        }

        return FALSE;
}

void do_drink(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        int amount;
        int liquid;

        one_argument(argument, arg);

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (arg[0] == '\0')
        {
                for (obj = ch->in_room->contents; obj; obj = obj->next_content)
                {
                        if (obj->item_type == ITEM_FOUNTAIN)
                                break;
                }

                if (!obj)
                {
                        if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                        {
                                send_to_char("Get moisture from what?\n\r", ch);
                        }
                        else
                        {
                                send_to_char("Drink what?\n\r", ch);
                        }
                        return;
                }
        }
        else
        {
                if (!(obj = get_obj_here(ch, arg)))
                {
                        send_to_char("You can't find it.\n\r", ch);
                        return;
                }
        }

        if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] >= MAX_DRUNK)
        {
                if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                {
                        send_to_char("You're too drunk to do that.  *Hic*\n\r", ch);
                }
                else
                {
                        send_to_char("You fail to reach your mouth.  *Hic*\n\r", ch);
                }
                return;
        }

        switch (obj->item_type)
        {
        default:
                if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                {
                        send_to_char("You can't get moisture from that.\n\r", ch);
                }
                else
                {
                        send_to_char("You can't drink from that.\n\r", ch);
                }
                break;

        case ITEM_FOUNTAIN:

                liquid = liquid_id_or_water(obj->value[2]);

                if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                {
                        /* Bathing in any liquid restores body moisture for sahuagin and grung */
                        if (!IS_NPC(ch))
                        {
                                ch->pcdata->condition[COND_THIRST] = MAX_DRINK;
                        }
                        act("You bathe yourself in $T from $p.", ch, obj, liq_table[liquid].liq_name, TO_CHAR);
                        send_to_char("You are fully hydrated.\n\r", ch);
                        act("$n bathes $mself in $T from $p.", ch, obj, liq_table[liquid].liq_name, TO_ROOM);
                }
                else
                {
                        act("You drink $T from $p.", ch, obj, liq_table[liquid].liq_name, TO_CHAR);
                        act("$n drinks $T from $p.", ch, obj, liq_table[liquid].liq_name, TO_ROOM);
                        media_play_consume_sfx_room(ch->in_room, CONSUME_ACT_DRINK, ch);

                        amount = MAX_DRINK;

                        gain_condition(ch, COND_DRUNK, amount * liq_table[liquid].liq_effect[COND_DRUNK]);
                        gain_condition(ch, COND_FULL, amount * liq_table[liquid].liq_effect[COND_FULL]);
                        gain_condition(ch, COND_THIRST, amount * liq_table[liquid].liq_effect[COND_THIRST]);

                        if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] >= 1 && ch->pcdata->condition[COND_DRUNK] <= 13)
                                send_to_char("You feel a bit tipsy.\n\r", ch);

                        if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] > 13 && ch->pcdata->condition[COND_DRUNK] <= 26)
                                send_to_char("You are inebriated.\n\r", ch);

                        if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] > 26 && ch->pcdata->condition[COND_DRUNK] <= 39)
                                send_to_char("You are really quite drunk.\n\r", ch);

                        if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] > 39)
                                send_to_char("You are absolutely blind roaring drunk.\n\r", ch);

                        if (!IS_NPC(ch) && ch->pcdata->condition[COND_THIRST] > (MAX_DRINK - 5))
                        {
                                send_to_char("You do not feel thirsty.\n\r", ch);
                        }

                        if (ch->race != RACE_SAHUAGIN && ch->race != RACE_GRUNG)
                        {
                                if (!IS_NPC(ch) && ch->pcdata->condition[COND_FULL] > (MAX_FOOD - 5))
                                {
                                        send_to_char("You are full.\n\r", ch);
                                }
                        }

                        /* Fountain has been poisoned */
                        if (obj->value[3] != 0 && !resists_ingested_poison(ch))
                        {
                                AFFECT_DATA af;

                                send_to_char("You choke and gag.\n\r", ch);
                                act("$n chokes and gags.", ch, NULL, NULL, TO_ROOM);
                                af.type = gsn_poison;
                                af.duration = 3 * amount;
                                af.location = APPLY_STR;
                                af.modifier = -5;
                                af.bitvector = AFF_POISON;
                                affect_join(ch, &af);
                        }
                }

                /* Vampires can't just drink blood from containers/fountains */
                if ((ch->sub_class == SUB_CLASS_VAMPIRE)
                &&  (liquid == 13)
                &&  (obj->value[3] == 0))
                {
                        send_to_char(
                            "{RDelicious, but blood must be from a fresh corpse "
                            "to satisfy your bloodlust.{x\n\r",
                            ch);
                }

                /*
                 * Ordinary races actually drank the liquid above.
                 * Sahuagin/grung bathed instead; leave that contact for
                 * the later holy-water splash/contact mechanic.
                 */
                if (ch->race != RACE_SAHUAGIN
                &&  ch->race != RACE_GRUNG)
                {
                        holy_water_drink_effect(ch, liquid);
                }

                break;

        case ITEM_DRINK_CON:
                if (obj->value[1] <= 0)
                {
                        send_to_char("It's empty.\n\r", ch);
                        return;
                }

                liquid = liquid_id_or_water(obj->value[2]);
                if (liquid != obj->value[2])
                {
                        bug("Do_drink: bad liquid number %d.", obj->value[2]);
                        obj->value[2] = liquid;
                }

                if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                {
                        act("You cover yourself in $T from $p.",
                            ch, obj, liq_table[liquid].liq_name, TO_CHAR);
                        act("$n covers $mself in $T from $p.",
                            ch, obj, liq_table[liquid].liq_name, TO_ROOM);
                }
                else
                {
                        act("You drink $T from $p.",
                            ch, obj, liq_table[liquid].liq_name, TO_CHAR);
                        act("$n drinks $T from $p.",
                            ch, obj, liq_table[liquid].liq_name, TO_ROOM);
                        media_play_consume_sfx_room(ch->in_room, CONSUME_ACT_DRINK, ch);
                }
                amount = number_range(3, 10);
                amount = UMIN(amount, obj->value[1]);

                /* Salt water has the same effect as regular water for sahuagin & grung */

                if ((ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG) && (liquid == 14))
                        liquid = 0;

                gain_condition(ch, COND_DRUNK,
                               amount * liq_table[liquid].liq_effect[COND_DRUNK]);
                gain_condition(ch, COND_FULL,
                               amount * liq_table[liquid].liq_effect[COND_FULL]);
                gain_condition(ch, COND_THIRST,
                               amount * liq_table[liquid].liq_effect[COND_THIRST]);

                if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] >= 1 && ch->pcdata->condition[COND_DRUNK] <= 13)
                        send_to_char("You feel a bit tipsy.\n\r", ch);

                if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] > 13 && ch->pcdata->condition[COND_DRUNK] <= 26)
                        send_to_char("You are inebriated.\n\r", ch);

                if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] > 26 && ch->pcdata->condition[COND_DRUNK] <= 39)
                        send_to_char("You are really quite drunk.\n\r", ch);

                if (!IS_NPC(ch) && ch->pcdata->condition[COND_DRUNK] > 39)
                        send_to_char("You are absolutely blind roaring drunk.\n\r", ch);

                if (ch->race != RACE_SAHUAGIN && ch->race != RACE_GRUNG)
                {
                        if (!IS_NPC(ch) && ch->pcdata->condition[COND_FULL] > (MAX_FOOD - 5))
                                send_to_char("You are full.\n\r", ch);
                }

                if (ch->race == RACE_SAHUAGIN || ch->race == RACE_GRUNG)
                {
                        if (!IS_NPC(ch) && ch->pcdata->condition[COND_THIRST] > (MAX_DRINK - 5))
                                send_to_char("Your body's moisture is completely restored.\n\r", ch);
                }
                else
                {
                        if (!IS_NPC(ch) && ch->pcdata->condition[COND_THIRST] > (MAX_DRINK - 5))
                                send_to_char("You do not feel thirsty.\n\r", ch);
                }

                /* Vampires can't just drink blood from containers/fountains */
                if ((ch->sub_class == SUB_CLASS_VAMPIRE) && (liquid == 13) && (obj->value[3] == 0))
                {
                        send_to_char("{RDelicious, but blood must be from a fresh corpse to satisfy your bloodlust.{x\n\r", ch);
                }

                if (obj->value[3] != 0 && !resists_ingested_poison(ch))
                {
                        AFFECT_DATA af;

                        send_to_char("You choke and gag.\n\r", ch);
                        act("$n chokes and gags.", ch, NULL, NULL, TO_ROOM);
                        af.type = gsn_poison;
                        af.duration = 3 * amount;
                        af.location = APPLY_STR;
                        af.modifier = -5;
                        af.bitvector = AFF_POISON;
                        affect_join(ch, &af);
                }

                obj->value[1] -= amount;

                if (obj->value[1] <= 0)
                {
                        obj->value[1] = 0;
                        send_to_char("The container is now empty.\n\r", ch);
                }

                /*
                 * Resolve the consumed liquid after its draughts have
                 * actually been removed from the container.
                 */
                if (ch->race != RACE_SAHUAGIN
                &&  ch->race != RACE_GRUNG)
                {
                        holy_water_drink_effect(ch, liquid);
                }

                break;
        }

        return;
}

/*
 * Poison splashed onto a target requires living organic physiology.
 * Undead status alone is irrelevant: an organic vampire may be poisoned,
 * while an inorganic skeleton or ghost may not.
 */
static bool liquid_splash_poison_target(CHAR_DATA *victim)
{
        return victim && victim->hit > 0 && can_be_poisoned(victim);
}

/*
 * A splash is hostile when one of its current mechanical effects is hostile.
 * Keep this in step with liquid_splash_effect().
 */
static bool liquid_splash_is_hostile(
    OBJ_DATA *container,
    int liquid,
    CHAR_DATA *victim)
{
        if (!victim || victim->deleted)
                return FALSE;

        if (container
        &&  !container->deleted
        &&  container->value[3] != 0
        &&  liquid_splash_poison_target(victim))
        {
                return TRUE;
        }

        switch (liquid)
        {
        case LIQ_HOLY_WATER:
                return holy_water_harms(victim);

        default:
                return FALSE;
        }
}

/*
 * Apply contact poison from a poisoned liquid.
 *
 * This is biological RES_POISON, not magical poison. Existing player
 * Resist Toxin/Bonus Exotic and the shared resistance/save machinery apply.
 */
static void liquid_splash_poison_effect(
    CHAR_DATA *ch,
    CHAR_DATA *victim,
    int amount)
{
        AFFECT_DATA af;
        AFFECT_DATA *paf;

        if (!ch || !victim
        ||  ch->deleted || victim->deleted
        ||  amount <= 0
        ||  !liquid_splash_poison_target(victim))
        {
                return;
        }

        if (is_affected(victim, gsn_prayer_plague))
                return;

        /*
         * Preserve the existing player Resist Toxin and Bonus Exotic
         * protection used by the normal poison spell.
         */
        if (!IS_NPC(victim)
        &&  (is_affected(victim, gsn_bonus_exotic)
          || number_percent()
             < victim->pcdata->learned[gsn_resist_toxin]))
        {
                if (victim->gag < 2)
                {
                        sound_combat_resist_toxin_sfx(victim);
                        send_to_char(
                            "<46>Yo<47>u r<48>es<49>is<48>t t<47>he "
                            "<46>po<47>is<48>on.<0>\n\r",
                            victim);
                }

                if (ch != victim)
                {
                        send_to_char(
                            "The poison fails to take hold.\n\r",
                            ch);
                }

                return;
        }

        /*
         * A poisoned liquid is nonmagical poison contact. Do not include
         * RES_MAGIC simply because spell_poison() normally does.
         */
        if (saves_resistance_effect(
                ch,
                UMAX(1, ch->level),
                victim,
                RES_POISON))
        {
                if (ch != victim)
                {
                        send_to_char(
                            "The poison fails to take hold.\n\r",
                            ch);
                }

                if (victim->gag < 2)
                {
                        send_to_char(
                            "You resist the poison.\n\r",
                            victim);
                }

                return;
        }

        memset(&af, 0, sizeof(af));

        af.type = gsn_poison;
        af.duration = 2 + amount;
        af.location = APPLY_STR;
        af.modifier = -2;
        af.bitvector = AFF_POISON;

        /*
         * Preserve the existing poison stacking limit.
         */
        for (paf = victim->affected; paf; paf = paf->next)
        {
                if (paf->deleted || paf->type != gsn_poison)
                        continue;

                af.duration = UMAX(1, amount);

                if (paf->modifier <= -20)
                {
                        af.modifier = 0;
                        af.duration = 0;
                }

                break;
        }

        affect_join(victim, &af);

        if (ch != victim)
        {
                send_to_char(
                    "The poisoned liquid takes effect.\n\r",
                    ch);
        }

        send_to_char(
            "<154>The poisoned liquid makes you feel very sick.<0>\n\r",
            victim);
}

/* Each splash has its own expiry. Even at the limit the splash itself still hits. */
static void leave_holy_burn(CHAR_DATA *victim, int base)
{
        int count = 0;
        AFFECT_DATA burn = {0};

        for (AFFECT_DATA *af = victim->affected; af; af = af->next)
                if (!af->deleted && af->type == gsn_holy_burns)
                        count++;
        if (count >= HOLY_BURN_LIMIT)
                return;

        /* Leave AFF_DOT clear. It would also roll for damage during combat. */
        burn.type = gsn_holy_burns;
        burn.duration = HOLY_BURN_TICKS;
        burn.location = APPLY_NONE;
        burn.modifier = UMAX(1, base / 10);
        affect_to_char(victim, &burn);
        if (!count)
                send_to_char("The holy water keeps burning. Your wounds won't heal!\n\r", victim);
}

/*
 * Resolve the special effect of liquid which has already been splashed.
 *
 * Generic splash handling—container validation, quantity consumption,
 * messages and action cost—belongs in do_splash(). Add future liquid
 * effects here rather than adding liquid-specific branches to the command.
 */
static void liquid_splash_effect(
    CHAR_DATA *ch,
    CHAR_DATA *victim,
    OBJ_DATA *container,
    int liquid,
    int amount)
{
        int dam;

        if (!ch || !victim
        ||  ch->deleted || victim->deleted
        ||  amount <= 0)
                return;

        /*
         * Poison belongs to the container's liquid state rather than to
         * any particular liquid type, so resolve it independently first.
         */
        if (container
        &&  !container->deleted
        &&  container->value[3] != 0)
        {
                liquid_splash_poison_effect(
                    ch, victim, amount);
        }

        switch (liquid)
        {
        case LIQ_HOLY_WATER:
                /*
                 * Holy water has no special splash effect on a living
                 * target. Against undead it is explicit holy damage.
                 */
                if (!holy_water_harms(victim))
                        return;

                dam = UMAX(
                    10,
                    UMIN(
                        effective_max_hit(victim) / 8,
                        UMAX(10, ch->level * 4)));

                send_to_char(
                    "{WThe holy water burns through your undead essence!{x\n\r",
                    victim);

                act(
                    "{WThe holy water burns into $N's undead form!{x",
                    ch, NULL, victim, TO_CHAR);

                act(
                    "{WThe holy water burns into $N's undead form!{x",
                    ch, NULL, victim, TO_NOTVICT);

                int deaths = action_deaths(victim);
                int dealt = damage_with_resistance_types(
                    ch, victim, dam, TYPE_UNDEFINED, FALSE, RES_HOLY);
                if (dealt > 0 && action_character_alive(victim, deaths))
                        leave_holy_burn(victim, dam);
                return;

        default:
                /*
                 * Ordinary liquids currently have no mechanical splash
                 * effect. They have still been physically splashed and
                 * consumed by do_splash().
                 */
                return;
        }
}

/* Count matching bottles across all three places so 2.vial works even
 * when you carry the first vial loose and keep the second in your pouch. */
static OBJ_DATA *splash_container(CHAR_DATA *ch, char *argument)
{
        enum { INVENTORY, EQUIPMENT, POUCH };
        OBJ_DATA *pouch = get_eq_char(ch, WEAR_POUCH);
        OBJ_DATA *obj;
        char name[MAX_INPUT_LENGTH];
        uint64_t id;
        bool by_id = parse_target_id(argument, &id);
        int number = by_id ? 1 : number_argument(argument, name);
        int count = 0;
        int place;

        for (place = INVENTORY; place <= POUCH; place++)
        {
                if (place == POUCH)
                {
                        if (!pouch || pouch->item_type != ITEM_CONTAINER
                            || IS_SET(pouch->value[1], CONT_CLOSED))
                                break;
                        obj = pouch->contains;
                }
                else
                        obj = ch->carrying;

                for (; obj; obj = obj->next_content)
                {
                        if (obj->deleted || obj->item_type != ITEM_DRINK_CON)
                                continue;
                        if (place == INVENTORY && obj->wear_loc != WEAR_NONE)
                                continue;
                        if (place == EQUIPMENT && obj->wear_loc == WEAR_NONE)
                                continue;
                        /* As with QUAFF, you can find things in your pouch by feel. */
                        if (place != POUCH && !can_see_obj(ch, obj))
                                continue;
                        if (by_id ? obj->target_id == id : is_name(name, obj->name))
                        {
                                if (++count == number)
                                        return obj;
                        }
                }
        }
        return NULL;
}

void do_splash(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        int amount;
        int liquid;
        bool hostile;

        argument = one_argument(argument, arg1);
        one_argument(argument, arg2);

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char(
                    "You cannot handle a container in your current form.\n\r",
                    ch);
                return;
        }

        if (arg1[0] == '\0' || arg2[0] == '\0')
        {
                send_to_char(
                    "Syntax: splash <container> <target>\n\r",
                    ch);
                return;
        }

        if (!(obj = splash_container(ch, arg1)))
        {
                send_to_char(
                    "You don't have a drink container like that handy.\n\r",
                    ch);
                return;
        }

        if (obj->value[1] <= 0)
        {
                send_to_char(
                    "That container is empty.\n\r",
                    ch);
                return;
        }

        liquid = obj->value[2];

        if (liquid < 0 || liquid >= LIQ_MAX)
        {
                bug(
                    "Do_splash: bad liquid number %d.",
                    liquid);
                send_to_char(
                    "Something is wrong with the liquid in that container.\n\r",
                    ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg2)))
        {
                send_to_char(
                    "They aren't here.\n\r",
                    ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char(
                    "You would have better luck pouring it over yourself.\n\r",
                    ch);
                return;
        }

        hostile = liquid_splash_is_hostile(
            obj, liquid, victim);

        if (hostile && is_safe(ch, victim))
                return;

        amount = UMIN(5, obj->value[1]);
        obj->value[1] -= amount;

        WAIT_STATE(ch, PULSE_VIOLENCE);

        {
                char buf[MAX_STRING_LENGTH];

                snprintf(
                    buf, sizeof(buf),
                    "You splash $N with %s from $p!",
                    liq_table[liquid].liq_name);
                act(buf, ch, obj, victim, TO_CHAR);

                snprintf(
                    buf, sizeof(buf),
                    "$n splashes you with %s from $p!",
                    liq_table[liquid].liq_name);
                act(buf, ch, obj, victim, TO_VICT);

                snprintf(
                    buf, sizeof(buf),
                    "$n splashes $N with %s from $p!",
                    liq_table[liquid].liq_name);
                act(buf, ch, obj, victim, TO_NOTVICT);
        }

        if (obj->value[1] <= 0)
        {
                obj->value[1] = 0;
                send_to_char(
                    "The container is now empty.\n\r",
                    ch);
        }

        liquid_splash_effect(
            ch,
            victim,
            obj,
            liquid,
            amount);
}

static OBJ_DATA *carried_crystal(CHAR_DATA *ch, int vnum)
{
        for (OBJ_DATA *o = ch->carrying; o; o = o->next_content)
                if (!o->deleted && o->pIndexData->vnum == vnum
                && o->wear_loc == WEAR_NONE && is_obj_owner(o, ch))
                        return o;
        return NULL;
}

static const struct triton_crossing *triton_gate(int portal)
{
        const struct triton_crossing *gate;

        for (gate = triton_crossings; gate->portal; gate++)
                if (gate->portal == portal)
                        return gate;
        return NULL;
}

/* Charge only after the ordinary portal checks have succeeded. */
static bool guarded_crossing(CHAR_DATA *ch, OBJ_DATA *obj)
{
        const struct triton_crossing *c = triton_gate(obj->pIndexData->vnum);

        if (!c)
                return TRUE;

        if (IS_NPC(ch) || ch->fighting || ch->position != POS_STANDING
        || ch->in_room->vnum != c->room || obj->in_room != ch->in_room
        || !find_ready_mob(ch->in_room, c->keeper, spec_triton_gatewarden))
        {
                send_to_char("The gate is closed. You and the warden must both be ready.\n\r", ch);
                return FALSE;
        }
        if (c->trial)
        {
                if (ch->pcdata->monolith_pass <= current_time)
                {
                        send_to_char("The warden looks in vain for the champion's mark upon your wrist\n\r"
                                     "and points to the tablet below.\n\r", ch);
                        return FALSE;
                }
                ch->pcdata->monolith_pass = 0;
                send_to_char("At a touch of the warden's finger the coral upon your wrist dissolves\n\r"
                             "in a little cloud of white.\n\r", ch);
        }
        if (c->key && !(c->reusable && carried_crystal(ch, c->reusable)))
        {
                OBJ_DATA *key = carried_crystal(ch, c->key);
                if (!key)
                {
                        send_to_char("Bring a prismatic crystal from the House of Attunement.\n\r", ch);
                        return FALSE;
                }
                act("$p crumbles to a fine blue dust.", ch, key, NULL, TO_CHAR);
                extract_obj(key);
        }
        if (c->gold)
        {
                char buf[128];
                if (!coins_from_char((int64_t)c->gold * COIN_GOLD, ch))
                {
                        snprintf(buf, sizeof buf, "The warden requires %d gold for passage.\n\r", c->gold);
                        send_to_char(buf, ch);
                        return FALSE;
                }
                snprintf(buf, sizeof buf, "You pay the warden %d gold.\n\r", c->gold);
                send_to_char(buf, ch);
        }
        return TRUE;
}

static void enter_portal(CHAR_DATA *ch, OBJ_DATA *obj, MOB_INDEX_DATA *quarry)
{
        ROOM_INDEX_DATA *room = NULL;
        int i;

        /*
         * Portal code updated by Gezhp, November 2000
         *
         * Values are now:
         * <room vnun low> <room vnum high> <lower level limit> <upper level limit>
         *
         * If value0 < 1, portal is dead and cannot be used.
         *
         * If value1 > 0, attempt made to take random room vnum within low-high
         * range.
         *
         * Level limits restrict mortals entering the portal
         */

        if (obj->value[0] < 1)
        {
                send_to_char("The portal is dead: you cannot use it.\n\r", ch);
                return;
        }

        if (!IS_NPC(ch) && ch->level <= LEVEL_HERO && (ch->level < obj->value[2] || ch->level > obj->value[3]))
        {
                send_to_char("You cannot use that portal.\n\r", ch);
                return;
        }

        if (obj->value[1] > 0)
        {
                for (i = 0; i < 100; i++)
                {
                        room = get_room_index(number_range(obj->value[0], obj->value[1]));
                        /* Nobody can walk to the Sets room to collect a hunt prize. */
                        if (room && room->vnum == ROOM_VNUM_SETS_VOID && IS_NPC(ch)
                        && ((obj->pIndexData->vnum == OBJECT_VNUM_IMMQUEST_PORTAL
                             && ch->pIndexData->vnum == MOB_VNUM_SLOG)
                         || (obj->pIndexData->vnum == OBJECT_VNUM_MOBQUEST_PORTAL && quarry)))
                                room = NULL;
                        /* Slog needs somewhere he can drop the quest piece. */
                        if (room && obj->pIndexData->vnum == OBJECT_VNUM_IMMQUEST_PORTAL
                        &&  IS_SET(room->room_flags, ROOM_NO_DROP))
                                room = NULL;
                        if (room && quarry && (room == ch->in_room
                        || !room_allows_spawn(quarry, room)))
                                room = NULL;
                        if (room)
                                break;
                }
        }
        else
                room = get_room_index(obj->value[0]);

        if (!room)
        {
                send_to_char("You are completely lost.\n\r", ch);
                return;
        }

        if (ch->mount && ((mob_needs_water(ch->mount) && !room_is_water(room))
                          || IS_SET(room->room_flags, ROOM_NO_MOUNT)))
        {
                send_to_char("Your mount cannot go through that portal.\n\r", ch);
                return;
        }

        if (!room_allows_travel(ch, room))
        {
                send_to_char("That room will not let you through.\n\r", ch);
                return;
        }

        if (!guarded_crossing(ch, obj))
                return;

        if (is_affected(ch, gsn_mist_walk))
        {
                act("<87>A glowing mist drifts through the shimmering portal...<0>",
                    ch, NULL, NULL, TO_ROOM);
                act("<87>You drift into the shimmering portal...<0>\n\r",
                    ch, NULL, NULL, TO_CHAR);
        }
        else
        {
                act("<87>$n calmly steps through the shimmering portal...<0>",
                    ch, NULL, NULL, TO_ROOM);
                act("<87>You step into the shimmering portal...<0>\n\r",
                    ch, NULL, NULL, TO_CHAR);
        }

        sound_portal_enter_sfx(ch);

        GMCPSetArrival(ch->desc,
                       ch->in_room->vnum,
                       room->vnum,
                       -1,
                       "portal");

        exploration_move(ch, room, TRIP_PORTAL, -1);

        sound_portal_exit_sfx(ch);

        if (is_affected(ch, gsn_mist_walk))
                act("<87>A glowing mist emerges from the portal.<0>", ch, NULL, NULL, TO_ROOM);
        else
                act("<87>$n emerges from the portal.<0>", ch, NULL, NULL, TO_ROOM);

        do_look(ch, "auto");

        if (ch->mount)
        {
                char_from_room(ch->mount);
                char_to_room(ch->mount, room);
        }

        if (obj->pIndexData->vnum == OBJECT_VNUM_PURGATORY_PORTAL)
                save_char_obj(ch);
}

void do_enter(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                for (obj = ch->in_room->contents; obj; obj = obj->next_content)
                {
                        if (obj->item_type == ITEM_PORTAL && obj->pIndexData->vnum != OBJ_VNUM_NEXUS)
                                break;
                }

                if (!obj)
                {
                        send_to_char("Enter what?\n\r", ch);
                        return;
                }
        }
        else
        {
                if (!(obj = get_obj_here(ch, arg)))
                {
                        send_to_char("You can't find it.\n\r", ch);
                        return;
                }
        }

        if (obj->item_type != ITEM_PORTAL)
        {
                send_to_char("You can't enter that.\n\r", ch);
                return;
        }

        if (obj->pIndexData->vnum == OBJ_VNUM_NEXUS)
        {
                enter_nexus(ch, obj);
                return;
        }

        if (!arg[0] && triton_gate(obj->pIndexData->vnum))
        {
                send_to_char("Name the gate to accept its terms and cross.\n\r", ch);
                return;
        }

        enter_portal(ch, obj, NULL);
}

/* A quest trophy belongs to the creature we just made, even if another
 * creature in the room answers to the same name. */
void do_mpscatter(CHAR_DATA *ch, char *argument)
{
        char mob_arg[MAX_INPUT_LENGTH], trophy_arg[MAX_INPUT_LENGTH];
        MOB_INDEX_DATA *quarry;
        OBJ_INDEX_DATA *prize;
        ROOM_INDEX_DATA *home;
        OBJ_DATA *portal, *trophy;
        CHAR_DATA *carrier;

        if (!ch || ch->deleted || !IS_NPC(ch) || ch->desc || IS_AFFECTED(ch, AFF_CHARM)
        || ch->pIndexData->vnum != MOB_VNUM_SCATTERER || !ch->in_room
        || ch->in_room->vnum != ROOM_VNUM_MOBQUEST)
                return;

        argument = one_argument(argument, mob_arg);
        one_argument(argument, trophy_arg);
        if (!is_number(mob_arg) || !is_number(trophy_arg)
        || !(quarry = get_mob_index(atoi(mob_arg)))
        || !(prize = get_obj_index(atoi(trophy_arg)))
        || !IS_SET(prize->wear_flags, ITEM_TAKE))
        {
                bug("Mpscatter - Bad quarry or trophy for mob %d.", ch->pIndexData->vnum);
                return;
        }

        home = ch->in_room;
        for (portal = home->contents; portal; portal = portal->next_content)
                if (!portal->deleted && portal->item_type == ITEM_PORTAL
                && portal->pIndexData->vnum == OBJECT_VNUM_MOBQUEST_PORTAL)
                        break;
        if (!portal || portal->value[1] <= 0)
                return;

        enter_portal(ch, portal, quarry);
        if (ch->deleted || !ch->in_room || ch->in_room == home
        || !room_allows_spawn(quarry, ch->in_room))
                return;

        carrier = create_mobile(quarry);
        if (!carrier || carrier->deleted)
                return;
        char_to_room(carrier, ch->in_room);
        trophy = create_object(prize, 1, "common", CREATED_NO_RANDOMISER);
        if (!trophy || trophy->deleted)
        {
                extract_char(carrier, TRUE);
                return;
        }
        obj_to_char(trophy, carrier);
}

/* A consumed spell may kill and respawn its user without deleting them. */
static bool consumable_user_alive(CHAR_DATA *ch, int killed)
{
        return !ch->deleted && ch->in_room && ch->position != POS_DEAD
            && (IS_NPC(ch) || ch->pcdata->killed == killed);
}

static void do_eat_activation(CHAR_DATA *ch, char *argument);
void do_eat(CHAR_DATA *ch, char *argument)
{
        MAGIC_ACTIVATION_DATA activation;
        begin_magic_activation(&activation, ch);
        do_eat_activation(ch, argument);
        end_magic_activation(&activation);
}
static void do_eat_activation(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *pouch;
        char arg[MAX_INPUT_LENGTH];
        int killed;
        int slot;

        one_argument(argument, arg);

        /* Imms can scoff their entire inventories.  Why not?  -- Owl 9/3/22 */

        if ((!str_cmp(arg, "all")) && (ch->level > LEVEL_HERO))
        {
                OBJ_DATA *obj_next;

                for (obj = ch->carrying; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;
                        extract_obj(obj);
                }
                act("You eat everything you are carrying.", ch, obj, NULL, TO_CHAR);
                act("$n eats everything $e is carrying.", ch, obj, NULL, TO_ROOM);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (arg[0] == '\0')
        {
                send_to_char("Eat what?\n\r", ch);
                return;
        }

        if (IS_NPC(ch) && !(obj = get_obj_here(ch, arg)))
        {
                send_to_char("You can't find it.\n\r", ch);
                return;
        }

        /* Pouch code follows... */

        pouch = get_eq_char(ch, WEAR_POUCH);

        if (ch->position == POS_FIGHTING && !IS_NPC(ch))
        {
                if (!pouch)
                {
                        send_to_char("You are not wearing a pouch to get a pill from!\n\r", ch);
                        return;
                }
                else
                {
                        /*
                        if (!check_blind(ch))
                                return;
                        */

                        if (!(obj = get_obj_list(ch, arg, pouch->contains)))
                        {
                                send_to_char("You do not have that in your pouch.\n\r", ch);
                                return;
                        }
                }
        }
        else
        {
                if (!(obj = get_obj_carry(ch, arg)) && !IS_NPC(ch))
                {
                        if (!pouch)
                        {
                                send_to_char("You do not have that pill on your person.\n\r", ch);
                                return;
                        }
                        else if (!(obj = get_obj_list(ch, arg, pouch->contains)))
                        {
                                send_to_char("You do not have that pill on you or in your pouch.\n\r", ch);
                                return;
                        }
                }
        }

        if (ch->position == POS_FIGHTING && IS_NPC(ch))
        {
                /* Mobs can only eat pills they are holding during combat -- Owl 1/7/22 */
                if (!(obj = get_eq_char(ch, WEAR_HOLD)))
                {
                        send_to_char("You can only eat pills you are holding during combat!\n\r", ch);
                        return;
                }
        }

        if (!obj)
        {
                send_to_char("You can't find it.\n\r", ch);
                return;
        }

        if (ch->level <= LEVEL_HERO)
        {
                if (obj->item_type != ITEM_FOOD && obj->item_type != ITEM_PILL)
                {
                        send_to_char("That's not edible.\n\r", ch);
                        return;
                }

                if (!IS_NPC(ch) && ch->level < LEVEL_HERO
                    && ch->sub_class != SUB_CLASS_VAMPIRE
                    && ch->pcdata->condition[COND_FULL] > (MAX_FOOD - 5))
                {
                        send_to_char("You are too full to eat more.\n\r", ch);
                        return;
                }
        }

        if (obj->item_type == ITEM_PILL && tournament_action_illegal(ch, TOURNAMENT_OPTION_NOPILL))
        {
                send_to_char("You may not eat pills during this tournament!\n\r", ch);
                return;
        }

        act("You eat $p.", ch, obj, NULL, TO_CHAR);
        act("$n eats $p.", ch, obj, NULL, TO_ROOM);
        killed = IS_NPC(ch) ? 0 : ch->pcdata->killed;

        switch (obj->item_type)
        {
        case ITEM_FOOD:
                if (!IS_NPC(ch))
                {
                        int condition;

                        condition = ch->pcdata->condition[COND_FULL];
                        gain_condition(ch, COND_FULL, obj->value[0]);
                        if (ch->pcdata->condition[COND_FULL] > (MAX_FOOD - 5))
                                send_to_char("You are full.\n\r", ch);
                        else if (condition <= 0 && ch->pcdata->condition[COND_FULL] > 0)
                                send_to_char("You are no longer hungry.\n\r", ch);
                }

                if (obj->value[3] != 0 && !resists_ingested_poison(ch))
                {
                        AFFECT_DATA af;

                        act("$n chokes and gags.", ch, 0, 0, TO_ROOM);
                        send_to_char("You choke and gag.\n\r", ch);

                        af.type = gsn_poison;
                        /* Level sets potency; nutrition adds up to twice the duration. */
                        af.duration =
                            (URANGE(1, obj->level, LEVEL_HERO)
                             * (24 + URANGE(0, obj->value[0], 24)) + 23) / 24;
                        af.location = APPLY_STR;
                        af.modifier = -5;
                        af.bitvector = AFF_POISON;
                        affect_join(ch, &af);
                }
                media_play_consume_sfx_room(ch->in_room, CONSUME_ACT_EAT, ch);
                break;

        case ITEM_PILL:
                if (obj->level > ch->level)
                        act("$p is too high level for you.", ch, obj, NULL, TO_CHAR);
                else
                {
                        for (slot = 1; slot <= 3; slot++)
                        {
                                if (obj->deleted || !consumable_user_alive(ch, killed))
                                        break;
                                obj_cast_spell(obj->value[slot], obj->value[0], ch, ch, NULL);
                        }
                }
                if (consumable_user_alive(ch, killed))
                        media_play_consume_sfx_room(ch->in_room, CONSUME_ACT_PILL, ch);
                break;
        }

        if (consumable_user_alive(ch, killed) && ch->fighting)
                WAIT_STATE(ch, PULSE_VIOLENCE / 2);

        if (!obj->deleted)
                extract_obj(obj);
        if (!consumable_user_alive(ch, killed))
                return;
        /* After eating, notify web clients of inventory and equipment update */
        if (!IS_NPC(ch) && ch->desc)
        {
                extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                extern void webgate_send_char_equipment_for_desc(DESCRIPTOR_DATA * d);
                webgate_send_char_inventory_for_desc(ch->desc);
                webgate_send_char_equipment_for_desc(ch->desc);
        }
        return;
}

static bool can_remove_obj(CHAR_DATA *ch, OBJ_DATA *obj, bool fReplace)
{
        if (!obj)
                return TRUE;

        if (!fReplace)
                return FALSE;

        if (is_floating_disc(obj) || IS_SET(obj->extra_flags, ITEM_NOREMOVE))
        {
                act("You can't remove $p.", ch, obj, NULL, TO_CHAR);
                return FALSE;
        }

        if (IS_SET(obj->extra_flags, ITEM_BODY_PART))
        {
                act("You try in vain to pull your $p from your body, but to no avail.", ch, obj, NULL, TO_CHAR);
                return FALSE;
        }

        return TRUE;
}

bool remove_obj(CHAR_DATA *ch, int iWear, bool fReplace)
{
        OBJ_DATA *obj = get_eq_char(ch, iWear);

        if (!can_remove_obj(ch, obj, fReplace))
                return FALSE;
        if (!obj)
                return TRUE;

        unequip_char(ch, obj);
        act("$n stops using $p.", ch, obj, NULL, TO_ROOM);
        act("You stop using $p.", ch, obj, NULL, TO_CHAR);
        return TRUE;
}

typedef struct wield_preview_data
{
        OBJ_DATA *removed[3];
        int removed_count;
        int remove_slots[3];
        int remove_count;
} WIELD_PREVIEW_DATA;

static OBJ_DATA *wield_preview_eq(CHAR_DATA *ch, int iWear,
                                  WIELD_PREVIEW_DATA *preview)
{
        OBJ_DATA *obj = get_eq_char(ch, iWear);
        int i;

        for (i = 0; i < preview->removed_count; i++)
        {
                if (preview->removed[i] == obj)
                        return NULL;
        }

        return obj;
}

static bool wield_preview_remove(CHAR_DATA *ch, int iWear, bool fReplace,
                                 WIELD_PREVIEW_DATA *preview)
{
        OBJ_DATA *obj = wield_preview_eq(ch, iWear, preview);

        if (!can_remove_obj(ch, obj, fReplace))
                return FALSE;
        if (!obj)
                return TRUE;

        preview->remove_slots[preview->remove_count++] = iWear;
        preview->removed_count = preview_wield_removal(
            ch, obj, preview->removed, preview->removed_count);
        return TRUE;
}

/*
 * Reject an impossible replacement before disturbing existing equipment.
 * Eligibility uses the strength left after removals, including their normal
 * automatic drops, but not the incoming weapon or any set bonus it adds.
 */
static void wield_melee_weapon(CHAR_DATA *ch, OBJ_DATA *obj, bool fReplace,
                               bool dual_wield)
{
        WIELD_PREVIEW_DATA preview = { { NULL }, 0, { 0 }, 0 };
        OBJ_DATA *other_weapon = NULL;
        int iWear = WEAR_WIELD;
        int weight;
        int i;

        if (dual_wield)
        {
                if (wield_preview_eq(ch, WEAR_WIELD, &preview) &&
                    ((wield_preview_eq(ch, WEAR_DUAL, &preview) &&
                      !wield_preview_remove(ch, WEAR_DUAL, fReplace, &preview)) ||
                     !wield_preview_remove(ch, WEAR_SHIELD, fReplace, &preview)) &&
                    !wield_preview_remove(ch, WEAR_WIELD, fReplace, &preview))
                        return;

                if (!wield_preview_eq(ch, WEAR_WIELD, &preview))
                {
                        other_weapon = wield_preview_eq(ch, WEAR_DUAL, &preview);
                }
                else if (!wield_preview_eq(ch, WEAR_DUAL, &preview))
                {
                        iWear = WEAR_DUAL;
                        other_weapon = wield_preview_eq(ch, WEAR_WIELD, &preview);
                }
                else
                {
                        bug("Wear_obj: no free weapon slot.", 0);
                        send_to_char("You already wield two weapons.\n\r", ch);
                        return;
                }
        }
        else if (!wield_preview_remove(ch, WEAR_WIELD, fReplace, &preview))
        {
                return;
        }

        weight = other_weapon ? get_obj_weight(other_weapon) : 0;
        if (weight + get_obj_weight(obj) > get_wield_limit_after_removals(
                ch, preview.removed, preview.removed_count))
        {
                send_to_char("It is too heavy for you to wield.\n\r", ch);
                return;
        }

        if (!check_equip_alignment(ch, obj))
                return;

        for (i = 0; i < preview.remove_count; i++)
        {
                if (!remove_obj(ch, preview.remove_slots[i], fReplace))
                        return;
        }

        if (iWear == WEAR_DUAL)
        {
                act("You dual wield $p.", ch, obj, NULL, TO_CHAR);
                act("$n dual wields $p.", ch, obj, NULL, TO_ROOM);
        }
        else
        {
                act("You wield $p.", ch, obj, NULL, TO_CHAR);
                act("$n wields $p.", ch, obj, NULL, TO_ROOM);
        }
        equip_char(ch, obj, iWear);
}

/*
 * Wear one object.
 * Optional replacement of existing objects.
 * Big repetitive code, ick.
 *
 * Learn C they said.  Write beautiful code they said.  Run a MUD they said.
 */
static void wear_obj_internal(CHAR_DATA *ch, OBJ_DATA *obj, bool fReplace,
                              bool hold_wand_or_staff)
{
        char buf[MAX_STRING_LENGTH];
        int eff_class;

        eff_class = ch->class;
        if (ch->sub_class)
                eff_class = MAX_CLASS - 1 + ch->sub_class;

        if (ch->level < obj->level)
        {
                sprintf(buf, "You must be at least level %d to use this object.\n\r",
                        obj->level);
                send_to_char(buf, ch);
                act("$n tries to use $p, but is too inexperienced.",
                    ch, obj, NULL, TO_ROOM);
                return;
        }

        if (!IS_NPC(ch))
        {
                if ((ch->class == CLASS_MAGE && IS_OBJ_STAT(obj, ITEM_ANTI_MAGE)) || (ch->class == CLASS_CLERIC && IS_OBJ_STAT(obj, ITEM_ANTI_CLERIC)) || (ch->class == CLASS_THIEF && IS_OBJ_STAT(obj, ITEM_ANTI_THIEF)) || (ch->class == CLASS_WARRIOR && IS_OBJ_STAT(obj, ITEM_ANTI_WARRIOR)) || (ch->class == CLASS_PSIONICIST && IS_OBJ_STAT(obj, ITEM_ANTI_PSIONIC)) || (ch->class == CLASS_BRAWLER && IS_OBJ_STAT(obj, ITEM_ANTI_BRAWLER)) || (ch->class == CLASS_RANGER && IS_OBJ_STAT(obj, ITEM_ANTI_RANGER)) || (ch->class == CLASS_SMITHY && IS_OBJ_STAT(obj, ITEM_ANTI_SMITHY)) || (ch->class == CLASS_SHAPE_SHIFTER && IS_OBJ_STAT(obj, ITEM_ANTI_SHAPE_SHIFTER)))
                {
                        act("Your class cannot use $p.", ch, obj, NULL, TO_CHAR);
                        act("$n tries to use $p, but $s class cannot use it.", ch, obj, NULL, TO_ROOM);
                        return;
                }
        }

        if (!is_obj_owner(obj, ch))
        {
                sprintf(buf, "You can't wear %s: it belongs to %s.\n\r",
                        obj->short_descr,
                        capitalize_initial(get_obj_owner(obj)));
                send_to_char(buf, ch);
                return;
        }

        if (hold_wand_or_staff
        &&  (obj->item_type == ITEM_WAND || obj->item_type == ITEM_STAFF))
        {
                if (!pet_can_wear(ch, BIT_HOLD) || (ch->form && !form_wear_table[ch->form].can_wear[BIT_HOLD]))
                {
                        send_to_char("You cannot hold that in your current form.\n\r", ch);
                        return;
                }
                if (!remove_obj(ch, WEAR_HOLD, fReplace))
                        return;
                act("You hold $p in your hands.", ch, obj, NULL, TO_CHAR);
                act("$n holds $p in $s hands.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_HOLD);
                return;
        }

        if (obj->item_type == ITEM_LIGHT)
        {
                if (CAN_WEAR(eff_class, ch->form, obj, ITEM_TAKE, BIT_LIGHT))
                {
                        if (!remove_obj(ch, WEAR_LIGHT, fReplace))
                                return;
                        act("You light $p and hold it.", ch, obj, NULL, TO_CHAR);
                        act("$n lights $p and holds it.", ch, obj, NULL, TO_ROOM);
                        equip_char(ch, obj, WEAR_LIGHT);
                        return;
                }
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_FINGER, BIT_WEAR_FINGER))
        {
                if (get_eq_char(ch, WEAR_FINGER_L) && get_eq_char(ch, WEAR_FINGER_R) && !remove_obj(ch, WEAR_FINGER_L, fReplace) && !remove_obj(ch, WEAR_FINGER_R, fReplace))
                        return;

                if (!get_eq_char(ch, WEAR_FINGER_L))
                {
                        act("You wear $p on your left finger.", ch, obj, NULL, TO_CHAR);
                        act("$n wears $p on $s left finger.", ch, obj, NULL, TO_ROOM);
                        equip_char(ch, obj, WEAR_FINGER_L);
                        return;
                }

                if (!get_eq_char(ch, WEAR_FINGER_R))
                {
                        act("You wear $p on your right finger.", ch, obj, NULL, TO_CHAR);
                        act("$n wears $p on $s right finger.", ch, obj, NULL, TO_ROOM);
                        equip_char(ch, obj, WEAR_FINGER_R);
                        return;
                }

                bug("Wear_obj: no free finger.", 0);
                send_to_char("You already wear two rings.\n\r", ch);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_NECK, BIT_WEAR_NECK))
        {
                if (get_eq_char(ch, WEAR_NECK_1) && get_eq_char(ch, WEAR_NECK_2) && !remove_obj(ch, WEAR_NECK_1, fReplace) && !remove_obj(ch, WEAR_NECK_2, fReplace))
                        return;

                if (!get_eq_char(ch, WEAR_NECK_1))
                {
                        act("You wear $p around your neck.", ch, obj, NULL, TO_CHAR);
                        act("$n wears $p around $s neck.", ch, obj, NULL, TO_ROOM);
                        equip_char(ch, obj, WEAR_NECK_1);
                        return;
                }

                if (!get_eq_char(ch, WEAR_NECK_2))
                {
                        act("You wear $p around your neck.", ch, obj, NULL, TO_CHAR);
                        act("$n wears $p around $s neck.", ch, obj, NULL, TO_ROOM);
                        equip_char(ch, obj, WEAR_NECK_2);
                        return;
                }

                bug("Wear_obj: no free neck.", 0);
                send_to_char("You already wear two neck items.\n\r", ch);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_BODY, BIT_WEAR_BODY))
        {
                if (!remove_obj(ch, WEAR_BODY, fReplace))
                        return;
                act("You wear $p on your body.", ch, obj, NULL, TO_CHAR);
                act("$n wears $p on $s body.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_BODY);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_HEAD, BIT_WEAR_HEAD))
        {
                if (!remove_obj(ch, WEAR_HEAD, fReplace))
                        return;
                act("You wear $p on your head.", ch, obj, NULL, TO_CHAR);
                act("$n wears $p on $s head.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_HEAD);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_LEGS, BIT_WEAR_LEGS))
        {
                if (!remove_obj(ch, WEAR_LEGS, fReplace))
                        return;
                act("You wear $p on your legs.", ch, obj, NULL, TO_CHAR);
                act("$n wears $p on $s legs.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_LEGS);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_FEET, BIT_WEAR_FEET))
        {
                if (!remove_obj(ch, WEAR_FEET, fReplace))
                        return;
                act("You wear $p on your feet.", ch, obj, NULL, TO_CHAR);
                act("$n wears $p on $s feet.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_FEET);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_HANDS, BIT_WEAR_HANDS))
        {
                if (!remove_obj(ch, WEAR_HANDS, fReplace))
                        return;
                act("You wear $p on your hands.", ch, obj, NULL, TO_CHAR);
                act("$n wears $p on $s hands.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_HANDS);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_ARMS, BIT_WEAR_ARMS))
        {
                if (!remove_obj(ch, WEAR_ARMS, fReplace))
                        return;
                act("You wear $p on your arms.", ch, obj, NULL, TO_CHAR);
                act("$n wears $p on $s arms.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_ARMS);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_ABOUT, BIT_WEAR_ABOUT))
        {
                if (!remove_obj(ch, WEAR_ABOUT, fReplace))
                        return;
                act("You wear $p about your body.", ch, obj, NULL, TO_CHAR);
                act("$n wears $p about $s body.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_ABOUT);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_WAIST, BIT_WEAR_WAIST))
        {
                if (!remove_obj(ch, WEAR_WAIST, fReplace))
                        return;
                act("You wear $p about your waist.", ch, obj, NULL, TO_CHAR);
                act("$n wears $p about $s waist.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_WAIST);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_POUCH, BIT_WEAR_POUCH))
        {
                if (!remove_obj(ch, WEAR_POUCH, fReplace))
                        return;
                act("You secure $p onto your belt.", ch, obj, NULL, TO_CHAR);
                act("$n secures $p onto $s belt.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_POUCH);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_WRIST, BIT_WEAR_WRIST))
        {
                if (get_eq_char(ch, WEAR_WRIST_L) && get_eq_char(ch, WEAR_WRIST_R) && !remove_obj(ch, WEAR_WRIST_L, fReplace) && !remove_obj(ch, WEAR_WRIST_R, fReplace))
                        return;

                if (!get_eq_char(ch, WEAR_WRIST_L))
                {
                        act("You wear $p around your left wrist.", ch, obj, NULL, TO_CHAR);
                        act("$n wears $p around $s left wrist.", ch, obj, NULL, TO_ROOM);
                        equip_char(ch, obj, WEAR_WRIST_L);
                        return;
                }

                if (!get_eq_char(ch, WEAR_WRIST_R))
                {
                        act("You wear $p around your right wrist.", ch, obj, NULL, TO_CHAR);
                        act("$n wears $p around $s right wrist.", ch, obj, NULL, TO_ROOM);
                        equip_char(ch, obj, WEAR_WRIST_R);
                        return;
                }

                bug("Wear_obj: no free wrist.", 0);
                send_to_char("You already wear two wrist items.\n\r", ch);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WEAR_SHIELD, BIT_WEAR_SHIELD))
        {
                if (!remove_obj(ch, WEAR_DUAL, fReplace))
                        return;
                if (!remove_obj(ch, WEAR_SHIELD, fReplace))
                        return;
                act("$n wears $p as a shield.", ch, obj, NULL, TO_ROOM);
                act("You wear $p as a shield.", ch, obj, NULL, TO_CHAR);
                equip_char(ch, obj, WEAR_SHIELD);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_WIELD, BIT_WIELD))
        {
                if (obj->item_type != ITEM_WEAPON)
                {
                        send_to_char("You cannot use that as a weapon.\n\r", ch);
                        return;
                }

                if (IS_NPC(ch) || (!IS_NPC(ch) && CAN_DO(ch, gsn_dual)))
                {
                        /*
                         * If you think this looks ugly now, just imagine how
                         * I felt trying to write it!  --- Thelonius (Monk)
                         * Now, it will attempt to wear in 1 if open, then 2 if
                         * open, else replace 2, else replace 1.
                         */

                        if (IS_SET(obj->extra_flags, ITEM_POISONED) && !can_use_poison_weapon(ch))
                        {
                                send_to_char("That's an evil weapon, you can't wield that!\n\r", ch);
                                return;
                        }

                        if (IS_SET(obj->extra_flags, ITEM_BOW) || IS_SET(obj->extra_flags, ITEM_LANCE))
                        {
                                if (IS_SET(obj->extra_flags, ITEM_BOW) && !(ch->class == CLASS_RANGER))
                                {
                                        send_to_char("You cannot use bows.\n\r", ch);
                                        return;
                                }

                                if (IS_SET(obj->extra_flags, ITEM_LANCE) && ch->sub_class != SUB_CLASS_KNIGHT)
                                {
                                        send_to_char("You cannot use lances.\n\r", ch);
                                        return;
                                }

                                if (get_eq_char(ch, WEAR_RANGED_WEAPON))
                                {
                                        if (!remove_obj(ch, WEAR_RANGED_WEAPON, fReplace))
                                                return;
                                }

                                act("You ready $p.", ch, obj, NULL, TO_CHAR);
                                act("$n readies $p.", ch, obj, NULL, TO_ROOM);
                                equip_char(ch, obj, WEAR_RANGED_WEAPON);
                                return;
                        }

                        wield_melee_weapon(ch, obj, fReplace, TRUE);
                        return;
                }
                else /* can only wield one weapon */
                {
                        if ((IS_SET(obj->extra_flags, ITEM_BOW)) || (IS_SET(obj->extra_flags, ITEM_LANCE)))
                        {
                                if (IS_SET(obj->extra_flags, ITEM_BOW) && !(ch->class == CLASS_RANGER))
                                {
                                        send_to_char("You cannot use bows.\n\r", ch);
                                        return;
                                }

                                if (IS_SET(obj->extra_flags, ITEM_LANCE) && ch->sub_class != SUB_CLASS_KNIGHT)
                                {
                                        send_to_char("You cannot use lances.\n\r", ch);
                                        return;
                                }

                                if (get_eq_char(ch, WEAR_RANGED_WEAPON))
                                {
                                        if (!remove_obj(ch, WEAR_RANGED_WEAPON, fReplace))
                                                return;
                                }

                                act("You ready $p.", ch, obj, NULL, TO_CHAR);
                                act("$n readies $p.", ch, obj, NULL, TO_ROOM);
                                equip_char(ch, obj, WEAR_RANGED_WEAPON);
                                return;
                        }

                        if (!can_remove_obj(ch, get_eq_char(ch, WEAR_WIELD), fReplace))
                                return;

                        if (IS_SET(obj->extra_flags, ITEM_POISONED) && (!can_use_poison_weapon(ch)))
                        {
                                send_to_char("That's an evil weapon, you can't wield that!\n\r", ch);
                                return;
                        }

                        wield_melee_weapon(ch, obj, fReplace, FALSE);
                        return;
                }
        }

        if (((obj->item_type == ITEM_WAND || obj->item_type == ITEM_STAFF || obj->item_type == ITEM_PIPE)
             && pet_can_wear(ch, BIT_HOLD)
             && (!ch->form || form_wear_table[ch->form].can_wear[BIT_HOLD]))
        || CAN_WEAR(eff_class, ch->form, obj, ITEM_HOLD, BIT_HOLD))
        {
                if (!remove_obj(ch, WEAR_HOLD, fReplace))
                        return;
                act("You hold $p in your hands.", ch, obj, NULL, TO_CHAR);
                act("$n holds $p in $s hands.", ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_HOLD);
                return;
        }

        if (CAN_WEAR(eff_class, ch->form, obj, ITEM_FLOAT, BIT_FLOAT))
        {
                if (!remove_obj(ch, WEAR_FLOAT, fReplace))
                        return;
                act("You release $p and it starts orbiting your head.",
                    ch, obj, NULL, TO_CHAR);
                act("$n releases $p, which slowly orbits $s head.",
                    ch, obj, NULL, TO_ROOM);
                equip_char(ch, obj, WEAR_FLOAT);
                return;
        }

        if ((obj->item_type != ITEM_WAND && obj->item_type != ITEM_STAFF && obj->item_type != ITEM_PIPE) && !wear_table[eff_class].can_wear[obj->item_type])
        {
                if (ch->sub_class)
                        send_to_char("Your sub class cannot use that type of item.\n\r", ch);
                else
                        send_to_char("Your class cannot use that type of item.\n\r", ch);
                return;
        }

        /* deny message for form restrictions or class on location */
        {
                int i, j;
                for (i = 1, j = 1; i <= ITEM_BIT_COUNT; i++, j *= 2)
                {
                        if (IS_SET(obj->wear_flags, j))
                        {
                                if (!IS_NPC(ch) && !IS_IMMORTAL(ch))
                                {
                                        if (!loc_wear_table[eff_class].can_wear[i])
                                        {
                                                send_to_char("Your profession prohibits wearing anything in that location.\n\r", ch);
                                                return;
                                        }

                                        if (!form_wear_table[ch->form].can_wear[i])
                                        {
                                                send_to_char("You cannot wear that in your current form.\n\r", ch);
                                                return;
                                        }
                                }
                        }
                }
        }

        if (fReplace)
                send_to_char("You can't wear, wield, or hold that.\n\r", ch);
}

void wear_obj(CHAR_DATA *ch, OBJ_DATA *obj, bool fReplace)
{
        wear_obj_internal(ch, obj, fReplace, FALSE);
}

static void wear_command(CHAR_DATA *ch, char *argument, bool hold_wand_or_staff)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Wear, wield, or hold what?\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (!str_cmp(arg, "all"))
        {
                OBJ_DATA **items;
                size_t count = 0;
                size_t i = 0;

                if (ch->fighting)
                {
                        send_to_char("Not while fighting.\n\r", ch);
                        return;
                }

                /* Equipping an item can drop other gear and relink the list. */
                for (obj = ch->carrying; obj; obj = obj->next_content)
                        count++;

                items = count ? calloc(count, sizeof(*items)) : NULL;
                if (count && !items)
                {
                        send_to_char("You can't sort through your gear right now.\n\r", ch);
                        return;
                }

                for (obj = ch->carrying; obj; obj = obj->next_content)
                        items[i++] = obj;

                for (i = 0; i < count; i++)
                {
                        obj = items[i];
                        if (!obj->deleted && obj->carried_by == ch
                        &&  obj->wear_loc == WEAR_NONE && can_see_obj(ch, obj))
                                wear_obj(ch, obj, FALSE);
                }
                free(items);
                /* After wear all, notify web clients of inventory and equipment update */
                if (!IS_NPC(ch) && ch->desc)
                {
                        extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                        extern void webgate_send_char_equipment_for_desc(DESCRIPTOR_DATA * d);
                        webgate_send_char_inventory_for_desc(ch->desc);
                        webgate_send_char_equipment_for_desc(ch->desc);
                }

                return;
        }
        else
        {
                if (!(obj = get_obj_carry(ch, arg)))
                {
                        send_to_char("You do not have that item.\n\r", ch);
                        return;
                }

                if (ch->fighting && !(obj->item_type == ITEM_WEAPON))
                {
                        send_to_char("Not while fighting.\n\r", ch);
                        return;
                }

                wear_obj_internal(ch, obj, TRUE, hold_wand_or_staff);
        }

        /* Notify web clients of inventory and equipment update */
        if (!IS_NPC(ch) && ch->desc)
        {
                extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                extern void webgate_send_char_equipment_for_desc(DESCRIPTOR_DATA * d);
                webgate_send_char_inventory_for_desc(ch->desc);
                webgate_send_char_equipment_for_desc(ch->desc);
        }

        return;
}

void do_wear(CHAR_DATA *ch, char *argument)
{
        wear_command(ch, argument, FALSE);
}

void do_hold(CHAR_DATA *ch, char *argument)
{
        wear_command(ch, argument, TRUE);
}

void do_remove(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Remove what?\n\r", ch);
                return;
        }

        /* No removing in combat - Shade Sept 99 */
        if (ch->fighting)
        {
                send_to_char("You're a bit busy for that!\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (!str_cmp(arg, "all"))
        {
                int slots[MAX_WEAR];
                int count = 0;
                int i;

                /* Unequipping stat gear can drop a weapon from this list. */
                for (obj = ch->carrying; obj; obj = obj->next_content)
                {
                        if (!obj->deleted && obj->wear_loc >= 0
                            && obj->wear_loc < MAX_WEAR && count < MAX_WEAR)
                                slots[count++] = obj->wear_loc;
                }

                for (i = 0; i < count; i++)
                        remove_obj(ch, slots[i], TRUE);

                /* After remove all, notify web clients of inventory and equipment update */
                if (!IS_NPC(ch) && ch->desc)
                {
                        extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                        extern void webgate_send_char_equipment_for_desc(DESCRIPTOR_DATA * d);
                        webgate_send_char_inventory_for_desc(ch->desc);
                        webgate_send_char_equipment_for_desc(ch->desc);
                }

                return;
        }
        else
        {
                if (!(obj = get_obj_wear(ch, arg)))
                {
                        send_to_char("You do not have that item.\n\r", ch);
                        return;
                }
        }

        remove_obj(ch, obj->wear_loc, TRUE);

        /* Notify web clients of inventory and equipment update */
        if (!IS_NPC(ch) && ch->desc)
        {
                extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                extern void webgate_send_char_equipment_for_desc(DESCRIPTOR_DATA * d);
                webgate_send_char_inventory_for_desc(ch->desc);
                webgate_send_char_equipment_for_desc(ch->desc);
        }
}

/*
 * clan stuff - Brutus
 */

void do_leav(CHAR_DATA *ch, char *argument)
{
        send_to_char("You must type the full command to leave the clan.\n\r", ch);
        return;
}

void do_leave(CHAR_DATA *ch, char *argument)
{
        char buf[MAX_STRING_LENGTH];

        if (IS_NPC(ch))
                return;

        if (!ch->clan)
        {
                send_to_char("You must join a clan in order to leave.\n\r", ch);
                return;
        }

        if (ch->fighting)
        {
                send_to_char("You may not leave your clan while fighting.\n\r", ch);
                return;
        }

        if (ch->pcdata->confirm_leave)
        {
                if (argument[0] != '\0')
                {
                        send_to_char("Leave status removed.\n\r", ch);
                        ch->pcdata->confirm_leave = FALSE;
                        return;
                }
                else
                {
                        send_to_char("You are no longer a clan member!\n\r", ch);

                        sprintf(buf, "%s is no longer a member of clan %s.\n\r",
                                ch->name, clan_table[ch->clan].who_name);
                        do_info(ch, buf);

                        player_leaves_clan(ch);
                        return;
                }
        }

        if (argument[0] != '\0')
        {
                send_to_char("Just type leave. No argument.\n\r", ch);
                return;
        }

        send_paragraph_to_char("{RWarning!{x  You are about to leave your clan!  Once you leave "
                               "you will not be able to rejoin a clan unless an Immortal removes "
                               "your 'deserter' status.  You will not automatically become RONIN "
                               "if you leave your clan either: an Immortal must set your "
                               "ronin status.\n\r\n\rType LEAVE again to confirm this command.  "
                               "Type LEAVE with an argument to cancel leave status and reapply "
                               "this warning message.\n\r",
                               ch, 0);

        ch->pcdata->confirm_leave = TRUE;
}

void do_bounty(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];
        int amnt;

        const int max_bounty = 1000000;

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (IS_NPC(ch))
                return;

        if (!(victim = get_char_world(ch, arg1)))
        {
                send_to_char("Put a bounty on whose head?\n\r", ch);
                return;
        }

        if (ch == victim)
        {
                send_to_char("Your bravery is noted, but your stupidity far exceeds it.\n\r", ch);
                return;
        }

        if (!parse_bank_amount(arg2, &amnt))
        {
                send_to_char("What amount of coin for the reward was that?\n\r", ch);
                return;
        }

        if (IS_NPC(victim))
        {
                send_to_char("Rewards may only be offered for the death of Players.\n\r", ch);
                return;
        }

        if (!ch->clan)
        {
                send_to_char("You must join a clan in order to offer bounties.\n\r", ch);
                return;
        }

        if (!victim->clan)
        {
                send_to_char("You can only offer bounties on other clan members.\n\r", ch);
                return;
        }

        if (ch->clan == victim->clan)
        {
                send_to_char("Traitors are reviled, why offer a reward for the scalp of your own brethren?\n\r", ch);
                return;
        }

        /*
        if (victim->pcdata->bounty > 0)
        {
                sprintf(buf, "There is already a bounty on %s's head.\n\r", victim->name);
                send_to_char(buf, ch);
                return;
        }
         */

        if (victim->level < 20)
        {
                send_to_char("You must wait until they are at least level 20.\n\r", ch);
                return;
        }

        if (victim->level > LEVEL_HERO)
        {
                send_to_char("Yeah right.\n\r", ch);
                return;
        }

        if (amnt < 100000)
        {
                send_to_char("Bounty-hunting is a highly-paid profession; murder comes at a higher price than that...\n\r", ch);
                return;
        }

        if (total_coins_char(ch) < amnt)
        {
                send_to_char("You do not have enough money for the reward you are trying to post.\n\r", ch);
                return;
        }

        if ((int64_t)victim->pcdata->bounty + amnt > max_bounty)
        {
                send_to_char("You can't add that many more coins to the reward, sorry.\n\r", ch);
                return;
        }

        if (!coins_from_char(amnt, ch))
                return;

        if (victim->pcdata->bounty)
        {
                sprintf(buf, "You increase the reward for %s's murder!\n\r", victim->name);
                send_to_char(buf, ch);
                sprintf(buf, "The reward for %s's murder has been increased by %d platinum coins!",
                        victim->name, amnt / 1000);
                do_info(ch, buf);
        }
        else
        {
                sprintf(buf, "You offer a reward for %s's scalp!\n\r", victim->name);
                send_to_char(buf, ch);
                sprintf(buf, "A reward of %d platinum coins has been posted for the MURDER of %s!\n\r",
                        amnt / 1000, victim->name);
                do_info(ch, buf);
        }

        victim->pcdata->bounty += amnt;
        SET_BIT(victim->status, PLR_HUNTED);
        update_wanted_table(victim);
        save_char_obj(victim);
}

void do_guild(CHAR_DATA *ch, char *argument)
{
        /*
         *  Tidied and extended by Gezhp 2000
         */

        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];

        CHAR_DATA *victim;
        int clan;

        if (IS_NPC(ch))
                return;

        if (!IS_SET(ch->act, PLR_LEADER) && ch->level <= LEVEL_HERO)
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (arg1[0] == '\0')
        {
                send_to_char("Syntax: guild <character> [clan|remove]\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg1)))
        {
                send_to_char("That player is not in this room.\n\r", ch);
                return;
        }

        if (IS_NPC(victim))
                return;

        /*
         *  Add to clan
         */

        if (str_cmp(arg2, "none") && str_cmp(arg2, "remove"))
        {
                if (ch != victim && ch->clan && victim->clan == ch->clan && ch->level <= LEVEL_HERO)
                {
                        send_to_char("They are already a member of your clan!\n\r", ch);
                        return;
                }

                if (victim->level > 40 && ch->level < L_JUN)
                {
                        send_to_char("That person is too high level to be clanned.\n\r", ch);
                        return;
                }

                if (victim->level < 20)
                {
                        send_to_char("You cannot guild people below level 20.\n\r", ch);
                        return;
                }

                if (victim->clan && victim->clan != ch->clan && ch->level <= LEVEL_HERO)
                {
                        send_to_char("You cannot guild a member of another clan.\n\r", ch);
                        return;
                }

                if (arg2[0] == '\0' && ch->clan)
                        clan = ch->clan;
                else
                {
                        if ((clan = clan_lookup(arg2)) == -1)
                        {
                                send_to_char("No such clan exists.\n\r", ch);
                                return;
                        }
                        if (clan != ch->clan && ch->level <= LEVEL_HERO)
                        {
                                send_to_char("You must add people to YOUR clan!\n\r", ch);
                                return;
                        }
                }

                if (IS_SET(victim->status, PLR_LEFT_CLAN) && ch->level <= LEVEL_HERO)
                {
                        sprintf(buf, "%s is a clan deserter and may not be guilded by a mortal!\n\r",
                                victim->name);
                        send_to_char(buf, ch);
                        return;
                }

                if (clan_table[clan].independent)
                {
                        if (ch != victim)
                        {
                                sprintf(buf, "They are now a %s.\n\r", clan_table[clan].name);
                                send_to_char(buf, ch);
                        }
                        sprintf(buf, "You are now a %s.\n\r", clan_table[clan].name);
                        send_to_char(buf, victim);
                }
                else
                {
                        if (ch != victim)
                        {
                                sprintf(buf, "They are now a member of clan %s.\n\r",
                                        capitalize_initial(clan_table[clan].who_name));
                                send_to_char(buf, ch);
                        }

                        sprintf(buf, "%s is now a member of clan %s.\n\r",
                                victim->name,
                                capitalize_initial(clan_table[clan].who_name));
                        do_info(victim, buf);

                        sprintf(buf, "You are now a member of clan %s.\n\r",
                                capitalize_initial(clan_table[clan].who_name));
                        send_to_char(buf, victim);

                        if (IS_SET(victim->status, PLR_RONIN))
                        {
                                REMOVE_BIT(victim->status, PLR_RONIN);
                                send_to_char("You are no longer considered RONIN.\n\r", victim);
                                if (ch != victim)
                                        send_to_char("They are no longer considered RONIN.\n\r", ch);
                        }
                }

                if (victim->clan != clan)
                        victim->pcdata->confirm_leave = FALSE;
                victim->clan = clan;
                victim->clan_level = 0;
                REMOVE_BIT(victim->act, PLR_LEADER);
                REMOVE_BIT(victim->act, PLR_GUIDE);
                victim->pcdata->recall_points[CLAN_RECALL] = clan_table[clan].hall;
                destroy_clan_items(victim);
                update_wanted_table(victim);

                return;
        }

        /*
         *  Remove from clan
         */
        else
        {
                if (!victim->clan)
                {
                        send_to_char("That player is not in a clan.\n\r", ch);
                        return;
                }

                if (ch == victim && ch->level <= LEVEL_HERO)
                {
                        send_to_char("You must LEAVE your clan.\n\r", ch);
                        return;
                }

                if (ch->clan != victim->clan && ch->level <= LEVEL_HERO)
                {
                        send_to_char("You may only remove members of your own clan.\n\r", ch);
                        return;
                }

                if (IS_SET(victim->act, PLR_LEADER) && ch->level <= LEVEL_HERO)
                {
                        send_to_char("You may not remove other leaders.\n\r", ch);
                        return;
                }

                sprintf(buf, "You are no longer a member of clan %s.\n\r",
                        clan_table[victim->clan].who_name);
                send_to_char(buf, victim);

                if (victim != ch)
                        send_to_char("They are now clanless.\n\r", ch);

                sprintf(buf, "%s is no longer a member of clan %s.\n\r",
                        victim->name, clan_table[victim->clan].who_name);
                do_info(victim, buf);

                player_leaves_clan(victim);
                return;
        }
}

void do_sacrifice(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        int level_dif;
        bool earns_coin;

        one_argument(argument, arg);

        if (IS_NPC(ch))
                return;

        if (!ch->in_room)
        {
                send_to_char("Your coin reward cannot be delivered right now.\n\r", ch);
                return;
        }

        if (arg[0] == '\0' || !str_cmp(arg, ch->name))
        {
                send_to_char("God appreciates your offer and may accept it later.\n\r", ch);
                act("$n offers $mself to God, who graciously declines.",
                    ch, NULL, NULL, TO_ROOM);
                return;
        }

        obj = get_obj_list(ch, arg, ch->in_room->contents);

        if (!obj)
        {
                send_to_char("You can't find it.\n\r", ch);
                return;
        }

        if ((!IS_SET(obj->wear_flags, ITEM_TAKE) && obj->item_type != ITEM_CORPSE_NPC && obj->item_type != ITEM_REMAINS) || obj->item_type == ITEM_CLAN_OBJECT || obj->item_type == ITEM_PORTAL || obj->item_type == ITEM_FOUNTAIN || obj->item_type == ITEM_ANVIL || obj->item_type == ITEM_CORPSE_PC || !is_obj_owner(obj, ch))
        {
                send_to_char("You can't sacrifice that.\n\r", ch);
                return;
        }

        earns_coin = obj->item_type == ITEM_CORPSE_NPC
            && !(IS_SET(ch->in_room->room_flags, ROOM_SAFE)
                 || IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE));
        level_dif = earns_coin ? obj->level - ch->level : 0;
        if (earns_coin
        && !reward_coins(ch, 0, level_dif > 5 ? 1 : 0,
                         level_dif <= 5 && level_dif > -6 ? 1 : 0,
                         level_dif <= -6 ? 1 : 0))
                return;

        act("$n sacrifices $p to $s god.", ch, obj, NULL, TO_ROOM);
        act("You sacrifice $p to $D.", ch, obj, NULL, TO_CHAR);

        if (earns_coin)
        {
                if (level_dif > 5)
                {
                        send_to_char("Your god gives you one gold coin for your sacrifice.\n\r", ch);
                }
                else if (level_dif > -6)
                {
                        send_to_char("Your god gives you one silver coin for your sacrifice.\n\r", ch);
                }
                else
                {
                        send_to_char("Your god gives you one copper coin for your sacrifice.\n\r", ch);
                }

                if (ch->pcdata->deity_patron > -1)
                {
                        if (level_dif < -9)
                        {
                                SET_DEITY_PERSONALITY_TIMER(ch, DEITY_PERSONALITY_JUDGEMENTAL, 1);
                                SET_DEITY_PERSONALITY_TIMER(ch, DEITY_PERSONALITY_PROUD, 1);
                        }
                        else if (level_dif > 5)
                        {
                                SET_DEITY_PERSONALITY_TIMER(ch, DEITY_PERSONALITY_JUDGEMENTAL, -3);
                                SET_DEITY_PERSONALITY_TIMER(ch, DEITY_PERSONALITY_PROUD, -3);
                        }
                        else
                                SET_DEITY_PERSONALITY_TIMER(ch, DEITY_PERSONALITY_JUDGEMENTAL, -1);

                        SET_DEITY_TYPE_TIMER(ch, DEITY_TYPE_DEATH, -2);
                }
        }

        extract_obj(obj);
}

static void do_smear_activation(CHAR_DATA *ch, char *argument);
void do_smear(CHAR_DATA *ch, char *argument)
{
        MAGIC_ACTIVATION_DATA activation;
        begin_magic_activation(&activation, ch);
        do_smear_activation(ch, argument);
        end_magic_activation(&activation);
}
static void do_smear_activation(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *pouch;
        char arg[MAX_INPUT_LENGTH];

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Smear what?\n\r", ch);
                return;
        }

        /* Pouch code follows... */

        pouch = get_eq_char(ch, WEAR_POUCH);

        if (ch->position == POS_FIGHTING && !IS_NPC(ch))
        {
                if (!pouch)
                {
                        send_to_char("You are not wearing a pouch to get a paint from!\n\r", ch);
                        return;
                }
                else
                {
                        /*
                        if (!check_blind(ch))
                                return;
                        */

                        if (!(obj = get_obj_list(ch, arg, pouch->contains)))
                        {
                                send_to_char("You do not have that paint in your pouch.\n\r", ch);
                                return;
                        }
                }
        }
        else
        {
                if (!(obj = get_obj_carry(ch, arg)) && !IS_NPC(ch))
                {
                        if (!pouch)
                        {
                                send_to_char("You do not have that paint on your person.\n\r", ch);
                                return;
                        }
                        else if (!(obj = get_obj_list(ch, arg, pouch->contains)))
                        {
                                send_to_char("You do not have that paint on you or in your pouch.\n\r", ch);
                                return;
                        }
                }
        }

        if (ch->position == POS_FIGHTING && IS_NPC(ch))
        {
                /* Mobs can only smear paints they are holding during combat -- Owl 1/7/22 */
                if (!(obj = get_eq_char(ch, WEAR_HOLD)))
                {
                        send_to_char("You can only smear paints you are holding during combat!\n\r", ch);
                        return;
                }
        }

        if (!obj)
        {
                send_to_char("You do not have that paint on your person.\n\r", ch);
                return;
        }

        if (obj->item_type != ITEM_PAINT)
        {
                send_to_char("You can only smear with paints and pigments.\n\r", ch);
                return;
        }

        act("You paint yourself with $p.", ch, obj, NULL, TO_CHAR);
        act("$n paints $mself with $p.", ch, obj, NULL, TO_ROOM);
        media_play_consume_sfx_room(ch->in_room, CONSUME_ACT_SMEAR, ch);

        if (obj->level > ch->level)
                act("$p is too high level for you.", ch, obj, NULL, TO_CHAR);
        else
        {
                obj->level = obj->value[0];
                obj_cast_spell(obj->value[1], obj->level, ch, ch, NULL);
                obj_cast_spell(obj->value[2], obj->level, ch, ch, NULL);
                obj_cast_spell(obj->value[3], obj->level, ch, ch, NULL);
        }

        extract_obj(obj);
        return;
}

static void do_quaff_activation(CHAR_DATA *ch, char *argument);
void do_quaff(CHAR_DATA *ch, char *argument)
{
        MAGIC_ACTIVATION_DATA activation;
        begin_magic_activation(&activation, ch);
        do_quaff_activation(ch, argument);
        end_magic_activation(&activation);
}
static void do_quaff_activation(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *pouch;
        char arg[MAX_INPUT_LENGTH];
        int killed;
        int slot;

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Quaff what?\n\r", ch);
                return;
        }

        pouch = get_eq_char(ch, WEAR_POUCH);

        if (ch->position == POS_FIGHTING && !IS_NPC(ch))
        {

                if (!pouch)
                {
                        send_to_char("You are not wearing a pouch to get a potion from!\n\r", ch);
                        return;
                }
                else
                {
                        if (!(obj = get_obj_list(ch, arg, pouch->contains)))
                        {
                                send_to_char("You do not have that potion in your pouch.\n\r", ch);
                                return;
                        }
                }
        }
        else
        {
                if (!(obj = get_obj_carry(ch, arg)) && !IS_NPC(ch))
                {
                        if (!pouch)
                        {
                                send_to_char("You do not have that potion on your person.\n\r", ch);
                                return;
                        }
                        else if (!(obj = get_obj_list(ch, arg, pouch->contains)))
                        {
                                send_to_char("You do not have that potion on you or in your pouch.\n\r", ch);
                                return;
                        }
                }
        }

        if (ch->position == POS_FIGHTING && IS_NPC(ch))
        {
                /* Mobs can only quaff potions they are holding during combat -- Owl 1/7/22 */
                if (!(obj = get_eq_char(ch, WEAR_HOLD)))
                {
                        send_to_char("You can only quaff potions you are holding during combat!\n\r", ch);
                        return;
                }
        }

        if (!obj)
        {
                send_to_char("You do not have that potion on your person.\n\r", ch);
                return;
        }

        if (obj->item_type != ITEM_POTION)
        {
                send_to_char("You can quaff only potions.\n\r", ch);
                return;
        }

        /* Pouch transfers must preserve self-only potion ownership. */
        if (!is_obj_owner(obj, ch))
        {
                act("$p does not belong to you.", ch, obj, NULL, TO_CHAR);
                return;
        }

        if (tournament_action_illegal(ch, TOURNAMENT_OPTION_NOQUAFF))
        {
                send_to_char("You can't quaff potions in this tournament!\n\r", ch);
                return;
        }

        act("You quaff $p.", ch, obj, NULL, TO_CHAR);
        act("$n quaffs $p.", ch, obj, NULL, TO_ROOM);
        media_play_consume_sfx_room(ch->in_room, CONSUME_ACT_QUAFF, ch);
        killed = IS_NPC(ch) ? 0 : ch->pcdata->killed;

        if (obj->level > ch->level)
                act("$p is too high level for you.", ch, obj, NULL, TO_CHAR);
        else
        {
                obj->level = obj->value[0];
                for (slot = 1; slot <= 3; slot++)
                {
                        if (obj->deleted || !consumable_user_alive(ch, killed))
                                break;
                        obj_cast_spell(obj->value[slot], obj->level, ch, ch, NULL);
                }
        }

        if (consumable_user_alive(ch, killed) && ch->fighting)
                WAIT_STATE(ch, PULSE_VIOLENCE / 2);

        if (!obj->deleted)
                extract_obj(obj);
        return;
}

/* A scroll must not keep working on an object that left its caster's reach. */
static bool spell_object_present(CHAR_DATA *ch, OBJ_DATA *obj)
{
        OBJ_DATA *slow = obj;
        OBJ_DATA *fast = obj;

        if (!ch || !ch->in_room || !obj)
                return FALSE;

        /* Bad container links must not turn a range check into an endless loop. */
        while (fast && fast->in_obj)
        {
                slow = slow->in_obj;
                fast = fast->in_obj->in_obj;
                if (fast && slow == fast)
                        return FALSE;
        }

        for (; obj; obj = obj->in_obj)
        {
                if (obj->deleted)
                        return FALSE;
                if (obj->in_obj)
                        continue;
                if (obj->carried_by)
                        return action_character_alive(obj->carried_by,
                                   action_deaths(obj->carried_by))
                            && obj->carried_by->in_room == ch->in_room;
                return obj->in_room == ch->in_room;
        }
        return FALSE;
}

static void do_recite_activation(CHAR_DATA *ch, char *argument);
void do_recite(CHAR_DATA *ch, char *argument)
{
        MAGIC_ACTIVATION_DATA activation;
        begin_magic_activation(&activation, ch);
        do_recite_activation(ch, argument);
        end_magic_activation(&activation);
}
static void do_recite_activation(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *scroll;
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        int deaths = action_deaths(ch);
        int victim_deaths;
        int slot;

        if (!action_character_alive(ch, deaths))
                return;

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (!(scroll = get_eq_char(ch, WEAR_HOLD)))
        {
                send_to_char("You hold nothing in your hand.\n\r", ch);
                return;
        }

        if (scroll->item_type != ITEM_SCROLL)
        {
                send_to_char("You can recite only scrolls.\n\r", ch);
                return;
        }

        /* A named scroll must be the one actually being recited. */
        if (arg1[0] != '\0' && get_obj_wear(ch, arg1) != scroll)
        {
                send_to_char("You are not holding that scroll.\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
        {
                send_to_char("An anti-magic field prevents any casting here.\n\r", ch);
                return;
        }

        obj = NULL;
        if (arg2[0] == '\0')
        {
                victim = ch;
        }
        else
        {
                if (!(victim = get_char_room(ch, arg2)) && !(obj = get_obj_here(ch, arg2)))
                {
                        send_to_char("You can't find it.\n\r", ch);
                        return;
                }
        }

        victim_deaths = action_deaths(victim);

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You can't remember how to do that.\n\r", ch);
                return;
        }

        act("You recite $p.", ch, scroll, NULL, TO_CHAR);
        act("$n recites $p.", ch, scroll, NULL, TO_ROOM);

        if (scroll->level > ch->level)
                act("$p is too high level for you.", ch, scroll, NULL, TO_CHAR);
        else
        {
                scroll->level = scroll->value[0];
                for (slot = 1; slot <= 3; slot++)
                {
                        if (scroll->deleted || !action_character_alive(ch, deaths))
                                break;
                        if (victim && (!action_character_alive(victim, victim_deaths)
                            || victim->in_room != ch->in_room))
                                break;
                        if (obj && !spell_object_present(ch, obj))
                                break;
                        obj_cast_spell(scroll->value[slot], scroll->level, ch, victim, obj);
                }
        }

        if (!scroll->deleted)
                extract_obj(scroll);
        return;
}

static void do_brandish_activation(CHAR_DATA *ch, char *argument);
void do_brandish(CHAR_DATA *ch, char *argument)
{
        MAGIC_ACTIVATION_DATA activation;
        begin_magic_activation(&activation, ch);
        do_brandish_activation(ch, argument);
        end_magic_activation(&activation);
}
static void do_brandish_activation(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *staff;
        CHAR_DATA *vch;
        int sn;
        int eff_class = 0;
        int deaths = action_deaths(ch);
        ROOM_INDEX_DATA *room;
        ACTION_ROOM_TARGET *targets;
        size_t count;
        size_t i;

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;

        if (!IS_NPC(ch))
        {
                eff_class = ch->class;
                if (ch->sub_class)
                        eff_class = MAX_CLASS - 1 + ch->sub_class;
        }

        if (!(staff = get_eq_char(ch, WEAR_HOLD)))
        {
                send_to_char("You hold nothing in your hand.\n\r", ch);
                return;
        }

        if (staff->item_type != ITEM_STAFF)
        {
                send_to_char("You can brandish only with a staff.\n\r", ch);
                return;
        }

        if (tournament_action_illegal(ch, TOURNAMENT_OPTION_NOBRANDISH))
        {
                send_to_char("You may not brandish during this tournament!\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
        {
                send_to_char("An anti-magic field prevents any casting here.\n\r", ch);
                act("$n's attempt to brandish their staff fizzles out.",
                    ch, NULL, NULL, TO_ROOM);
                return;
        }

        if (!IS_NPC(ch) && !wear_table[eff_class].can_wear[staff->item_type])
        {
                send_to_char("You shake the staff, twirl it around, and shake it again.\n\r", ch);
                send_to_char("You succeed only in stubbing your big toe.\n\r", ch);
                return;
        }

        if ((sn = staff->value[3]) < 0 || sn >= MAX_SKILL || skill_table[sn].spell_fun == 0)
        {
                bug("Do_brandish: bad sn %d.", sn);
                return;
        }

        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

        if (staff->value[2] > 0)
        {
                targets = action_room_snapshot(room, &count);
                if (!targets)
                        return;

                act("You brandish $p.", ch, staff, NULL, TO_CHAR);
                act("$n brandishes $p.", ch, staff, NULL, TO_ROOM);

                for (i = 0; i < count; i++)
                {
                        if (staff->deleted || !action_character_in_room(ch, room, deaths))
                                break;
                        vch = targets[i].character;
                        if (!action_character_in_room(vch, room, targets[i].deaths))
                                continue;

                        /* A Prayer staff invokes the group prayer once. */
                        if (skill_table[sn].spell_fun == spell_prayer && vch != ch)
                                continue;
                        switch (spell_benefits_undead(sn, vch)
                            ? TAR_CHAR_DEFENSIVE
                            : spell_afflicts_undead(sn, ch, vch)
                                ? TAR_CHAR_OFFENSIVE_SINGLE : skill_table[sn].target)
                        {
                        default:
                                bug("Do_brandish: bad target for sn %d.", sn);
                                free(targets);
                                return;

                        case TAR_IGNORE:
                                if (vch != ch)
                                        continue;
                                break;

                        case TAR_CHAR_OFFENSIVE:
                        case TAR_CHAR_OFFENSIVE_SINGLE:
                                if (is_same_group(ch, vch)
                                ||  vch == ch->mount
                                ||  is_group_members_mount(vch, ch)
                                ||  (IS_AFFECTED(ch, AFF_CHARM) && ch->master == vch)
                                ||  (IS_NPC(ch) ? IS_NPC(vch) : !IS_NPC(vch))
                                ||  !mob_interacts_players(vch)
                                ||  is_safe(ch, vch))
                                        continue;
                                break;

                        case TAR_CHAR_DEFENSIVE:
                                if (!is_same_group(ch, vch)
                                ||  (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch)))
                                        continue;
                                break;

                        case TAR_CHAR_SELF:
                                if (vch != ch)
                                        continue;
                                break;
                        }

                        obj_cast_spell(staff->value[3], staff->value[0], ch, vch, NULL);
                }
                free(targets);
        }

        if (!staff->deleted && --staff->value[2] <= 0)
        {
                if (action_character_alive(ch, deaths) && staff->carried_by == ch)
                {
                        act("$p blazes bright and is gone.", ch, staff, NULL, TO_CHAR);
                        act("$p blazes bright and is gone.", ch, staff, NULL, TO_ROOM);
                }
                extract_obj(staff);
        }

        return;
}

static void do_smoke_activation(CHAR_DATA *ch, char *argument);
void do_smoke(CHAR_DATA *ch, char *argument)
{
        MAGIC_ACTIVATION_DATA activation;
        begin_magic_activation(&activation, ch);
        do_smoke_activation(ch, argument);
        end_magic_activation(&activation);
}
static void do_smoke_activation(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *pipe;
        OBJ_DATA *smokeable;
        char arg[MAX_INPUT_LENGTH];
        int base_thirst_inc = 4;
        int r_5;
        int r_20;
        int benefit_reduction;
        int power_level;
        /* char      buf [ MAX_STRING_LENGTH ]; */

        one_argument(argument, arg);

        if ((ch->in_room->sector_type == SECT_UNDERWATER) || (ch->in_room->sector_type == SECT_UNDERWATER_GROUND))
        {
                send_to_char("You can't smoke a pipe underwater.\n\r", ch);
                return;
        }

        if (ch->position < POS_RESTING)
        {
                send_to_char("You're really in no state to do that.\n\r", ch);
                return;
        }

        if (arg[0] == '\0')
        {
                send_to_char("Smoke what?\n\r", ch);
                return;
        }

        if (!(pipe = get_eq_char(ch, WEAR_HOLD)))
        {
                send_to_char("You need to be holding a pipe to smoke.\n\r", ch);
                return;
        }

        if (pipe->item_type != ITEM_PIPE)
        {
                send_to_char("What were you planning to smoke <558>with<559>, exactly?\n\r", ch);
                return;
        }

        if (ch->position == POS_FIGHTING)
        {
                send_to_char("No way! You are fighting.\n\r", ch);
                return;
        }

        if (!(smokeable = get_obj_carry(ch, arg)))
        {
                send_to_char("You don't have any of that handy.\n\r", ch);
                return;
        }

        if (smokeable->item_type != ITEM_SMOKEABLE)
        {
                send_to_char("You can't smoke that, you goofball!\n\r", ch);
                return;
        }

        if (pipe->value[0] == 0)
        {
                send_to_char("Your pipe is completely blocked by resin.  It needs a clean.\n\r", ch);
                return;
        }

        /* Okay, smoking time.  Apply the effects of the smokeable substance, modified by the pipe. Decrease
        the pipe's benefit % and remove a use from the smokeable substance--destroying ("extracting") it if final use */

        if (pipe->level > ch->level)
        {
                act("The pipe is too sophisticated for you to use effectively.", ch, smokeable, NULL, TO_CHAR);
                return;
        }

        if (smokeable->level > ch->level)
        {
                act("You're not ready to try smoking $p just yet.", ch, smokeable, NULL, TO_CHAR);
                return;
        }
        else
        {
                act("You pack your pipe and smoke some {W$p{x.", ch, smokeable, NULL, TO_CHAR);
                act("$n packs $s pipe and smokes some $p.", ch, smokeable, NULL, TO_ROOM);
                media_play_consume_sfx_room(ch->in_room, CONSUME_ACT_SMOKE, ch);

                /* Some random 'colour' effects */

                r_20 = number_range(1, 20);

                switch (r_20)
                {
                default:
                        break;

                case 11:
                        act("<111>You blow a perfect smoke ring, which wafts away and slowly loses its shape.<0>", ch, smokeable, NULL, TO_CHAR);
                        act("<111>$n blows a perfect smoke ring, which wafts away and slowly loses its shape.<0>", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 12:
                        act("Delightful.  Some of the best $p you've ever smoked.", ch, smokeable, NULL, TO_CHAR);
                        act("$n smiles contently as $e puffs on $s pipe.", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 13:
                        act("As you inhale, the rich, smoky flavour of the $p fills your mouth.  You sigh.", ch, smokeable, NULL, TO_CHAR);
                        act("$n sighs contentedly as $e smokes $s pipe.", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 14:
                        act("You savour the complex flavours swirling in your mouth with each puff.", ch, smokeable, NULL, TO_CHAR);
                        act("$n smiles, savouring the flavours of $s $p as he smokes it.", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 15:
                        act("The ritual of tamping and relighting the $p is meditative and grounding.", ch, smokeable, NULL, TO_CHAR);
                        act("$n looks relaxed and content as $e tamps and relights $s pipe.", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 16:
                        act("As the bowl of the pipe glows, you are drawn into the moment; the world around you fades.", ch, smokeable, NULL, TO_CHAR);
                        act("$n stares into the distance as $e smokes, seeming barely aware of your presence.", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 17:
                        act("You hold the pipe with an air of elegance, puffing thoughtfully.", ch, smokeable, NULL, TO_CHAR);
                        act("$n holds $s pipe with an air of elegance, puffing thoughtfully.", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 18:
                        act("You expertly manipulate the pipe, tamping the $p with practised movements.", ch, smokeable, NULL, TO_CHAR);
                        act("$n expertly manipulates $s pipe, tamping the $p with practised movements.", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 19:
                        act("The warmth of the pipe in your hand is comforting and familiar.", ch, smokeable, NULL, TO_CHAR);
                        act("The rich scent of $n's pipe fills the space, distinct and aromatic.", ch, smokeable, NULL, TO_ROOM);
                        break;

                case 20:
                        act("As you finish you gently knock out the ash, ending your relaxing session.", ch, smokeable, NULL, TO_CHAR);
                        act("$n gently knocks the ash out of $s pipe as $e finishes smoking.", ch, smokeable, NULL, TO_ROOM);
                        break;
                }

                power_level = ((((ch->level * 100) / 2) * (pipe->value[0] * 100)) / 1000000);

                if (power_level <= 0)
                {
                        /* We know by here that the pipe benefit is at least 1% and ch-> level is at least 1, so this is legit */
                        power_level = 1;
                }

                obj_cast_spell(smokeable->value[1], power_level, ch, ch, smokeable);
                obj_cast_spell(smokeable->value[2], power_level, ch, ch, smokeable);
                obj_cast_spell(smokeable->value[3], power_level, ch, ch, smokeable);
        }

        /* apply thirst */

        if (!IS_NPC(ch) && ch->level < LEVEL_HERO)
        {
                ch->pcdata->condition[COND_THIRST] -= (long long)pipe->value[2] * base_thirst_inc / 100;
        }

        /* pipe benefit reduction  (1-5% randomly of max_benefit (pipe->value[1]) )*/

        r_5 = number_range(1, 5);

        benefit_reduction = rintf(((float)pipe->value[1] * (float)100) * (float)r_5 / (float)10000);

        pipe->value[0] = (pipe->value[0] - benefit_reduction);

        if (pipe->value[0] <= 0)
        {
                send_to_char("When you finish smoking, you notice your pipe is completely blocked by resin.\n\r", ch);
                pipe->value[0] = 0;
        }

        /* smokeable quantity reduction */

        smokeable->value[0] -= 1;

        if (smokeable->value[0] <= 0)
        {
                act("You smoke the last of the $p.", ch, smokeable, NULL, TO_CHAR);
                extract_obj(smokeable);
        }

        if (ch->level < LEVEL_IMMORTAL)
        {
                WAIT_STATE(ch, pipe->value[3]);
        }

        return;
}

/* clean <pipe keyword> <pipe cleaner keyword> */

void do_clean(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *cleaner;
        OBJ_DATA *pipe;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        int r_2;
        int r_10_20;
        int clean_reduction;

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (arg1[0] == '\0')
        {
                send_to_char("Clean which pipe?\n\r", ch);
                return;
        }

        if (arg2[0] == '\0')
        {
                send_to_char("Clean your pipe with what?\n\r", ch);
                return;
        }

        if (ch->position < POS_RESTING)
        {
                send_to_char("You're really in no state to do that.\n\r", ch);
                return;
        }

        if (!(pipe = get_eq_char(ch, WEAR_HOLD)))
        {
                send_to_char("You need to be holding a pipe to clean it.\n\r", ch);
                return;
        }

        if (pipe->item_type != ITEM_PIPE)
        {
                send_to_char("That's not a pipe you're holding, unfortunately.\n\r", ch);
                return;
        }

        if (ch->position == POS_FIGHTING)
        {
                send_to_char("No way! You are fighting.\n\r", ch);
                return;
        }

        if (get_obj_wear(ch, arg1) != pipe)
        {
                send_to_char("You are not holding that pipe.\n\r", ch);
                return;
        }

        /* need to check inventory for a pipe cleaner */

        if (!(cleaner = get_obj_carry(ch, arg2)))
        {
                send_to_char("You do not have that item.\n\r", ch);
                return;
        }

        if (cleaner->item_type != ITEM_PIPE_CLEANER)
        {
                send_to_char("That's not a pipe cleaner.\n\r", ch);
                return;
        }

        /* increase pipe benefit by up to pipe_cleaner->value[2] */

        if (cleaner->value[0] == 0)
        {
                send_to_char("Your pipe cleaner is in terrible shape.  You'd probably just make the pipe dirtier.\n\r", ch);
                return;
        }

        if ((pipe->value[0] < pipe->value[1]) && (cleaner->value[0] > 0))
        {
                if ((pipe->value[0] + cleaner->value[2]) >= pipe->value[1])
                {
                        pipe->value[0] = pipe->value[1];
                        send_to_char("You give your pipe a thorough cleaning--it is as good as new!\n\r", ch);
                }
                else if (cleaner->value[2] == 0)
                {
                        send_to_char("Your pipe cleaner is too dirty to improve your pipe's condition.\n\r", ch);
                        cleaner->value[0]--;
                        return;
                }
                else
                {
                        pipe->value[0] = (pipe->value[0] + cleaner->value[2]);
                        send_to_char("You clean your pipe for a while--it is much improved!\n\r", ch);
                }

                /* remove a use from pipe cleaner, 50% chance of decreasing its clean value by 10-20% */

                if (cleaner->value[0] > 0)
                {
                        cleaner->value[0]--;
                }

                if (cleaner->value[0] == 0)
                {
                        send_to_char("Your pipe cleaner looks to have just about had it, though.\n\r", ch);
                        return;
                }

                r_2 = number_range(1, 2);

                if (r_2 == 2)
                {
                        r_10_20 = number_range(10, 20);
                        clean_reduction = rintf(((float)cleaner->value[2] * (float)100) * (float)r_10_20 / (float)10000);

                        if ((cleaner->value[2] - clean_reduction) >= 0)
                        {
                                cleaner->value[2] = (cleaner->value[2] - clean_reduction);
                                send_to_char("Your pipe cleaner seems a little the worse for wear.\n\r", ch);
                        }
                }
        }
        else
        {
                send_to_char("Nothing to do here--your pipe is already clean!\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

        return;
}

static void do_zap_activation(CHAR_DATA *ch, char *argument);
void do_zap(CHAR_DATA *ch, char *argument)
{
        MAGIC_ACTIVATION_DATA activation;
        begin_magic_activation(&activation, ch);
        do_zap_activation(ch, argument);
        end_magic_activation(&activation);
}
static void do_zap_activation(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *wand;
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int eff_class = 0;
        int deaths = action_deaths(ch);

        if (!action_character_alive(ch, deaths))
                return;

        if (!IS_NPC(ch))
        {
                eff_class = ch->class;
                if (ch->sub_class)
                        eff_class = MAX_CLASS - 1 + ch->sub_class;
        }

        one_argument(argument, arg);
        if (arg[0] == '\0' && !ch->fighting)
        {
                send_to_char("Zap whom or what?\n\r", ch);
                return;
        }

        if (!(wand = get_eq_char(ch, WEAR_HOLD)))
        {
                send_to_char("You hold nothing in your hand.\n\r", ch);
                return;
        }

        if (wand->item_type != ITEM_WAND)
        {
                send_to_char("You can zap only with a wand.\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
        {
                send_to_char("An anti-magic field prevents any casting here.\n\r", ch);
                act("$n's attempt to use a wand fizzles out.", ch, NULL, NULL, TO_ROOM);
                return;
        }

        obj = NULL;

        if (arg[0] == '\0')
        {
                if (ch->fighting)
                        victim = ch->fighting;
                else
                {
                        send_to_char("Zap whom or what?\n\r", ch);
                        return;
                }
        }
        else
        {
                if (!(victim = get_char_room(ch, arg)) && !(obj = get_obj_here(ch, arg)))
                {
                        send_to_char("You can't find it.\n\r", ch);
                        return;
                }
        }

        if (!IS_NPC(ch) && !wear_table[eff_class].can_wear[wand->item_type])
        {
                send_to_char("You vigorously shake the wand in different directions.\n\r", ch);
                send_to_char("You succeed only in attracting some small rodents.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

        if (wand->value[2] > 0)
        {
                if (victim)
                {
                        if (ch == victim)
                        {
                                act("You zap yourself with $p.", ch, wand, victim, TO_CHAR);
                                act("$n zaps $mself with $p.", ch, wand, victim, TO_NOTVICT);
                        }
                        else
                        {
                                act("You zap $N with $p.", ch, wand, victim, TO_CHAR);
                                act("$n zaps you with $p!", ch, wand, victim, TO_VICT);
                                act("$n zaps $N with $p.", ch, wand, victim, TO_NOTVICT);
                        }
                }
                else
                {
                        act("You zap $P with $p.", ch, wand, obj, TO_CHAR);
                        act("$n zaps $P with $p.", ch, wand, obj, TO_ROOM);
                }

                obj_cast_spell(wand->value[3], wand->value[0], ch, victim, obj);
        }

        if (!wand->deleted && --wand->value[2] <= 0)
        {
                if (action_character_alive(ch, deaths) && wand->carried_by == ch)
                {
                        act("$p explodes into fragments.", ch, wand, NULL, TO_CHAR);
                        act("$p explodes into fragments.", ch, wand, NULL, TO_ROOM);
                }
                extract_obj(wand);
        }

        return;
}

/* Keep carried-only numbering, using the thief's sight rather than the owner's. */
static OBJ_DATA *get_steal_obj(CHAR_DATA *ch, CHAR_DATA *victim, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        int number;
        int count = 0;
        uint64_t target_id;

        if (parse_target_id(argument, &target_id))
        {
                for (obj = victim->carrying; obj; obj = obj->next_content)
                {
                        if (obj->deleted || obj->wear_loc != WEAR_NONE
                        ||  obj->target_id != target_id)
                                continue;

                        return can_see_obj(ch, obj) ? obj : NULL;
                }

                return NULL;
        }

        number = number_argument(argument, arg);

        for (obj = victim->carrying; obj; obj = obj->next_content)
        {
                if (!obj->deleted && obj->wear_loc == WEAR_NONE
                &&  can_see_obj(ch, obj) && is_name(arg, obj->name))
                {
                        if (++count == number)
                                return obj;
                }
        }

        return NULL;
}

void do_steal(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char buf[MAX_STRING_LENGTH];
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        int percent;
        int chance;

        /* STEAL is a player skill, including when followers receive orders. */
        if (IS_NPC(ch))
                return;

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (arg1[0] == '\0' || arg2[0] == '\0')
        {
                send_to_char("Steal what from whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg2)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        /* Can't steal off people if they or you are in mist form - Owl 07/10/00 */
        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
        {
                send_to_char("You cannot rob your victim in their current form.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("You cannot rob your victim in your current form.\n\r", ch);
                return;
        }

        /* mobs can't steal from mobs */
        if (IS_NPC(ch) && IS_NPC(victim))
                return;

        if (victim == ch)
        {
                send_to_char("That's pointless.\n\r", ch);
                return;
        }

        if (!IS_NPC(victim) && !IS_NPC(ch))
        {
                if (IS_SET(victim->in_room->room_flags, ROOM_SAFE) || IS_SET(victim->in_room->area->area_flags, AREA_FLAG_SAFE))
                {
                        send_to_char("Not in a place of Sanctuary.\n\r", ch);
                        return;
                }

                if (IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER))
                {
                        send_to_char("You can't steal within the Arena.\n\r", ch);
                        return;
                }

                if (ch->pcdata->tailing)
                {
                        send_to_char("You can't get close enough without revealing yourself!\n\r", ch);
                        return;
                }

                if ((ch->clan || IS_SET(ch->status, PLR_RONIN)) && (victim->clan || IS_SET(victim->status, PLR_RONIN)) && !in_pkill_range(ch, victim))
                {
                        send_to_char("You may only steal from those within your pkilling range.\n\r", ch);
                        return;
                }
        }

        WAIT_STATE(ch, skill_table[gsn_steal].beats);
        percent = number_percent() + (IS_AWAKE(victim) ? 5 : -50);
        chance = ch->pcdata->learned[gsn_steal];

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
                chance /= 2;

        if (ch->level + 15 < victim->level || victim->position == POS_FIGHTING || percent > chance)
        {
                /*
                 * Failure.
                 */
                send_to_char("Oops.\n\r", ch);
                act("$n tried to steal from you.\n\r", ch, NULL, victim, TO_VICT);
                act("$n tried to steal from $N.\n\r", ch, NULL, victim, TO_NOTVICT);
                sprintf(buf, "%s is a bloody thief!", capitalize_initial(ch->name));
                do_shout(victim, buf);

                if (!IS_NPC(ch))
                {
                        if (IS_NPC(victim))
                                multi_hit(victim, ch, TYPE_UNDEFINED);
                        else
                        {
                                sprintf(buf, "%s has stolen from %s",
                                        ch->name, victim->name);
                                log_string(buf);
                                if (!IS_SET(ch->status, PLR_THIEF) && (ch->clan == 0 || victim->clan == 0))
                                {
                                        SET_BIT(ch->status, PLR_THIEF);
                                        send_to_char("*** You are now a THIEF!! ***\n\r", ch);
                                        ch->pcdata->fame -= 200;
                                        check_fame_table(ch);
                                        save_char_obj(ch);
                                }
                                else if (in_pkill_range(ch, victim))
                                {
                                        chat_killer(victim, ch);
                                        multi_hit(victim, ch, TYPE_UNDEFINED);
                                }
                        }
                }
                return;
        }

        if (!IS_NPC(victim))
        {
                if (!IS_SET(ch->status, PLR_THIEF) && (ch->clan == 0 || victim->clan == 0))
                {
                        send_to_char("Oops.\n\r", ch);
                        act("$n tried to steal from you.\n\r", ch, NULL, victim, TO_VICT);
                        act("$n tried to steal from $N.\n\r", ch, NULL, victim, TO_NOTVICT);
                        sprintf(buf, "%s is a bloody thief!", capitalize(ch->name));
                        do_shout(victim, buf);

                        SET_BIT(ch->status, PLR_THIEF);
                        send_to_char("*** You are now a THIEF!! ***\n\r", ch);
                        ch->pcdata->fame -= 200;
                        check_fame_table(ch);
                        save_char_obj(ch);
                        return;
                }
        }

        if (!str_prefix(arg1, "coins"))
        {
                int64_t amount;
                CHAR_DATA before_victim;
                amount = total_coins_char(victim)
                       * number_range(10, 30) / 50;

                if (amount <= 0)
                {
                        send_to_char("You couldn't get any coins.\n\r", ch);
                        return;
                }

                if (!can_receive_coins(amount, ch))
                {
                        send_to_char("You cannot carry that many coins.\n\r", ch);
                        return;
                }
                before_victim = *victim;
                if (!coins_from_char(amount, victim))
                        return;
                if (!coins_to_char(amount, ch, COINS_ADD))
                {
                        victim->plat = before_victim.plat;
                        victim->gold = before_victim.gold;
                        victim->silver = before_victim.silver;
                        victim->copper = before_victim.copper;
                        calc_coin_weight(victim);
                        send_to_char("You cannot carry that many coins.\n\r", ch);
                        return;
                }
                sprintf(buf, "Jackpot!  You have stolen %lld coppers worth of coins.\n\r",
                        (long long)amount);
                send_to_char(buf, ch);
                return;
        }

        if (!(obj = get_steal_obj(ch, victim, arg1)))
        {
                send_to_char("You can't find it.\n\r", ch);
                return;
        }

        if (!can_drop_obj(ch, obj) || IS_SET(obj->extra_flags, ITEM_INVENTORY) || obj->level > ch->level)
        {
                send_to_char("You can't pry it away.\n\r", ch);
                return;
        }

        if (ch->carry_number + get_obj_number(obj) > can_carry_n(ch))
        {
                send_to_char("You have your hands full.\n\r", ch);
                return;
        }

        if ((ch->carry_weight + ch->coin_weight) + get_obj_weight(obj) > can_carry_w(ch))
        {
                send_to_char("You can't carry that much weight.\n\r", ch);
                return;
        }

        obj_from_char(obj);
        obj_to_char(obj, ch);
        send_to_char("Muhaha! They didn't even notice! You slink away from them, grinning.\n\r", ch);
        return;
}

/*
 * Shopping commands.
 */

CHAR_DATA *find_keeper(CHAR_DATA *ch)
{
        CHAR_DATA *keeper;
        SHOP_DATA *pShop;
        char buf[MAX_STRING_LENGTH];

        pShop = NULL;

        for (keeper = ch->in_room->people; keeper; keeper = keeper->next_in_room)
        {
                if (IS_NPC(keeper) && (pShop = keeper->pIndexData->pShop))
                        break;
        }

        if (!pShop || IS_AFFECTED(keeper, AFF_CHARM))
        {
                send_to_char("You can't do that here.\n\r", ch);
                return NULL;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                do_say(keeper, "I don't trade with folks I can't see.");
                return NULL;
        }

        if (ch->level > LEVEL_HERO)
                return keeper;

        /*
         * Undesirables.
         */
        if (!IS_NPC(ch) && IS_SET(ch->status, PLR_KILLER))
        {
                do_say(keeper, "Killers are not welcome!");
                sprintf(buf, "%s the KILLER is over here!", capitalize_initial(ch->name));
                do_shout(keeper, buf);
                return NULL;
        }

        if (!IS_NPC(ch) && IS_SET(ch->status, PLR_THIEF))
        {
                do_say(keeper, "Thieves are not welcome!");
                sprintf(buf, "%s the THIEF is over here!", capitalize_initial(ch->name));
                do_shout(keeper, buf);
                return NULL;
        }

        /*
         * Shop hours.
         */
        if (time_info.hour < pShop->open_hour)
        {
                do_say(keeper, "Sorry, come back later.");
                return NULL;
        }

        if (time_info.hour > pShop->close_hour)
        {
                do_say(keeper, "Sorry, come back tomorrow.");
                return NULL;
        }

        /*
         * Invisible or hidden people.
         */
        if (!can_see(keeper, ch))
        {
                do_say(keeper, "I don't trade with folks I can't see.");
                return NULL;
        }

        return keeper;
}

int get_cost(CHAR_DATA *keeper, OBJ_DATA *obj, bool fBuy)
{
        SHOP_DATA *pShop;
        int64_t cost;

        if (!obj || !(pShop = keeper->pIndexData->pShop))
                return 0;

        if (!fBuy && is_portkey(obj))
                return 0;

        /* The crystals have fixed asking prices. Shops buy them back like other treasure. */
        if (fBuy && (obj->pIndexData->vnum == OBJ_VNUM_PRISMATIC_CRYSTAL
                  || obj->pIndexData->vnum == OBJ_VNUM_ROYAL_CRYSTAL))
                return (obj->pIndexData->vnum == OBJ_VNUM_PRISMATIC_CRYSTAL ? 150 : 2500) * COIN_GOLD;

        if (obj->pIndexData->vnum == OBJ_VNUM_WARP_STONE)
                return fBuy ? 200 * COIN_GOLD : 0;

        if (fBuy)
                cost = (int64_t)obj->cost * (pShop->profit_buy + INT64_C(100)) / 100;
        else
        {
                OBJ_DATA *obj2;
                int itype;

                cost = 0;

                for (itype = 0; itype < MAX_TRADE; itype++)
                {
                        if (obj->item_type == pShop->buy_type[itype])
                        {
                                cost = (int64_t)obj->cost * pShop->profit_sell / 100;
                                break;
                        }
                }

                for (obj2 = keeper->carrying; obj2; obj2 = obj2->next_content)
                {
                        if (obj->pIndexData == obj2->pIndexData)
                                cost /= 2;
                }
        }

        if (cost < 0)
                return -1;

        if (obj->item_type == ITEM_STAFF || obj->item_type == ITEM_WAND)
        {
                int maximum = obj->value[1];
                int charges = obj->value[2];

                if (maximum <= 0 || charges < 0)
                        return -1;
                if (charges == 0)
                        return 0;

                /* Crafted recharges can leave a valid extra charge. */
                if (cost / maximum > INT_MAX / charges)
                        return -1;
                cost = (cost / maximum) * charges
                     + (cost % maximum) * charges / maximum;
        }

        return cost <= INT_MAX ? (int)cost : -1;
}

enum { SHOP_COIN_TYPES = 4 };

static const struct
{
        const char *name;
        int value;
} trade_coins[SHOP_COIN_TYPES] =
{
        {"platinum", COIN_PLAT}, {"gold", COIN_GOLD},
        {"silver", COIN_SILVER}, {"copper", COIN_COPPER}
};

static void format_trade_coins(char *buf, size_t size, const int coins[])
{
        size_t used = 0;

        buf[0] = '\0';
        for (int i = 0; i < SHOP_COIN_TYPES; ++i)
        {
                if (!coins[i])
                        continue;
                int next = snprintf(buf + used, size - used, "%s%d %s",
                                    used ? ", " : "", coins[i], trade_coins[i].name);
                if (next < 0 || (size_t)next >= size - used)
                        return;
                used += (size_t)next;
        }
        if (!used)
                snprintf(buf, size, "no coins");
}

static void split_trade_coins(int64_t value, int coins[])
{
        for (int i = 0; i < SHOP_COIN_TYPES; ++i)
        {
                coins[i] = (int)(value / trade_coins[i].value);
                value %= trade_coins[i].value;
        }
}

static void set_trade_purse(CHAR_DATA *ch, const int coins[])
{
        ch->plat = coins[0];
        ch->gold = coins[1];
        ch->silver = coins[2];
        ch->copper = coins[3];
        calc_coin_weight(ch);
}

/*
 * Spend the largest coins that fit the price first. If the remaining
 * small coins won't cover it, break the smallest available larger coin.
 * Commit only after checking the complete change against purse limits.
 */
static bool shop_payment(CHAR_DATA *ch, int64_t price, int tender[], int change[])
{
        int available[] = {ch->plat, ch->gold, ch->silver, ch->copper};

        if (price <= 0 || total_coins_char(ch) < price)
                return FALSE;

        for (int i = 0; i < SHOP_COIN_TYPES; ++i)
        {
                if (available[i] < 0)
                        return FALSE;
                tender[i] = (int)UMIN(available[i], price / trade_coins[i].value);
                available[i] -= tender[i];
                price -= (int64_t)tender[i] * trade_coins[i].value;
                change[i] = 0;
        }

        if (price)
        {
                bool paid = FALSE;
                for (int i = SHOP_COIN_TYPES - 1; i >= 0; --i)
                {
                        if (!available[i] || trade_coins[i].value <= price)
                                continue;

                        split_trade_coins(trade_coins[i].value - price, change);
                        bool fits = TRUE;
                        for (int j = 0; j < SHOP_COIN_TYPES; ++j)
                                if ((int64_t)available[j] + change[j] > INT_MAX)
                                        fits = FALSE;
                        if (!fits)
                                continue;
                        --available[i];
                        ++tender[i];
                        paid = TRUE;
                        break;
                }
                if (!paid)
                        return FALSE;
        }

        for (int i = 0; i < SHOP_COIN_TYPES; ++i)
                available[i] += change[i];
        set_trade_purse(ch, available);
        return TRUE;
}

static void report_shop_payment(CHAR_DATA *ch, const int tender[], const int change[])
{
        char coins[128], buf[180];

        format_trade_coins(coins, sizeof coins, tender);
        snprintf(buf, sizeof buf, "You pay %s.\n\r", coins);
        send_to_char(buf, ch);

        if (change[0] || change[1] || change[2] || change[3])
        {
                format_trade_coins(coins, sizeof coins, change);
                snprintf(buf, sizeof buf, "You receive %s in change.\n\r", coins);
                send_to_char(buf, ch);
        }
}

void do_buy(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];

        if (IS_NPC(ch))
                return;

        argument = one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Buy what?\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_PET_SHOP))
        {
                CHAR_DATA *pet;
                ROOM_INDEX_DATA *pRoomIndexNext;
                ROOM_INDEX_DATA *in_room;
                int tender[SHOP_COIN_TYPES], change[SHOP_COIN_TYPES];

                if (IS_NPC(ch))
                        return;

                pRoomIndexNext = get_room_index(ch->in_room->vnum + 1);

                if (!pRoomIndexNext)
                {
                        bug("Do_buy: bad pet shop at vnum %d.", ch->in_room->vnum);
                        send_to_char("Sorry, you can't buy that here.\n\r", ch);
                        return;
                }

                in_room = ch->in_room;
                ch->in_room = pRoomIndexNext;
                pet = get_char_room(ch, arg);
                ch->in_room = in_room;

                if (!pet || !IS_NPC(pet) || !pet->pIndexData
                || !IS_SET(pet->act, ACT_PET))
                {
                        sprintf(log_buf, "Pet: %s Pet->act: %lu", pet ? "Created" : "Not Created", pet ? pet->act : 0);
                        log_string(log_buf);
                        send_to_char("Sorry, you can't buy that here.\n\r", ch);
                        return;
                }

                if (IS_SET(ch->act, PLR_BOUGHT_PET) && !IS_IMMORTAL(ch))
                {
                        send_to_char("You already bought one pet this level.\n\r", ch);
                        return;
                }

                if (ch->level < pet->level)
                {
                        send_to_char("You're not ready for this pet.\n\r", ch);
                        return;
                }

                if (total_coins_char(ch) < (int64_t)10 * pet->level * pet->level)
                {
                        send_to_char("You can't afford it.\n\r", ch);
                        return;
                }

                if (!room_allows_spawn(pet->pIndexData, ch->in_room))
                {
                        send_to_char(IS_SET(pet->pIndexData->act, ACT_AQUATIC) && !room_is_water(ch->in_room)
                            ? "That pet needs water. You cannot buy it here.\n\r"
                            : "This room bars undead, so you cannot buy that pet here.\n\r", ch);
                        return;
                }

                one_argument(argument, arg);
                if (*arg && !pet_name_valid(arg))
                {
                        send_to_char("Choose a pet name of 1 to 16 letters.\n\r", ch);
                        return;
                }

                if (!shop_payment(ch, (int64_t)10 * pet->level * pet->level,
                                  tender, change))
                {
                        send_to_char("You can't afford it.\n\r", ch);
                        return;
                }
                pet = create_mobile_at_level(pet->pIndexData, pet->level);
                SET_BIT(ch->act, PLR_BOUGHT_PET);
                SET_BIT(pet->act, ACT_PET);
                SET_BIT(pet->affected_by, AFF_CHARM);

                char_to_room(pet, ch->in_room);
                add_follower(pet, ch);
                pet_bought(ch, pet, arg);
                report_shop_payment(ch, tender, change);
                send_to_char("Enjoy your pet.\n\r", ch);
                act("$n bought $N as a pet.", ch, NULL, pet, TO_ROOM);
                return;
        }
        else
        {
                char buf[MAX_STRING_LENGTH];
                OBJ_DATA *obj;
                CHAR_DATA *keeper;
                int cost;
                int64_t total_cost;
                int64_t charcoins;
                CHAR_DATA buyer_balance;
                int tender[SHOP_COIN_TYPES], change[SHOP_COIN_TYPES];
                int discount;

                /* multiple buy additions :P */
                char arg2[MAX_INPUT_LENGTH];
                int item_count = 1;

                argument = one_argument(argument, arg2);

                if (arg2[0])
                {
                        char *end;
                        long count;

                        if (!is_number(arg))
                        {
                                send_to_char("Syntax for BUY is: BUY [number] <<>item>\n\r\"number\" is an optional number of items to buy.\n\r", ch);
                                return;
                        }

                        errno = 0;
                        count = strtol(arg, &end, 10);
                        if (errno == ERANGE || end == arg || *end != '\0'
                            || count < 1 || count > INT_MAX)
                        {
                                send_to_char("Buy how many? Number must be a positive integer in range!\n\r", ch);
                                return;
                        }

                        item_count = (int)count;
                        strcpy(arg, arg2);
                }

                if (!(keeper = find_keeper(ch)))
                        return;

                discount = 0;

                if (ch->pcdata->fame > 400)
                        discount = UMIN((ch->pcdata->fame / 40), 50);

                obj = get_obj_carry(keeper, arg);
                cost = get_cost(keeper, obj, TRUE);
                cost -= (int)((int64_t)cost * discount / 100);

                if (cost <= 0)
                {
                        act("$n tells you 'I have no such thing for sale. Would you care to see a list of my wares?'", keeper, NULL, ch, TO_VICT);
                        if (webgate_has_web_desc(ch))
                                webgate_send_shop_inventory_safe(ch, keeper, "I have no such thing for sale. Would you care to see a list of my wares?");
                        return;
                }

                if (!can_see_obj(ch, obj))
                {
                        send_to_char("Buy what?  You can't see anything to buy.\n\r", ch);
                        if (webgate_has_web_desc(ch))
                                webgate_send_shop_inventory_safe(ch, keeper, "You can't see anything to buy.");
                        return;
                }

                if (ch->pcdata->fame < 0)
                {
                        act("$n tells you 'I will not serve the likes of YOU! GET OUT!'.",
                            keeper, NULL, ch, TO_VICT);
                        act("$n refuses to serve $N due to his reputation.",
                            keeper, NULL, ch, TO_ROOM);
                        return;
                }

                /* Check the full price before narrowing or changing inventory. */
                total_cost = (int64_t)cost * item_count;
                charcoins = total_coins_char(ch);

                if (total_cost > INT_MAX || charcoins < total_cost)
                {
                        if (item_count == 1)
                        {
                                act("$n tells you 'You can't afford to buy $p'.", keeper, obj, ch, TO_VICT);
                                if (webgate_has_web_desc(ch))
                                {
                                        char msg[MAX_STRING_LENGTH];
                                        snprintf(msg, sizeof(msg), "You can't afford to buy %s.", obj->short_descr);
                                        webgate_send_shop_inventory_safe(ch, keeper, msg);
                                }
                        }
                        else
                        {
                                char buf[MAX_STRING_LENGTH];
                                if ((charcoins / cost) > 0)
                                        sprintf(buf, "$n tells you 'You can only afford %lld of those!",
                                                (long long)(charcoins / cost));
                                else
                                        sprintf(buf, "$n tells you '%s? You must be kidding - you can't even afford a single one, let alone %d!'", capitalize(obj->short_descr), item_count);

                                act(buf, keeper, obj, ch, TO_VICT);
                                if (webgate_has_web_desc(ch))
                                {
                                        char msg[MAX_STRING_LENGTH];
                                        snprintf(msg, sizeof(msg), "%s", buf);
                                        webgate_send_shop_inventory_safe(ch, keeper, msg);
                                }
                        }

                        return;
                }

                if (obj->level > ch->level)
                {
                        act("$n tells you 'You can't use $p yet'.", keeper, obj, ch, TO_VICT);
                        ch->reply = keeper;
                        if (webgate_has_web_desc(ch))
                        {
                                char msg[MAX_STRING_LENGTH];
                                snprintf(msg, sizeof(msg), "You can't use %s yet.", obj->short_descr);
                                webgate_send_shop_inventory_safe(ch, keeper, msg);
                        }
                        return;
                }

                if ((int64_t)ch->carry_number
                    + (int64_t)get_obj_number(obj) * item_count > can_carry_n(ch))
                {
                        send_to_char("You can't carry that many items.\n\r", ch);
                        if (webgate_has_web_desc(ch))
                                webgate_send_shop_inventory_safe(ch, keeper, "You can't carry that many items.");
                        return;
                }

                /* Change can make the purse heavier or lighter. */
                buyer_balance = *ch;
                if (!shop_payment(&buyer_balance, total_cost, tender, change))
                {
                        send_to_char("You can't afford it.\n\r", ch);
                        return;
                }

                if ((int64_t)ch->carry_weight + buyer_balance.coin_weight
                    + (int64_t)item_count * get_obj_weight(obj) > can_carry_w(ch))
                {
                        send_to_char("You can't carry that much weight.\n\r", ch);
                        if (webgate_has_web_desc(ch))
                                webgate_send_shop_inventory_safe(ch, keeper, "You can't carry that much weight.");
                        return;
                }

                /* check for objects sold to the keeper */
                if ((item_count > 1) && !IS_SET(obj->extra_flags, ITEM_INVENTORY))
                {
                        act("$n tells you 'Sorry--$p is something I have only one of.'", keeper, obj, ch, TO_VICT);
                        if (webgate_has_web_desc(ch))
                        {
                                char msg[MAX_STRING_LENGTH];
                                snprintf(msg, sizeof(msg), "Sorry, %s is something I have only one of.", obj->short_descr);
                                webgate_send_shop_inventory_safe(ch, keeper, msg);
                        }
                        return;
                }

                ch->plat = buyer_balance.plat;
                ch->gold = buyer_balance.gold;
                ch->silver = buyer_balance.silver;
                ch->copper = buyer_balance.copper;
                ch->coin_weight = buyer_balance.coin_weight;

                if (ch->pcdata->fame < 400)
                        act("$n nods solemnly at you.", keeper, NULL, ch, TO_VICT);

                else if (ch->pcdata->fame < 700)
                        act("$n tells you 'I have heard rumors of your courage.'",
                            keeper, NULL, ch, TO_VICT);

                else if (ch->pcdata->fame < 1000)
                        act("$n tells you 'I have heard many rumors of your battles.'",
                            keeper, NULL, ch, TO_VICT);

                else if (ch->pcdata->fame < 1300)
                        act("$n smiles happily at you.", keeper, NULL, ch, TO_VICT);

                else if (ch->pcdata->fame < 1600)
                        act("$n grins broadly, recognising you immediately.",
                            keeper, NULL, ch, TO_VICT);

                else
                        act("$n tells you 'You are a legend to us $N!'", keeper, NULL,
                            ch, TO_VICT);

                if (item_count == 1)
                {
                        act("$n buys $p.", ch, obj, NULL, TO_ROOM);
                        act("You buy $p.", ch, obj, NULL, TO_CHAR);
                }
                else
                {
                        char buf[MAX_STRING_LENGTH];
                        sprintf(buf, "$n buys %d of $p.", item_count);
                        act(buf, ch, obj, NULL, TO_ROOM);
                        sprintf(buf, "You buy %d of $p.", item_count);
                        act(buf, ch, obj, NULL, TO_CHAR);
                }

                report_shop_payment(ch, tender, change);

                if (ch->pcdata->fame < 200 || discount == 0)
                        act("$n places the coins in $s purse.", keeper, NULL, ch, TO_VICT);

                else if (ch->pcdata->fame < 500)
                {
                        sprintf(buf, "You get a %2d%% discount for your valour.\n\r",
                                discount);
                        send_to_char(buf, ch);
                }

                else if (discount < 50)
                {
                        sprintf(buf, "You receive a %2d%% off for you Heroic deeds!!\n\r",
                                discount);
                        send_to_char(buf, ch);
                }

                else
                {
                        act("$n is so excited you are in his store, he only charges you half price!\n\r",
                            keeper, NULL, ch, TO_VICT);
                }

                /* coins_to_char(total_cost, keeper, COINS_ADD); */

                if (IS_SET(obj->extra_flags, ITEM_INVENTORY))
                {
                        for (; item_count > 0; item_count--)
                        {
                                obj = create_object(obj->pIndexData, obj->level, "common", CREATED_NO_RANDOMISER);
                                obj_to_char(obj, ch);
                        }
                }
                else
                {
                        obj_from_char(obj);
                        obj_to_char(obj, ch);
                }

                /* Trigger inventory update for web clients */
                if (ch->desc)
                {
                        extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                        webgate_send_char_inventory_for_desc(ch->desc);
                }
        }
}

/* Keep complete rows together and reserve space for a truncation notice. */
static const char shop_list_omitted[] =
        "Some entries could not be displayed.\n\r";

static bool append_shop_list_row(char *list, size_t capacity, size_t *used,
                                 const char *row)
{
        size_t length = strlen(row);

        if (*used >= capacity || length >= capacity - *used)
                return FALSE;

        memcpy(list + *used, row, length + 1);
        *used += length;
        return TRUE;
}

void do_list(CHAR_DATA *ch, char *argument)
{
        char buf[MAX_STRING_LENGTH];
        char buf1[MAX_STRING_LENGTH * 4];

        const char pet_header[] = "{d[{WLvl  Price{d]{W  Creature for sale{x\n\r";
        const char item_header[] = "{d[{WLvl Price{d]{W  Item for sale{x\n\r";
        const size_t capacity = sizeof(buf1) - sizeof(shop_list_omitted) + 1;
        size_t used = 0;
        int row_length;
        bool omitted = FALSE;

        buf1[0] = '\0';

        if (IS_SET(ch->in_room->room_flags, ROOM_PET_SHOP))
        {
                CHAR_DATA *pet;
                ROOM_INDEX_DATA *pRoomIndexNext;
                bool found;

                pRoomIndexNext = get_room_index(ch->in_room->vnum + 1);

                if (!pRoomIndexNext)
                {
                        bug("Do_list: bad pet shop at vnum %d.", ch->in_room->vnum);
                        send_to_char("You can't do that here.\n\r", ch);
                        return;
                }

                found = FALSE;

                for (pet = pRoomIndexNext->people; pet; pet = pet->next_in_room)
                {
                        if (IS_NPC(pet) && pet->pIndexData
                        && IS_SET(pet->act, ACT_PET))
                        {
                                if (!found)
                                {
                                        found = TRUE;
                                        append_shop_list_row(buf1, capacity,
                                                             &used, pet_header);
                                }
                                if (IS_TARGET_MODE(ch)
                                &&  pet->target_id != 0)
                                {
                                        row_length = snprintf(
                                                buf,
                                                sizeof(buf),
                                                "{d[{x{w%3d %6d{d]{x [#%llu] %s\n\r",
                                                pet->level,
                                                10 * pet->level * pet->level,
                                                (unsigned long long)pet->target_id,
                                                pet->short_descr);
                                }
                                else
                                {
                                        row_length = snprintf(
                                                buf,
                                                sizeof(buf),
                                                "{d[{x{w%3d %6d{d]{x  %s\n\r",
                                                pet->level,
                                                10 * pet->level * pet->level,
                                                pet->short_descr);
                                }
                                if (row_length < 0
                                || (size_t)row_length >= sizeof(buf))
                                {
                                        omitted = TRUE;
                                        continue;
                                }
                                if (!append_shop_list_row(buf1, capacity,
                                                          &used, buf))
                                {
                                        omitted = TRUE;
                                        break;
                                }
                        }
                }
                if (!found)
                        send_to_char("Sorry, we're out of pets right now.\n\r", ch);

                if (omitted)
                        append_shop_list_row(buf1, sizeof(buf1), &used,
                                             shop_list_omitted);
                if (found)
                        send_to_char_paged(buf1, ch);
                return;
        }
        else
        {
                OBJ_DATA *obj;
                CHAR_DATA *keeper;
                char arg[MAX_INPUT_LENGTH];
                int cost;
                bool found;
                uint64_t target_id;
                bool by_target_id;

                one_argument(argument, arg);
                by_target_id = parse_target_id(arg, &target_id);

                if (!(keeper = find_keeper(ch)))
                        return;

                found = FALSE;

                for (obj = keeper->carrying; obj; obj = obj->next_content)
                {
                        if (obj->wear_loc != WEAR_NONE || (cost = get_cost(keeper, obj, TRUE)) < 0)
                                continue;

                        if (can_see_obj(ch, obj)
                        &&  (arg[0] == '\0'
                            || (by_target_id
                                && obj->target_id == target_id)
                            || (!by_target_id
                                && is_name(arg, obj->name))))
                        {
                                if (!found)
                                {
                                        found = TRUE;
                                        append_shop_list_row(buf1, capacity,
                                                             &used, item_header);
                                }

                                if (IS_TARGET_MODE(ch)
                                &&  obj->target_id != 0)
                                {
                                        row_length = snprintf(
                                                buf,
                                                sizeof(buf),
                                                "{d[{x{w%3d %5d{d]{x [#%llu] %s\n\r",
                                                obj->level,
                                                cost,
                                                (unsigned long long)obj->target_id,
                                                obj->short_descr);
                                }
                                else
                                {
                                        row_length = snprintf(
                                                buf,
                                                sizeof(buf),
                                                "{d[{x{w%3d %5d{d]{x  %s\n\r",
                                                obj->level,
                                                cost,
                                                obj->short_descr);
                                }

                                if (row_length < 0
                                || (size_t)row_length >= sizeof(buf))
                                {
                                        omitted = TRUE;
                                        continue;
                                }
                                if (!append_shop_list_row(buf1, capacity,
                                                          &used, buf))
                                {
                                        omitted = TRUE;
                                        break;
                                }
                        }
                }

                if (!found)
                {
                        if (arg[0] == '\0')
                                send_to_char("You can't buy anything here.\n\r", ch);
                        else
                                send_to_char("You can't buy that here.\n\r", ch);
                        return;
                }

                if (omitted)
                        append_shop_list_row(buf1, sizeof(buf1), &used,
                                             shop_list_omitted);
                if (found)
                        send_to_char_paged(buf1, ch);

                /* Send shop inventory to web client via GMCP */
                if (webgate_has_web_desc(ch))
                        webgate_send_shop_inventory_safe(ch, keeper, NULL);

                return;
        }
}

void do_sell(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *keeper;
        CHAR_DATA seller_balance;
        CHAR_DATA keeper_balance;
        char buf[MAX_STRING_LENGTH];
        char arg[MAX_INPUT_LENGTH];
        int cost, repayment;
        int paid[SHOP_COIN_TYPES];
        char coin_text[128];

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Sell what?\n\r", ch);
                return;
        }

        if (!(keeper = find_keeper(ch)))
                return;

        if (!(obj = get_obj_carry(ch, arg)))
        {
                act("$n tells you 'You don't have that item'.", keeper, NULL, ch, TO_VICT);
                ch->reply = keeper;
                if (webgate_has_web_desc(ch))
                        webgate_send_shop_inventory_safe(ch, keeper, "You don't have that item.");
                return;
        }

        if (!can_drop_obj(ch, obj))
        {
                send_to_char("You can't let go of it.\n\r", ch);
                if (webgate_has_web_desc(ch))
                        webgate_send_shop_inventory_safe(ch, keeper, "You can't let go of it.");
                return;
        }

        if (obj->owner[0] != '\0')
        {
                act("$n looks uninterested in $p.", keeper, obj, ch, TO_VICT);
                if (webgate_has_web_desc(ch))
                {
                        char msg[MAX_STRING_LENGTH];
                        snprintf(msg, sizeof(msg), "%s looks uninterested in %s.", keeper->short_descr, obj->short_descr);
                        webgate_send_shop_inventory_safe(ch, keeper, msg);
                }
                return;
        }

        if (IS_SET(obj->extra_flags, ITEM_DONATED))
        {
                send_to_char("You can't sell a donated item.\n\r", ch);
                if (webgate_has_web_desc(ch))
                        webgate_send_shop_inventory_safe(ch, keeper, "You can't sell a donated item.");
                return;
        }

        if (!can_see_obj(keeper, obj))
        {
                act("$n tells you 'I can't see that item'.", keeper, NULL, ch, TO_VICT);
                ch->reply = keeper;
                if (webgate_has_web_desc(ch))
                        webgate_send_shop_inventory_safe(ch, keeper, "I can't see that item.");
                return;
        }

        if ((cost = get_cost(keeper, obj, FALSE)) <= 0)
        {
                act("$n looks uninterested in $p.", keeper, obj, ch, TO_VICT);
                if (webgate_has_web_desc(ch))
                {
                        char msg[MAX_STRING_LENGTH];
                        snprintf(msg, sizeof(msg), "%s looks uninterested in %s.", keeper->short_descr, obj->short_descr);
                        webgate_send_shop_inventory_safe(ch, keeper, msg);
                }
                return;
        }

        if (IS_SET(obj->extra_flags, ITEM_POISONED))
        {
                act("$n tells you 'I won't buy that!  It's poisoned!'",
                    keeper, NULL, ch, TO_VICT);
                ch->reply = keeper;
                if (webgate_has_web_desc(ch))
                        webgate_send_shop_inventory_safe(ch, keeper, "I won't buy that! It's poisoned!");
                return;
        }

        /* Plan both wallets before transferring the item or repaying a loan. */
        seller_balance = *ch;
        repayment = !IS_NPC(ch) && ch->pcdata->bank < 0 ? cost / 2 : 0;
        if (!coins_to_char(cost - repayment, &seller_balance, COINS_ADD))
        {
                send_to_char("You cannot carry that many coins.\n\r", ch);
                if (webgate_has_web_desc(ch))
                        webgate_send_shop_inventory_safe(ch, keeper,
                                "You cannot carry that many coins.");
                return;
        }

        keeper_balance = keeper == ch ? seller_balance : *keeper;
        if (total_coins_char(&keeper_balance) < cost)
        {
                if (!coins_to_char(0, &keeper_balance, COINS_REPLACE))
                        return;
        }
        else if (!coins_from_char(cost, &keeper_balance))
        {
                send_to_char("That sale cannot be completed.\n\r", ch);
                return;
        }

        ch->plat = seller_balance.plat;
        ch->gold = seller_balance.gold;
        ch->silver = seller_balance.silver;
        ch->copper = seller_balance.copper;
        calc_coin_weight(ch);
        keeper->plat = keeper_balance.plat;
        keeper->gold = keeper_balance.gold;
        keeper->silver = keeper_balance.silver;
        keeper->copper = keeper_balance.copper;
        calc_coin_weight(keeper);

        act("You sell $p.", ch, obj, NULL, TO_CHAR);
        split_trade_coins(cost - repayment, paid);
        format_trade_coins(coin_text, sizeof coin_text, paid);
        snprintf(buf, sizeof buf, "$n pays you %s.", coin_text);
        act(buf, keeper, NULL, ch, TO_VICT);
        act("$n sells $p.", ch, obj, NULL, TO_ROOM);

        if (repayment > 0)
        {
                snprintf(buf, sizeof(buf), "$n tells you 'I am sending %d copper to the bank for your loan.'",
                         repayment);
                act(buf, keeper, NULL, ch, TO_VICT);
                ch->reply = keeper;
                ch->pcdata->bank += repayment;
        }

        if (obj->item_type == ITEM_TRASH)
                extract_obj(obj);
        else
        {
                obj_from_char(obj);
                obj_to_char(obj, keeper);
        }

        /* Trigger inventory update for web clients */
        if (ch->desc)
        {
                extern void webgate_send_char_inventory_for_desc(DESCRIPTOR_DATA * d);
                webgate_send_char_inventory_for_desc(ch->desc);
        }

        return;
}

void do_value(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *keeper;
        char buf[MAX_STRING_LENGTH];
        char arg[MAX_INPUT_LENGTH];
        int cost;

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Value what?\n\r", ch);
                return;
        }

        if (!(keeper = find_keeper(ch)))
                return;

        if (!(obj = get_obj_carry(ch, arg)))
        {
                act("$n tells you 'You don't have that item'.", keeper, NULL, ch, TO_VICT);
                ch->reply = keeper;
                return;
        }

        if (!can_drop_obj(ch, obj))
        {
                send_to_char("You can't let go of it.\n\r", ch);
                return;
        }

        if (obj->owner[0] != '\0')
        {
                act("$n looks uninterested in $p.", keeper, obj, ch, TO_VICT);
                return;
        }

        if (IS_SET(obj->extra_flags, ITEM_DONATED))
        {
                send_to_char("You can't sell a donated item.\n\r", ch);
                return;
        }

        if (!can_see_obj(keeper, obj))
        {
                act("$n tells you 'You are offering me an imaginary object!?!?'.",
                    keeper, NULL, ch, TO_VICT);
                ch->reply = keeper;
                return;
        }

        if ((cost = get_cost(keeper, obj, FALSE)) <= 0)
        {
                act("$n looks uninterested in $p.", keeper, obj, ch, TO_VICT);
                return;
        }

        if (IS_SET(obj->extra_flags, ITEM_POISONED))
        {
                act("$n tells you 'I won't buy that!  It's poisoned!'",
                    keeper, NULL, ch, TO_VICT);
                ch->reply = keeper;
                return;
        }

        sprintf(buf, "$n tells you 'I'll give you %d coins for $p'.", cost);
        act(buf, keeper, obj, ch, TO_VICT);
        ch->reply = keeper;

        return;
}

/* Poison weapon by Thelonius for EnvyMud */
void do_poison_weapon(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *pobj = NULL;
        OBJ_DATA *wobj = NULL;
        char arg[MAX_INPUT_LENGTH];
        bool in_c_room;
        int obj_craft_bonus;
        int mod_room_bonus;

        in_c_room = FALSE;

        obj_craft_bonus = get_craft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_POISON_WEAPON + obj_craft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_CRAFT))
        {
                in_c_room = TRUE;
        }

        if (IS_NPC(ch))
                return;

        if (!CAN_DO(ch, gsn_poison_weapon))
        {
                send_to_char("What do you think you are, a thief?\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("What are you trying to poison?\n\r", ch);
                return;
        }

        if (ch->fighting)
        {
                send_to_char("While you're fighting?  Nice try.\n\r", ch);
                return;
        }

        if (!(obj = get_obj_carry(ch, arg)))
        {
                send_to_char("You do not have that weapon.\n\r", ch);
                return;
        }

        if (!is_bladed_weapon(obj))
        {
                send_to_char("You can only poison bladed weapons.\n\r", ch);
                return;
        }

        if (IS_OBJ_STAT(obj, ITEM_POISONED))
        {
                send_to_char("That weapon is already poisoned.\n\r", ch);
                return;
        }

        for (pobj = ch->carrying; pobj; pobj = pobj->next_content)
        {
                if (pobj->item_type == ITEM_POISON_POWDER)
                        break;
        }

        if (!pobj)
        {
                send_to_char("You do not have any poison powder.\n\r", ch);
                return;
        }

        for (wobj = ch->carrying; wobj; wobj = wobj->next_content)
        {
                if (wobj->item_type == ITEM_DRINK_CON && wobj->value[1] > 0 && wobj->value[2] == 0)
                        break;
        }

        if (!wobj)
        {
                send_to_char("You have no water to mix with the powder.\n\r", ch);
                return;
        }

        if (get_curr_dex(ch) < 20 || ch->pcdata->condition[COND_DRUNK] > 0)
        {
                send_to_char("Your hands aren't steady enough to properly mix the poison.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
        {
                send_to_char("Your arms are too badly damaged to coordinate this task.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You can't remember how to do that.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, skill_table[gsn_poison_weapon].beats);

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA) && (number_percent() >= (ch->pcdata->learned[gsn_poison_weapon] / 2)))
        {
                send_to_char("You fail due to clumsiness and spill some on yourself.  Ouch!\n\r", ch);
                act("$n spills the poison all over!", ch, NULL, NULL, TO_ROOM);
                damage(ch, ch, ch->level, gsn_poison_weapon, FALSE);
                extract_obj(pobj);
                extract_obj(wobj);
                return;
        }

        if (number_percent() >= ch->pcdata->learned[gsn_poison_weapon])
        {
                send_to_char("You failed and spill some on yourself.  Ouch!\n\r", ch);
                act("$n spills the poison all over!", ch, NULL, NULL, TO_ROOM);
                damage(ch, ch, ch->level, gsn_poison_weapon, FALSE);
                extract_obj(pobj);
                extract_obj(wobj);
                return;
        }

        if (in_c_room)
                send_to_char("{CYour use of specialised tools improves the longevity of your poison!\n\r{x", ch);

        act("You pour poison over $p, which glistens wickedly!", ch, obj, NULL, TO_CHAR);
        act("$n pours poison over $p, which glistens wickedly!", ch, obj, NULL, TO_ROOM);

        SET_BIT(obj->extra_flags, ITEM_POISONED);
        set_obj_owner(obj, ch->name);
        obj->timer = (in_c_room) ? 30 + ((ch->level * mod_room_bonus) / 100) * 2 : 30 + ch->level * 2;
        obj->timermax = (in_c_room) ? 30 + ((ch->level * mod_room_bonus) / 100) * 2 : 30 + ch->level * 2;

        act("The remainder of the poison eats through $p.", ch, wobj, NULL, TO_CHAR);
        act("The remainder of the poison eats through $p.", ch, wobj, NULL, TO_ROOM);
        extract_obj(pobj);
        extract_obj(wobj);
}

void do_bladethirst(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *pobj;
        OBJ_DATA *wobj;
        AFFECT_DATA *paf;
        char arg[MAX_INPUT_LENGTH];
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_BLADETHIRST + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (IS_NPC(ch))
                return;

        if (!CAN_DO(ch, gsn_bladethirst))
        {
                send_to_char("What do you think you are, a necromancer?\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("What weapon do you want to use?\n\r", ch);
                return;
        }

        if (ch->fighting)
        {
                send_to_char("While you're fighting?  Nice try.\n\r", ch);
                return;
        }

        if (!(obj = get_obj_carry(ch, arg)))
        {
                send_to_char("You do not have that weapon.\n\r", ch);
                return;
        }

        if (!is_bladed_weapon(obj))
        {
                send_to_char("You must have a bladed weapon.\n\r", ch);
                return;
        }

        if (IS_OBJ_STAT(obj, ITEM_BLADE_THIRST))
        {
                send_to_char("That weapon is already thirsty.\n\r", ch);
                return;
        }

        for (pobj = ch->carrying; pobj; pobj = pobj->next_content)
        {
                if (pobj->item_type == ITEM_MITHRIL)
                        break;
        }

        if (!pobj)
        {
                send_to_char("You do not have the mithril.\n\r", ch);
                return;
        }

        for (wobj = ch->carrying; wobj; wobj = wobj->next_content)
        {
                if (wobj->item_type == ITEM_DRINK_CON && wobj->value[1] > 0 && wobj->value[2] == 13)
                        break;
        }

        if (!wobj)
        {
                send_to_char("You need some blood for this skill.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, skill_table[gsn_bladethirst].beats);

        if (number_percent() > ch->pcdata->learned[gsn_bladethirst])
        {
                send_to_char("You failed and spill some on yourself.  Ouch!\n\r", ch);
                damage(ch, ch, ch->level * 2, gsn_bladethirst, FALSE);
                act("$n spills the blade thirst liquid all over!", ch, NULL, NULL, TO_ROOM);
                extract_obj(pobj);
                extract_obj(wobj);
                return;
        }

        act("You mix $p in $P, creating an evil looking potion!",
            ch, pobj, wobj, TO_CHAR);
        act("$n mixes $p in $P, creating an evil looking potion!",
            ch, pobj, wobj, TO_ROOM);

        if (in_sc_room)
                send_to_char("{MYour use of spellcrafting resources improves your potion's potency!{x\n\r", ch);

        act("You pour the potion over $p, which glistens wickedly!",
            ch, obj, NULL, TO_CHAR);
        act("$n pours the potion over $p, which glistens wickedly!",
            ch, obj, NULL, TO_ROOM);

        SET_BIT(obj->extra_flags, ITEM_BLADE_THIRST);
        set_obj_owner(obj, ch->name);
        obj->timer = (in_sc_room) ? 60 + (ch->level / 15) * (30 * mod_room_bonus / 100) : 60 + (ch->level / 15) * 30;
        obj->timermax = (in_sc_room) ? 60 + (ch->level / 15) * (30 * mod_room_bonus / 100) : 60 + (ch->level / 15) * 30;

        act("The remainder of the potion eats through $p.", ch, wobj, NULL, TO_CHAR);
        act("The remainder of the potion eats through $p.", ch, wobj, NULL, TO_ROOM);
        extract_obj(pobj);
        extract_obj(wobj);

        if (!affect_free)
        {
                paf = alloc_perm(sizeof(*paf));
        }
        else
        {
                paf = affect_free;
                affect_free = affect_free->next;
        }

        paf->type = -1;
        paf->duration = -1;
        paf->location = APPLY_DAMROLL;
        paf->modifier = (in_sc_room) ? 2 + (long long)ch->level * mod_room_bonus / 500 : 2 + ch->level / 5;
        paf->bitvector = 0;
        paf->next = obj->affected;
        obj->affected = paf;
}

static void mark_donated_recursive(OBJ_DATA *obj)
{
        OBJ_DATA *content;

        SET_BIT(obj->extra_flags, ITEM_DONATED);
        for (content = obj->contains; content; content = content->next_content)
                mark_donated_recursive(content);
}

void do_donate(CHAR_DATA *ch, char *argument)
{
        ROOM_INDEX_DATA *pRoomIndex;
        char arg[MAX_INPUT_LENGTH];
        OBJ_DATA *obj;
        OBJ_DATA *obj_next;
        bool found;

        argument = one_argument(argument, arg);
        pRoomIndex = get_room_index(ROOM_VNUM_DONATION);

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (arg[0] == '\0')
        {
                send_to_char("Donate what?\n\r", ch);
                return;
        }

        if (str_cmp(arg, "all") && str_prefix("all.", arg))
        {
                if (!(obj = get_obj_carry(ch, arg)))
                {
                        send_to_char("You do not have that item.\n\r", ch);
                        return;
                }

                if (IS_SET(obj->extra_flags, ITEM_NODROP))
                {
                        send_to_char("You can't let go of it!\n\r", ch);
                        return;
                }

                if (IS_SET(obj->extra_flags, ITEM_CURSED))
                {
                        send_to_char("It is oddly resistant to being donated.\n\r", ch);
                        return;
                }

                if (obj->item_type == ITEM_WEAPON)
                {
                        if (obj->level <= 5)
                                pRoomIndex = get_room_index(ROOM_VNUM_DONATION_5);
                        else
                                pRoomIndex = get_room_index(ROOM_VNUM_DONATION_1);
                }

                else if (obj->item_type == ITEM_ARMOR)
                {
                        if (obj->level <= 5)
                                pRoomIndex = get_room_index(ROOM_VNUM_DONATION_5);
                        else
                                pRoomIndex = get_room_index(ROOM_VNUM_DONATION_2);
                }

                else if (obj->item_type == ITEM_TRASH || obj->item_type == ITEM_FURNITURE || obj->item_type == ITEM_CORPSE_NPC || obj->item_type == ITEM_REMAINS)
                {
                        pRoomIndex = get_room_index(ROOM_VNUM_DONATION_4);
                }

                else
                        pRoomIndex = get_room_index(ROOM_VNUM_DONATION_3);

                obj_from_char(obj);
                obj_to_room(obj, pRoomIndex);
                mark_donated_recursive(obj);

                act("$n donates $p.", ch, obj, NULL, TO_ROOM);
                act("You donate $p.", ch, obj, NULL, TO_CHAR);

                act_at_room("$p appears suddenly before falling to the floor!",
                            ch, obj, NULL, TO_ROOM, pRoomIndex);
        }
        else
        {
                /* 'donate all' or 'donate all.obj' */
                found = FALSE;

                for (obj = ch->carrying; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;

                        if ((arg[3] == '\0' || is_name(&arg[4], obj->name)) && can_see_obj(ch, obj) && obj->wear_loc == WEAR_NONE && can_drop_obj(ch, obj))
                        {
                                if (IS_SET(obj->extra_flags, ITEM_NODROP))
                                {
                                        send_to_char("You can't let go of that!\n\r", ch);
                                        return;
                                }

                                if (IS_SET(obj->extra_flags, ITEM_CURSED))
                                {
                                        send_to_char("It is oddly resistant to being donated.\n\r", ch);
                                        return;
                                }

                                if (obj->item_type == ITEM_WEAPON)
                                {
                                        if (obj->level <= 5)
                                                pRoomIndex = get_room_index(ROOM_VNUM_DONATION_5);
                                        else
                                                pRoomIndex = get_room_index(ROOM_VNUM_DONATION_1);
                                }

                                else if (obj->item_type == ITEM_ARMOR)
                                {
                                        if (obj->level <= 5)
                                                pRoomIndex = get_room_index(ROOM_VNUM_DONATION_5);
                                        else
                                                pRoomIndex = get_room_index(ROOM_VNUM_DONATION_2);
                                }

                                else if (obj->item_type == ITEM_TRASH || obj->item_type == ITEM_FURNITURE || obj->item_type == ITEM_CORPSE_NPC || obj->item_type == ITEM_REMAINS)
                                {
                                        pRoomIndex = get_room_index(ROOM_VNUM_DONATION_4);
                                }

                                else
                                        pRoomIndex = get_room_index(ROOM_VNUM_DONATION_3);

                                found = TRUE;
                                obj_from_char(obj);
                                obj_to_room(obj, pRoomIndex);
                                mark_donated_recursive(obj);
                                act("$n donates $p.", ch, obj, NULL, TO_ROOM);
                                act("You donate $p.", ch, obj, NULL, TO_CHAR);

                                act_at_room("$p appears suddenly before falling to the floor!",
                                            ch, obj, NULL, TO_ROOM, pRoomIndex);
                        }
                }

                if (!found)
                {
                        if (arg[3] == '\0')
                                act("You are not carrying anything.", ch, NULL, NULL, TO_CHAR);
                        else
                                act("You are not carrying any $T.", ch, NULL, &arg[4], TO_CHAR);
                }
        }

        return;
}

/* Reject invalid imprints before brew/scribe can alter or destroy the item.
 * Keep spell_imprint's attempt rolls and costs unchanged. */
static bool can_craft_imprint(CHAR_DATA *ch, OBJ_DATA *obj, int sn)
{
        int i, sp_slot;

        if (skill_table[sn].spell_fun == spell_null)
        {
                send_to_char("That is not a spell.\n\r", ch);
                return FALSE;
        }

        if (ch->pcdata->learned[sn] <= 0)
        {
                send_to_char("You don't know any spells by that name.\n\r", ch);
                return FALSE;
        }

        if (gateway_spell(sn))
        {
                send_to_char("You must cast that spell yourself with a warp stone.\n\r", ch);
                return FALSE;
        }

        /* QUAFF cannot supply a separate object target. */
        if (obj->item_type == ITEM_POTION
        &&  (skill_table[sn].target == TAR_OBJ_INV
             || skill_table[sn].target == TAR_OBJ_ROOM))
        {
                send_to_char("You can't brew a spell that targets an object.\n\r", ch);
                return FALSE;
        }

        /* Item casting does not implement room-object spell targets. */
        if (obj->item_type == ITEM_SCROLL && skill_table[sn].target == TAR_OBJ_ROOM)
        {
                send_to_char("You can't scribe a spell that targets an object in the room.\n\r", ch);
                return FALSE;
        }

        for (sp_slot = i = 1; i < 4; i++)
        {
                if (obj->value[i] != -1)
                        sp_slot++;
        }

        if (sp_slot > 3)
        {
                act("$p cannot contain any more spells.", ch, obj, NULL, TO_CHAR);
                return FALSE;
        }

        if (ch->mana < 4 * mana_cost(ch, sn))
        {
                send_to_char("You don't have enough mana.\n\r", ch);
                return FALSE;
        }

        return TRUE;
}

void do_brew(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        OBJ_DATA *obj;
        int sn;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_BREW + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (IS_NPC(ch))
                return;

        if (!CAN_DO(ch, gsn_brew))
        {
                send_to_char("You do not know how to brew potions.\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Brew what spell?\n\r", ch);
                return;
        }

        for (obj = ch->carrying; obj; obj = obj->next_content)
        {
                if (obj->item_type == ITEM_POTION && obj->wear_loc == WEAR_HOLD)
                        break;
        }

        if (!obj)
        {
                send_to_char("You are not holding a vial.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You can't remember how to do that.\n\r", ch);
                return;
        }

        if ((sn = class_fireshield(ch, skill_lookup(arg))) < 0)
        {
                send_to_char("You don't know any spells by that name.\n\r", ch);
                return;
        }

        if (!can_craft_imprint(ch, obj, sn))
                return;

        send_to_char("You focus your mind's energies...\n\r", ch);
        act("$n begins preparing a potion.", ch, obj, NULL, TO_ROOM);
        WAIT_STATE(ch, skill_table[gsn_brew].beats);

        if (number_percent() > ch->pcdata->learned[gsn_brew] || number_percent() > ((get_curr_int(ch) - 13) * 5 + (get_curr_wis(ch) - 13) * 3))
        {
                act("$p explodes violently!", ch, obj, NULL, TO_CHAR);
                act("$p explodes violently!", ch, obj, NULL, TO_ROOM);
                spell_acid_blast(skill_lookup("acid blast"), ((ch->level / 4) * 3), ch, ch);
                extract_obj(obj);
                return;
        }

        if (in_sc_room)
                send_to_char("{MYour brew's strength will be increased by the use of spellcrafting resources!{x\n\r", ch);

        if (!spell_imprint(sn, ch->level, ch, obj))
                return;

        obj->level = ch->level;
        obj->value[0] = (in_sc_room) ? (ch->level / 2 * mod_room_bonus) / 100 : ch->level / 2;

        if (skill_table[sn].target == TAR_CHAR_SELF)
        {
                set_obj_owner(obj, ch->name);
        }
}

void do_scribe(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        OBJ_DATA *obj;
        int sn;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_SCRIBE + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (IS_NPC(ch))
                return;

        if (!CAN_DO(ch, gsn_scribe))
        {
                send_to_char("You do not know how to scribe scrolls.\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Scribe what spell?\n\r", ch);
                return;
        }

        for (obj = ch->carrying; obj; obj = obj->next_content)
        {
                if (obj->item_type == ITEM_SCROLL && obj->wear_loc == WEAR_HOLD)
                        break;
        }
        if (!obj)
        {
                send_to_char("You are not holding a parchment.\n\r", ch);
                return;
        }

        if ((sn = class_fireshield(ch, skill_lookup(arg))) < 0)
        {
                send_to_char("You don't know any spells by that name.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You can't remember how to do that.\n\r", ch);
                return;
        }

        if (!can_craft_imprint(ch, obj, sn))
                return;

        act("$n begins writing a scroll.", ch, obj, NULL, TO_ROOM);
        WAIT_STATE(ch, skill_table[gsn_scribe].beats);

        if (number_percent() > ch->pcdata->learned[gsn_scribe] || number_percent() > ((get_curr_int(ch) - 13) * 5 + (get_curr_wis(ch) - 13) * 3))
        {
                act("$p bursts in flames!", ch, obj, NULL, TO_CHAR);
                act("$p bursts in flames!", ch, obj, NULL, TO_ROOM);
                spell_fireball(skill_lookup("fireball"), ch->level, ch, ch);
                extract_obj(obj);
                return;
        }

        if (in_sc_room)
                send_to_char("{MYour scroll's power will be increased by the use of spellcrafting resources!{x\n\r", ch);

        if (!spell_imprint(sn, ch->level, ch, obj))
                return;

        obj->level = ch->level;
        obj->value[0] = (in_sc_room) ? (ch->level / 2 * mod_room_bonus) / 100 : ch->level / 2;

        if (skill_table[sn].target == TAR_CHAR_SELF)
        {
                set_obj_owner(obj, ch->name);
        }
}

void do_auction(CHAR_DATA *ch, char *argument)
{
        /*
         * All bids are now in platinum.
         * auction->bet and auction->reserve are *platinum* amounts.
         */

        OBJ_DATA *obj;
        OBJ_DATA *wobj;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (IS_NPC(ch))
                return;

        if (arg1[0] == '\0')
        {
                if (auction->item)
                {
                        sprintf(buf, "The following item is being auctioned: %s.\n\r\n\r",
                                auction->item->short_descr);
                        send_to_char(buf, ch);

                        spell_identify(0, LEVEL_HERO, ch, auction->item);

                        if (auction->bet > 0)
                                sprintf(buf, "\n\rCurrent bid on this item is {W%d{x platinum.\n\r",
                                        auction->bet);
                        else
                                sprintf(buf, "\n\rNo bids on this item have been received.\n\r"
                                             "The reserve price for this item is %d platinum.\n\r",
                                        auction->reserve);

                        send_to_char(buf, ch);

                        if (ch->level > LEVEL_HERO && auction->buyer)
                        {
                                sprintf(buf, "Seller: %s.  Bidder: %s.  Round: %d.\n\r",
                                        auction->seller->name,
                                        auction->buyer->name,
                                        auction->going + 1);
                                send_to_char(buf, ch);

                                sprintf(buf, "Time left in round: %d.\n\r", auction->pulse);
                                send_to_char(buf, ch);
                        }
                }
                else
                        send_to_char("Auction what item?\n\r", ch);

                return;
        }

        if (ch->level > LEVEL_HERO && !str_cmp(arg1, "stop"))
        {
                if (!auction->item)
                {
                        send_to_char("There is no auction to stop.\n\r", ch);
                        return;
                }
                else
                {
                        if (!refund_auction_bid())
                                return;

                        sprintf(buf, "Sale of %s has been stopped and the item confiscated.",
                                auction->item->short_descr);
                        talk_auction(buf);

                        obj_to_char(auction->item, ch);
                        memset(auction, 0, sizeof(*auction));

                        return;
                }
        }

        if (!str_cmp(arg1, "bet"))
        {
                /*
                if (ch->level > LEVEL_HERO)
                {
                        send_to_char("Immortals may not bet in auctions.\n\r", ch);
                        return;
                }
                Removed 2/3/22 by Owl. imms do what they want.
                */

                if (auction->item)
                {
                        int newbet;
                        int payment;
                        bool raising;
                        bool use_bank_for_bet;

                        if (arg2[0] == '\0')
                        {
                                send_to_char("Bet how much?\n\r", ch);
                                return;
                        }

                        /* newbet is bet in platinum */
                        newbet = parsebet(auction->bet, arg2);

                        if (ch == auction->seller)
                        {
                                send_to_char("You can't bid on your own item.\n\r", ch);
                                return;
                        }

                        if (newbet < auction->reserve)
                        {
                                sprintf(buf, "You must meet the reserve price of %d platinum.\n\r",
                                        auction->reserve);
                                send_to_char(buf, ch);
                                return;
                        }

                        if (newbet < auction->bet + 5 && auction->bet > 0)
                        {
                                send_to_char("You must bid at least 5 platinum coins over the current bet.\n\r", ch);
                                return;
                        }

                        if (newbet > 1000000)
                        {
                                send_to_char("You can not bid more than one million platinum.\n\r", ch);
                                return;
                        }

                        raising = ch == auction->buyer;
                        payment = (newbet - (raising ? auction->bet : 0))
                                * COIN_PLAT;

                        /* Try the bank first, then carried coins. */
                        if (payment <= ch->pcdata->bank)
                        {
                                use_bank_for_bet = TRUE;
                        }
                        else if (payment <= total_coins_char(ch)
                                 && can_receive_coins(0, ch))
                        {
                                use_bank_for_bet = FALSE;
                        }
                        else
                        {
                                send_to_char("You don't have that much money!\n\r", ch);
                                return;
                        }

                        /* A raise keeps existing escrow and charges only the increase. */
                        if (!raising && !refund_auction_bid())
                                return;

                        if (use_bank_for_bet)
                        {
                                ch->pcdata->bank -= payment;
                                auction->bank_bet += payment / COIN_PLAT;
                        }
                        else if (!coins_from_char(payment, ch))
                                return;

                        auction->buyer = ch;
                        auction->bet = newbet;
                        auction->going = 0;
                        auction->pulse = PULSE_AUCTION;

                        sprintf(buf, "A bet of %d platinum has been received on %s.",
                                newbet,
                                auction->item->short_descr);
                        talk_auction(buf);
                }
                else
                        send_to_char("There isn't anything being auctioned right now.\n\r", ch);

                return;
        }

        /*
        if (ch->level > LEVEL_HERO)
        {
                send_to_char("Immortals may not auction items.\n\r", ch);
                return;
        }
        Removed 2/3/22 by Owl. imms do what they want.
        */

        for (wobj = ch->carrying; wobj; wobj = wobj->next_content)
        {
                if (wobj->item_type == ITEM_AUCTION_TICKET)
                        break;
        }

        if (!wobj)
        {
                send_to_char("You need an auction ticket to sell an item.\n\r", ch);
                return;
        }

        if (!(obj = get_obj_carry(ch, arg1)))
        {
                send_to_char("You do not have that item.\n\r", ch);
                return;
        }

        if (!auction->item)
        {
                int min_reserve = UMAX(obj->level / 10, 1);
                int reserve = min_reserve;

                if (!can_drop_obj(ch, obj))
                {
                        send_to_char("You can't let go of it.\n\r", ch);
                        return;
                }

                if (obj->item_type != ITEM_WEAPON && obj->item_type != ITEM_ARMOR && obj->item_type != ITEM_STAFF && obj->item_type != ITEM_LIGHT && obj->item_type != ITEM_WAND && obj->item_type != ITEM_TREASURE && obj->item_type != ITEM_FURNITURE && obj->item_type != ITEM_CONTAINER && obj->item_type != ITEM_DRINK_CON && obj->item_type != ITEM_SCROLL && obj->item_type != ITEM_POTION && obj->item_type != ITEM_PAINT && obj->item_type != ITEM_PILL && obj->item_type != ITEM_INSTRUMENT && obj->item_type != ITEM_SMOKEABLE && obj->item_type != ITEM_PIPE && obj->item_type != ITEM_COMBAT_PULSE && obj->item_type != ITEM_DEFENSIVE_PULSE)
                {
                        send_to_char("You cannot auction that kind of item.\n\r", ch);
                        return;
                }

                if (obj->owner[0] != '\0')
                {
                        send_to_char("You cannot auction that item.\n\r", ch);
                        return;
                }

                if (str_cmp(obj->short_descr, obj->pIndexData->short_descr))
                {
                        send_to_char("You cannot auction renamed items.\n\r", ch);
                        return;
                }

                if (arg2[0] != '\0')
                {
                        if (!is_number(arg2))
                        {
                                send_to_char("Reserve price must be a number.\n\r", ch);
                                return;
                        }

                        reserve = atoi(arg2);

                        if (reserve < min_reserve)
                        {
                                sprintf(buf, "Sorry, the reserve price for this item must be at least %d platinum.\n\r",
                                        min_reserve);
                                send_to_char(buf, ch);
                                return;
                        }

                        if (reserve > 10000)
                        {
                                send_to_char("Sorry, the reserve price cannot be higher than 10000 platinum.\n\r", ch);
                                return;
                        }
                }

                extract_obj(wobj);
                obj_from_char(obj);

                auction->item = obj;
                auction->bet = 0;
                auction->buyer = NULL;
                auction->seller = ch;
                auction->pulse = PULSE_AUCTION * 2;
                auction->going = 0;
                auction->reserve = reserve;

                REMOVE_BIT(ch->deaf, CHANNEL_AUCTION);

                sprintf(buf, "A new item has been received: %s.", obj->short_descr);
                talk_auction(buf);
                /* One-shot “auction just started” cue for everyone who would see the channel */
                {
                        DESCRIPTOR_DATA *d;
                        for (d = descriptor_list; d; d = d->next)
                        {
                                CHAR_DATA *och = d->original ? d->original : d->character;
                                CHAR_DATA *vch = d->character;

                                if (d->connected != CON_PLAYING || !vch || IS_NPC(vch))
                                        continue;
                                if (IS_SET(och->deaf, CHANNEL_AUCTION) || och->silent_mode)
                                        continue;

                                /* Optional: if you ever restrict auction visibility, mirror the same checks here */

                                sound_emit_char(vch, "notify.auction.start", -1);
                        }
                }

                sprintf(buf, "The reserve for this item is %d platinum.",
                        auction->reserve);
                talk_auction(buf);
                return;
        }

        act("Try again later: $p is being auctioned right now!", ch, auction->item, NULL, TO_CHAR);
}

void coin_crunch(int numcoins, COIN_DATA *coins)
{
        if (numcoins > (COIN_PLAT - 1))
        {
                coins->plat = numcoins / COIN_PLAT;
                numcoins = numcoins % (COIN_PLAT * coins->plat);
        }
        else
                coins->plat = 0;

        if (numcoins > (COIN_GOLD - 1))
        {
                coins->gold = numcoins / COIN_GOLD;
                numcoins = numcoins % (COIN_GOLD * coins->gold);
        }
        else
                coins->gold = 0;

        if (numcoins > (COIN_SILVER - 1))
        {
                coins->silver = numcoins / COIN_SILVER;
                numcoins = numcoins % (COIN_SILVER * coins->silver);
        }
        else
                coins->silver = 0;

        coins->copper = numcoins;
}

void do_balance(CHAR_DATA *ch, char *argument)
{
        COIN_DATA *coins;
        char buf[MAX_STRING_LENGTH];

        if (IS_NPC(ch))
                return;

        if (ch->pcdata->bank < 0)
        {
                sprintf(buf, "You currently owe the bank %d coins.\n\r", -ch->pcdata->bank);
                send_to_char(buf, ch);
        }
        else
        {
                coins = (COIN_DATA *)malloc(sizeof(COIN_DATA));
                if (!coins)
                {
                        bug("do_balance: COIN_DATA - not enough memory to allocate", 0);
                        exit(1);
                }
                coin_crunch(ch->pcdata->bank, coins);

                sprintf(buf, "You currently have %d platinum, %d gold, %d silver and %d copper coins in the bank.\n\r",
                        coins->plat, coins->gold, coins->silver, coins->copper);
                send_to_char(buf, ch);

                free(coins);
        }
}

static bool parse_bank_amount(char *argument, int *amount)
{
        char *end;
        long value;

        if (!is_number(argument))
                return FALSE;

        errno = 0;
        value = strtol(argument, &end, 10);
        if (errno == ERANGE || end == argument || *end != '\0'
            || value < 1 || value > INT_MAX)
                return FALSE;

        *amount = (int)value;
        return TRUE;
}

void do_deposit(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *banker = NULL;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];
        int amnt = 0;
        int64_t new_balance;
        bool depositok = FALSE;
        bool all = FALSE;

        const int max_balance = 1000000000; /* 1 million platinum */

        if (IS_NPC(ch))
                return;

        for (banker = ch->in_room->people; banker; banker = banker->next_in_room)
        {
                if (IS_NPC(banker) && IS_SET(banker->pIndexData->act, ACT_BANKER))
                        break;
        }

        if (!banker)
        {
                send_to_char("There is no banker here.\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (arg1[0] == '\0')
        {
                send_to_char("How many coins do you want to deposit?\n\r", ch);
                return;
        }

        if (!str_cmp(arg1, "all"))
                all = TRUE;
        else
        {
                if (!parse_bank_amount(arg1, &amnt))
                {
                        send_to_char("That is not a valid number of coins to deposit.\n\r", ch);
                        return;
                }
        }

        if (arg2[0] == '\0')
        {
                if (!all)
                {
                        send_to_char("You must specify a coin type: platinum, gold, silver or copper.\n\r", ch);
                        return;
                }

                if (!ch->plat && !ch->gold && !ch->silver && !ch->copper)
                        send_to_char("You have no coins to deposit.\n\r", ch);
                else
                {
                        new_balance = (int64_t)ch->pcdata->bank
                                    + (int64_t)ch->plat * COIN_PLAT
                                    + (int64_t)ch->gold * COIN_GOLD
                                    + (int64_t)ch->silver * COIN_SILVER
                                    + (int64_t)ch->copper * COIN_COPPER;

                        if (new_balance > max_balance)
                        {
                                sprintf(buf, "Sorry %s, but you may only keep the equivalent of one million "
                                             "platinum in your account.",
                                        ch->name);
                                do_say(banker, buf);
                                return;
                        }

                        ch->pcdata->bank = (int)new_balance;
                        ch->plat = 0;
                        ch->gold = 0;
                        ch->silver = 0;
                        ch->copper = 0;
                        calc_coin_weight(ch);

                        send_to_char("You deposit all of your coins.\n\r", ch);
                        do_balance(ch, "");
                }

                return;
        }

        if (!str_prefix(arg2, "platinum"))
        {
                if (all)
                        amnt = ch->plat;

                if (ch->plat == 0)
                {
                        sprintf(buf, "%s, you have no platinum coins to deposit.", ch->name);
                        do_say(banker, buf);
                        return;
                }

                if (amnt > ch->plat)
                {
                        sprintf(buf, "%s, you do not have %d platinum coins to deposit.", ch->name, amnt);
                        do_say(banker, buf);
                        return;
                }

                new_balance = (int64_t)ch->pcdata->bank
                            + (int64_t)amnt * COIN_PLAT;
                if (new_balance > max_balance)
                {
                        sprintf(buf, "Sorry %s, but you may only keep the equivalent of one million "
                                     "platinum in your account.",
                                ch->name);
                        do_say(banker, buf);
                        return;
                }

                ch->pcdata->bank = (int)new_balance;
                ch->plat -= amnt;
                depositok = TRUE;
        }

        if (!str_prefix(arg2, "gold"))
        {
                if (all)
                        amnt = ch->gold;

                if (ch->gold == 0)
                {
                        sprintf(buf, "%s, you have no gold coins to deposit.", ch->name);
                        do_say(banker, buf);
                        return;
                }

                if (amnt > ch->gold)
                {
                        sprintf(buf, "%s, you do not have %d gold coins to deposit.",
                                ch->name, amnt);
                        do_say(banker, buf);
                        return;
                }

                new_balance = (int64_t)ch->pcdata->bank
                            + (int64_t)amnt * COIN_GOLD;
                if (new_balance > max_balance)
                {
                        sprintf(buf, "Sorry %s, but you may only keep the equivalent of one million "
                                     "platinum in your account.",
                                ch->name);
                        do_say(banker, buf);
                        return;
                }

                ch->pcdata->bank = (int)new_balance;
                ch->gold -= amnt;
                depositok = TRUE;
        }

        if (!str_prefix(arg2, "silver"))
        {
                if (all)
                        amnt = ch->silver;

                if (ch->silver == 0)
                {
                        sprintf(buf, "%s, you have no silver coins to deposit.", ch->name);
                        do_say(banker, buf);
                        return;
                }

                if (amnt > ch->silver)
                {
                        sprintf(buf, "%s, you do not have %d silver coins to deposit.", ch->name, amnt);
                        do_say(banker, buf);
                        return;
                }

                new_balance = (int64_t)ch->pcdata->bank
                            + (int64_t)amnt * COIN_SILVER;
                if (new_balance > max_balance)
                {
                        sprintf(buf, "Sorry %s, but you may only keep the equivalent of one million "
                                     "platinum in your account.",
                                ch->name);
                        do_say(banker, buf);
                        return;
                }

                ch->pcdata->bank = (int)new_balance;
                ch->silver -= amnt;
                depositok = TRUE;
        }

        if (!str_prefix(arg2, "copper"))
        {
                if (all)
                        amnt = ch->copper;

                if (ch->copper == 0)
                {
                        sprintf(buf, "%s, you have no copper coins to deposit.", ch->name);
                        do_say(banker, buf);
                        return;
                }

                if (amnt > ch->copper)
                {
                        sprintf(buf, "%s, you do not have %d copper coins to deposit.", ch->name, amnt);
                        do_say(banker, buf);
                        return;
                }

                new_balance = (int64_t)ch->pcdata->bank
                            + (int64_t)amnt * COIN_COPPER;
                if (new_balance > max_balance)
                {
                        sprintf(buf, "Sorry %s, but you may only keep the equivalent of one million "
                                     "platinum in your account.",
                                ch->name);
                        do_say(banker, buf);
                        return;
                }

                ch->pcdata->bank = (int)new_balance;
                ch->copper -= amnt;
                depositok = TRUE;
        }

        if (!depositok)
        {
                sprintf(buf, "I'm sorry %s, but %s is not a valid coin of the realm.",
                        ch->name, arg2);
                do_say(banker, buf);
                return;
        }

        calc_coin_weight(ch);
        sprintf(buf, "Thank you for your custom %s.", ch->name);
        do_say(banker, buf);
        do_balance(ch, " ");

        return;
}

static CHAR_DATA *find_coin_banker(CHAR_DATA *ch)
{
        for (CHAR_DATA *banker = ch->in_room->people; banker;
             banker = banker->next_in_room)
                if (!banker->deleted && IS_NPC(banker)
                &&  IS_SET(banker->pIndexData->act, ACT_BANKER))
                        return banker;

        send_to_char("There is no banker here.\n\r", ch);
        return NULL;
}

static int trade_denomination(const char *name)
{
        if (*name)
                for (int i = 0; i < SHOP_COIN_TYPES; ++i)
                        if (!str_prefix(name, trade_coins[i].name))
                                return i;
        return -1;
}

static bool credit_trade_coins(CHAR_DATA *ch, const int credit[])
{
        int coins[] = {ch->plat, ch->gold, ch->silver, ch->copper};

        for (int i = 0; i < SHOP_COIN_TYPES; ++i)
                if (coins[i] < 0 || credit[i] < 0
                ||  (int64_t)coins[i] + credit[i] > INT_MAX)
                        return FALSE;
                else
                        coins[i] += credit[i];

        set_trade_purse(ch, coins);
        return TRUE;
}

static void report_bank_payment(CHAR_DATA *ch, CHAR_DATA *banker, const int coins[])
{
        char text[128], buf[180];

        format_trade_coins(text, sizeof text, coins);
        snprintf(buf, sizeof buf, "$n hands you %s.", text);
        act(buf, banker, NULL, ch, TO_VICT);
}

void do_withdraw(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *banker;
        char amount[MAX_INPUT_LENGTH], denomination[MAX_INPUT_LENGTH];
        int count, type;
        int coins[SHOP_COIN_TYPES] = {0};
        int64_t value;

        if (IS_NPC(ch) || !(banker = find_coin_banker(ch)))
                return;

        argument = one_argument(argument, amount);
        argument = one_argument(argument, denomination);
        type = trade_denomination(denomination);

        if (*argument || (*denomination && type == -1))
                goto syntax;

        if (!str_cmp(amount, "all") && !*denomination)
                value = ch->pcdata->bank;
        else if (parse_bank_amount(amount, &count))
        {
                value = type == -1 ? count : (int64_t)count * trade_coins[type].value;
                if (type != -1)
                        coins[type] = count;
        }
        else
                goto syntax;

        if (value <= 0 || value > ch->pcdata->bank)
        {
                send_to_char("You do not have that much in the bank.\n\r", ch);
                return;
        }

        if (type == -1)
                split_trade_coins(value, coins);

        if (!credit_trade_coins(ch, coins))
        {
                send_to_char("You cannot carry that many coins.\n\r", ch);
                return;
        }

        ch->pcdata->bank -= (int)value;
        report_bank_payment(ch, banker, coins);
        do_balance(ch, "");
        return;

syntax:
        send_to_char("Syntax: withdraw <amount in copper> | all | <amount> <coin type>\n\r",
                     ch);
}

/* Read one or more amount/denomination pairs, optionally ending at FOR. */
static bool parse_trade_mix(char **argument, int mix[], int64_t *value, bool *has_target)
{
        char amount[MAX_INPUT_LENGTH], denomination[MAX_INPUT_LENGTH];
        int count, type;

        *value = 0;
        for (;;)
        {
                *argument = one_argument(*argument, amount);
                if (!*amount)
                        return *value > 0;
                if (has_target && !str_cmp(amount, "for"))
                {
                        *has_target = TRUE;
                        return *value > 0;
                }

                *argument = one_argument(*argument, denomination);
                type = trade_denomination(denomination);
                if (type == -1 || !parse_bank_amount(amount, &count)
                ||  (int64_t)mix[type] + count > INT_MAX)
                        return FALSE;

                mix[type] += count;
                *value += (int64_t)count * trade_coins[type].value;
        }
}

void do_exchange(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *banker;
        int give[SHOP_COIN_TYPES] = {0}, receive[SHOP_COIN_TYPES] = {0};
        int purse[] = {ch->plat, ch->gold, ch->silver, ch->copper};
        int64_t paid, returned;
        bool has_target = FALSE;

        if (IS_NPC(ch) || !(banker = find_coin_banker(ch)))
                return;

        if (!parse_trade_mix(&argument, give, &paid, &has_target))
                goto syntax;

        if (has_target)
        {
                if (!parse_trade_mix(&argument, receive, &returned, NULL))
                        goto syntax;
                if (paid != returned)
                {
                        send_to_char("The two sides of the exchange must have the same value.\n\r",
                                     ch);
                        return;
                }
        }
        else
        {
                if (paid / COIN_PLAT > INT_MAX)
                {
                        send_to_char("You cannot carry that many platinum coins.\n\r", ch);
                        return;
                }
                split_trade_coins(paid, receive);
        }

        for (int i = 0; i < SHOP_COIN_TYPES; ++i)
        {
                if (purse[i] < give[i])
                {
                        send_to_char("You do not have those coins in your purse.\n\r", ch);
                        return;
                }
                if ((int64_t)purse[i] - give[i] + receive[i] > INT_MAX)
                {
                        send_to_char("You cannot carry that many coins.\n\r", ch);
                        return;
                }
                purse[i] = purse[i] - give[i] + receive[i];
        }

        set_trade_purse(ch, purse);
        report_bank_payment(ch, banker, receive);
        return;

syntax:
        send_to_char("Syntax: exchange <amount> <coin type> ... [for <amount> <coin type> ...]\n\r",
                     ch);
}

void do_borrow(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *banker = NULL;
        char arg[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];
        int amnt;
        int64_t debt;
        COIN_DATA coins;

        if (IS_NPC(ch))
                return;

        for (banker = ch->in_room->people; banker; banker = banker->next_in_room)
        {
                if (IS_NPC(banker) && IS_SET(banker->pIndexData->act, ACT_BANKER))
                        break;
        }

        if (!banker)
        {
                sprintf(buf, "There is no banker here.\n\r");
                send_to_char(buf, ch);
                return;
        }

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                sprintf(buf, "How many coins do you wish to borrow?\n\r");
                send_to_char(buf, ch);
                return;
        }

        if (!parse_bank_amount(arg, &amnt))
        {
                send_to_char("That is not a valid number of coins to borrow.\n\r", ch);
                return;
        }

        debt = (int64_t)amnt - ch->pcdata->bank;

        if (debt > ch->level * 2000)
        {
                sprintf(buf, "Your credit limit is %d %s.", ch->level * 2000, ch->name);
                do_say(banker, buf);
                return;
        }

        if (debt < 0)
        {
                sprintf(buf, "If you are only borrowing that much, withdraw the coins instead %s.", ch->name);
                do_say(banker, buf);
                return;
        }

        if (amnt < 100)
        {
                sprintf(buf, "You must borrow at least 100 coins %s.", ch->name);
                do_say(banker, buf);
                return;
        }

        coin_crunch(amnt, &coins);
        if ((int64_t)ch->plat + coins.plat > INT_MAX
            || (int64_t)ch->gold + coins.gold > INT_MAX
            || (int64_t)ch->silver + coins.silver > INT_MAX
            || (int64_t)ch->copper + coins.copper > INT_MAX)
        {
                send_to_char("You cannot carry that many coins.\n\r", ch);
                return;
        }

        if (!coins_to_char(amnt, ch, COINS_ADD))
        {
                send_to_char("You cannot carry that many coins.\n\r", ch);
                return;
        }
        ch->pcdata->bank -= amnt;
        int paid[] = {coins.plat, coins.gold, coins.silver, coins.copper};
        report_bank_payment(ch, banker, paid);

        if (ch->pcdata->bank < 0)
        {
                sprintf(buf, "%s, you now owe us %d copper after taking out %d.",
                        ch->name, -ch->pcdata->bank, amnt);
                do_say(banker, buf);
                do_say(banker, "While you owe us, half of each sale, rounded down, goes to your bank account.");
        }
        else
                do_say(banker, "That uses your available balance. You owe us nothing.");

        return;
}

/*
 * Calculate weight of coins carried by player and add to carry_weight
 */
void calc_coin_weight(CHAR_DATA *ch)
{
        int cw;

        cw = (int)(((int64_t)ch->plat + ch->gold
                    + ch->silver + ch->copper) / 10);
        ch->coin_weight = cw;
}

/* Greedy change must fit the existing saved denomination fields. */
static bool coin_crunch_wide(int64_t numcoins, COIN_DATA *coins)
{
        if (numcoins < 0 || numcoins / COIN_PLAT > INT_MAX)
                return FALSE;

        coins->plat = (int)(numcoins / COIN_PLAT);
        numcoins %= COIN_PLAT;
        coins->gold = (int)(numcoins / COIN_GOLD);
        numcoins %= COIN_GOLD;
        coins->silver = (int)(numcoins / COIN_SILVER);
        coins->copper = (int)(numcoins % COIN_SILVER);
        return TRUE;
}

/* Preflight each denomination without exchanging the recipient's coins. */
bool can_receive_coins(int64_t numcoins, CHAR_DATA *ch)
{
        COIN_DATA coins;

        if (!ch || !coin_crunch_wide(numcoins, &coins)
        ||  ch->plat < 0 || ch->gold < 0
        ||  ch->silver < 0 || ch->copper < 0)
                return FALSE;

        return (int64_t)ch->plat + coins.plat <= INT_MAX
            && (int64_t)ch->gold + coins.gold <= INT_MAX
            && (int64_t)ch->silver + coins.silver <= INT_MAX
            && (int64_t)ch->copper + coins.copper <= INT_MAX;
}

/*
 * Preserve reward denominations and their complete value when a purse fills.
 * Validate and allocate the ground remainder before changing any balance.
 */
bool reward_coins(CHAR_DATA *ch, int plat, int gold, int silver, int copper)
{
        COIN_DATA credit;
        COIN_DATA remainder;
        OBJ_DATA *money = NULL;
        ROOM_INDEX_DATA *room;

        if (!ch || ch->deleted)
                return FALSE;

        if (!ch->in_room || plat < 0 || gold < 0 || silver < 0 || copper < 0
        ||  ch->plat < 0 || ch->gold < 0 || ch->silver < 0 || ch->copper < 0)
        {
                send_to_char("Your coin reward cannot be delivered right now.\n\r", ch);
                return FALSE;
        }

        room = ch->in_room;
        credit.plat = UMIN(plat, INT_MAX - ch->plat);
        credit.gold = UMIN(gold, INT_MAX - ch->gold);
        credit.silver = UMIN(silver, INT_MAX - ch->silver);
        credit.copper = UMIN(copper, INT_MAX - ch->copper);
        remainder.plat = plat - credit.plat;
        remainder.gold = gold - credit.gold;
        remainder.silver = silver - credit.silver;
        remainder.copper = copper - credit.copper;

        if (remainder.plat || remainder.gold || remainder.silver || remainder.copper)
        {
                money = create_money(remainder.plat, remainder.gold,
                                     remainder.silver, remainder.copper);
                if (!money)
                {
                        send_to_char("Your coin reward cannot be delivered right now.\n\r", ch);
                        return FALSE;
                }
        }

        ch->plat += credit.plat;
        ch->gold += credit.gold;
        ch->silver += credit.silver;
        ch->copper += credit.copper;
        calc_coin_weight(ch);

        if (money)
        {
                obj_to_room(money, room);
                send_to_char("Some of your reward coins will not fit in your purse.\n\r"
                             "They have been placed on the ground here.\n\r", ch);
        }
        return TRUE;
}

/* Failed credits leave every denomination and its weight unchanged. */
bool coins_to_char(int64_t numcoins, CHAR_DATA *ch, int mode)
{
        COIN_DATA coins;

        if (!ch || !coin_crunch_wide(numcoins, &coins)
        ||  (mode == COINS_ADD && !can_receive_coins(numcoins, ch)))
                return FALSE;

        if (mode == COINS_ADD)
        {
                ch->plat += coins.plat;
                ch->gold += coins.gold;
                ch->silver += coins.silver;
                ch->copper += coins.copper;
        }
        else
        {
                ch->plat = coins.plat;
                ch->gold = coins.gold;
                ch->silver = coins.silver;
                ch->copper = coins.copper;
        }

        calc_coin_weight(ch);
        return TRUE;
}

void smelted_to_char(int st, int ti, int ad, int el, int sm, CHAR_DATA *ch, int mode)
{
        if (mode == COINS_ADD)
        {
                ch->smelted_steel += st;
                ch->smelted_titanium += ti;
                ch->smelted_adamantite += ad;
                ch->smelted_electrum += el;
                ch->smelted_starmetal += sm;
        }
        else
        {
                ch->smelted_steel -= st;
                ch->smelted_titanium -= ti;
                ch->smelted_adamantite -= ad;
                ch->smelted_electrum -= el;
                ch->smelted_starmetal -= sm;
        }
        return;
}

/*
 * Debit only sufficient valid balances, preserving copper, silver, gold,
 * then platinum spending order. Wide change avoids intermediate overflow
 * without promoting or normalizing denominations that were not spent.
 */
bool coins_from_char(int64_t numcoins, CHAR_DATA *ch)
{
        int64_t holder;

        if (!ch || numcoins < 0
        ||  ch->plat < 0 || ch->gold < 0
        ||  ch->silver < 0 || ch->copper < 0
        ||  total_coins_char(ch) < numcoins)
                return FALSE;

        if (ch->copper >= numcoins)
        {
                ch->copper -= (int)numcoins;
                calc_coin_weight(ch);
                return TRUE;
        }
        numcoins -= ch->copper;
        ch->copper = 0;

        holder = (int64_t)ch->silver * COIN_SILVER;
        if (holder >= numcoins)
        {
                holder -= numcoins;
                ch->silver = (int)(holder / COIN_SILVER);
                ch->copper = (int)(holder % COIN_SILVER);
                calc_coin_weight(ch);
                return TRUE;
        }
        numcoins -= holder;
        ch->silver = 0;

        holder = (int64_t)ch->gold * COIN_GOLD;
        if (holder >= numcoins)
        {
                holder -= numcoins;
                ch->gold = (int)(holder / COIN_GOLD);
                ch->silver = (int)(holder % COIN_GOLD / COIN_SILVER);
                ch->copper = (int)(holder % COIN_SILVER);
                calc_coin_weight(ch);
                return TRUE;
        }
        numcoins -= holder;
        ch->gold = 0;

        holder = (int64_t)ch->plat * COIN_PLAT - numcoins;
        ch->plat = (int)(holder / COIN_PLAT);
        holder %= COIN_PLAT;
        ch->gold = (int)(holder / COIN_GOLD);
        holder %= COIN_GOLD;
        ch->silver = (int)(holder / COIN_SILVER);
        ch->copper = (int)(holder % COIN_SILVER);
        calc_coin_weight(ch);
        return TRUE;
}

int64_t total_coins_char(CHAR_DATA *ch)
{
        return (int64_t)ch->plat * COIN_PLAT
             + (int64_t)ch->gold * COIN_GOLD
             + (int64_t)ch->silver * COIN_SILVER + ch->copper;
}

/*
 *  Get all money objects from a container.
 *  Used to collect coin from corpses when AUTOCOIN config option is set.
 *  Not a regular do_fun; no messages to be given to players upon
 *  errors, etc.   Gezzles 2000
 */
void do_get_coins(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *container;
        OBJ_DATA *obj_next;
        char arg[MAX_INPUT_LENGTH];

        /* Get name of container object */
        argument = one_argument(argument, arg);

        /* Some basic checks */
        if (IS_NPC(ch) || IS_AFFECTED(ch, AFF_NON_CORPOREAL) || arg[0] == '\0')
                return;

        /* Check we have a valid open container */
        if (!(container = get_obj_here(ch, arg)) || (container->item_type != ITEM_CONTAINER && container->item_type != ITEM_CORPSE_NPC && container->item_type != ITEM_REMAINS) || IS_SET(container->value[1], CONT_CLOSED))
                return;

        /* Recover coins */
        for (obj = container->contains; obj; obj = obj_next)
        {
                obj_next = obj->next_content;
                if (obj->item_type == ITEM_MONEY && can_see_obj(ch, obj))
                        get_obj(ch, obj, container);
        }
}

/*
 * can_use_poison_weapon(ch)
 *
 * Used to check a pc is evil or a class that can use poisoned weapons
 */
bool can_use_poison_weapon(CHAR_DATA *ch)
{
        if (IS_NPC(ch))
                return TRUE;

        if (IS_EVIL(ch))
                return TRUE;

        if (ch->class == CLASS_THIEF || ch->sub_class == SUB_CLASS_THUG || ch->sub_class == SUB_CLASS_BOUNTY || ch->sub_class == SUB_CLASS_NINJA || ch->sub_class == SUB_CLASS_WITCH || ch->sub_class == SUB_CLASS_WEREWOLF || ch->sub_class == SUB_CLASS_VAMPIRE || ch->sub_class == SUB_CLASS_INFERNALIST || ch->sub_class == SUB_CLASS_NECROMANCER)
                return TRUE;

        if (ch->form == FORM_SPIDER || ch->form == FORM_SNAKE || ch->form == FORM_SCORPION)
                return TRUE;

        return FALSE;
}

/*
 *  Object ownership; Shade and Gezhp 2000
 */

char *get_obj_owner(OBJ_DATA *obj)
{
        return obj->owner;
}

void set_obj_owner(OBJ_DATA *obj, char *owner)
{
        snprintf(obj->owner, sizeof(obj->owner), "%.30s", owner ? owner : "");
}

/*
 * function returns FALSE if obj has owner and owner isn't ch
 */
bool is_obj_owner(OBJ_DATA *obj, CHAR_DATA *ch)
{
        if (obj->owner[0] == '\0' || ch->level > LEVEL_HERO)
                return TRUE;

        if (IS_NPC(ch))
                return FALSE;

        if (!str_cmp(get_obj_owner(obj), ch->name))
                return TRUE;

        return FALSE;
}

/* Remove clan equipment from inventory and vault without destroying loot. */
static bool destroy_clan_item(CHAR_DATA *ch, OBJ_DATA *obj, bool vaulted)
{
        OBJ_DATA *content, *next, *container;
        bool found = FALSE;
        int clan;

        if (obj->deleted)
                return FALSE;

        for (content = obj->contains; content; content = next)
        {
                next = content->next_content;
                if (destroy_clan_item(ch, content, vaulted))
                        found = TRUE;
        }

        for (clan = 0; clan < MAX_CLAN; clan++)
        {
                if (obj->pIndexData->vnum != clan_item_list[clan].first_item
                    && obj->pIndexData->vnum != clan_item_list[clan].second_item
                    && obj->pIndexData->vnum != clan_item_list[clan].third_item
                    && obj->pIndexData->vnum != clan_item_list[clan].pouch_item)
                        continue;

                /* Keep ordinary contents in the enclosing bag or inventory. */
                container = obj->in_obj;
                for (content = obj->contains; content; content = next)
                {
                        next = content->next_content;
                        if (content->deleted)
                                continue;
                        if (vaulted)
                        {
                                ch->pcdata->vault_weight -= get_obj_weight(content);
                                obj_from_objvault(content);
                                if (container)
                                        obj_to_objvault(content, container);
                                else
                                        obj_to_charvault(content, ch);
                        }
                        else
                        {
                                obj_from_obj(content);
                                if (container)
                                        obj_to_obj(content, container);
                                else
                                        obj_to_char(content, ch);
                        }
                }
                extract_obj(obj);
                return TRUE;
        }

        return found;
}

void destroy_clan_items(CHAR_DATA *ch)
{
        OBJ_DATA *obj, *obj_next;
        bool found = FALSE;

        for (obj = ch->carrying; obj; obj = obj_next)
        {
                obj_next = obj->next_content;
                if (destroy_clan_item(ch, obj, FALSE))
                        found = TRUE;
        }

        if (ch->pcdata)
        {
                for (obj = ch->pcdata->vault; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;
                        if (destroy_clan_item(ch, obj, TRUE))
                                found = TRUE;
                }
        }

        if (found)
                send_to_char("Your clan items disappear in a flash of light!\n\r", ch);
}

bool has_ego_item_effect(CHAR_DATA *ch, int flag)
{
        OBJ_DATA *obj;

        if (flag < 1)
                return FALSE;

        for (obj = ch->carrying; obj; obj = obj->next_content)
        {
                if (obj->deleted || obj->wear_loc == WEAR_NONE)
                        continue;

                if (IS_SET(obj->extra_flags, ITEM_EGO) && IS_SET(obj->ego_flags, flag))
                        return TRUE;
        }

        return FALSE;
}

void player_leaves_clan(CHAR_DATA *ch)
{
        /*
         *  Tidy up all clan related variables
         */

        if (IS_NPC(ch) || !ch->clan)
                return;

        ch->pcdata->confirm_leave = FALSE;
        SET_BIT(ch->status, PLR_LEFT_CLAN);
        REMOVE_BIT(ch->act, PLR_LEADER);
        REMOVE_BIT(ch->status, PLR_HUNTED);
        ch->clan = 0;
        ch->clan_level = 0;
        ch->pcdata->bounty = 0;
        ch->pcdata->recall_points[CLAN_RECALL] = -1;
        destroy_clan_items(ch);
        remove_from_wanted_table(ch->name);
}

int get_craft_obj_bonus(CHAR_DATA *ch)
{
        /*
         * Check if there is a crafting object in the room ch is in, if so
         * check its bonus value and return it. Shouldn't be multiple in a
         * room, so only return value of first object found.
         */

        OBJ_DATA *obj;

        int craft_bonus;
        craft_bonus = 0;

        for (obj = ch->in_room->contents; obj; obj = obj->next_content)
        {
                if (obj->item_type == ITEM_CRAFT)
                {
                        craft_bonus = obj->value[0];
                        return craft_bonus;
                }
        }

        return craft_bonus;
}

int get_spellcraft_obj_bonus(CHAR_DATA *ch)
{
        /*
         * Check if there is a crafting object in the room ch is in, if so
         * check its bonus value and return it. Shouldn't be multiple in a
         * room, so only return value of first object found.
         */

        OBJ_DATA *obj;

        int spellcraft_bonus;
        spellcraft_bonus = 0;

        for (obj = ch->in_room->contents; obj; obj = obj->next_content)
        {
                if (obj->item_type == ITEM_SPELLCRAFT)
                {
                        spellcraft_bonus = obj->value[0];
                        return spellcraft_bonus;
                }
        }

        return spellcraft_bonus;
}

/*
 * Auction betting bollocks
 */
/*
int advatoi (const char *s)
{
        char string[MAX_INPUT_LENGTH];
        char *stringptr = string;
        char tempstring[2];
        int number = 0;
        int multiplier = 0;

        strcpy (string,s);

        while ( isdigit (*stringptr))
        {
                strncpy (tempstring,stringptr,1);
                number = (number * 10) + atoi (tempstring);
                stringptr++;
        }

        switch (UPPER(*stringptr))
        {
            case 'K'  : multiplier = 1000;    number *= multiplier; stringptr++; break;
            case 'M'  : multiplier = 1000000; number *= multiplier; stringptr++; break;
            case '\0' : break;
            default   : return 0;
        }

        while ( isdigit (*stringptr) && (multiplier > 1))
        {
                strncpy (tempstring, stringptr, 1);
                multiplier = multiplier / 10;
                number = number + (atoi (tempstring) * multiplier);
                stringptr++;
        }

        if (*stringptr != '\0' && !isdigit(*stringptr))
                return 0;

        return (number);
}
*/

int parsebet(const int currentbet, const char *argument)
{
        int64_t newbet;
        long factor;
        char *end;

        if (!argument || currentbet < 0 || !*argument)
                return 0;

        if (isdigit((unsigned char)*argument))
                return advatoi(argument);

        if (*argument != '+' && *argument != '*' && *argument != 'x')
                return 0;

        if (!argument[1])
                factor = *argument == '+' ? 25 : 2;
        else
        {
                errno = 0;
                factor = strtol(argument + 1, &end, 10);
                if (errno == ERANGE || end == argument + 1 || *end != '\0'
                ||  factor < INT_MIN || factor > INT_MAX)
                        return 0;
        }

        /* Relative bids use wide arithmetic before the existing int ceiling. */
        if (*argument == '+')
                newbet = (int64_t)currentbet * (100 + (int64_t)factor) / 100;
        else
                newbet = (int64_t)currentbet * factor;

        return newbet < 0 || newbet > INT_MAX ? 0 : (int)newbet;
}

int random_qnd(int ap_value, char *rank, int ap_type)
{
        /*

        Given an APPLY type from an item, this will transform it using a quasi-standard
        normal (but 3 SD hard-bounded) distribution, affected by the mobrank of a mob if
        it's loaded on a mob (assumes 'common' if not).  Used to randomise item statistics
        for items with the ITEM_WEAK_RANDOMISE/"steady" flag.

        If item has the ITEM_DONOT_RANDOMISE flag on it its apply values shouldn't be
        changed at all.  This should be checked by the calling function, not this one, which
        will assume you've checked before calling it.

        --Owl 1/1/23

        */

        float changed_ap_value = ap_value;

        float minus_3_lb;
        float minus_3_ub;
        float minus_2_lb;
        float minus_2_ub;
        float minus_1_lb;
        float plus_1_ub;
        float plus_2_lb;
        float plus_2_ub;
        float plus_3_lb;
        float plus_3_ub;
        float sd_divisor = 12.0;
        float av_sd = ap_value / sd_divisor;
        float bonus_from_rank = 0.0;
        float r;

        /* indicates whether a negative value for an APPLY is of benefit to a player or not */
        bool negative_benefits = false;

        char buf[MAX_STRING_LENGTH];

        int r_100 = number_percent();

        if (ap_type > APPLY_LAST)
        {
                sprintf(buf, "APPLY type (%d) supplied to random_qnd() function is > APPLY_LAST (%d). Edit function if APPLY type is valid.",
                        ap_type,
                        APPLY_LAST);
                log_string(buf);
                return ap_value;
        }

        /*
           Set the upper and lower boundary values for our distribution.
           See image at: http://dragons-domain.org/main/building/snd.png to understand
           what is happening here.
        */

        /* 2% chance, r_100 = 1 or 2 */
        minus_3_lb = (ap_value - (3 * av_sd));
        minus_3_ub = (ap_value - (2 * av_sd));

        /* 14% chance, r_100 = 3 to 16 */
        minus_2_lb = (ap_value - (2 * av_sd) + 0.000001);
        minus_2_ub = (ap_value - av_sd);

        /* 68% chance, r_100 = 17 to 84 */
        minus_1_lb = (ap_value - av_sd + 0.000001);
        plus_1_ub = (ap_value + av_sd);

        /* 14% chance, r_100 = 85 to 98 */
        plus_2_lb = (ap_value + av_sd + 0.000001);
        plus_2_ub = (ap_value + (2 * av_sd));

        /* 2% chance, r_100 = 99 or 100 */
        plus_3_lb = (ap_value + (2 * av_sd) + 0.000001);
        plus_3_ub = (ap_value + (3 * av_sd));

        /* sprintf(buf,"r_100 is: %d", r_100);
        log_string(buf); */

        if (r_100 == 1 || r_100 == 2)
        {
                r = (float)rng_unit();
                changed_ap_value = minus_3_lb + r * (minus_3_ub - minus_3_lb);
                /* printf("return ap value for -3SD between %f and %f: %f\n", minus_3_lb, minus_3_ub, changed_ap_value); */
        }

        if (r_100 > 2 && r_100 < 17)
        {
                r = (float)rng_unit();
                changed_ap_value = minus_2_lb + r * (minus_2_ub - minus_2_lb);
                /* printf("return ap value for -2SD between %f and %f: %f\n", minus_2_lb, minus_2_ub, changed_ap_value); */
        }

        if (r_100 > 16 && r_100 < 85)
        {
                r = (float)rng_unit();
                changed_ap_value = minus_1_lb + r * (plus_1_ub - minus_1_lb);
                /* printf("return ap value for -1SD/+1SD between %f and %f: %f\n", minus_1_lb, plus_1_ub, changed_ap_value); */
        }

        if (r_100 > 84 && r_100 < 99)
        {
                r = (float)rng_unit();
                changed_ap_value = plus_2_lb + r * (plus_2_ub - plus_2_lb);
                /* printf("return ap value for +2SD between %f and %f: %f\n", plus_2_lb, plus_2_ub, changed_ap_value); */
        }

        if (r_100 == 99 || r_100 == 100)
        {
                r = (float)rng_unit();
                changed_ap_value = plus_3_lb + r * (plus_3_ub - plus_3_lb);
                /* printf("return ap value for +3SD between %f and %f: %f\n", plus_3_lb, plus_3_ub, changed_ap_value); */
        }

        /* sprintf(buf,"ap_type: %d | ap_value: %d | changed_ap_value: %f | rank: %s | minus_3_lb: %f | minus_3_ub: %f | minus_2_lb: %f | minus_2_ub: %f | minus_1_lb: %f | plus_1_ub: %f | plus_2_lb: %f | plus_2_ub: %f | plus_3_lb: %f | plus_3_ub: %f |",
                ap_type,
                ap_value,
                changed_ap_value,
                rank,
                minus_3_lb,
                minus_3_ub,
                minus_2_lb,
                minus_2_ub,
                minus_1_lb,
                plus_1_ub,
                plus_2_lb,
                plus_2_ub,
                plus_3_lb,
                plus_3_ub
        );
        log_string(buf); */

        /* sprintf(buf, "Passed: ap_value: %d rank: %d ap_type: %d \n\r", ap_value, rank, ap_type);
        send_to_char(buf, ch); */

        /*
               ap_value is the base apply value from the area file. So might be 3 for APPLY_STRENGTH
               on an item or whatever.  May have to investigate types to see if some are prohibited
               from being certain sizes or negative etc.
       */

        switch (ap_type)
        {
        case APPLY_STR:
                break;

        case APPLY_DEX:
                break;

        case APPLY_INT:
                break;

        case APPLY_WIS:
                break;

        case APPLY_CON:
                break;

        case APPLY_MANA:
                break;

        case APPLY_HIT:
                break;

        case APPLY_MOVE:
                break;

        case APPLY_AC:
                negative_benefits = true;
                break;

        case APPLY_HITROLL:
                break;

        case APPLY_DAMROLL:
                break;

        case APPLY_SAVING_PARA:
                negative_benefits = true;
                break;

        case APPLY_SAVING_ROD:
                negative_benefits = true;
                break;

        case APPLY_SAVING_PETRI:
                negative_benefits = true;
                break;

        case APPLY_SAVING_BREATH:
                negative_benefits = true;
                break;

        case APPLY_SAVING_SPELL:
                negative_benefits = true;
                break;

        case APPLY_NONE:
        case APPLY_SANCTUARY:
        case APPLY_SNEAK:
        case APPLY_FLY:
        case APPLY_INVIS:
        case APPLY_DETECT_INVIS:
        case APPLY_DETECT_HIDDEN:
        case APPLY_FLAMING:
        case APPLY_PROTECT:
        case APPLY_PASS_DOOR:
        case APPLY_GLOBE:
        case APPLY_DRAGON_AURA:
        case APPLY_BREATHE_WATER:
        case APPLY_SET_UNCOMMON:
        case APPLY_SET_RARE:
        case APPLY_SET_EPIC:
        case APPLY_SET_LEGENDARY:
        case APPLY_INSCRIBED:
        case APPLY_BALANCE:
        case APPLY_ENGRAVED:
        case APPLY_STRENGTHEN:
        case APPLY_SERRATED:
        case APPLY_SEX:
        case APPLY_CLASS:
        case APPLY_LEVEL:
        case APPLY_AGE:
        case APPLY_HEIGHT:
        case APPLY_WEIGHT:
        case APPLY_GOLD:
        case APPLY_EXP:
                return ap_value;

        case APPLY_RESIST_HEAT:
                break;

        case APPLY_RESIST_COLD:
                break;

        case APPLY_RESIST_LIGHTNING:
                break;

        case APPLY_RESIST_ACID:
                break;

        case APPLY_CRIT:
                break;

        case APPLY_SWIFTNESS:
                break;
        }

        /*
                'ranks' possible are in rank_table in mob.c  Currently 5 is max.

                         name, rank_bonus, hp_bonus, who_format
                        { "none",       1,      1,      "{WCommon.{x "},
                        { "common",     1,      1,      "{WCommon.{x "},
                        { "rare",       3,      2,      "<39>[Rare]<0> "},
                        { "elite",      3,      5,      "<93>[Elite]<0> "},
                        { "boss",       4,      7,      "<514><556><16>[<560>BOSS<561>]<0><557> "},
                        { "world",      5,     30,      "<81>[WO<75>RL<69>D B<75>OS<81>S]<0> "}

                See mob.c.
                We assume common  if something not here is passed.
                Tweak this if you add more ranks.

        */

        if (str_cmp(rank, "none") && str_cmp(rank, "common"))
        {

                if (negative_benefits)
                {
                        bonus_from_rank = -(rank_bonus(rank) * fabs(av_sd));
                        /* sprintf(buf,"Rank bonus is: %f with negative benefit YES and av_sd: %f",bonus_from_rank, av_sd);
                        log_string(buf); */
                }
                else
                {
                        bonus_from_rank = (rank_bonus(rank) * fabs(av_sd));
                        /* sprintf(buf,"Rank bonus is: %f with negative benefit NO and av_sd: %f",bonus_from_rank, av_sd);
                        log_string(buf); */
                }
        }
        /* round and convert back to int before returning  etc*/
        /* should also do mob level stuff here, as currently assuming common */
        /* sprintf(buf,"Pre-rounding value of changed_ap_value is: %f",
                changed_ap_value);
        log_string(buf); */

        /* sprintf(buf,"Rank bonus is: %f, based on a passed mob rank of %s, av_sd of %f, negative_benefits value of %d and apply type %d",
                bonus_from_rank, rank, av_sd, negative_benefits, ap_type);
        log_string(buf); */

        changed_ap_value = (changed_ap_value + bonus_from_rank);

        /* sprintf(buf,"Pre-rounding value of changed_ap_value with rank bonus is: %f",
                changed_ap_value);
        log_string(buf); */

        ap_value = round(changed_ap_value);

        /* sprintf(buf,"Post-rounding value of changed_ap_value is: %d",
                ap_value);
        log_string(buf); */
        return ap_value;
}
