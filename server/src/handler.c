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

#if defined( macintosh )
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include "merc.h"
#include "protocol.h"
#include "webgate.h"
#include "sound.h"

AFFECT_DATA *affect_free;

void affect_modify(CHAR_DATA *ch, AFFECT_DATA *paf, bool fAdd,
                   OBJ_DATA *weapon);

static void affect_modify_source(CHAR_DATA *ch, AFFECT_DATA *paf,
                                 bool fAdd, OBJ_DATA *weapon,
                                 int source_type, uint64_t source_id);


/*
 * Retrieve a character's trusted level for permission checking.
 */
int get_trust( CHAR_DATA *ch )
{
        if ( ch->desc && ch->desc->original )
                ch = ch->desc->original;

        if ( ch->trust != 0 )
                return ch->trust;

        if ( IS_NPC( ch ) && ch->level >= LEVEL_HERO )
                return LEVEL_HERO - 1;
        else
                return ch->level;
}


/*
 * Retrieve a character's age.
 */
int get_age( CHAR_DATA *ch )
{
        return 17 + ( ch->played + (int) ( current_time - ch->logon ) ) / 14400;
        /* 14400 assumes 30 second hours, 24 hours a day, 20 day - Kahn */
}

long long get_played_hours(CHAR_DATA *ch)
{
        long long seconds = (long long)ch->played + (current_time - ch->logon);

        return UMAX(0, seconds) / 3600;
}


/*
 * Retrieve character's current stats........ - geoff.
 */

static int get_curr_str_modified(CHAR_DATA *ch, int modifier)
{
        int max;

        if (IS_NPC(ch))
        {
                AFFECT_DATA *paf;
                int drain = 0;
                /* NPC stats stay at their old defaults except for this timed drain. */
                for (paf = ch->affected; paf; paf = paf->next)
                        if (!paf->deleted && gsn_strength_drain >= 0
                        && paf->type == gsn_strength_drain && paf->location == APPLY_STR)
                                drain = UMAX(drain, -paf->modifier);
                return 13 - URANGE(0, drain, 3);
        }

        max = 25 + race_table[ch->race].str_bonus +  class_table[ch->class].class_stats[0];
        return URANGE(3, ch->pcdata->perm_str + ch->pcdata->mod_str + modifier, max);
}


/*
 * Only the selected spells contribute. Item, form and other sourced
 * effects must not change mob balance through this path.
 */
int mob_spell_stat_loss(const CHAR_DATA *ch, int location)
{
        const AFFECT_DATA *af;
        int loss = 0;

        if (!IS_NPC(ch))
                return 0;

        for (af = ch->affected; af; af = af->next)
        {
                int sn = af->type;

                if (af->deleted || af->source_type != AFFECT_SOURCE_NONE
                ||  af->location != location || af->modifier >= 0 || sn < 0)
                        continue;

                if (sn == gsn_chill_touch || sn == gsn_poison
                ||  sn == gsn_paralysis || sn == gsn_weaken
                ||  sn == gsn_psychic_drain || sn == gsn_feeblemind
                ||  sn == gsn_hex || sn == gsn_steal_strength
                ||  sn == gsn_nausea || sn == gsn_confusion)
                {
                        /* The blast and gas use nausea/confusion affects. */
                        loss = UMAX(loss, -UMAX(-MAX_LEVEL, af->modifier));
                }
        }

        return loss;
}

/* Percentage points. Keep the usual spell ranges linear, then taper. */
int mob_spell_stat_penalty(int loss)
{
        return UMIN(loss, 8) + UMAX(0, loss - 8) / 4;
}

/* Two percent per point through five, then a quarter percent per point. */
int mob_spell_scale_physical(int amount, int loss)
{
        if (amount <= 0 || loss <= 0)
                return amount;

        int reduction = 8 * UMIN(loss, 5) + UMAX(0, loss - 5);
        int delta = (int)(((int64_t)amount * reduction + 200) / 400);
        return UMAX(1, amount - delta);
}

int get_curr_str(CHAR_DATA *ch)
{
        return get_curr_str_modified(ch, 0);
}


int get_curr_int(CHAR_DATA *ch)
{
        int max;

        if (IS_NPC(ch))
                return 13;

        max = 25 + race_table[ch->race].int_bonus +  class_table[ch->class].class_stats[1];
        return URANGE(3, ch->pcdata->perm_int + ch->pcdata->mod_int, max);
}


int get_curr_wis(CHAR_DATA *ch)
{
        int max;

        if (IS_NPC(ch))
        {
                AFFECT_DATA *af;
                int drain = 0;
                for (af = ch->affected; af; af = af->next)
                        if (!af->deleted && af->type == gsn_lamia_touch && af->location == APPLY_WIS)
                                drain = UMAX(drain, -af->modifier);
                return 13 - URANGE(0, drain, 3);
        }

        max = 25 + race_table[ch->race].wis_bonus +  class_table[ch->class].class_stats[2];
        return URANGE(3, ch->pcdata->perm_wis + ch->pcdata->mod_wis, max);
}


int get_curr_dex(CHAR_DATA *ch)
{
        int max;

        if (IS_NPC(ch))
                return 13;

        max = 25 + race_table[ch->race].dex_bonus + class_table[ch->class].class_stats[3];
        return URANGE(3, ch->pcdata->perm_dex + ch->pcdata->mod_dex, max);
}


int get_curr_con(CHAR_DATA *ch)
{
        int max;

        if (IS_NPC(ch))
                return 13;

        max = 25 + race_table[ch->race].con_bonus + class_table[ch->class].class_stats[4];
        return URANGE(3, ch->pcdata->perm_con + ch->pcdata->mod_con, max);
}


/*
 * Retrieve a character's carry capacity.
 */
int can_carry_n( CHAR_DATA *ch )
{
        if ( !IS_NPC( ch ) && ch->level >= LEVEL_IMMORTAL )
                return 1000;

        /*if ( IS_NPC( ch ) && IS_SET( ch->act, ACT_PET ) )
                return 0;*/

        return MAX_WEAR + 2 * get_curr_dex( ch ) / 2;
}

/*
 * Retrieve a character's vault item-number capacity.
 */
int can_vault_n( CHAR_DATA *ch )
{
        if ( !IS_NPC( ch ) && ch->level >= LEVEL_IMMORTAL )
                return 1000;

        /*if ( IS_NPC( ch ) && IS_SET( ch->act, ACT_PET ) )
                return 0;*/

        return (UMAX(20, (ch->level * 2)));
}


/*
 * Retrieve a character's carry capacity.
 */
int can_carry_w( CHAR_DATA *ch )
{
        if ( !IS_NPC( ch ) && ch->level >= LEVEL_IMMORTAL )
                return 1000000;

        /*if ( IS_NPC( ch ) && IS_SET( ch->act, ACT_PET ) )
                return 0;*/

        return str_app[get_curr_str( ch )].carry;
}

/*
 * Retrieve a character's vault weight capacity.
 */
int can_vault_w( CHAR_DATA *ch )
{
        if ( !IS_NPC( ch ) && ch->level >= LEVEL_IMMORTAL )
                return 1000000;

        /*if ( IS_NPC( ch ) && IS_SET( ch->act, ACT_PET ) )
                return 0;*/

        return (UMAX(100, (ch->level * 10)));
}

/*
 * Check to see if ch has any crafting or spellcrafting skills.  Update these functions if you add spells/skills
 * that fit into either of those categories. --Owl 4/5/22
 */

bool can_craft( CHAR_DATA *ch )
{
        if ( ( ch->pcdata->learned[gsn_forge]
        ||     ch->pcdata->learned[gsn_poison_weapon]
        ||     ch->pcdata->learned[gsn_sharpen]
        ||     ch->class == CLASS_SMITHY )
        && ( !IS_NPC( ch ) ) )
        {
                return TRUE;
        }
        else {
                return FALSE;
        }
}

bool can_spellcraft( CHAR_DATA *ch )
{
        if ( ( ch->pcdata->learned[gsn_bark_skin]
        ||     ch->pcdata->learned[gsn_bladethirst]
        ||     ch->pcdata->learned[gsn_bless_weapon]
        ||     ch->pcdata->learned[gsn_brew]
        ||     ch->pcdata->learned[gsn_continual_light]
        ||     ch->pcdata->learned[gsn_create_food]
        ||     ch->pcdata->learned[gsn_create_spring]
        ||     ch->pcdata->learned[gsn_create_water]
        ||     ch->pcdata->learned[gsn_enchant_weapon]
        ||     ch->pcdata->learned[gsn_enhance_armor]
        ||     ch->pcdata->learned[gsn_flesh_armor]
        ||     ch->pcdata->learned[gsn_scribe]
        ||     ch->pcdata->learned[gsn_summon_demon]
        ||     ch->pcdata->learned[gsn_summon_familiar]
        ||     ch->pcdata->learned[gsn_recharge_item]
        ||     ch->pcdata->learned[gsn_stone_skin] )
        && ( !IS_NPC( ch ) ) )
        {
                return TRUE;
        }
        else {
                return FALSE;
        }
}


/*
 * See if a string is one of the names of an object.
 * New is_name sent in by Alander.
 */
bool is_name( const char *str, char *namelist )
{
        char name [ MAX_INPUT_LENGTH ];

        for ( ; ; )
        {
                namelist = one_argument( namelist, name );
                if ( name[0] == '\0' )
                        return FALSE;
                if ( !str_prefix( str, name ) )
                        return TRUE;
        }
}


/*
 * Match multiple keywords against a name list
 * Gezhp 2000
 */
bool multi_keyword_match (char *keys, char *namelist)
{
        char buf [MAX_INPUT_LENGTH];
        bool match = FALSE;

        for (;;)
        {
                keys = one_argument (keys, buf);
                if (buf[0] == '\0')
                        break;
                if (!is_name (buf, namelist))
                        return FALSE;
                match = TRUE;
        }

        return match;
}


bool is_full_name( const char *str, char *namelist )
{
        char name [ MAX_INPUT_LENGTH ];

        for ( ; ; )
        {
                namelist = one_argument( namelist, name );
                if ( name[0] == '\0' )
                        return FALSE;
                if ( !str_cmp( str, name ) )
                        return TRUE;
        }
}

/*
 * Parse an exact live-instance selector such as "#123".
 *
 * Returns TRUE only if the entire argument is:
 *
 *     #
 *     followed by one or more decimal digits
 *     representing a non-zero uint64_t value.
 */
bool parse_target_id(const char *argument, uint64_t *target_id)
{
        const unsigned char *p;
        uint64_t value;
        unsigned int digit;

        if (!argument || !target_id)
                return FALSE;

        if (argument[0] != '#' || argument[1] == '\0')
                return FALSE;

        value = 0;

        for (p = (const unsigned char *)argument + 1; *p; p++)
        {
                if (!isdigit(*p))
                        return FALSE;

                digit = (unsigned int)(*p - '0');

                if (value > (UINT64_MAX - digit) / 10)
                        return FALSE;

                value = value * 10 + digit;
        }

        if (value == 0)
                return FALSE;

        *target_id = value;
        return TRUE;
}

/* Gear remains owned while combat temporarily suppresses its stealth bits. */
static unsigned long int combat_gear_stealth_mask(CHAR_DATA *ch)
{
        CHAR_DATA *fch;
        bool fighting;
        unsigned long int mask;

        if (!ch)
                return 0;

        fighting = ch->combat_stealth_transition || ch->fighting != NULL;
        if (!fighting)
        {
                for (fch = char_list; fch; fch = fch->next)
                {
                        if (!fch->deleted && fch->fighting == ch)
                        {
                                fighting = TRUE;
                                break;
                        }
                }
        }

        if (!fighting)
                return 0;

        mask = AFF_INVISIBLE;
        if (ch->form != FORM_CHAMELEON)
                mask |= AFF_SNEAK | AFF_HIDE;
        return mask;
}

static unsigned long int affect_bits_from_source(CHAR_DATA *ch,
    unsigned long int bits, int source_type)
{
        if (source_type == AFFECT_SOURCE_OBJECT
        ||  source_type == AFFECT_SOURCE_OBJSET)
                bits &= ~combat_gear_stealth_mask(ch);
        return bits;
}

unsigned long int affect_effective_bits(CHAR_DATA *ch, AFFECT_DATA *paf)
{
        if (!paf || paf->deleted)
                return 0;
        return affect_bits_from_source(ch, paf->bitvector, paf->source_type);
}

/* Raw object bitvectors do not have character-owned APPLY records. */
static unsigned long int worn_gear_stealth_bits(CHAR_DATA *ch)
{
        OBJ_DATA *obj;
        AFFECT_DATA *paf;
        unsigned long int bits = 0;

        for (obj = ch->carrying; obj; obj = obj->next_content)
        {
                if (obj->deleted || obj->wear_loc == WEAR_NONE
                ||  obj->wear_loc == WEAR_RANGED_WEAPON)
                        continue;

                if (!obj->how_created || obj->how_created == CREATED_PRE_DD5)
                {
                        for (paf = obj->pIndexData->affected; paf; paf = paf->next)
                                if (!paf->deleted)
                                        bits |= paf->bitvector;
                }
                for (paf = obj->affected; paf; paf = paf->next)
                        if (!paf->deleted)
                                bits |= paf->bitvector;
        }

        return bits & (AFF_INVISIBLE | AFF_SNEAK | AFF_HIDE);
}

/* Re-read current providers; never replay a saved pre-combat flag mask. */
void refresh_combat_gear_stealth(CHAR_DATA *ch)
{
        AFFECT_DATA *paf;
        unsigned long int gear_bits;
        unsigned long int other_bits;
        unsigned long int mask;

        if (!ch || ch->deleted)
                return;

        gear_bits = worn_gear_stealth_bits(ch);
        other_bits = IS_NPC(ch) ? ch->intrinsic_affected_by : 0;
        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted)
                        continue;
                if (paf->source_type == AFFECT_SOURCE_OBJECT
                ||  paf->source_type == AFFECT_SOURCE_OBJSET)
                        gear_bits |= paf->bitvector;
                else
                        other_bits |= paf->bitvector;
        }

        gear_bits &= AFF_INVISIBLE | AFF_SNEAK | AFF_HIDE;
        mask = combat_gear_stealth_mask(ch);
        REMOVE_BIT(ch->affected_by, gear_bits & mask & ~other_bits);
        SET_BIT(ch->affected_by, gear_bits & ~mask);
}

/* Restore only the currently effective bits of remaining providers. */
static void restore_shared_affect_bits(CHAR_DATA *ch, AFFECT_DATA *removed)
{
        AFFECT_DATA *paf;
        unsigned long int shared_bits;

        if (!ch || !removed || !removed->bitvector)
                return;

        /*
         * An NPC's currently active intrinsic flags are independent
         * providers.  Removing a temporary spell, item, set or form affect
         * must not erase an overlapping intrinsic mob flag.
         *
         * Deliberate dispels/removal effects clear intrinsic_affected_by
         * separately before this restoration is relevant.
         */
        if (IS_NPC(ch))
        {
                shared_bits =
                    ch->intrinsic_affected_by
                    & removed->bitvector;
        }
        else
        {
                shared_bits = 0;
        }

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf == removed || paf->deleted)
                        continue;

                shared_bits |=
                    affect_effective_bits(ch, paf)
                    & removed->bitvector;
        }

        SET_BIT(ch->affected_by, shared_bits);
}

/*
 * Equipped-object effects are owned by the wear slot rather than target_id.
 *
 * target_id identifies a live runtime object, but saved objects do not retain
 * that identifier across login.  A wear slot is stable across save/load and
 * only one object can occupy a slot at a time.
 */
static uint64_t equipment_affect_source_id(int wear_loc)
{
        return (uint64_t)(wear_loc + 1);
}


/*
 * Each object-set bonus tier needs its own stable source.
 */
static uint64_t objset_affect_source_id(OBJSET_INDEX_DATA *pObjSetIndex,
                                        int pos)
{
        return ((uint64_t)(unsigned int)pObjSetIndex->vnum * 16ULL)
             + (uint64_t)(unsigned int)pos;
}


/*
 * Apply/remove one of the APPLY_* values which represents a persistent
 * character affect rather than a numeric modifier.
 *
 * Different providers receive different source ownership, allowing spells,
 * forms, equipment and set bonuses to coexist without removing one another.
 */
static void modify_sourced_special_apply(CHAR_DATA *ch, AFFECT_DATA *source,
                                         bool fAdd, int source_type,
                                         uint64_t source_id)
{
        AFFECT_DATA af;
        AFFECT_DATA *legacy;
        int sn = -1;
        unsigned long int bit = 0;
        bool was_active;
        bool is_active;
        const char *gain_char = NULL;
        const char *gain_room = NULL;
        const char *lose_char = NULL;
        const char *lose_room = NULL;

        switch (source->location)
        {
        case APPLY_SANCTUARY:
                sn = skill_lookup("sanctuary");
                bit = AFF_SANCTUARY;
                gain_char = "<15>You are surrounded by a white aura.<0>\n\r";
                gain_room = "<15>$c is surrounded by a white aura.<0>";
                lose_char = "<250>The white aura around your body vanishes.<0>\n\r";
                lose_room = "<250>The white aura around $n's body vanishes.<0>";
                break;

        case APPLY_SNEAK:
                sn = skill_lookup("sneak");
                bit = AFF_SNEAK;
                gain_char = "You can now move amongst the shadows.\n\r";
                gain_room = "$n can now move amongst the shadows.";
                lose_char = "You emerge from the shadows.\n\r";
                lose_room = "$n emerges from the shadows.";
                break;

        case APPLY_INVIS:
                sn = skill_lookup("invis");
                bit = AFF_INVISIBLE;
                gain_char = "<39>You fade out of existence.<0>\n\r";
                gain_room = "$n fades out of existence.";
                lose_char = "You fade back into existence.\n\r";
                lose_room = "$n fades back into existence.";
                break;

        case APPLY_DETECT_INVIS:
                sn = skill_lookup("detect invis");
                bit = AFF_DETECT_INVIS;
                gain_char = "Your eyes tingle.\n\r";
                gain_room = "$n's eyes tingle.";
                lose_char = "You no longer see invisible objects.\n\r";
                lose_room = "$n's eyes stop tingling.";
                break;

        case APPLY_DETECT_HIDDEN:
                sn = skill_lookup("detect hidden");
                bit = AFF_DETECT_HIDDEN;
                gain_char = "Your awareness improves.\n\r";
                lose_char = "You feel less aware of your surroundings.\n\r";
                break;

        case APPLY_FLAMING:
                sn = skill_lookup("fireshield");
                bit = AFF_FLAMING;
                gain_char = "<196>A flaming aura surrounds you!<0>\n\r";
                gain_room = "<196>The air around $n's form bursts into flame.<0>";
                lose_char = "<88>The flames around your body fizzle out.<0>\n\r";
                lose_room = "<88>The flames around $n's body fizzle out.<0>";
                break;

        case APPLY_PROTECT:
                sn = skill_lookup("protection");
                bit = AFF_PROTECT;
                gain_char = "You feel protected.\n\r";
                lose_char = "<214>You feel less protected.<0>\n\r";
                break;

        case APPLY_FLY:
                sn = skill_lookup("fly");
                bit = AFF_FLYING;
                gain_char = "The sensation of gravity leaves your body.\n\r";
                gain_room = "$n seems no longer to be affected by gravity.";
                lose_char = "You feel the pull of gravity slowly return.\n\r";
                lose_room = "$n seems to be affected by gravity once more.";
                break;

        case APPLY_PASS_DOOR:
                sn = skill_lookup("pass door");
                bit = AFF_PASS_DOOR;
                gain_char = "<230>You become translucent.<0>\n\r";
                gain_room = "$n turns translucent.";
                lose_char = "You feel solid again.\n\r";
                lose_room = "$n looks solid once more.";
                break;

        case APPLY_GLOBE:
                sn = skill_lookup("globe");
                bit = AFF_GLOBE;
                gain_char = "You are surrounded by an invulnerable globe.\n\r";
                gain_room = "$n is surrounded by a scintillating globe.";
                lose_char = "The globe around you implodes.\n\r";
                lose_room = "The globe around $n implodes.";
                break;

        case APPLY_BREATHE_WATER:
                sn = skill_lookup("breathe water");
                bit = 0;
                gain_char = "Your lungs begin to tingle and pulse.\n\r";
                lose_char = "Your lungs revert to normal.\n\r";
                break;

        default:
                return;
        }

        if (sn < 0)
        {
                bug("Modify_sourced_special_apply: missing skill for apply %d.",
                    source->location);
                return;
        }

        if (bit)
                was_active = IS_AFFECTED(ch, bit);
        else
                was_active = is_affected(ch, sn);

        if (fAdd)
        {
                /*
                 * Only suppress a duplicate from this exact provider.
                 *
                 * A spell, form, another item or a set bonus supplying the
                 * same effect must not prevent this provider being recorded.
                 */
                if (!is_affected_source(ch, sn, source_type, source_id))
                {
                        memset(&af, 0, sizeof(af));

                        af.type = sn;
                        af.duration = -1;
                        af.location = APPLY_NONE;
                        af.modifier = 0;
                        af.bitvector = bit;

                        affect_to_char_source(
                            ch,
                            &af,
                            source_type,
                            source_id);
                }
        }
        else
        {
                if (source_type == AFFECT_SOURCE_NONE)
                {
                        affect_strip(ch, sn);
                }
                else
                {
                        /*
                         * Backwards compatibility for player files written
                         * before equipment/set affects had source ownership.
                         *
                         * Old item APPLYs created an unsourced permanent
                         * affect. Adopt a matching legacy copy before removing
                         * it. Finite-duration spell affects are deliberately
                         * left alone.
                         */
                        if (!is_affected_source(
                                ch,
                                sn,
                                source_type,
                                source_id))
                        {
                                for (legacy = ch->affected;
                                     legacy;
                                     legacy = legacy->next)
                                {
                                        if (legacy->deleted)
                                                continue;

                                        if (legacy->type == sn
                                        &&  legacy->duration == -1
                                        &&  legacy->location == APPLY_NONE
                                        &&  legacy->modifier == 0
                                        &&  legacy->bitvector == bit
                                        &&  legacy->source_type
                                                == AFFECT_SOURCE_NONE)
                                        {
                                                legacy->source_type =
                                                    source_type;
                                                legacy->source_id =
                                                    source_id;
                                                break;
                                        }
                                }
                        }

                        affect_strip_source_sn(
                            ch,
                            sn,
                            source_type,
                            source_id);
                }
        }

        if (bit)
                is_active = IS_AFFECTED(ch, bit);
        else
                is_active = is_affected(ch, sn);

        /*
         * Only describe an effect appearing/disappearing when its overall
         * state actually changes. Removing one of several providers should
         * not claim that the effect has vanished.
         */
        if (fAdd && !was_active && is_active)
        {
                if (gain_char)
                        send_to_char(gain_char, ch);

                if (gain_room)
                        act(gain_room, ch, NULL, NULL, TO_ROOM);
        }
        else if (!fAdd && was_active && !is_active)
        {
                if (lose_char)
                        send_to_char(lose_char, ch);

                if (lose_room)
                        act(lose_room, ch, NULL, NULL, TO_ROOM);
        }
}

static int affect_update_depth;

static bool rem_bonus_objset_after_removals(
    OBJSET_INDEX_DATA *pObjSetIndex, CHAR_DATA *ch, OBJ_DATA *obj, int pos,
    OBJ_DATA *const *removed, int removed_count);

static bool wield_preview_removed(OBJ_DATA *obj,
                                  OBJ_DATA *const *removed, int removed_count)
{
        int i;

        for (i = 0; i < removed_count; i++)
        {
                if (removed[i] == obj)
                        return TRUE;
        }

        return FALSE;
}

/* Keep real and projected automatic drops in the same priority order. */
static OBJ_DATA *overweight_weapon(OBJ_DATA *primary, OBJ_DATA *secondary,
                                   int max_weight)
{
        int primary_weight = primary ? get_obj_weight(primary) : 0;
        int secondary_weight = secondary ? get_obj_weight(secondary) : 0;

        if (primary && primary_weight > max_weight)
                return primary;
        if (secondary && secondary_weight > max_weight)
                return secondary;
        if (primary && secondary
            && primary_weight + secondary_weight > max_weight)
                return secondary;

        return NULL;
}

/* Ranged-slot objects contribute these affects only while held to shoot. */
static int object_wield_strength(const OBJ_DATA *obj)
{
        const AFFECT_DATA *paf;
        int strength = 0;

        if (!obj->how_created || obj->how_created == CREATED_PRE_DD5)
        {
                for (paf = obj->pIndexData->affected; paf; paf = paf->next)
                        if (paf->location == APPLY_STR)
                                strength += paf->modifier;
        }

        for (paf = obj->affected; paf; paf = paf->next)
                if (paf->location == APPLY_STR)
                        strength += paf->modifier;

        return strength;
}

/*
 * Predict complete unequips without changing affects, equipment or messages.
 * Removed objects are ordered, so a set bonus is lost only at the same
 * threshold crossing as a real unequip.
 */
static int strength_delta_after_removals(CHAR_DATA *ch,
                                         OBJ_DATA *const *removed,
                                         int removed_count)
{
        int modifier = 0;
        int i;

        for (i = 0; i < removed_count; i++)
        {
                OBJ_DATA *obj = removed[i];
                OBJSET_INDEX_DATA *pObjSetIndex;
                AFFECT_DATA *paf;

                pObjSetIndex = objects_objset(obj->pIndexData->vnum);
                if (pObjSetIndex)
                {
                        int pos = 0;

                        for (paf = pObjSetIndex->affected; paf; paf = paf->next)
                        {
                                pos++;
                                if (rem_bonus_objset_after_removals(
                                        pObjSetIndex, ch, obj, pos, removed, i))
                                {
                                        if (paf->location == APPLY_STR)
                                                modifier -= paf->modifier;
                                        break;
                                }
                        }
                }

                if (obj->wear_loc != WEAR_RANGED_WEAPON)
                        modifier -= object_wield_strength(obj);
        }

        return modifier;
}

/* A newly equipped item cannot supply strength for an ordinary WIELD. */
int get_wield_limit_after_removals(CHAR_DATA *ch, OBJ_DATA *const *removed,
                                  int removed_count)
{
        int modifier = IS_NPC(ch) ? 0
            : strength_delta_after_removals(ch, removed, removed_count);

        return str_app[get_curr_str_modified(ch, modifier)].wield;
}

/* The bow stays in the same set while it moves out of its ranged slot. */
bool can_hold_readied_bow(CHAR_DATA *ch, OBJ_DATA *bow,
                          OBJ_DATA *const *removed, int removed_count)
{
        int modifier;

        if (IS_NPC(ch))
                return TRUE;

        modifier = strength_delta_after_removals(ch, removed, removed_count)
            + object_wield_strength(bow);
        return get_obj_weight(bow)
            <= str_app[get_curr_str_modified(ch, modifier)].wield;
}

/*
 * WIELD can remove only its two weapons and shield. The caller provides
 * three entries and passes each manual removal only while it is still worn
 * in the preview. Automatic drops follow the normal completed-unequip check.
 */
int preview_wield_removal(CHAR_DATA *ch, OBJ_DATA *obj,
                          OBJ_DATA **removed, int removed_count)
{
        removed[removed_count++] = obj;

        if (IS_NPC(ch) || affect_update_depth)
                return removed_count;

        for (;;)
        {
                OBJ_DATA *primary = get_eq_char(ch, WEAR_WIELD);
                OBJ_DATA *secondary = get_eq_char(ch, WEAR_DUAL);
                OBJ_DATA *wield;

                if (wield_preview_removed(primary, removed, removed_count))
                        primary = NULL;
                if (wield_preview_removed(secondary, removed, removed_count))
                        secondary = NULL;

                wield = overweight_weapon(
                    primary, secondary,
                    get_wield_limit_after_removals(ch, removed, removed_count));
                if (!wield)
                        break;

                removed[removed_count++] = wield;
        }

        return removed_count;
}

/*
 * Enforce the combined weapon-weight limit only after an affect or equipment
 * update has finished. Dropping a weapon can change strength again.
 */
static void check_weapon_weight(CHAR_DATA *ch, OBJ_DATA *weapon)
{
        OBJ_DATA *wield;

        if (IS_NPC(ch) || affect_update_depth)
                return;

        affect_update_depth++;

        for (;;)
        {
                OBJ_DATA *primary = get_eq_char(ch, WEAR_WIELD);
                OBJ_DATA *secondary = get_eq_char(ch, WEAR_DUAL);
                int max_weight = str_app[get_curr_str(ch)].wield;

                /* Never count or drop an item whose affects are in progress. */
                if (primary == weapon)
                        primary = NULL;
                if (secondary == weapon)
                        secondary = NULL;

                wield = overweight_weapon(primary, secondary, max_weight);
                if (!wield)
                        break;

                unequip_char(ch, wield);
                /* Enforce the weight limit without bypassing ROOM_NO_DROP. */
                if (!ch->in_room)
                        continue;
                if (IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
                {
                        act("$p is too heavy for you to hold! You keep it in your inventory.",
                            ch, wield, NULL, TO_CHAR);
                        act("$n stops wielding $p.", ch, wield, NULL, TO_ROOM);
                        continue;
                }
                obj_from_char(wield);
                act("$p is too heavy for you to hold!\n\rYour weapon slips from your hand.",
                    ch, wield, NULL, TO_CHAR);
                act("$n drops $p.", ch, wield, NULL, TO_ROOM);
                obj_to_room(wield, ch->in_room);
        }

        affect_update_depth--;
}


/*
 * Keep transient strength changes from dropping gear during equipment swaps.
 * Finish the swap before invoking combat callbacks.
 */
void begin_equipment_update(void)
{
        affect_update_depth++;
}

void end_equipment_update(CHAR_DATA *ch)
{
        affect_update_depth--;
        check_weapon_weight(ch, NULL);
}


/* Only the strongest Curse/Hex boon supplies each overlapping stat bonus. */
static bool is_undead_boon_stat(const AFFECT_DATA *paf)
{
        SPELL_FUN *spell;

        if (!paf || paf->type < 0 || paf->type >= MAX_SKILL
        ||  paf->source_type != AFFECT_SOURCE_NONE)
                return FALSE;
        spell = skill_table[paf->type].spell_fun;
        if (spell != spell_curse && spell != spell_hex)
                return FALSE;
        switch (paf->location)
        {
        case APPLY_HITROLL:
        case APPLY_DAMROLL:
                return paf->modifier > 0;
        case APPLY_AC:
        case APPLY_SAVING_SPELL:
        case APPLY_SAVING_BREATH:
                return paf->modifier < 0;
        default:
                return FALSE;
        }
}

static int undead_boon_stat_delta(CHAR_DATA *ch, const AFFECT_DATA *paf)
{
        AFFECT_DATA *other;
        long long strongest = 0;
        long long amount;

        if (!is_undead_boon_stat(paf))
                return paf->modifier;
        for (other = ch->affected; other; other = other->next)
        {
                if (other == paf || other->deleted
                ||  other->location != paf->location
                ||  !is_undead_boon_stat(other))
                        continue;
                amount = other->modifier < 0
                    ? -(long long)other->modifier : other->modifier;
                strongest = UMAX(strongest, amount);
        }
        amount = paf->modifier < 0 ? -(long long)paf->modifier : paf->modifier;
        amount = UMAX(0, amount - strongest);
        return (int)(paf->modifier < 0 ? -amount : amount);
}

/* Discount the movement cost, not recall's room, item or combat restrictions. */
int recall_move_cost(CHAR_DATA *ch)
{
        AFFECT_DATA *paf;
        int cost;
        int reduction = 0;
        SPELL_FUN *spell;

        if (!ch)
                return 0;
        cost = ch->move - ch->move / 2;
        if (cost <= 0 || !IS_UNDEAD(ch))
                return cost;
        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted || paf->source_type != AFFECT_SOURCE_NONE
                ||  paf->location != APPLY_NONE || paf->modifier <= 0
                ||  paf->type < 0 || paf->type >= MAX_SKILL)
                        continue;
                spell = skill_table[paf->type].spell_fun;
                if (spell == spell_curse && paf->modifier == 25)
                        reduction = UMAX(reduction, 25);
                else if (spell == spell_hex && paf->modifier == 50)
                        reduction = UMAX(reduction, 50);
        }
        /* Round the charge up so a small positive cost does not disappear. */
        return (int)(((long long)cost * (100 - reduction) + 99) / 100);
}

/*
 * Apply or remove an affect to a character.
 */
static void affect_modify_source(CHAR_DATA *ch, AFFECT_DATA *paf,
                                 bool fAdd, OBJ_DATA *weapon,
                                 int source_type, uint64_t source_id)
{
        OBJ_DATA *wield;
        char buf [MAX_STRING_LENGTH];
        int mod;

        bool heard_before = can_hear(ch);

        affect_update_depth++;
        mod = source_type == AFFECT_SOURCE_NONE
            ? undead_boon_stat_delta(ch, paf) : paf->modifier;

        if ( fAdd )
        {
                SET_BIT(ch->affected_by,
                    affect_bits_from_source(ch, paf->bitvector, source_type));
                if (paf->bitvector & AFF_FLYING)
                        clear_fall_source(ch);
        }
        else
        {
                REMOVE_BIT(ch->affected_by, paf->bitvector);
                restore_shared_affect_bits(ch, paf);
                mod = 0 - mod;
        }

        if (heard_before != can_hear(ch) && ch->desc)
                media_hearing_refresh(ch->desc);

        switch ( paf->location )
        {
            default:
                sprintf( buf, "Affect_modify: unknown location %d on %s.",
                        paf->location, ch->name );
                bug ( buf, 0 );
                affect_update_depth--;
                return;

            case APPLY_NONE:
                break;

            case APPLY_STR:
                    if ( !IS_NPC( ch ) )
                            ch->pcdata->mod_str += mod;
                    break;

            case APPLY_DEX:
                if ( !IS_NPC( ch ) )
                        ch->pcdata->mod_dex += mod;
                break;

            case APPLY_INT:
                if ( !IS_NPC( ch ) )
                        ch->pcdata->mod_int += mod;
                break;

            case APPLY_WIS:
                if ( !IS_NPC( ch ) )
                        ch->pcdata->mod_wis += mod;
                break;

            case APPLY_CON:
                if ( !IS_NPC( ch ) )
                        ch->pcdata->mod_con += mod;
                break;

            case APPLY_SEX:
                ch->sex += mod;
                break;

            case APPLY_CLASS:
            case APPLY_LEVEL:
            case APPLY_AGE:
            case APPLY_HEIGHT:
            case APPLY_WEIGHT:
            case APPLY_GOLD:
            case APPLY_EXP:
            case APPLY_DRAGON_AURA:
                break;

            case APPLY_SWIFTNESS:
                ch->swiftness +=mod;
                break;

            case APPLY_CRIT:
                ch->crit +=mod;
                break;

            case APPLY_MANA:
                ch->max_mana += mod;
                break;

            case APPLY_HIT:
                ch->max_hit += mod;
                break;

            case APPLY_MOVE:
                ch->max_move += mod;
                break;

            case APPLY_AC:
                ch->armor += mod;
                break;

            case APPLY_HITROLL:
                ch->hitroll += mod;
                break;

            case APPLY_DAMROLL:
                ch->damroll += mod;
                break;

            case APPLY_SAVING_PARA:
            case APPLY_SAVING_ROD:
            case APPLY_SAVING_PETRI:
            case APPLY_SAVING_BREATH:
            case APPLY_SAVING_SPELL:
                ch->saving_throw += mod;
                break;

            case APPLY_INSCRIBED:
                ch->inscription_total += mod;
                break;

            case APPLY_STRENGTHEN:
                if ( fAdd )
                {
                        ch->damage_mitigation += mod;
                        send_to_char( "Your armour provides additional damage mitigation.\n\r", ch );
                        break;
                }
                else
                {
                        ch->damage_mitigation += mod;
                        send_to_char( "Your damage mitigation reduces somewhat.\n\r", ch );
                        break;
                }

            case APPLY_ENGRAVED:
                if ( fAdd )
                {
                        ch->damage_enhancement += mod;
                        if ( ( (wield = get_eq_char(ch, WEAR_WIELD)) && !IS_SET(wield->ego_flags, EGO_ITEM_ENGRAVED))
                                || !(wield = get_eq_char(ch, WEAR_WIELD)) )
                        {
                              send_to_char( "You will need to wield an engraved weapon to benefit from this engraving.\n\r", ch );
                        }
                        break;
                }
                else
                {
                        ch->damage_enhancement += mod;
                        break;
                }


            case APPLY_BALANCE:
                if( fAdd )
                {
                        send_to_char( "The counterbalanced weapon will improve your attack speed.\n\r", ch );
                        break;
                }
                else
                {
                        send_to_char( "You feel less prepared for battle.\n\r", ch );
                        break;
                }
            case APPLY_SERRATED:
                if( fAdd )
                {
                        break;
                }
                else
                {
                        break;
                }

            case APPLY_SANCTUARY:
            case APPLY_SNEAK:
            case APPLY_INVIS:
            case APPLY_DETECT_INVIS:
            case APPLY_DETECT_HIDDEN:
            case APPLY_FLAMING:
            case APPLY_PROTECT:
            case APPLY_FLY:
            case APPLY_PASS_DOOR:
            case APPLY_GLOBE:
            case APPLY_BREATHE_WATER:
                modify_sourced_special_apply(
                    ch,
                    paf,
                    fAdd,
                    source_type,
                    source_id);
                break;

            case APPLY_RESIST_HEAT:
                ch->resist_heat += mod;
                break;

            case APPLY_RESIST_COLD:
                ch->resist_cold += mod;
                break;

            case APPLY_RESIST_LIGHTNING:
                ch->resist_lightning += mod;
                break;

            case APPLY_RESIST_ACID:
                ch->resist_acid += mod;
                break;



        }

        affect_update_depth--;
        check_weapon_weight(ch, weapon);
}

void affect_modify(CHAR_DATA *ch, AFFECT_DATA *paf,
                   bool fAdd, OBJ_DATA *weapon)
{
        affect_modify_source(
            ch,
            paf,
            fAdd,
            weapon,
            AFFECT_SOURCE_NONE,
            0);
}

/*
 * Human-readable marker for the owner of a sourced affect.
 *
 * Ordinary spell affects remain unmarked.  Intrinsic NPC AFF flags are not
 * AFFECT_DATA sources and therefore also retain their existing display.
 */
const char *affect_source_display_suffix(const AFFECT_DATA *paf)
{
        if (!paf)
                return "   ";

        switch (paf->source_type)
        {
        case AFFECT_SOURCE_OBJECT:
                return "{x({WO{x){x";

        case AFFECT_SOURCE_OBJSET:
                return "{x({CS{x){x";

        case AFFECT_SOURCE_CREATURE:
                return "{x({mC{x){x";

        case AFFECT_SOURCE_FORM:
                return "{x({gF{x){x";

        case AFFECT_SOURCE_NONE:
        default:
                return "   ";
        }
}

void affect_to_char_source(CHAR_DATA *ch, AFFECT_DATA *paf,
                           int source_type, uint64_t source_id)
{
        AFFECT_DATA *paf_new;

        if (!affect_free)
        {
                paf_new = alloc_perm(sizeof(*paf_new));
        }
        else
        {
                paf_new = affect_free;
                affect_free = affect_free->next;
        }

        *paf_new = *paf;
        paf_new->source_type = source_type;
        paf_new->source_id = source_id;
        paf_new->deleted = FALSE;
        paf_new->next = ch->affected;
        ch->affected = paf_new;

        affect_modify_source(ch, paf_new, TRUE, NULL, source_type, source_id);

        /* Phasing ends combat references while preserving group membership. */
        if ((paf_new->bitvector & AFF_NON_CORPOREAL)
        &&  is_noncorporeal_player(ch))
                stop_fighting(ch, TRUE);
}


void affect_to_char(CHAR_DATA *ch, AFFECT_DATA *paf)
{
        affect_to_char_source(
                ch,
                paf,
                AFFECT_SOURCE_NONE,
                0);
}

/*
 * Remove an affect from a char.
 */
void affect_remove( CHAR_DATA *ch, AFFECT_DATA *paf )
{
        bool was_charmed;

        if ( !ch->affected )
        {
                bug( "Affect_remove: no affect.", 0 );
                return;
        }

        if (paf->deleted)
                return;

        /* A cure/dispel owns this affect, not the victim's own prey. */
        if (ch->body_wrap_affect == paf)
        {
                CHAR_DATA *source = ch->body_wrap_source;
                if (source && source->target_id == ch->body_wrap_source_id
                && source->body_wrap_target == ch)
                        source->body_wrap_target = NULL;
                ch->body_wrap_affect = NULL;
                ch->body_wrap_source = NULL;
                ch->body_wrap_source_id = 0;
                ch->body_wrap_pulses = 0;
        }
        was_charmed = IS_AFFECTED(ch, AFF_CHARM) != 0;
        affect_modify( ch, paf, FALSE, NULL );

        paf->deleted = TRUE;

        /* Control ends only when its final charm provider is gone. */
        if (was_charmed && !IS_AFFECTED(ch, AFF_CHARM) && ch->master)
                stop_follower(ch);

        /* The inside link belongs only to the ordinary swallow affects. */
        if (paf->type == gsn_swallow
        &&  paf->source_type == AFFECT_SOURCE_NONE)
        {
                AFFECT_DATA *other;

                for (other = ch->affected; other; other = other->next)
                {
                        if (!other->deleted && other->type == gsn_swallow
                        &&  other->source_type == AFFECT_SOURCE_NONE)
                                break;
                }
                if (!other)
                        ch->inside = NULL;
        }

        return;
}


/* Generic Fireshield checks include its class spells. Named queries stay exact. */
static bool matches_affect_type(const AFFECT_DATA *paf, int sn)
{
        return paf->type == sn || (sn == gsn_fireshield
            && (paf->type == gsn_seraphic_mantle || paf->type == gsn_malefic_immolation));
}

void affect_strip( CHAR_DATA *ch, int sn )
{
        AFFECT_DATA *paf;

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted)
                        continue;

                /*
                 * Generic stripping applies only to ordinary affects.
                 * Form- and object-owned affects must be removed by their
                 * owning source.
                 */
                if (matches_affect_type(paf, sn)
                && (paf->source_type == AFFECT_SOURCE_NONE
                    /* Physical gas uses the ordinary paralysis cures. */
                    || (sn == gsn_paralysis && paf->duration >= 0
                        && paf->source_type == AFFECT_SOURCE_CREATURE)))
                {
                        affect_remove(ch, paf);
                }
        }

        return;
}

/*
 * Remove only affects belonging to one specific source.
 */
void affect_strip_source(CHAR_DATA *ch, int source_type, uint64_t source_id)
{
        AFFECT_DATA *paf;

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted)
                        continue;

                if (paf->source_type == source_type
                &&  paf->source_id == source_id)
                {
                        affect_remove(ch, paf);
                }
        }
}

/*
 * Return true if a char is affected by a spell.
 */
bool is_affected( CHAR_DATA *ch, int sn )
{
        AFFECT_DATA *paf;

        for ( paf = ch->affected; paf; paf = paf->next )
        {
                if ( paf->deleted )
                        continue;

                if ( matches_affect_type(paf, sn) )
                        return TRUE;
        }

        return FALSE;
}

bool affect_bit_is_supplied(CHAR_DATA *ch, unsigned long int bit)
{
        AFFECT_DATA *paf;

        if (!ch || !bit)
                return FALSE;

        /*
         * NPC prototype/spawn flags are an independent provider.
         *
         * They are not represented by AFFECT_DATA and therefore must be
         * checked explicitly before examining temporary/sourced affects.
         */
        if (IS_NPC(ch)
        &&  IS_SET(ch->intrinsic_affected_by, bit))
        {
                return TRUE;
        }

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted)
                        continue;

                if (affect_effective_bits(ch, paf) & bit)
                        return TRUE;
        }

        return FALSE;
}

/*
 * Return true if a status bit has a raw/intrinsic provider rather than
 * existing solely because of AFFECT_DATA.
 *
 * For NPCs, intrinsic_affected_by records the currently active intrinsic
 * providers.  The second case preserves support for legacy/raw runtime bits
 * which are not represented by AFFECT_DATA.
 */
bool affect_bit_has_raw_source(CHAR_DATA *ch, unsigned long int bit)
{
        if (!ch || !bit)
                return FALSE;

        if (IS_NPC(ch)
        &&  IS_SET(ch->intrinsic_affected_by, bit))
        {
                return TRUE;
        }

        if (IS_AFFECTED(ch, bit)
        &&  !affect_bit_is_supplied(ch, bit))
        {
                return TRUE;
        }

        return FALSE;
}


/*
 * Deliberately remove a raw/intrinsic provider of a status bit.
 *
 * This differs from ordinary AFFECT_DATA expiry.  On an NPC, the intrinsic
 * provider itself is removed for the remainder of this mob instance's life.
 *
 * Other AFFECT_DATA providers remain authoritative.  Thus dispelling an
 * intrinsic Sanctuary while an item still supplies Sanctuary removes the
 * intrinsic copy but leaves the character Sanctuaried until the item is
 * removed.
 *
 * Returns TRUE if the aggregate status remains active from another provider.
 */
bool affect_strip_raw_bit(CHAR_DATA *ch, unsigned long int bit)
{
        bool was_charmed;

        if (!ch || !bit)
                return FALSE;

        was_charmed = IS_AFFECTED(ch, AFF_CHARM) != 0;

        if (IS_NPC(ch))
        {
                REMOVE_BIT(
                    ch->intrinsic_affected_by,
                    bit);
        }

        if (affect_bit_is_supplied(ch, bit))
        {
                SET_BIT(
                    ch->affected_by,
                    bit);
        }
        else
        {
                REMOVE_BIT(
                    ch->affected_by,
                    bit);
        }

        if (was_charmed && !IS_AFFECTED(ch, AFF_CHARM) && ch->master)
                stop_follower(ch);

        return IS_AFFECTED(ch, bit) != 0;
}

/*
 * Remove one affect type belonging to one specific source.
 */
void affect_strip_source_sn(CHAR_DATA *ch, int sn,
                            int source_type, uint64_t source_id)
{
        AFFECT_DATA *paf;

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted)
                        continue;

                if (paf->type == sn
                &&  paf->source_type == source_type
                &&  paf->source_id == source_id)
                {
                        affect_remove(ch, paf);
                }
        }
}

/*
 * Return true if a specific source supplies this affect.
 */
bool is_affected_source(CHAR_DATA *ch, int sn,
                        int source_type, uint64_t source_id)
{
        AFFECT_DATA *paf;

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted)
                        continue;

                if (matches_affect_type(paf, sn)
                &&  paf->source_type == source_type
                &&  paf->source_id == source_id)
                {
                        return TRUE;
                }
        }

        return FALSE;
}

/*
 * Elemental resistance can be supplied either by a named character
 * affect or by an APPLY_RESIST_* modifier from equipment/set bonuses.
 */
bool has_elemental_resistance(CHAR_DATA *ch, int sn)
{
        if (!ch)
                return FALSE;

        /*
         * Spells and form-owned effects retain their normal identity.
         */
        if (is_affected(ch, sn))
                return TRUE;

        /*
         * Equipment and set bonuses contribute through the numeric
         * resistance fields.
         */
        if (sn == gsn_resist_heat)
                return ch->resist_heat > 0;

        if (sn == gsn_resist_cold)
                return ch->resist_cold > 0;

        if (sn == gsn_resist_lightning)
                return ch->resist_lightning > 0;

        if (sn == gsn_resist_acid)
                return ch->resist_acid > 0;

        return FALSE;
}

/*
 * Add or enhance an affect.
 */
void affect_join( CHAR_DATA *ch, AFFECT_DATA *paf )
{
        AFFECT_DATA *paf_old;

        for (paf_old = ch->affected; paf_old; paf_old = paf_old->next)
        {
                if (paf_old->deleted)
                        continue;

                /*
                 * Ordinary joined affects must not absorb an affect owned by
                 * a form, object, or other explicit source.
                 */
                if (paf_old->type == paf->type
                &&  paf_old->source_type == AFFECT_SOURCE_NONE)
                {
                        paf->duration += paf_old->duration;
                        paf->modifier += paf_old->modifier;
                        affect_remove(ch, paf_old);
                        break;
                }
        }

        affect_to_char( ch, paf );
        return;
}

/*
 * Check actual room membership, not merely a saved room pointer.
 *
 * Loading a player file sets ch->in_room before the character enters
 * the world. That temporary character must not affect room lighting.
 * NPCs and linkdead players still count when present in the room.
 */
static bool char_is_in_room_list(const CHAR_DATA *ch)
{
        const CHAR_DATA *rch;

        if (!ch || !ch->in_room)
                return FALSE;

        for (rch = ch->in_room->people; rch; rch = rch->next_in_room)
        {
                if (rch == ch)
                        return TRUE;
        }

        return FALSE;
}

/*
 * Move a char out of a room.
 */
/* Remove only the new wrap, leaving every other Hold provider intact. */
void clear_body_wrap(CHAR_DATA *victim)
{
        AFFECT_DATA *af;
        CHAR_DATA *source;

        if (!victim || !(af = victim->body_wrap_affect))
                return;
        source = victim->body_wrap_source;
        if (source && source->target_id == victim->body_wrap_source_id
        && source->body_wrap_target == victim)
                source->body_wrap_target = NULL;
        victim->body_wrap_affect = NULL;
        victim->body_wrap_source = NULL;
        victim->body_wrap_source_id = 0;
        victim->body_wrap_pulses = 0;
        if (!af->deleted)
                affect_remove(victim, af);
}

/* Invalidate callbacks even if someone leaves and returns at once. */
void release_body_wraps(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        if (!ch)
                return;
        ++ch->bounded_power_generation;
        victim = ch->body_wrap_target;
        ch->body_wrap_target = NULL;
        if (victim && victim->body_wrap_source == ch
        && victim->body_wrap_source_id == ch->target_id)
                clear_body_wrap(victim);
        clear_body_wrap(ch);
}

void char_from_room( CHAR_DATA *ch )
{
        OBJ_DATA *obj;

        gateway_leave(ch);

        release_body_wraps(ch);
        clear_rescue_retaliation(ch);
        clear_fall_source(ch);

        if ( !ch->in_room )
        {
                bug( "Char_from_room: NULL.", 0 );
                return;
        }

        release_creature_grips(ch);

        /* Departure ends this target's exposure and restores its modifier. */
        clear_stench_exposure(ch, FALSE);

        if ( !IS_NPC( ch ) )
                --ch->in_room->area->nplayer;

        if ( ( obj = get_eq_char( ch, WEAR_LIGHT ) )
            && obj->item_type == ITEM_LIGHT
            && obj->value[2] != 0
            && char_is_in_room_list(ch)
            && ch->in_room->light > 0 )
        {
                --ch->in_room->light;
        }

        if ( ch == ch->in_room->people )
        {
                ch->in_room->people = ch->next_in_room;
        }
        else
        {
                CHAR_DATA *prev;

                for ( prev = ch->in_room->people; prev; prev = prev->next_in_room )
                {
                        if ( prev->next_in_room == ch )
                        {
                                prev->next_in_room = ch->next_in_room;
                                break;
                        }
                }

                if ( !prev )
                        bug( "Char_from_room: ch not found.", 0 );
        }

        ROOM_INDEX_DATA *old_room = ch->in_room;

        ch->in_room      = NULL;
        ch->next_in_room = NULL;

        /* Notify web clients in the room that room contents changed */
        if (old_room && webgate_room_has_web_clients(old_room))
        {
                webgate_notify_room_update(old_room);
        }

        return;
}


/*
 * Move a char into a room.
 */
void char_to_room( CHAR_DATA *ch, ROOM_INDEX_DATA *pRoomIndex )
{
        OBJ_DATA *obj;

        if ( !pRoomIndex )
        {
                bug( "Char_to_room: NULL.", 0 );
                return;
        }

        ch->in_room             = pRoomIndex;
        ch->next_in_room        = pRoomIndex->people;
        pRoomIndex->people      = ch;

        update_creature_sunlight(ch);

        if (!IS_NPC(ch))
        {
                ++ch->in_room->area->nplayer;

                /*
                 * Replenish breath only outside both underwater sectors.
                 * Moving between underwater rooms must preserve remaining air.
                 */
                if ( ( ch->in_room->sector_type != SECT_UNDERWATER )
                  && ( ch->in_room->sector_type != SECT_UNDERWATER_GROUND ) )
                {
                        ch->pcdata->air_supply = FULL_AIR_SUPPLY;
                }
        }

        if ((obj = get_eq_char(ch, WEAR_LIGHT))
            && obj->item_type == ITEM_LIGHT
            && obj->value[2] != 0 )
        {
                ++ch->in_room->light;
        }

        /*
         * Refresh both persistent looping layers.
         *
         * Ambient:
         *     room > area > sector
         *
         * Music:
         *     room > area
         */
        media_env_refresh(ch, pRoomIndex, FALSE);
        media_music_refresh(ch, pRoomIndex, FALSE);
        update_weather_for_char(ch);

        /* Notify web clients in the room that room contents changed (both NPCs and players) */
        if (webgate_room_has_web_clients(pRoomIndex))
                webgate_notify_room_update(pRoomIndex);

        return;
}


/*
 * Give an obj to a char.
 */
void obj_to_char( OBJ_DATA *obj, CHAR_DATA *ch )
{
        obj->next_content = ch->carrying;
        ch->carrying = obj;
        obj->carried_by = ch;
        obj->in_room = NULL;
        obj->in_obj = NULL;
        ch->carry_number += get_obj_number( obj );
        if (!is_floating_disc(obj))
                ch->carry_weight += get_obj_weight( obj );
}

/*
 * Place an obj in a char's vault.
 */
void obj_to_charvault( OBJ_DATA *obj, CHAR_DATA *ch )
{
        obj->next_content = ch->pcdata->vault;
        ch->pcdata->vault = obj;
        obj->vaulted_by = ch;
        obj->in_room = NULL;
        obj->in_obj = NULL;
        ch->pcdata->vault_number += get_obj_number( obj );
        ch->pcdata->vault_weight += get_obj_weight( obj );
/*         sprintf(log_buf, "Vault weight is: %d\r\n", ch->pcdata->vault_weight);
        log_string(log_buf);
        sprintf(log_buf, "Vault number is: %d\r\n", ch->pcdata->vault_number);
        log_string(log_buf); */
        return;
}

/*
 * Give obj to char from a char's vault.
 */
void obj_to_charfromvault( OBJ_DATA *obj, CHAR_DATA *ch )
{
        obj->next_content = ch->carrying;
        ch->carrying = obj;
        obj->vaulted_by = NULL;
        obj->carried_by = ch;
        obj->in_room = NULL;
        obj->in_obj = NULL;
        ch->carry_number += get_obj_number( obj );
        if (!is_floating_disc(obj))
                ch->carry_weight += get_obj_weight( obj );
        ch->pcdata->vault_number -= get_obj_number( obj );
        ch->pcdata->vault_weight -= get_obj_weight( obj );
}


static void clear_morph_slots(CHAR_DATA *ch, const OBJ_DATA *obj)
{
        int slot;

        if (IS_NPC(ch) || !ch->pcdata)
                return;

        for (slot = 0; slot < MAX_WEAR; slot++)
                if (ch->pcdata->morph_list[slot] == obj)
                        ch->pcdata->morph_list[slot] = NULL;
}


/*
 * Take an obj from its character.
 */
void obj_from_char( OBJ_DATA *obj )
{
        CHAR_DATA *ch;

        gateway_released(obj);

        if ( !( ch = obj->carried_by ) )
        {
                bug( "Obj_from_char: null ch.", 0 );
                return;
        }

        if ( obj->wear_loc != WEAR_NONE )
                unequip_char( ch, obj );

        if ( ch->carrying == obj )
        {
                ch->carrying = obj->next_content;
        }
        else
        {
                OBJ_DATA *prev;

                for ( prev = ch->carrying; prev; prev = prev->next_content )
                {
                        if ( prev->next_content == obj )
                        {
                                prev->next_content = obj->next_content;
                                break;
                        }
                }

                if ( !prev )
                        bug( "Obj_from_char: obj not in list.", 0 );
        }

        clear_morph_slots(ch, obj);

        obj->carried_by = NULL;
        obj->next_content = NULL;
        ch->carry_number -= get_obj_number( obj );
        if (!is_floating_disc(obj))
                ch->carry_weight -= get_obj_weight( obj );
}

/*
 * Take an obj from a pc's vault
 */
void obj_from_charvault( OBJ_DATA *obj )
{
        CHAR_DATA *ch;

        if ( !( ch = obj->vaulted_by ) )
        {
                bug( "Obj_from_char: null ch.", 0 );
                return;
        }

        if ( ch->pcdata->vault == obj )
        {
                ch->pcdata->vault = obj->next_content;
        }
        else
        {
                OBJ_DATA *prev;

                for ( prev = ch->pcdata->vault; prev; prev = prev->next_content )
                {
                        if ( prev->next_content == obj )
                        {
                                prev->next_content = obj->next_content;
                                break;
                        }
                }

                if ( !prev )
                        bug( "Obj_from_char VAULT: obj not in VAULT list.", 0 );
        }


        obj->vaulted_by = NULL;
        obj->next_content = NULL;
        /* ch->pcdata->vault_number -= get_obj_number( obj );
        ch->pcdata->vault_weight -= get_obj_weight( obj ); */
}

/* Determine the highest level object in a container. Deals with deep nesting. */
int max_obj_in_obj_level(OBJ_DATA *obj)
{
    int max_level;
    int sub_max_level;
    OBJ_DATA *sub_obj;

    max_level = obj->level;

    for (sub_obj = obj->contains; sub_obj != NULL; sub_obj = sub_obj->next_content)
    {
        if (sub_obj->deleted)
        {
            continue;
        }

        sub_max_level = max_obj_in_obj_level(sub_obj);
        if (sub_max_level > max_level)
        {
            max_level = sub_max_level;
        }
    }
    return max_level;
}

/*
 * Find the ac value of an obj, including position effect.
 */
int apply_ac( OBJ_DATA *obj, int iWear )
{
        if ( obj->item_type != ITEM_ARMOR )
                return 0;

        switch ( iWear )
        {
            case WEAR_BODY:     return 3 * obj->value[0];
            case WEAR_HEAD:     return 2 * obj->value[0];
            case WEAR_LEGS:     return 2 * obj->value[0];
            case WEAR_FEET:     return     obj->value[0];
            case WEAR_HANDS:    return     obj->value[0];
            case WEAR_ARMS:     return     obj->value[0];
            case WEAR_SHIELD:   return     obj->value[0];
            case WEAR_FINGER_L: return     obj->value[0];
            case WEAR_FINGER_R: return     obj->value[0];
            case WEAR_NECK_1:   return     obj->value[0];
            case WEAR_NECK_2:   return     obj->value[0];
            case WEAR_ABOUT:    return 2 * obj->value[0];
            case WEAR_WAIST:    return     obj->value[0];
            case WEAR_WRIST_L:  return     obj->value[0];
            case WEAR_WRIST_R:  return     obj->value[0];
            case WEAR_HOLD:     return     obj->value[0];
        }

        return 0;
}


/*
 * Find a piece of eq on a character.
 */
OBJ_DATA *get_eq_char( CHAR_DATA *ch, int iWear )
{
        OBJ_DATA *obj;

        for ( obj = ch->carrying; obj; obj = obj->next_content )
        {
                if ( obj->deleted )
                        continue;

                if ( obj->wear_loc == iWear )
                        return obj;
        }

        return NULL;
}

/* Injured body weapons stay equipped, but cannot supply an attack. */
bool bodypart_weapon_usable(CHAR_DATA *ch, OBJ_DATA *obj)
{
        if (!ch || !obj || obj->deleted)
                return FALSE;
        if (obj->item_type != ITEM_WEAPON || !IS_OBJ_STAT(obj, ITEM_BODY_PART))
                return TRUE;
        if (obj->value[0] == 1)
                return HAS_HEAD(ch) && !IS_AFFECTED(ch, AFF_HEAD_TRAUMA);
        if (obj->value[0] == 3)
                return HAS_ARMS(ch) && !IS_AFFECTED(ch, AFF_ARM_TRAUMA);
        if (obj->value[0] == 6)
                return !IS_AFFECTED(ch, AFF_TAIL_TRAUMA);
        return TRUE;
}


/* Keep inventory/equipment lookups separate from offensive eligibility. */
OBJ_DATA *get_attack_weapon(CHAR_DATA *ch, int iWear)
{
        OBJ_DATA *obj;
        if (!ch)
                return NULL;
        obj = get_eq_char(ch, iWear);
        return bodypart_weapon_usable(ch, obj) ? obj : NULL;
}


/*
 * Reject incompatible equipment before a replacement removes existing gear.
 */
bool check_equip_alignment(CHAR_DATA *ch, OBJ_DATA *obj)
{
        if (   ( IS_OBJ_STAT( obj, ITEM_ANTI_EVIL   ) && IS_EVIL   ( ch ) )
            || ( IS_OBJ_STAT( obj, ITEM_ANTI_GOOD   ) && IS_GOOD   ( ch ) )
            || ( IS_OBJ_STAT( obj, ITEM_ANTI_NEUTRAL) && IS_NEUTRAL( ch ) ) )
        {
                /*
                 * Thanks to Morgenes for the bug fix here!
                 */
                act( "You are {Yzapped{x by $p and drop it.", ch, obj, NULL, TO_CHAR );
                act( "$n is {Yzapped{x by $p and drops it.",  ch, obj, NULL, TO_ROOM );
                obj_from_char( obj );
                obj_to_room( obj, ch->in_room );
                return FALSE;
        }

        return TRUE;
}


/*
 * An alignment change can invalidate equipment already being worn.
 * Restart after a drop: losing strength can also drop another weapon.
 */
void check_worn_alignment(CHAR_DATA *ch)
{
        OBJ_DATA *obj, *obj_next;

        for (obj = ch->carrying; obj; obj = obj_next)
        {
                obj_next = obj->next_content;

                if (obj->deleted || obj->wear_loc == WEAR_NONE)
                        continue;

                if (!check_equip_alignment(ch, obj))
                        obj_next = ch->carrying;
        }
}


/*
 * Equip a char with an obj.
 */
void equip_char( CHAR_DATA *ch, OBJ_DATA *obj, int iWear )
{
        AFFECT_DATA *paf;
        OBJSET_INDEX_DATA *pObjSetIndex;
        char         buf [ MAX_STRING_LENGTH ];

        if ( get_eq_char( ch, iWear ) )
        {
                sprintf( buf, "Equip_char: %s already equipped at %d.",
                        ch->name, iWear );
                bug( buf, 0 );
                return;
        }
        if (!check_equip_alignment(ch, obj))
                return;


        affect_update_depth++;

                /* set bonus hack - Brutus Jul 2022 */
        if ( !IS_NPC(ch) && ( pObjSetIndex = objects_objset(obj->pIndexData->vnum ) ) )
        {
                int count;

                count = 0;

                for ( paf = pObjSetIndex->affected; paf; paf = paf->next )
                {
                        count++;

                     /*   bug( "EQUIP_CHAR DEBUG: total count %d.", count ); */

                        if ( gets_bonus_objset ( pObjSetIndex, ch, obj, count) )
                        {
                                affect_modify_source(
                                    ch,
                                    paf,
                                    TRUE,
                                    obj,
                                    AFFECT_SOURCE_OBJSET,
                                    objset_affect_source_id(
                                        pObjSetIndex,
                                        count));

                                /* If the object your about to wear is NOT a set OR it is and you get a bonus then Apply effect */
                                send_to_char ( "{WYou obtain a set bonus.{x\n\r", ch);
                                break;
                        }
                }

        }
                /* End set bonus hack */

        if( iWear != WEAR_RANGED_WEAPON )
        {
                ch->armor -= apply_ac( obj, iWear );

                if (!obj->how_created || obj->how_created == CREATED_PRE_DD5)
                {
                        for ( paf = obj->pIndexData->affected; paf; paf = paf->next )
                        {
                                affect_modify_source(
                                    ch,
                                    paf,
                                    TRUE,
                                    obj,
                                    AFFECT_SOURCE_OBJECT,
                                    equipment_affect_source_id(iWear));
                        }
                }

                for ( paf = obj->affected; paf; paf = paf->next )
                {
                        affect_modify_source(
                            ch,
                            paf,
                            TRUE,
                            obj,
                            AFFECT_SOURCE_OBJECT,
                            equipment_affect_source_id(iWear));
                }

                if ( obj->item_type == ITEM_LIGHT
                    && iWear == WEAR_LIGHT
                    && obj->value[2] != 0
                    && char_is_in_room_list(ch) )
                        ++ch->in_room->light;
        }

        obj->wear_loc = iWear;
        clear_morph_slots(ch, obj);
        affect_update_depth--;
        check_weapon_weight(ch, NULL);
        update_pos( ch );
        return;
}


void form_equip_char (CHAR_DATA *ch, OBJ_DATA *obj, int iWear)
{
        OBJ_DATA *removed = NULL;

        /* force removal of old weapon */
        if ((removed = get_eq_char(ch, iWear)))
        {
                /* Shade Apr 2022 - don't forget to remember the weapon if applicable */
                unequip_char(ch, removed);
                ch->pcdata->morph_list[iWear] = removed;
        }

        /* do the equipping */
        equip_char(ch, obj, iWear);
}


/*
 * Unequip a char with an obj.
 */
void unequip_char( CHAR_DATA *ch, OBJ_DATA *obj )
{
        AFFECT_DATA *paf;
        char         buf [ MAX_STRING_LENGTH ];
        OBJSET_INDEX_DATA *pObjSetIndex;

        if ( obj->wear_loc == WEAR_NONE )
        {
                sprintf( buf, "Unequip_char: %s already unequipped with %d.",
                        ch->name, obj->pIndexData->vnum );
                bug( buf, 0 );
                return;
        }

        affect_update_depth++;

        /* Forced removals must stop songs just like the REMOVE command. */
        if (obj->item_type == ITEM_INSTRUMENT && obj->wear_loc == WEAR_HOLD)
                remove_songs(ch);

        /* set bonus hack - Brutus Jul 2022 */
        if ( !IS_NPC(ch) && ( pObjSetIndex = objects_objset(obj->pIndexData->vnum ) ) )
        {
                int count;

                count = 0;

                for ( paf = pObjSetIndex->affected; paf; paf = paf->next )
                {
                        count++;

                        if ( rem_bonus_objset ( pObjSetIndex, ch, obj, count) )
                        {
                                affect_modify_source(
                                    ch,
                                    paf,
                                    FALSE,
                                    obj,
                                    AFFECT_SOURCE_OBJSET,
                                    objset_affect_source_id(
                                        pObjSetIndex,
                                        count));

                                send_to_char ( "{WYour set bonus is removed.{x\n\r", ch);
                                break;
                        }
                }

        }  /* End set bonus hack */

        if( obj->wear_loc != WEAR_RANGED_WEAPON )
        {
                ch->armor += apply_ac( obj, obj->wear_loc );

                if (!obj->how_created || obj->how_created == CREATED_PRE_DD5)
                {
                        for ( paf = obj->pIndexData->affected; paf; paf = paf->next )
                        {
                                affect_modify_source(
                                    ch,
                                    paf,
                                    FALSE,
                                    obj,
                                    AFFECT_SOURCE_OBJECT,
                                    equipment_affect_source_id(
                                        obj->wear_loc));
                        }
                }

                for ( paf = obj->affected; paf; paf = paf->next )
                {
                        affect_modify_source(
                            ch,
                            paf,
                            FALSE,
                            obj,
                            AFFECT_SOURCE_OBJECT,
                            equipment_affect_source_id(
                                obj->wear_loc));
                }

                if ( obj->item_type == ITEM_LIGHT
                    && obj->wear_loc == WEAR_LIGHT
                    && obj->value[2] != 0
                    && char_is_in_room_list(ch)
                    && ch->in_room->light > 0 )
                        --ch->in_room->light;
        }

        obj->wear_loc = -1;
        affect_update_depth--;
        check_weapon_weight(ch, NULL);
        return;
}


/*
 * Bulk removal must clean every equipment affect without dropping another
 * inventory item into a room list while the caller is transferring gear.
 * Normal unequip cleanup still runs; no weapon remains worn afterwards.
 */
void unequip_all_for_removal(CHAR_DATA *ch)
{
        OBJ_DATA *obj;

        affect_update_depth++;
        for (obj = ch->carrying; obj; obj = obj->next_content)
        {
                if (!obj->deleted && obj->wear_loc != WEAR_NONE)
                        unequip_char(ch, obj);
        }
        affect_update_depth--;
}


/*
 * Count occurrences of an obj in a list.
 */
int count_obj_list( OBJ_INDEX_DATA *pObjIndex, OBJ_DATA *list )
{
        OBJ_DATA *obj;
        int       nMatch;

        nMatch = 0;
        for ( obj = list; obj; obj = obj->next_content )
        {
                if ( obj->deleted )
                        continue;

                if ( obj->pIndexData == pObjIndex )
                        nMatch++;
        }

        return nMatch;
}


/*
 * Move an obj out of a room.
 */
void obj_from_room( OBJ_DATA *obj )
{
        ROOM_INDEX_DATA *in_room;

        if ( !( in_room = obj->in_room ) )
        {
                bug( "obj_from_room: NULL.", 0 );
                return;
        }

        if (obj->pIndexData->vnum == OBJ_VNUM_NEXUS)
                gateway_removed(obj);

        if ( obj == in_room->contents )
        {
                in_room->contents = obj->next_content;
        }
        else
        {
                OBJ_DATA *prev;

                for ( prev = in_room->contents; prev; prev = prev->next_content )
                {
                        if ( prev->next_content == obj )
                        {
                                prev->next_content = obj->next_content;
                                break;
                        }
                }

                if ( !prev )
                {
                        bug( "Obj_from_room: obj not found.", 0 );
                        return;
                }
        }

        obj->in_room      = NULL;
        obj->next_content = NULL;
        return;
}

/*
 * Move an obj into a room.
 */
void obj_to_room( OBJ_DATA *obj, ROOM_INDEX_DATA *pRoomIndex )
{
        obj->next_content = pRoomIndex->contents;
        pRoomIndex->contents = obj;
        obj->in_room = pRoomIndex;
        obj->carried_by = NULL;
        obj->in_obj = NULL;
        return;
}


/* Keep the real weight for PUT and LOOK. Only the carrier gets relief. */
bool is_floating_disc(const OBJ_DATA *obj)
{
        return obj && obj->pIndexData
            && obj->pIndexData->vnum == OBJ_VNUM_FLOATING_DISC;
}

/* Move whole bags and their contents before the disc is extracted. */
void spill_floating_disc(OBJ_DATA *disc, ROOM_INDEX_DATA *room)
{
        while (disc->contains)
        {
                OBJ_DATA *obj = disc->contains;
                obj_from_obj(obj);
                obj_to_room(obj, room);
        }
}

/*
 * Move an object into an object.
 */
void obj_to_obj( OBJ_DATA *obj, OBJ_DATA *obj_to )
{
        if ( obj_to->deleted )
        {
                bug( "Obj_to_obj:  Obj_to already deleted", 0 );
                return;
        }

        obj->next_content = obj_to->contains;
        obj_to->contains = obj;
        obj->in_obj = obj_to;
        obj->in_room = NULL;
        obj->carried_by = NULL;

        for ( ; obj_to; obj_to = obj_to->in_obj )
        {
                if ( obj_to->deleted )
                        continue;

                if ( obj_to->carried_by && !is_floating_disc(obj_to) )
                {
                        /* Strider - Comment out line below - Container code fix  */
                        /* obj_to->carried_by->carry_number += get_obj_number( obj ); */
                        obj_to->carried_by->carry_weight += get_obj_weight( obj );
                }
        }

        return;
}

void obj_to_objvault( OBJ_DATA *obj, OBJ_DATA *obj_to )
{
        if ( obj_to->deleted )
        {
                bug( "Obj_to_obj:  Obj_to already deleted", 0 );
                return;
        }

        obj->next_content = obj_to->contains;
        obj_to->contains = obj;
        obj->in_obj = obj_to;
        obj->in_room = NULL;
        obj->vaulted_by = NULL;

        for ( ; obj_to; obj_to = obj_to->in_obj )
        {
                if ( obj_to->deleted )
                        continue;

                if ( obj_to->vaulted_by )
                {
                        /* Strider - Comment out line below - Container code fix  */
                        /* obj_to->carried_by->carry_number += get_obj_number( obj ); */
                        obj_to->vaulted_by->pcdata->vault_weight += get_obj_weight( obj );
                }
        }

        return;
}


/*
 * Move an object out of an object.
 */
void obj_from_obj( OBJ_DATA *obj )
{
        OBJ_DATA *obj_from;

        if ( !( obj_from = obj->in_obj ) )
        {
                bug( "Obj_from_obj: null obj_from.", 0 );
                return;
        }

        if ( obj == obj_from->contains )
        {
                obj_from->contains = obj->next_content;
        }
        else
        {
                OBJ_DATA *prev;

                for ( prev = obj_from->contains; prev; prev = prev->next_content )
                {
                        if ( prev->next_content == obj )
                        {
                                prev->next_content = obj->next_content;
                                break;
                        }
                }

                if ( !prev )
                {
                        bug( "Obj_from_obj: obj not found.", 0 );
                        return;
                }
        }

        obj->next_content = NULL;
        obj->in_obj       = NULL;

        for ( ; obj_from; obj_from = obj_from->in_obj )
        {
                if ( obj_from->deleted )
                        continue;
                if ( obj_from->carried_by && !is_floating_disc(obj_from) )
                {
                        /* Strider - Comment out line below - Container code fix  */
                        /*obj_from->carried_by->carry_number -= get_obj_number( obj ); */
                        obj_from->carried_by->carry_weight -= get_obj_weight( obj );
                }
        }

        return;
}

/*
 * Move an object out of an object that is in a vault. --Owl 23/2/23
 */
void obj_from_objvault( OBJ_DATA *obj )
{
        OBJ_DATA *obj_from;

        if ( !( obj_from = obj->in_obj ) )
        {
                bug( "Obj_from_obj: null obj_from.", 0 );
                return;
        }

        if ( obj == obj_from->contains )
        {
                obj_from->contains = obj->next_content;
        }
        else
        {
                OBJ_DATA *prev;

                for ( prev = obj_from->contains; prev; prev = prev->next_content )
                {
                        if ( prev->next_content == obj )
                        {
                                prev->next_content = obj->next_content;
                                break;
                        }
                }

                if ( !prev )
                {
                        bug( "Obj_from_obj VAULT: obj not found.", 0 );
                        return;
                }
        }

        obj->next_content = NULL;
        obj->in_obj       = NULL;

        for ( ; obj_from; obj_from = obj_from->in_obj )
        {
                if ( obj_from->deleted )
                        continue;
                if ( obj_from->vaulted_by )
                {
                        /* Strider - Comment out line below - Container code fix  */
                        /*obj_from->carried_by->carry_number -= get_obj_number( obj ); */
                        /*obj_from->vaulted_by->pcdata->vault_weight -= get_obj_weight( obj );*/
                }
        }

        return;
}


/*
 * Extract an obj from the world.
 */
void extract_obj( OBJ_DATA *obj )
{
        OBJ_DATA *obj_content;
        OBJ_DATA *obj_next;
        OBJ_DATA *obj_container;
        CHAR_DATA *vault_owner;
        extern bool delete_obj;

        if ( obj->deleted )
        {
                bug( "Extract_obj:  Obj already deleted", 0 );
                return;
        }

        /* Auction references must end before this object can be recycled. */
        if (auction && auction->item == obj
            && !cancel_auction("the item is no longer available", FALSE, NULL))
                return;

        gateway_removed(obj);

        if ( obj->in_room )
                obj_from_room( obj );

        else if ( obj->carried_by )
                obj_from_char( obj );

        else if ( obj->vaulted_by )
        {
                /* Unlink vault items before they can be recycled. */
                vault_owner = obj->vaulted_by;
                vault_owner->pcdata->vault_number -= get_obj_number( obj );
                vault_owner->pcdata->vault_weight -= get_obj_weight( obj );
                obj_from_charvault( obj );
        }

        else if ( obj->in_obj )
        {
                obj_container = obj->in_obj;
                while ( obj_container->in_obj )
                        obj_container = obj_container->in_obj;

                vault_owner = obj_container->vaulted_by;
                if ( vault_owner )
                {
                        /* Contents use vault weight, but no extra slot. */
                        vault_owner->pcdata->vault_weight -= get_obj_weight( obj );
                        obj_from_objvault( obj );
                }
                else
                        obj_from_obj( obj );
        }

        for ( obj_content = obj->contains; obj_content; obj_content = obj_next )
        {
                obj_next = obj_content->next_content;
                if( obj_content->deleted )
                        continue;
                extract_obj( obj_content );
        }

        obj->deleted = TRUE;
        delete_obj   = TRUE;
        return;
}

/*
 * Extract a char from the world.
 */
void extract_char( CHAR_DATA *ch, bool fPull )
{
        CHAR_DATA *wch;
        OBJ_DATA  *obj;
        OBJ_DATA  *obj_next;
        extern bool delete_char;

        release_body_wraps(ch);
        clear_rescue_retaliation(ch);
        invalidate_fall_source(ch);
        release_creature_grips(ch);

        if ( !ch->in_room )
        {
                bug( "Extract_char: NULL.", 0 );
                return;
        }

        /* Full removal needs refunds before the original room is lost. */
        if (fPull && auction && auction->item
            && (auction->buyer == ch || auction->seller == ch)
            && !cancel_auction("a participant is leaving", TRUE, ch))
                return;

        if (fPull)
                tournament_character_extracted(ch);
        if (fPull && !IS_NPC(ch))
                pet_depart(ch);
        invalidate_order_context(ch);

        /* Extraction must not leave links to this character behind. */
        if (ch->inside || is_affected(ch, gsn_swallow))
                strip_swallow(ch);
        for (wch = char_list; wch; wch = wch->next)
        {
                if (wch->inside == ch)
                        strip_swallow(wch);
        }

        /* Grab protocol (may be NULL for NPCs or non-GMCP connections) */
        protocol_t *p = (ch->desc ? ch->desc->pProtocol : NULL);

        if ( fPull )
        {
            char* name;

                if ( IS_NPC ( ch ) )
                        name = ch->short_descr;
                else
                        name = ch->name;

                die_follower( ch, name );
        }

        stop_fighting( ch, TRUE );

        if (ch->rider)
        {
                act( "With your mount no longer here, you fall off.", ch->rider, NULL, NULL, TO_CHAR);
                act( "$c falls from $s slain mount.", ch->rider, NULL, NULL, TO_ROOM);
                strip_mount (ch->rider);
        }

        if (ch->mount)
        {
                act ("$c falls from $s mount.", ch, NULL, NULL, TO_ROOM);
                strip_mount (ch);
        }

        /* --- Internal bounce to LIMBO with media suppressed --- */
        if (p) p->MediaSuppress = TRUE;

        /* Prevent reporting of removal of perm affect items to active players */
        char_from_room (ch);
        char_to_room (ch, get_room_index(ROOM_VNUM_LIMBO));

        unequip_all_for_removal(ch);

        for ( obj = ch->carrying; obj; obj = obj_next )
        {
                obj_next = obj->next_content;
                if ( obj->deleted )
                        continue;
                extract_obj( obj );
        }

        char_from_room (ch);
        if ( !fPull )
        {
                /* We're moving the living character to Purgatory: re-enable media now. */
                if (p) {
                    p->MediaSuppress = FALSE;
                }

                ROOM_INDEX_DATA *location = get_room_index( ROOM_VNUM_PURGATORY_A );
                if ( !location )
                {
                        bug( "Purgatory A does not exist!", 0 );
                        location = get_room_index( ROOM_VNUM_ALTAR );
                }

                /* Move to Purgatory (this should normally assert ambience). */
                char_to_room( ch, location );

                /* --- Belt-and-braces: if nothing is active after the move, assert explicitly. --- */
                if ( ch->desc && ch->desc->pProtocol
                  && ch->desc->pProtocol->bGMCP
                  && ch->desc->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] )
                {
                        protocol_t *pp = ch->desc->pProtocol;

                        if (!pp->MediaRoomActive && !pp->MediaAreaActive && !pp->MediaSectorActive)
                        {
                                /* Ensure base URL (harmless if already set). */
                                GMCP_Media_Default(ch->desc, "https://www.dragons-domain.org/main/gui/custom/audio/");

                                const char *want_name = NULL;
                                int         want_vol  = 0;
                                const char *want_key  = NULL;

                                /* Prefer room ambience if present… */
                                if (ch->in_room
                                 && ch->in_room->ambient_sound && *ch->in_room->ambient_sound
                                 && ch->in_room->ambient_volume > 0)
                                {
                                        want_name = ch->in_room->ambient_sound;
                                        want_vol  = URANGE(1, ch->in_room->ambient_volume, 100);
                                        want_key  = "dd.ambient.room";
                                }
                                /* …else area ambience… */
                                else if (ch->in_room && ch->in_room->area
                                      && ch->in_room->area->ambient_sound && *ch->in_room->area->ambient_sound
                                      && ch->in_room->area->ambient_volume > 0)
                                {
                                        want_name = ch->in_room->area->ambient_sound;
                                        want_vol  = URANGE(1, ch->in_room->area->ambient_volume, 100);
                                        want_key  = "dd.ambient.area";
                                }
                                /* …else sector fallback (if defined). */
                                else if (ch->in_room
                                      && ch->in_room->sector_type >= 0
                                      && ch->in_room->sector_type < SECT_MAX)
                                {
                                        extern const sector_ambience_t sector_ambience_defaults[SECT_MAX];
                                        const sector_ambience_t *sa = &sector_ambience_defaults[ch->in_room->sector_type];
                                        if (sa && sa->name && *sa->name && sa->volume > 0) {
                                                want_name = sa->name;
                                                want_vol  = URANGE(1, sa->volume, 100);
                                                want_key  = "dd.ambient.sector";
                                        }
                                }

                                if (want_name && want_key)
                                {
                                        char opts[256];
                                        snprintf(opts, sizeof(opts),
                                                 "\"type\":\"music\",\"tag\":\"environment\",\"key\":\"%s\","
                                                 "\"volume\":%d,\"loops\":-1,\"continue\":true,\"fadein\":800",
                                                 want_key, media_hearing_volume(ch, want_vol));
                                        GMCP_Media_Play(ch->desc, want_name, opts);

                                        /* Update cache so subsequent moves behave idempotently. */
                                        if (!str_cmp(want_key, "dd.ambient.room")) {
                                                if (pp->MediaRoomName) free_string((char*)pp->MediaRoomName);
                                                pp->MediaRoomName   = str_dup(want_name);
                                                pp->MediaRoomVol    = want_vol;
                                                pp->MediaRoomActive = TRUE;
                                        } else if (!str_cmp(want_key, "dd.ambient.area")) {
                                                if (pp->MediaAreaName) free_string((char*)pp->MediaAreaName);
                                                pp->MediaAreaName   = str_dup(want_name);
                                                pp->MediaAreaVol    = want_vol;
                                                pp->MediaAreaActive = TRUE;
                                        } else {
                                                if (pp->MediaSectorName) free_string((char*)pp->MediaSectorName);
                                                pp->MediaSectorName   = str_dup(want_name);
                                                pp->MediaSectorVol    = want_vol;
                                                pp->MediaSectorActive = TRUE;
                                        }
                                }
                        }
                }

                return;
        }

        /* fPull == TRUE : full extraction (quit, purge, etc.) */

        if ( IS_NPC( ch ) )
        {
                if (ch->pet_shop)
                        --ch->pIndexData->purchased_count;
                --ch->pIndexData->count;
        }

        if ( ch->desc && ch->desc->original )
                do_return( ch, "" );

        for ( wch = char_list; wch; wch = wch->next )
        {
                if ( wch->reply == ch )
                        wch->reply = NULL;
        }

        ch->deleted = TRUE;

        if ( ch->desc )
                ch->desc->character = NULL;

        delete_char = TRUE;

        /* Stop all sound/media as the last thing the client sees */
        if (!IS_NPC(ch) && ch->desc)
        {
                /* Clear suppression: we want these Stop frames to go out */
                if (p) p->MediaSuppress = FALSE;

                /*
                 * Fade out all audio over two seconds.
                 *
                 * "music" covers ambient and background music.
                 * "sound" covers SFX, foley, notifications, combat sounds, etc.
                 */
                GMCP_Media_Stop(
                        ch->desc,
                        "\"type\":\"music\",\"fadeaway\":true,\"fadeout\":3000"
                );

                GMCP_Media_Stop(
                        ch->desc,
                        "\"type\":\"sound\",\"fadeaway\":true,\"fadeout\":3000"
                );

                /* Also clear cached protocol state if present */
                if (p)
                {
                        if (p->MediaRoomName)   { free_string((char*)p->MediaRoomName);   p->MediaRoomName   = NULL; }
                        if (p->MediaAreaName)   { free_string((char*)p->MediaAreaName);   p->MediaAreaName   = NULL; }
                        if (p->MediaSectorName) { free_string((char*)p->MediaSectorName); p->MediaSectorName = NULL; }
                        p->MediaRoomVol = p->MediaAreaVol = p->MediaSectorVol = 0;
                        p->MediaRoomActive = p->MediaAreaActive = p->MediaSectorActive = FALSE;
                }
        }

        return;
}

/*
 * Find a char in the room.
 */
CHAR_DATA *get_char_room(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *rch;
        char arg[MAX_INPUT_LENGTH];
        int number;
        int count;
        uint64_t target_id;

        /*
         * Exact instance selector.
         *
         * Only NPCs receive target IDs. Knowing an ID must not bypass
         * visibility restrictions.
         */
        if (parse_target_id(argument, &target_id))
        {
                for (rch = ch->in_room->people;
                     rch;
                     rch = rch->next_in_room)
                {
                        if (!IS_NPC(rch))
                                continue;

                        if (rch->target_id != target_id)
                                continue;

                        if (!can_see(ch, rch))
                                return NULL;

                        return rch;
                }

                return NULL;
        }

        number = number_argument(argument, arg);
        count = 0;

        if (!str_cmp(arg, "self"))
                return ch;

        for (rch = ch->in_room->people;
             rch;
             rch = rch->next_in_room)
        {
                if (!can_see(ch, rch)
                ||  !is_name(arg, rch->name))
                        continue;

                if (++count == number)
                        return rch;
        }

        return NULL;
}

/*
 * Find a char in the world.
 */
CHAR_DATA *get_char_world(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *wch;
        char arg[MAX_INPUT_LENGTH];
        int number;
        int count;
        uint64_t target_id;

        /*
         * Prefer the current room, as before.
         */
        if ((wch = get_char_room(ch, argument)))
                return wch;

        /*
         * Exact world-scoped NPC selector.
         */
        if (parse_target_id(argument, &target_id))
        {
                for (wch = char_list; wch; wch = wch->next)
                {
                        if (!IS_NPC(wch))
                                continue;

                        if (wch->target_id != target_id)
                                continue;

                        if (!can_see(ch, wch))
                                return NULL;

                        return wch;
                }

                return NULL;
        }

        number = number_argument(argument, arg);
        count = 0;

        for (wch = char_list; wch; wch = wch->next)
        {
                if (!can_see(ch, wch)
                ||  !multi_keyword_match(arg, wch->name))
                        continue;

                if (++count == number)
                        return wch;
        }

        return NULL;
}


/*
 * Get quest mob from world
 */
CHAR_DATA *get_qchar_world(CHAR_DATA *ch, char *argument, int vnum)
{
        CHAR_DATA *wch;

        for (wch = char_list; wch; wch = wch->next)
        {
                /*
                 * Check the live creature too. A summoned servant can
                 * have reward restrictions its prototype does not.
                 */
                if (wch->deleted
                ||  !IS_NPC(wch)
                ||  !wch->in_room
                ||  IS_SET(wch->act, ACT_NO_QUEST)
                ||  IS_SET(wch->act, ACT_NO_EXPERIENCE)
                ||  !can_see(ch, wch)
                ||  strcmp(argument, wch->name)
                ||  vnum != wch->pIndexData->vnum)
                {
                        continue;
                }

                return wch;
        }

        return NULL;
}


/*
 * Find some object with a given index data.
 * Used by area-reset 'P' command.
 */
OBJ_DATA *get_obj_type( OBJ_INDEX_DATA *pObjIndex )
{
        OBJ_DATA *obj;

        for ( obj = object_list; obj; obj = obj->next )
        {
                if ( obj->deleted )
                        continue;

                if ( obj->pIndexData == pObjIndex )
                        return obj;
        }

        return NULL;
}


/*
 * Find an obj in a list.
 */
OBJ_DATA *get_obj_list(
        CHAR_DATA *ch,
        char *argument,
        OBJ_DATA *list)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        int number;
        int count;
        uint64_t target_id;

        if (parse_target_id(argument, &target_id))
        {
                for (obj = list; obj; obj = obj->next_content)
                {
                        bool visible;

                        if (obj->deleted)
                                continue;

                        if (obj->target_id != target_id)
                                continue;

                        visible =
                                can_see_obj(ch, obj)
                                || (obj->in_obj
                                    && IS_SET(
                                            obj->in_obj->wear_flags,
                                            ITEM_WEAR_POUCH));

                        if (!visible)
                                return NULL;

                        return obj;
                }

                return NULL;
        }

        number = number_argument(argument, arg);
        count = 0;

        for (obj = list; obj; obj = obj->next_content)
        {
                if ((can_see_obj(ch, obj)
                     || (obj->in_obj
                         && IS_SET(
                                 obj->in_obj->wear_flags,
                                 ITEM_WEAR_POUCH)))
                &&  is_name(arg, obj->name))
                {
                        if (++count == number)
                                return obj;
                }
        }

        return NULL;
}


/*
 * Find an obj in player's inventory.
 */
OBJ_DATA *get_obj_carry(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        int number;
        int count;
        uint64_t target_id;

        if (parse_target_id(argument, &target_id))
        {
                for (obj = ch->carrying;
                     obj;
                     obj = obj->next_content)
                {
                        if (obj->deleted)
                                continue;

                        if (obj->wear_loc != WEAR_NONE)
                                continue;

                        if (obj->target_id != target_id)
                                continue;

                        if (!can_see_obj(ch, obj))
                                return NULL;

                        return obj;
                }

                return NULL;
        }

        number = number_argument(argument, arg);
        count = 0;

        for (obj = ch->carrying;
             obj;
             obj = obj->next_content)
        {
                if (obj->wear_loc == WEAR_NONE
                &&  can_see_obj(ch, obj)
                &&  is_name(arg, obj->name))
                {
                        if (++count == number)
                                return obj;
                }
        }

        return NULL;
}

/*
 * Find an obj in player's vault.
 */
OBJ_DATA *get_obj_vaulted(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        int number;
        int count;
        uint64_t target_id;

        if (IS_NPC(ch) || !ch->pcdata)
                return NULL;

        if (parse_target_id(argument, &target_id))
        {
                for (obj = ch->pcdata->vault;
                     obj;
                     obj = obj->next_content)
                {
                        if (obj->deleted)
                                continue;

                        if (obj->wear_loc != WEAR_NONE)
                                continue;

                        if (obj->target_id != target_id)
                                continue;

                        if (!can_see_obj(ch, obj))
                                return NULL;

                        return obj;
                }

                return NULL;
        }

        number = number_argument(argument, arg);
        count = 0;

        for (obj = ch->pcdata->vault;
             obj;
             obj = obj->next_content)
        {
                if (obj->wear_loc == WEAR_NONE
                &&  can_see_obj(ch, obj)
                &&  is_name(arg, obj->name))
                {
                        if (++count == number)
                                return obj;
                }
        }

        return NULL;
}


/*
 * Find an obj in player's equipment.
 */
OBJ_DATA *get_obj_wear(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        int number;
        int count;
        uint64_t target_id;

        if (parse_target_id(argument, &target_id))
        {
                for (obj = ch->carrying;
                     obj;
                     obj = obj->next_content)
                {
                        if (obj->deleted)
                                continue;

                        if (obj->wear_loc == WEAR_NONE)
                                continue;

                        if (obj->target_id != target_id)
                                continue;

                        if (!can_see_obj(ch, obj))
                                return NULL;

                        return obj;
                }

                return NULL;
        }

        number = number_argument(argument, arg);
        count = 0;

        for (obj = ch->carrying;
             obj;
             obj = obj->next_content)
        {
                if (obj->wear_loc != WEAR_NONE
                &&  can_see_obj(ch, obj)
                &&  is_name(arg, obj->name))
                {
                        if (++count == number)
                                return obj;
                }
        }

        return NULL;
}


/*
 * returns race number
 */
int race_lookup (const char *name)
{
        int race;

        for ( race = 0; race_table[race].race_name != NULL; race++)
        {
                if (LOWER(name[0]) == LOWER(race_table[race].race_name[0])
                    &&  !str_prefix( name,race_table[race].race_name))
                        return race;
        }

        return 0;
}

/*
 * returns class number
 */
int class_lookup (const char *name)
{
        int class;

        for ( class = 0; class < MAX_CLASS; class++)
        {
                if (LOWER(name[0]) == LOWER(class_table[class].who_name[0])
                    &&  !str_prefix( name,class_table[class].who_name))
                        return class;
        }

        return -1;
}


bool is_clan (CHAR_DATA *ch)
{
    return ch->clan;
}


bool is_same_clan (CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (clan_table[ch->clan].independent)
                return FALSE;
        else
                return (ch->clan == victim->clan);
}


int clan_lookup (const char *name)
{
        int clan;
        char buf [MAX_INPUT_LENGTH];

        sprintf(buf, "Looking up clan %s", name);
        log_string(buf);

        for (clan = 0; clan < MAX_CLAN; clan++)
        {
                if (LOWER(name[0]) == LOWER(clan_table[clan].name[0])
                    &&  !str_prefix(name,clan_table[clan].name))
                {
                        sprintf(buf, "clan lookup clanname %d", clan);
                        log_string(buf);
                        return clan;
                }
        }

        /* &&  !str_prefix(name,clan_table[clan].who_name)) */

        for (clan = 0; clan < MAX_CLAN; clan++)
        {
                if (LOWER(name[0]) == LOWER(clan_table[clan].who_name[0])
                    && LOWER(name[1]) == LOWER(clan_table[clan].who_name[1])
                    && LOWER(name[2]) == LOWER(clan_table[clan].who_name[2]))
                {
                        sprintf(buf, "clan lookup clanwho %d", clan);
                        log_string(buf);
                        return clan;
                }
        }

        return -1;
}


/*
 * Find an obj in the room or in inventory.
 */
OBJ_DATA *get_obj_here( CHAR_DATA *ch, char *argument )
{
        OBJ_DATA *obj;

        obj = get_obj_list( ch, argument, ch->in_room->contents );

        if ( obj )
                return obj;

        if ( ( obj = get_obj_carry( ch, argument ) ) )
                return obj;

        if ( ( obj = get_obj_wear( ch, argument ) ) )
                return obj;

        return NULL;
}
/*
 * Find an object in a player's vault
 */
OBJ_DATA *get_obj_herevault( CHAR_DATA *ch, char *argument )
{
        OBJ_DATA *obj;

        if ( ( obj = get_obj_vaulted( ch, argument ) ) )
                return obj;

        return NULL;
}


/*
 * Find an obj in the world.
 */
OBJ_DATA *get_obj_world(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        char arg[MAX_INPUT_LENGTH];
        int number;
        int count;
        uint64_t target_id;

        /*
         * Preserve the existing preference for local objects.
         */
        if ((obj = get_obj_here(ch, argument)))
                return obj;

        if (parse_target_id(argument, &target_id))
        {
                for (obj = object_list; obj; obj = obj->next)
                {
                        if (obj->deleted)
                                continue;

                        if (obj->target_id != target_id)
                                continue;

                        if (!can_see_obj(ch, obj))
                                return NULL;

                        return obj;
                }

                return NULL;
        }

        number = number_argument(argument, arg);
        count = 0;

        for (obj = object_list; obj; obj = obj->next)
        {
                if (can_see_obj(ch, obj)
                &&  multi_keyword_match(arg, obj->name))
                {
                        if (++count == number)
                                return obj;
                }
        }

        return NULL;
}



/* Returns object_bonus from an objset set vnum and the position - Brutus */
char  *objset_bonus( OBJSET_INDEX_DATA *pObjSetIndex, int num )
{
        AFFECT_DATA *paf;
        int count;
        count = 0;

        if (  pObjSetIndex  )
        {
        for ( paf = pObjSetIndex->affected; paf; paf = paf->next )
        {
                count++;
                if (count == num);
                return "oh dear";
        }

        }
        return NULL;

}

/* Return how many items need to be worn to get a bonus from a
objsetvnum and position */
int objset_bonus_num_pos( int vnum, int pos)
{
        OBJSET_INDEX_DATA *objset;
        int bonus2;
        int bonus3;
        int bonus4;
        int bonus5;
        int bonust;
        int count;
        int i;

        if ( ( objset = get_objset_index( vnum ) ) )
        {

                bonus2 = 0;
                bonus3 = 0;
                bonus4 = 0;
                bonus5 = 0;
                bonust = 0;
                count = 0;

                for( i=0; i < 5; i++ )
                {
                        if( objset->bonus_num[i] == 2)
                                bonus2++;
                        if( objset->bonus_num[i] == 3)
                                bonus3++;
                        if( objset->bonus_num[i] == 4)
                                bonus4++;
                        if( objset->bonus_num[i] == 5)
                                bonus5++;
                }

                if ( bonus2 > 0)
                {
                        bonust = bonus2;
                        count++;
                        if ( (pos == count) )
                                return bonust;

                }
                if ( (bonus3 > 0) || ( bonus3 > bonust) )
                {
                        bonust += bonus3;
                        count++;
                        if ( (pos == count) )
                                return bonust;

                }
                if ( (bonus4 > 0) || ( bonus4 > bonust) )
                {
                        bonust += bonus4;
                        count++;
                        if ( (pos == count) )
                                return bonust;

                }
                if ( (bonus5 > 0) || ( bonus5 > bonust) )
                {
                        bonust += bonus5;
                        count++;
                        if (( pos == count ))
                                return bonust;
                }

        }
        return 0;
}

/* REturns number of set bonuses in a set */
int objset_bonus_num( int vnum)
{
        OBJSET_INDEX_DATA *objset;
        int bonus2;
        int bonus3;
        int bonus4;
        int bonus5;
        int bonust;
        int i;

        if ( ( objset = get_objset_index( vnum ) ) )
        {

                bonus2 = 0;
                bonus3 = 0;
                bonus4 = 0;
                bonus5 = 0;
                bonust = 0;

                for( i=0; i < 5; i++ )
                {
                        if( objset->bonus_num[i] == 2)
                                bonus2++;
                        if( objset->bonus_num[i] == 3)
                                bonus3++;
                        if( objset->bonus_num[i] == 4)
                                bonus4++;
                        if( objset->bonus_num[i] == 5)
                                bonus5++;
                }
                if ( bonus2 > 0)
                        bonust++;
                if (bonus3 > 0)
                        bonust++;
                if (bonus4 > 0)
                        bonust++;
                if (bonus5 > 0)
                        bonust++;
                return bonust;
        }
        return 0;
}

/* Returns the type of the objset e.g. rare or epic from the vnum of the objset */
char *objset_type( int vnum)
{
        OBJSET_INDEX_DATA *pObjSetIndex;
        int i;
        int bonus2;
        int bonus3;
        int bonus4;
        int bonus5;
        bonus2 = 0;
        bonus3 = 0;
        bonus4 = 0;
        bonus5 = 0;

        if ( ( pObjSetIndex = get_objset_index( vnum ) ) )
                {
                       for( i=0; i < 5; i++ )
                        {
                        if( pObjSetIndex->bonus_num[i] == 2)
                        bonus2++;
                        if( pObjSetIndex->bonus_num[i] == 3)
                        bonus3++;
                        if( pObjSetIndex->bonus_num[i] == 4)
                        bonus4++;
                        if( pObjSetIndex->bonus_num[i] == 5)
                        bonus5++;
                        }
                }

        if (bonus5 > 0)
                return "<178>Legendary<0>";
        if (bonus4 > 0)
                return "<93>Epic<0>";
        if (bonus3 > 0)
                return "<39>Rare<0>";
        if (bonus2 > 0)
                return "<34>Uncommon<0>";

        return "BUG: Log this as a fault, Lookup type of set in objset_type\n\r";
}

#define TABLE_SIZE 6

typedef struct {
  int key;
  int value;
} Entry;

typedef struct {
  Entry *entries;
} HashTable;

/* Create a new hash table */
HashTable *createTable() {
  HashTable *table = (HashTable *)malloc(sizeof(HashTable));
  table->entries = (Entry *)malloc(TABLE_SIZE * sizeof(Entry));
  return table;
}

/* Hash function to determine the index for a given key */
int hash(int key) {
  return key % TABLE_SIZE;
}

/* Two pieces of the same set can have vnums six apart. Look for the
 * actual piece before counting a second copy or filling a free slot. */
static Entry *set_piece_slot(HashTable *table, int key)
{
        int start = hash(key);
        for (int i = 0; i < TABLE_SIZE; i++)
        {
                Entry *entry = &table->entries[(start + i) % TABLE_SIZE];
                if (!entry->key || entry->key == key)
                        return entry;
        }
        return NULL;
}

void insert(HashTable *table, int key, int value)
{
        Entry *entry = set_piece_slot(table, key);
        if (entry)
        {
                entry->key = key;
                entry->value = value;
        }
}

void insert_with_duplicates(HashTable *table, int key, int value) {
    int index = hash(key);
    table->entries[index].key = key;
    table->entries[index].value = value;
}

/* Check if a key is in the hash table */
bool contains(HashTable *table, int key) {
  Entry *entry = set_piece_slot(table, key);
  return entry && entry->key == key;
}

/* print the has table */
void printTable(HashTable *table) {
        int i;
        for (i = 0; i < TABLE_SIZE; i++) {
        Entry *entry = &table->entries[i];
        if (entry->key != 0) {
                printf("%d: %d\n", entry->key, entry->value);
                }
        }
}

int countTable(HashTable *table) {
        int i;
        int count=0;
        for (i = 0; i < TABLE_SIZE; i++) {
                if (table->entries[i].key != 0)
                        count++;
        }
        return count;
}

/* Zero the hash table*/
void zeroTable(HashTable *table) {
        int i;
  for ( i = 0; i < TABLE_SIZE; i++) {
    Entry *entry = &table->entries[i];
    entry->key = 0;
    entry->value = 0;
  }
}

/*Destroy the hash table*/
void destroyTable(HashTable *table) {
        int i;
  /* Zero the hash table */
  for (i = 0; i < TABLE_SIZE; i++) {
    Entry *entry = &table->entries[i];
    entry->key = 0;
    entry->value = 0;
  }

  /* Free the memory for the hash table and its entries */
  free(table->entries);
  free(table);
}

/* Brutus says: CAREFUL IF COPYING THIS You want to make sure that you destroy the has table from mem BEFORE
returning out of this function returnes TRUE/FALSE when wearing an object. */
bool  gets_bonus_objset ( OBJSET_INDEX_DATA *pObjSetIndex, CHAR_DATA *ch, OBJ_DATA *obj, int pos )
{
        int worn;
        OBJ_DATA *objworn;
        OBJSET_INDEX_DATA *pobjsetworn;
        AFFECT_DATA *paf;
        HashTable *table = createTable();
        int index =1;

        zeroTable(table);
        for ( objworn = ch->carrying; objworn; objworn = objworn->next_content )
        {

                /* Skip if the object we find thats already worn is not part of this objects objectset*/
                if (objects_objset(obj->pIndexData->vnum) != objects_objset(objworn->pIndexData->vnum))
                        continue;

                /* return FALSE skip if we find the object to be worn is already worn */
                if ( obj->pIndexData->vnum == objworn->pIndexData->vnum && (objworn->wear_loc != WEAR_NONE))
                {
                        destroyTable(table);
                        return FALSE;
                }
                /* proceed if this object is part of an objset*/
                if ( (pobjsetworn =  objects_objset(objworn->pIndexData->vnum) ) && (objworn->wear_loc != WEAR_NONE) )
                {
                        insert(table, objworn->pIndexData->vnum , index);
                        index++;
                }

        }
        /* Insert our object into the table to get a view of what things woudl look like AFTER WEARING*/
        insert(table, obj->pIndexData->vnum , index);
        index++;
        /* printTable(table); */
        worn =0;

        /* Count the number of entries in the hash table (OF WHAT THINGS WOULD LOOK LIKE IF WE DID WEAR THIS)*/
        worn = countTable(table);
        destroyTable(table);

        if ( worn == 0 )
                return FALSE;
        /* we have found an object, which is part of an objset set - proceed */
       for ( paf = pObjSetIndex->affected; paf; paf = paf->next )
        {
                if ( worn > objset_bonus_num_pos(pObjSetIndex->vnum, pos)  )
                {
                       /* bug( "OBJSSET ADD FALSE: check if worn is great than current paf count %d", pos); */
                        return FALSE;
                }
                if ( (worn) == ( objset_bonus_num_pos(pObjSetIndex->vnum, pos) ) ) /* if this item */
                {
                        /* bug( "OBJSET ADD TRUE: Total worm items %d", worn); */
                        return TRUE;
                }
        }
        return FALSE;
}

static bool rem_bonus_objset_after_removals(
    OBJSET_INDEX_DATA *pObjSetIndex, CHAR_DATA *ch, OBJ_DATA *obj, int pos,
    OBJ_DATA *const *removed, int removed_count)
{
        int pre_remove, post_remove;
        int required = objset_bonus_num_pos(pObjSetIndex->vnum, pos);
        OBJ_DATA *objworn;
        HashTable *before;
        HashTable *after;

        if (required <= 0)
                return FALSE;

        before = createTable();
        after = createTable();
        zeroTable(before);
        zeroTable(after);

        /* Count distinct worn pieces from this set in both views. */
        for (objworn = ch->carrying; objworn; objworn = objworn->next_content)
        {
                if (objworn->wear_loc == WEAR_NONE
                ||  wield_preview_removed(objworn, removed, removed_count)
                ||  objects_objset(objworn->pIndexData->vnum) != pObjSetIndex)
                        continue;

                insert(before, objworn->pIndexData->vnum, 1);

                /* Another worn copy still counts after this one is removed. */
                if (objworn != obj)
                        insert(after, objworn->pIndexData->vnum, 1);
        }

        pre_remove = countTable(before);
        post_remove = countTable(after);
        destroyTable(before);
        destroyTable(after);

        /* Remove only a bonus whose threshold is crossed downward. */
        return pre_remove >= required && post_remove < required;
}

bool rem_bonus_objset ( OBJSET_INDEX_DATA *pObjSetIndex, CHAR_DATA *ch, OBJ_DATA *obj, int pos )
{
        return rem_bonus_objset_after_removals(
            pObjSetIndex, ch, obj, pos, NULL, 0);
}

/* Returns the Object set from a objects vnum - Brutus */
OBJSET_INDEX_DATA *objects_objset( int vnum )
{

        OBJSET_INDEX_DATA *pObjSetIndex;
        extern int      top_objset_index;
        int osvnum;
        int nMatch;
        int i;
        nMatch  = 0;

        for ( osvnum = 0; nMatch < top_objset_index; osvnum++ )
        {
                if ( ( pObjSetIndex = get_objset_index( osvnum ) ) )
                {
                        nMatch++;
                        for( i=0; i < 5; i++ )
                        {
                                if ( vnum == pObjSetIndex->objects[i] )
                                {
                                        return pObjSetIndex;
                                }
                        }
                }
        }
        return NULL;
}

/*  Returns the objectset from a name  -Brutus  */
OBJSET_INDEX_DATA *get_objset( char *argument )
{
        OBJSET_INDEX_DATA *pObjSetIndex;
        extern int      top_objset_index;
        int             vnum;
        int             nMatch;
        nMatch = 0;

        for ( vnum = 0; nMatch < top_objset_index; vnum++ )
        {
                if ( ( pObjSetIndex = get_objset_index( vnum ) ) )
                {
                        nMatch++;
                        if ( multi_keyword_match( argument, pObjSetIndex->name ) )
                        {
                                return pObjSetIndex;
                        }
                }
        }
        return NULL;
}




/*
 * Create a 'money' obj.
 */
OBJ_DATA *create_money( int plat, int gold, int silver, int copper )
{
        OBJ_DATA *obj;
        int64_t coin_count = (int64_t)plat + gold + silver + copper;

        if (plat < 0 || gold < 0 || silver < 0 || copper < 0
        ||  coin_count <= 0)
        {
                bug("Create_money: zero or negative money.", 0);
                plat = gold = silver = 0;
                copper = 1;
                coin_count = 1;
        }

        if (coin_count == 1)
                obj = create_object( get_obj_index( OBJ_VNUM_MONEY_ONE  ), 0,"common", CREATED_NO_RANDOMISER );
        else
                obj = create_object( get_obj_index( OBJ_VNUM_MONEY_SOME ), 0,"common", CREATED_NO_RANDOMISER);

        obj->value[0] = copper;
        obj->value[1] = silver;
        obj->value[2] = gold;
        obj->value[3] = plat;
        /* Preserve every coin; only the int weight needs a bounded result. */
        obj->weight = coin_count > INT_MAX ? INT_MAX : (int)coin_count;

        return obj;
}


/*
 * Return # of objects which an object counts as.
 * Thanks to Tony Chamberlain for the correct recursive code here.
 */
int get_obj_number( OBJ_DATA *obj )
{
        return is_floating_disc(obj) ? 0 : 1;

        /*
         * Strider - Comment out entire function, replace with ->  return 1;
         * This fixes the container code
         *

        int number = 0;

        if ( obj->item_type == ITEM_CONTAINER )
        {
                for ( obj = obj->contains; obj; obj = obj->next_content )
                {
                        if ( obj->deleted )
                                continue;
                        number += get_obj_number( obj );
                }
                else
                        number = 1;
        }

        return number;
        */
}

int get_container_count( OBJ_DATA *obj)
{
        int number = 0;
        for ( obj = obj->contains; obj; obj = obj->next_content )
        {
                if ( obj->deleted )
                        continue;
                number++;
        }
        return number;
}


/*
 * Return weight of an object, including weight of contents.
 */
int get_obj_weight( OBJ_DATA *obj )
{
        int64_t weight = obj->weight;

        for ( obj = obj->contains; obj; obj = obj->next_content )
        {
                if ( obj->deleted )
                        continue;
                weight += get_obj_weight( obj );
        }

        /* Heavy money must not wrap a containing corpse into negative weight. */
        if (weight > INT_MAX)
                return INT_MAX;
        if (weight < INT_MIN)
                return INT_MIN;
        return (int)weight;
}


/*
 * True if room is dark.
 */
bool room_is_dark( ROOM_INDEX_DATA *pRoomIndex )
{
        OBJ_DATA *obj;

        if ( pRoomIndex->light > 0 )
                return FALSE;

        for ( obj = pRoomIndex->contents; obj; obj = obj->next_content )
        {
                if ( obj->deleted )
                        continue;

                if ( obj->item_type == ITEM_LIGHT && obj->value[2] != 0 )
                        return FALSE;
        }

        if ( IS_SET( pRoomIndex->room_flags, ROOM_DARK ) )
                return TRUE;

        if ( pRoomIndex->sector_type == SECT_INSIDE )
                return FALSE;

        if ( weather_info.sunlight == SUN_SET || weather_info.sunlight == SUN_DARK )
                return TRUE;

        return FALSE;
}

/*
 * Keep the room rule in one place so other entry paths can use it.
 */
bool room_has_undead_ward(const ROOM_INDEX_DATA *room)
{
        return room && room->undead_ward_ticks > 0;
}

bool room_blocks_undead(const ROOM_INDEX_DATA *room)
{
        return room
            && (IS_SET(room->room_flags, ROOM_NO_UNDEAD)
                || room_has_undead_ward(room));
}

/* The ward cannot make an idle mobile ignore its normal movement limits. */
static bool undead_ward_mobile_can_leave(CHAR_DATA *ch)
{
        if (!ch || ch->deleted || !IS_NPC(ch) || !IS_UNDEAD(ch)
        ||  !ch->in_room || !room_has_undead_ward(ch->in_room)
        ||  ch->position != POS_STANDING || ch->wait > 0
        ||  ch->fighting || is_in_combat(ch)
        ||  IS_SET(ch->act, ACT_SENTINEL | ACT_OBJECT)
        ||  IS_AFFECTED(ch, AFF_HOLD | AFF_DAZED | AFF_SWALLOWED)
        ||  is_affected(ch, gsn_coil)
        ||  ch->mount || ch->rider || is_affected(ch, gsn_mount))
                return FALSE;

        if (IS_AFFECTED(ch, AFF_CHARM)
        &&  ch->master && ch->master->in_room == ch->in_room)
                return FALSE;

        return TRUE;
}

bool undead_ward_repel_mobile(CHAR_DATA *ch)
{
        ROOM_INDEX_DATA *source;
        ROOM_INDEX_DATA *destination;
        EXIT_DATA *pexit;
        int first;
        int attempt;
        int door;

        if (!undead_ward_mobile_can_leave(ch))
                return FALSE;

        if (IS_AFFECTED(ch, AFF_SLOW) && number_percent() > 25)
                return FALSE;

        source = ch->in_room;
        first = number_range(0, 5);

        /* Try each direction once, without teleporting or breaking riding links. */
        for (attempt = 0; attempt < 6; attempt++)
        {
                door = (first + attempt) % 6;
                pexit = source->exit[door];

                if (!pexit || !(destination = pexit->to_room)
                ||  destination == source
                ||  IS_SET(destination->room_flags, ROOM_NO_MOB)
                ||  (IS_SET(ch->act, ACT_STAY_AREA)
                     && destination->area != source->area)
                ||  room_is_private(destination)
                ||  !room_allows_travel(ch, destination))
                        continue;

                if (IS_SET(pexit->exit_info, EX_CLOSED)
                &&  (IS_SET(pexit->exit_info, EX_PASSPROOF)
                     || !IS_AFFECTED(ch, AFF_PASS_DOOR | AFF_NON_CORPOREAL)))
                        continue;

                if (IS_SET(pexit->exit_info, EX_WALL)
                &&  !IS_AFFECTED(ch, AFF_FLYING))
                        continue;

                /* Let ordinary movement enforce its remaining checks and scripts. */
                move_char(ch, door);

                if (ch->deleted || ch->in_room != source
                ||  !undead_ward_mobile_can_leave(ch))
                        return TRUE;
        }

        return FALSE;
}

/* A marsh has wet ground. It still isn't open water. */
bool room_is_water(const ROOM_INDEX_DATA *room)
{
        return room && (room->sector_type == SECT_WATER_SWIM
                     || room->sector_type == SECT_WATER_NOSWIM
                     || room->sector_type == SECT_UNDERWATER
                     || room->sector_type == SECT_UNDERWATER_GROUND);
}

bool mob_needs_water(const CHAR_DATA *ch)
{
        return ch && IS_NPC(ch) && IS_SET(ch->act, ACT_AQUATIC);
}

/* A sea lion can swim ashore and back. Keep its natural swimming ability. */
bool mob_swims_naturally(const CHAR_DATA *ch)
{
        return ch && IS_NPC(ch) && ch->pIndexData
            && IS_SET(ch->pIndexData->affected_by, AFF_SWIM)
            && IS_AFFECTED(ch, AFF_SWIM);
}

bool room_allows_entry(const CHAR_DATA *ch,
                       const ROOM_INDEX_DATA *room)
{
        if (!ch || ch->deleted || !room)
                return FALSE;
        if (mob_needs_water(ch) && !room_is_water(room))
                return FALSE;

        /*
         * Player vampires can pass through. Their room burn is handled
         * by the normal character tick.
         */
        return !IS_NPC(ch)
            || !IS_UNDEAD(ch)
            || !room_blocks_undead(room);
}

bool room_allows_travel(const CHAR_DATA *ch,
                        const ROOM_INDEX_DATA *room)
{
        if (!room_allows_entry(ch, room))
                return FALSE;

        /*
         * Check the mounted pair before moving either half, rather than
         * leaving a rider on one side and the mount on the other.
         */
        if (ch->mount
        &&  !ch->mount->deleted
        &&  ch->mount->in_room == ch->in_room
        &&  !room_allows_entry(ch->mount, room))
        {
                return FALSE;
        }

        if (ch->rider
        &&  !ch->rider->deleted
        &&  ch->rider->in_room == ch->in_room
        &&  !room_allows_entry(ch->rider, room))
        {
                return FALSE;
        }

        return TRUE;
}

/*
 * Check the riding links before choosing or entering a destination.
 */
bool mounted_travel_ready(CHAR_DATA *ch)
{
        CHAR_DATA *mount;
        CHAR_DATA *rch;

        if (!ch || ch->deleted || !ch->in_room)
                return FALSE;

        if (ch->rider)
        {
                send_to_char("You cannot travel while someone is riding you.\n\r", ch);
                return FALSE;
        }

        if (ch->mount || is_affected(ch, gsn_mount))
        {
                mount = ch->mount;

                for (rch = ch->in_room->people; rch;
                     rch = rch->next_in_room)
                {
                        if (rch == mount)
                                break;
                }

                if (!rch || rch->deleted
                ||  mount->in_room != ch->in_room
                ||  mount->rider != ch
                ||  !is_affected(ch, gsn_mount))
                {
                        send_to_char("Your mount is not ready to travel with you.\n\r", ch);
                        return FALSE;
                }
        }

        return TRUE;
}

bool room_allows_spawn(const MOB_INDEX_DATA *index,
                       const ROOM_INDEX_DATA *room)
{
        if (!index || !room)
                return FALSE;

        /*
         * index->act already includes inheritance and the area's XOR
         * changes, so use those resolved flags here.
         */
        if (IS_SET(index->act, ACT_AQUATIC) && !room_is_water(room))
                return FALSE;
        return !IS_SET(index->act, ACT_UNDEAD)
            || !room_blocks_undead(room);
}

/*
 * True if room is private.
 */
bool room_is_private( ROOM_INDEX_DATA *pRoomIndex )
{
        CHAR_DATA *rch;
        int count = 0;

        for ( rch = pRoomIndex->people; rch; rch = rch->next_in_room )
        {
                if ( rch->deleted )
                        continue;
                count++;
        }

        if ( IS_SET( pRoomIndex->room_flags, ROOM_PRIVATE  ) && count >= 2 )
                return TRUE;

        if ( IS_SET( pRoomIndex->room_flags, ROOM_SOLITARY ) && count >= 1 )
                return TRUE;

        return FALSE;
}


/*
 * True if char can see through mist form - Istari
 */
bool can_see_mist (CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (victim->deleted )
                return FALSE;

        if (ch->level > LEVEL_HERO || ch->sub_class == SUB_CLASS_VAMPIRE)
                return TRUE;

        return FALSE;
}


/*
 * True if char can see victim.
 */
bool can_see (CHAR_DATA *ch, CHAR_DATA *victim)
{
        int chance;
        bool echo = creature_echo_locates(ch, victim);

        if (victim->deleted)
                return FALSE;

        if (ch == victim)
                return TRUE;

        if (!IS_NPC(victim)
            && IS_SET(victim->act, PLR_WIZINVIS)
            && get_trust(ch) < get_trust(victim))
                return FALSE;

        if (ch->level > LEVEL_HERO)
                return TRUE;

        if (!IS_NPC(ch)
            && IS_AFFECTED(ch, AFF_NON_CORPOREAL)
            && ch->in_room != victim->in_room)
                return FALSE;

        if (IS_AFFECTED(ch, AFF_BLIND) && !echo)
                return FALSE;

        if (IS_AFFECTED(ch, AFF_EYE_TRAUMA) && !echo)
                return FALSE;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_WIZINVIS_MOB))
                return FALSE;

        if (can_hear(ch) && !IS_NPC(ch) && is_affected(ch, gsn_song_of_revelation))
        {
                chance = ch->pcdata->learned[gsn_song_of_revelation];
                chance += (ch->level - victim->level) * 2;

                if (chance > 95)
                        chance = 95;

                if (chance < 5)
                        chance = 5;

                if (number_percent() < chance)
                        return TRUE;
        }

        if (!IS_NPC(victim) && victim->pcdata->tailing)
        {
                if (!IS_NPC(victim) && !str_cmp(ch->name, victim->pcdata->tailing))
                {
                        chance = 10;
                        chance += (ch->level - victim->level);

                        if (chance > 95)
                                chance = 95;

                        if (chance < 5)
                                chance = 5;

                        if (number_percent() < chance )
                        {
                                free_string(victim->pcdata->tailing);
                                victim->pcdata->tailing = NULL;
                        }
                        else
                                return FALSE;
                }
        }

        if (can_hear(victim) && !IS_NPC(victim) && is_affected(victim, gsn_song_of_shadows))
        {
                chance = victim->pcdata->learned[gsn_song_of_shadows];
                chance += (victim->level - ch->level) * 3;

                if (chance > 95)
                        chance = 95;

                if (chance < 5)
                        chance = 5;

                if (number_percent() < chance)
                        return FALSE;
        }

        if (!IS_NPC(ch) && IS_SET(ch->act, PLR_HOLYLIGHT))
                return TRUE;

        if (IS_NPC(ch)
            && !IS_NPC(victim)
            && IS_AFFECTED(victim, AFF_SNEAK)
            && !IS_AFFECTED(ch, AFF_DETECT_SNEAK) && !echo
            && number_percent() < (50 + (can_hear(ch) ? 0 : 10) + (victim->level - ch->level) * 5))
                return FALSE;

        if (IS_AFFECTED(victim, AFF_INVISIBLE) && !IS_AFFECTED(ch, AFF_DETECT_INVIS) && !echo)
                return FALSE;

        if (IS_AFFECTED(victim, AFF_HIDE) && !IS_AFFECTED(ch, AFF_DETECT_HIDDEN) && !echo)
                return FALSE;

        if (room_is_dark(ch->in_room)
            && (ch->sub_class == SUB_CLASS_VAMPIRE || ch->form == FORM_FLY))
                return TRUE;

        if (room_is_dark(ch->in_room) && !IS_AFFECTED(ch, AFF_INFRARED) && !is_affected(ch, gsn_clairvoyance) && !echo)
                return FALSE;

        if (victim->position == POS_DEAD)
                return TRUE;

        return TRUE;
}


/*
 * True if char can see obj.
 */
bool can_see_obj( CHAR_DATA *ch, OBJ_DATA *obj )
{
        if ( obj->deleted )
                return FALSE;

        if ( obj->item_type == ITEM_HOARD && obj->value[1] != 2 && !IS_IMMORTAL(ch) )
                return FALSE;

        if ( !IS_NPC( ch ) && IS_SET( ch->act, PLR_HOLYLIGHT ) )
                return TRUE;

        if ( IS_AFFECTED( ch, AFF_BLIND ) )
                return FALSE;

        if (IS_AFFECTED(ch, AFF_EYE_TRAUMA))
                return FALSE;

        if ( obj->item_type == ITEM_LIGHT && obj->value[2] != 0 )
                return TRUE;

        if (can_hear(ch) && !IS_NPC(ch) && is_affected(ch, gsn_song_of_revelation))
                return TRUE;

        if ( room_is_dark( ch->in_room ) && ch->sub_class != SUB_CLASS_VAMPIRE
            && !IS_AFFECTED( ch, AFF_INFRARED ) && !is_affected(ch, gsn_clairvoyance))
                return FALSE;

        if ( IS_SET( obj->extra_flags, ITEM_INVIS )
            && !IS_AFFECTED( ch, AFF_DETECT_INVIS ) )
                return FALSE;

        return TRUE;
}


/* A good smith can improve a blade's balance. Giving its owner extra
 * strength takes magic, even if the blade has no magic flag. */
static bool has_magical_apply(const AFFECT_DATA *paf)
{
        for (; paf; paf = paf->next)
        {
                switch (paf->location)
                {
                case APPLY_NONE:
                case APPLY_AC:
                case APPLY_HITROLL:
                case APPLY_DAMROLL:
                case APPLY_BALANCE:
                case APPLY_SET_UNCOMMON:
                case APPLY_SET_RARE:
                case APPLY_SET_EPIC:
                case APPLY_SET_LEGENDARY:
                case APPLY_STRENGTHEN:
                case APPLY_ENGRAVED:
                case APPLY_SERRATED:
                case APPLY_INSCRIBED:
                case APPLY_CRIT:
                case APPLY_SWIFTNESS:
                        break;

                /* These grant an effect even with a zero modifier. */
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
                case APPLY_BREATHE_WATER:
                        return TRUE;

                default:
                        if (paf->location > APPLY_NONE && paf->location <= APPLY_LAST
                            && paf->modifier != 0)
                                return TRUE;
                        break;
                }
        }
        return FALSE;
}

bool object_is_magical(const OBJ_DATA *obj)
{
        if (!obj)
                return FALSE;
        if (IS_OBJ_STAT(obj, ITEM_MAGIC))
                return TRUE;

        /* Match equip_char(). Newer items carry their own rolls. Only
         * legacy items still use the prototype's applies directly. */
        if ((!obj->how_created || obj->how_created == CREATED_PRE_DD5)
            && obj->pIndexData && has_magical_apply(obj->pIndexData->affected))
                return TRUE;

        return has_magical_apply(obj->affected);
}

bool is_blessed_weapon(const OBJ_DATA *obj)
{
        return obj && !obj->deleted && obj->item_type == ITEM_WEAPON
            && IS_OBJ_STAT(obj, ITEM_BLESS);
}

/*
 * True if char can drop obj.
 */
bool can_drop_obj( CHAR_DATA *ch, OBJ_DATA *obj )
{
        if (is_floating_disc(obj))
                return FALSE;
        if ( !IS_SET( obj->extra_flags, ITEM_NODROP ) )
                return TRUE;
        return FALSE;
}

/*
 * Return damage type description for a weapon given array element location
 */

char* weapon_damage_type_name (int dt_num)
{
        /* For use in ostat -- Owl 27/6/22 */

        if (dt_num == 0)    return "hit";
        if (dt_num == 1)    return "slice";
        if (dt_num == 2)    return "stab";
        if (dt_num == 3)    return "slash";
        if (dt_num == 4)    return "whip";
        if (dt_num == 5)    return "claw";
        if (dt_num == 6)    return "blast";
        if (dt_num == 7)    return "pound";
        if (dt_num == 8)    return "crush";
        if (dt_num == 9)    return "grep";
        if (dt_num == 10)   return "bite";
        if (dt_num == 11)   return "pierce";
        if (dt_num == 12)   return "suction";
        if (dt_num == 13)   return "chop";
        if (dt_num == 14)   return "rake";
        if (dt_num == 15)   return "swipe";
        if (dt_num == 16)   return "sting";
        if (dt_num == 17)   return "scoop";
        if (dt_num == 18)   return "mash";
        if (dt_num == 19)   return "hack";

        return "(unknown)";
}



/*
 * Return ascii name of an item type.
 */
char *item_type_name( OBJ_DATA *obj  )
{
        OBJ_DATA *in_obj;
        char buf [ MAX_STRING_LENGTH ];

        switch ( obj->item_type )
        {
            case ITEM_LIGHT:                    return "light";
            case ITEM_SCROLL:                   return "scroll";
            case ITEM_WAND:                     return "wand";
            case ITEM_STAFF:                    return "staff";
            case ITEM_WEAPON:                   return "weapon";
            case ITEM_DIGGER:                   return "digging implement";
            case ITEM_HOARD:                    return "hoard";
            case ITEM_TREASURE:                 return "treasure";
            case ITEM_ARMOR:                    return "armour";
            case ITEM_POTION:                   return "potion";
            case ITEM_FURNITURE:                return "furniture";
            case ITEM_TRASH:                    return "trash";
            case ITEM_CONTAINER:                return "container";
            case ITEM_DRINK_CON:                return "drink container";
            case ITEM_KEY:                      return "key";
            case ITEM_FOOD:                     return "food";
            case ITEM_MONEY:                    return "money";
            case ITEM_BOAT:                     return "boat";
            case ITEM_CORPSE_NPC:               return "npc corpse";
            case ITEM_CORPSE_PC:                return "pc corpse";
            case ITEM_FOUNTAIN:                 return "fountain";
            case ITEM_PILL:                     return "pill";
            case ITEM_CLIMBING_EQ:              return "climbing eq";
            case ITEM_PAINT:                    return "paint pigment";
            case ITEM_MOB:                      return "mob";
            case ITEM_ANVIL:                    return "anvil";
            case ITEM_AUCTION_TICKET:           return "auction ticket";
            case ITEM_CLAN_OBJECT:              return "clan item";
            case ITEM_PORTAL:                   return "portal";
            case ITEM_POISON_POWDER:            return "poison powder";
            case ITEM_LOCK_PICK:                return "lock pick";
            case ITEM_INSTRUMENT:               return "instrument";
            case ITEM_ARMOURERS_HAMMER:         return "armourer's hammer";
            case ITEM_MITHRIL:                  return "mithril";
            case ITEM_WHETSTONE:                return "whetstone";
            case ITEM_CRAFT:                    return "crafting";
            case ITEM_SPELLCRAFT:               return "spellcrafting";
            case ITEM_TURRET_MODULE:            return "turret module";
            case ITEM_FORGE:                    return "forge";
            case ITEM_ARRESTOR_UNIT:            return "arrestor unit";
            case ITEM_DRIVER_UNIT:              return "driver unit";
            case ITEM_REFLECTOR_UNIT:           return "reflector unit";
            case ITEM_SHIELD_UNIT:              return "shield unit";
            case ITEM_TURRET:                   return "turret";
            case ITEM_DEFENSIVE_TURRET_MODULE:  return "defensive turret module";
            case ITEM_COMBAT_PULSE:             return "combat pulse";
            case ITEM_DEFENSIVE_PULSE:          return "defensive pulse";
            case ITEM_PIPE:                     return "pipe";
            case ITEM_PIPE_CLEANER:             return "pipe cleaner";
            case ITEM_SMOKEABLE:                return "smokeable";
            case ITEM_REMAINS:                  return "remains";
        }

        for ( in_obj = obj; in_obj->in_obj; in_obj = in_obj->in_obj )
                ;

        if ( in_obj->carried_by )
                sprintf( buf, "Item_type_name: unknown type %d from %s owned by %s.",
                        obj->item_type, obj->name, obj->carried_by->name );
        else
                sprintf( buf,
                        "Item_type_name: unknown type %d from %s owned by (unknown).",
                        obj->item_type, obj->name );

        bug( buf, 0 );
        return "(unknown)";
}


/*
 * Return ascii name of an affect location.
 */
char *affect_loc_name( int location )
{
        switch ( location )
        {
            case APPLY_NONE:                return "none";
            case APPLY_STR:                 return "strength";
            case APPLY_DEX:                 return "dexterity";
            case APPLY_INT:                 return "intelligence";
            case APPLY_WIS:                 return "wisdom";
            case APPLY_CON:                 return "constitution";
            case APPLY_SEX:                 return "sex";
            case APPLY_CLASS:               return "class";
            case APPLY_LEVEL:               return "level";
            case APPLY_AGE:                 return "age";
            case APPLY_HEIGHT:              return "height";
            case APPLY_WEIGHT:              return "weight";
            case APPLY_MANA:                return "mana";
            case APPLY_HIT:                 return "hit points";
            case APPLY_MOVE:                return "moves";
            case APPLY_GOLD:                return "gold";
            case APPLY_EXP:                 return "experience";
            case APPLY_AC:                  return "armor class";
            case APPLY_HITROLL:             return "hit roll";
            case APPLY_DAMROLL:             return "damage roll";
            case APPLY_SAVING_PARA:         return "save vs paralysis";
            case APPLY_SAVING_ROD:          return "save vs rod";
            case APPLY_SAVING_PETRI:        return "save vs petrification";
            case APPLY_SAVING_BREATH:       return "save vs breath";
            case APPLY_SAVING_SPELL:        return "save vs spell";
            case APPLY_SANCTUARY:           return "sanctuary";
            case APPLY_SNEAK:               return "sneak";
            case APPLY_FLY:                 return "fly";
            case APPLY_INVIS:               return "invisibility";
            case APPLY_DETECT_INVIS:        return "detect invisibility";
            case APPLY_DETECT_HIDDEN:       return "detect hidden";
            case APPLY_PROTECT:             return "protection";
            case APPLY_PASS_DOOR:           return "pass door";
            case APPLY_GLOBE:               return "globe";
            case APPLY_FLAMING:             return "fireshield";
            case APPLY_RESIST_HEAT:         return "heat resistance";
            case APPLY_RESIST_COLD:         return "cold resistance";
            case APPLY_RESIST_LIGHTNING:    return "lightning resistance";
            case APPLY_RESIST_ACID:         return "acid resistance";
            case APPLY_BREATHE_WATER:       return "breathe water";
            case APPLY_BALANCE:             return "attack speed";
            case APPLY_STRENGTHEN:          return "damage mitigation";
            case APPLY_ENGRAVED:            return "damage enhancement";
            case APPLY_SERRATED:            return "bleed over time";
            case APPLY_INSCRIBED:           return "rune focus";
            case APPLY_CRIT:                return "critical hit chance";
            case APPLY_SWIFTNESS:           return "swift attack";
            case APPLY_DRAGON_AURA:         return "aura of the dragon";
        }

        bug( "Affect_location_name: unknown location %d.", location );
        return "(unknown)";
}


int item_name_type( char *name )
{
        if ( !str_cmp( name, "light"              ) ) return ITEM_LIGHT;
        if ( !str_cmp( name, "scroll"             ) ) return ITEM_SCROLL;
        if ( !str_cmp( name, "wand"               ) ) return ITEM_WAND;
        if ( !str_cmp( name, "staff"              ) ) return ITEM_STAFF;
        if ( !str_cmp( name, "weapon"             ) ) return ITEM_WEAPON;
        if ( !str_cmp( name, "digging implement"  ) ) return ITEM_DIGGER;
        if ( !str_cmp( name, "hoard"              ) ) return ITEM_HOARD;
        if ( !str_cmp( name, "treasure"           ) ) return ITEM_TREASURE;
        if ( !str_cmp( name, "armor"              ) ) return ITEM_ARMOR;
        if ( !str_cmp( name, "potion"             ) ) return ITEM_POTION;
        if ( !str_cmp( name, "furniture"          ) ) return ITEM_FURNITURE;
        if ( !str_cmp( name, "trash"              ) ) return ITEM_TRASH;
        if ( !str_cmp( name, "container"          ) ) return ITEM_CONTAINER;
        if ( !str_cmp( name, "drink"              ) ) return ITEM_DRINK_CON;
        if ( !str_cmp( name, "key"                ) ) return ITEM_KEY;
        if ( !str_cmp( name, "food"               ) ) return ITEM_FOOD;
        if ( !str_cmp( name, "money"              ) ) return ITEM_MONEY;
        if ( !str_cmp( name, "boat"               ) ) return ITEM_BOAT;
        if ( !str_cmp( name, "corpse"             ) ) return ITEM_CORPSE_NPC;
        if ( !str_cmp( name, "player corpse"      ) ) return ITEM_CORPSE_PC;
        if ( !str_cmp( name, "fountain"           ) ) return ITEM_FOUNTAIN;
        if ( !str_cmp( name, "pill"               ) ) return ITEM_PILL;
        if ( !str_cmp( name, "climbing equipment" ) ) return ITEM_CLIMBING_EQ;
        if ( !str_cmp( name, "paint"              ) ) return ITEM_PAINT;
        if ( !str_cmp( name, "mob"                ) ) return ITEM_MOB;
        if ( !str_cmp( name, "anvil"              ) ) return ITEM_ANVIL;
        if ( !str_cmp( name, "auction ticket"     ) ) return ITEM_AUCTION_TICKET;
        if ( !str_cmp( name, "clan object"        ) ) return ITEM_CLAN_OBJECT;
        if ( !str_cmp( name, "portal"             ) ) return ITEM_PORTAL;
        if ( !str_cmp( name, "poison powder"      ) ) return ITEM_POISON_POWDER;
        if ( !str_cmp( name, "lockpick"           ) ) return ITEM_LOCK_PICK;
        if ( !str_cmp( name, "instrument"         ) ) return ITEM_INSTRUMENT;
        if ( !str_cmp( name, "armourer's hammer"  ) ) return ITEM_ARMOURERS_HAMMER;
        if ( !str_cmp( name, "mithril"            ) ) return ITEM_MITHRIL;
        if ( !str_cmp( name, "whetstone"          ) ) return ITEM_WHETSTONE;
        if ( !str_cmp( name, "crafting item"      ) ) return ITEM_CRAFT;
        if ( !str_cmp( name, "spellcrafting item" ) ) return ITEM_SPELLCRAFT ;
        if ( !str_cmp( name, "turret module"      ) ) return ITEM_TURRET_MODULE;
        if ( !str_cmp( name, "forge"              ) ) return ITEM_FORGE;
        if ( !str_cmp( name, "turret"             ) ) return ITEM_TURRET;
        if ( !str_cmp( name, "turret module"      ) ) return ITEM_DEFENSIVE_TURRET_MODULE;
        if ( !str_cmp( name, "combat pulse"       ) ) return ITEM_COMBAT_PULSE;
        if ( !str_cmp( name, "defensive pulse"    ) ) return ITEM_DEFENSIVE_PULSE;
        if ( !str_cmp( name, "pipe"               ) ) return ITEM_PIPE;
        if ( !str_cmp( name, "pipe cleaner"       ) ) return ITEM_PIPE_CLEANER;
        if ( !str_cmp( name, "smokeable"          ) ) return ITEM_SMOKEABLE;
        if ( !str_cmp( name, "remains"            ) ) return ITEM_REMAINS;
        return 0;

}

/* Undead is not a body plan: a fleshy vampire still has organic tissue. */
bool has_organic_body(CHAR_DATA *ch)
{
        return ch && !IS_INORGANIC(ch)
            && !(IS_NPC(ch) && IS_SET(ch->act, ACT_OBJECT));
}

/* Explicit restrictions add to the older body and object tests. */
bool has_blood(CHAR_DATA *ch)
{
        return has_organic_body(ch)
            && !IS_SET(ch->body_form, BODY_BLOODLESS);
}

bool can_experience_pain(CHAR_DATA *ch)
{
        return ch && !IS_SET(ch->body_form, BODY_ANALGIC)
            && !is_mindless(ch)
            && !(IS_NPC(ch) && IS_SET(ch->act, ACT_OBJECT));
}

bool has_soul(CHAR_DATA *ch)
{
        return ch && !IS_SET(ch->body_form, BODY_SOULLESS)
            && !(IS_NPC(ch) && IS_SET(ch->act, ACT_OBJECT));
}

/* Freeze the effective result before death removes forms or equipment. */
void set_corpse_provenance(OBJ_DATA *corpse, CHAR_DATA *ch)
{
        if (!corpse || !ch)
                return;
        if (IS_UNDEAD(ch))
                SET_BIT(corpse->extra_flags, ITEM_UNDEAD);
        if (!has_blood(ch))
                SET_BIT(corpse->extra_flags, ITEM_BLOODLESS);
        if (!has_soul(ch))
                SET_BIT(corpse->extra_flags, ITEM_SOULLESS);
}

/* A player vampire supplies blood from its own pool, not from thin air. */
int gain_feeding_blood(CHAR_DATA *ch, CHAR_DATA *victim, int amount)
{
        int gain;

        if (!ch || !victim || ch == victim || amount <= 0
        ||  !has_blood(victim))
                return 0;
        gain = (int)UMIN((long long)amount,
                        UMAX(0LL, (long long)ch->max_rage - ch->rage));
        if (!IS_NPC(victim) && victim->sub_class == SUB_CLASS_VAMPIRE)
                gain = UMIN(gain, UMAX(0, victim->rage));
        if (gain <= 0)
                return 0;
        ch->rage += gain;
        if (!IS_NPC(victim) && victim->sub_class == SUB_CLASS_VAMPIRE)
                victim->rage -= gain;
        return gain;
}


bool holy_water_harms(CHAR_DATA *ch)
{
        return IS_UNDEAD(ch)
            && creature_trait_value(ch, CREATURE_TRAIT_HOLY_WATER_IMMUNITY) <= 0;
}

bool has_holy_burns(CHAR_DATA *ch)
{
        return IS_UNDEAD(ch) && gsn_holy_burns >= 0 && is_affected(ch, gsn_holy_burns);
}

/* These checks govern new poison applications, not automatic cures. */
bool can_be_poisoned(CHAR_DATA *ch)
{
        return ch && !ch->deleted && ch->in_room
            && ch->position != POS_DEAD && has_organic_body(ch)
            && !IS_AFFECTED(ch, AFF_NON_CORPOREAL)
            && get_resistance_result(ch, RES_POISON) != RES_RESULT_IMMUNE;
}

int action_deaths(CHAR_DATA *ch)
{
        return ch && !IS_NPC(ch) && ch->pcdata ? ch->pcdata->killed : 0;
}

/* A player may die and respawn without changing their character pointer. */
bool action_character_alive(CHAR_DATA *ch, int deaths)
{
        return ch && !ch->deleted && ch->in_room && ch->position != POS_DEAD
            && (IS_NPC(ch) || (ch->pcdata && ch->pcdata->killed == deaths));
}

bool action_character_in_room(CHAR_DATA *ch, ROOM_INDEX_DATA *room, int deaths)
{
        return room && action_character_alive(ch, deaths) && ch->in_room == room;
}

/* Keep room order, even when an earlier effect removes a later target. */
ACTION_ROOM_TARGET *action_room_snapshot(ROOM_INDEX_DATA *room, size_t *count)
{
        ACTION_ROOM_TARGET *targets;
        CHAR_DATA *ch;
        size_t size = 0;
        size_t i = 0;

        if (!count)
                return NULL;
        *count = 0;
        if (!room)
                return NULL;

        for (ch = room->people; ch; ch = ch->next_in_room)
        {
                if (!action_character_in_room(ch, room, action_deaths(ch)))
                        continue;
                if (size == (size_t)-1 / sizeof(*targets))
                {
                        bug("Action_room_snapshot: too many targets.", 0);
                        return NULL;
                }
                size++;
        }

        if (!size)
                return NULL;
        targets = calloc(size, sizeof(*targets));
        if (!targets)
        {
                bug("Action_room_snapshot: could not allocate targets.", 0);
                return NULL;
        }

        for (ch = room->people; ch; ch = ch->next_in_room)
        {
                if (!action_character_in_room(ch, room, action_deaths(ch)))
                        continue;
                targets[i].character = ch;
                targets[i].deaths = action_deaths(ch);
                i++;
        }
        *count = size;
        return targets;
}

/*
 * Mindlessness is an explicit trait.
 * Do not infer it from undead status, anatomy or intelligence.
 */
bool is_mindless(CHAR_DATA *ch)
{
        return ch && IS_AFFECTED(ch, AFF_MINDLESS);
}

/*
 * Reject an effect which requires a mind to influence.
 *
 * This does not change resistance masks, roll a saving throw, remove
 * existing effects, or alter follower relationships.
 */
bool reject_mindless_target(CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!is_mindless(victim))
                return FALSE;

        if (ch)
        {
                if (ch == victim)
                {
                        send_to_char(
                            "You have no mind to affect.\n\r",
                            ch);
                }
                else
                {
                        act(
                            "$N has no mind to affect.",
                            ch, NULL, victim, TO_CHAR);
                }
        }

        return TRUE;
}

/*
 * Return ascii name of an affect bit vector.
 * Remember to change the function directly below too.
 */
char *affect_bit_name (unsigned long int vector)
{
        if ( vector & AFF_BLIND             ) return "blind";
        if ( vector & AFF_DEAF              ) return "deaf";
        if ( vector & AFF_INVISIBLE         ) return "invisible";
        if ( vector & AFF_DETECT_EVIL       ) return "detect_evil";
        if ( vector & AFF_DETECT_INVIS      ) return "detect_invis";
        if ( vector & AFF_DETECT_MAGIC      ) return "detect_magic";
        if ( vector & AFF_DETECT_HIDDEN     ) return "detect_hidden";
        if ( vector & AFF_HOLD              ) return "hold";
        if ( vector & AFF_SANCTUARY         ) return "sanctuary";
        if ( vector & AFF_FAERIE_FIRE       ) return "faerie_fire";
        if ( vector & AFF_INFRARED          ) return "infrared";
        if ( vector & AFF_CURSE             ) return "curse";
        if ( vector & AFF_FLAMING           ) return "flaming";
        if ( vector & AFF_POISON            ) return "poisoned";
        if ( vector & AFF_PROTECT           ) return "protection";
        if ( vector & AFF_MEDITATE          ) return "meditating";
        if ( vector & AFF_SNEAK             ) return "sneak";
        if ( vector & AFF_HIDE              ) return "hide";
        if ( vector & AFF_SLEEP             ) return "sleep";
        if ( vector & AFF_CHARM             ) return "charm";
        if ( vector & AFF_FLYING            ) return "flying";
        if ( vector & AFF_PASS_DOOR         ) return "pass_door";
        if ( vector & AFF_DETECT_TRAPS      ) return "detect_traps";
        if ( vector & AFF_BATTLE_AURA       ) return "battle_aura";
        if ( vector & AFF_DETECT_SNEAK      ) return "detect_sneak";
        if ( vector & AFF_GLOBE             ) return "globed";
        if ( vector & AFF_DETER             ) return "deter";
        if ( vector & AFF_SWIM              ) return "swim";
        if ( vector & AFF_PRAYER_PLAGUE     ) return "plague";
        if ( vector & AFF_NON_CORPOREAL     ) return "non_corporeal";
        if ( vector & AFF_DETECT_CURSE      ) return "detect_curse";
        if ( vector & AFF_DETECT_GOOD       ) return "detect_good";
        if ( vector & AFF_SWALLOWED         ) return "swallowed";
        if ( vector & AFF_NO_RECALL         ) return "no_recall";
        if ( vector & AFF_SLOW              ) return "slow";
        if ( vector & AFF_DOT               ) return "DOT";
        if ( vector & AFF_DAZED             ) return "dazed";
        if ( vector & AFF_PRONE             ) return "prone";
        if ( vector & AFF_CONFUSION         ) return "confused";
        if ( vector & AFF_EYE_TRAUMA        ) return "eye_trauma";
        if ( vector & AFF_HEAD_TRAUMA       ) return "head_trauma";
        if ( vector & AFF_ARM_TRAUMA        ) return "arm_trauma";
        if ( vector & AFF_LEG_TRAUMA        ) return "leg_trauma";
        if ( vector & AFF_HEART_TRAUMA      ) return "heart_trauma";
        if ( vector & AFF_TAIL_TRAUMA       ) return "tail_trauma";
        if ( vector & AFF_TORSO_TRAUMA      ) return "torso_trauma";
        if ( vector & AFF_BONUS_DAMAGE      ) return "extra_damage";
        if ( vector & AFF_BONUS_ATTACK      ) return "extra_attack";
        if ( vector & AFF_BONUS_RESILIENCE  ) return "extra_resilience";
        if ( vector & AFF_BONUS_EXOTIC      ) return "exotic_reduction";
        if ( vector & AFF_BONUS_INITIATE    ) return "initiation_bonus";
        if ( vector & AFF_MINDLESS          ) return "mindless";
        if ( vector & AFF_STENCH            ) return "stench";

        return "none";
}

/*
 *  Used for the 'affect' command output
 */
char* affect_bit_name_nice (unsigned long int vector)
{
        if ( vector & AFF_BLIND             ) return "blindness";
        if ( vector & AFF_DEAF              ) return "deafness";
        if ( vector & AFF_INVISIBLE         ) return "invisibility";
        if ( vector & AFF_DETECT_EVIL       ) return "detect evil";
        if ( vector & AFF_DETECT_INVIS      ) return "detect invisibility";
        if ( vector & AFF_DETECT_MAGIC      ) return "detect magic";
        if ( vector & AFF_DETECT_HIDDEN     ) return "detect hidden";
        if ( vector & AFF_HOLD              ) return "hold";
        if ( vector & AFF_SANCTUARY         ) return "sanctuary";
        if ( vector & AFF_FAERIE_FIRE       ) return "faerie fire";
        if ( vector & AFF_INFRARED          ) return "infrared vision";
        if ( vector & AFF_CURSE             ) return "curse";
        if ( vector & AFF_FLAMING           ) return "fireshield";
        if ( vector & AFF_POISON            ) return "poison";
        if ( vector & AFF_PROTECT           ) return "protection";
        if ( vector & AFF_MEDITATE          ) return "meditation";
        if ( vector & AFF_SNEAK             ) return "sneak";
        if ( vector & AFF_HIDE              ) return "hide";
        if ( vector & AFF_SLEEP             ) return "sleep";
        if ( vector & AFF_CHARM             ) return "charm";
        if ( vector & AFF_FLYING            ) return "flight";
        if ( vector & AFF_PASS_DOOR         ) return "pass door";
        if ( vector & AFF_DETECT_TRAPS      ) return "detect traps";
        if ( vector & AFF_BATTLE_AURA       ) return "battle aura";
        if ( vector & AFF_DETECT_SNEAK      ) return "detect sneak";
        if ( vector & AFF_GLOBE             ) return "globe";
        if ( vector & AFF_DETER             ) return "deter aggression";
        if ( vector & AFF_SWIM              ) return "swim";
        if ( vector & AFF_PRAYER_PLAGUE     ) return "plague";
        if ( vector & AFF_NON_CORPOREAL     ) return "non-corporeal form";
        if ( vector & AFF_DETECT_CURSE      ) return "detect curse";
        if ( vector & AFF_DETECT_GOOD       ) return "detect good";
        if ( vector & AFF_SWALLOWED         ) return "swallowed";
        if ( vector & AFF_NO_RECALL         ) return "no recall";
        if ( vector & AFF_SLOW              ) return "slow";
        if ( vector & AFF_DOT               ) return "DOT";
        if ( vector & AFF_DAZED             ) return "dazed";
        if ( vector & AFF_PRONE             ) return "prone";
        if ( vector & AFF_CONFUSION         ) return "confused";
        if ( vector & AFF_EYE_TRAUMA        ) return "eye trauma";
        if ( vector & AFF_HEAD_TRAUMA       ) return "head trauma";
        if ( vector & AFF_ARM_TRAUMA        ) return "arm trauma";
        if ( vector & AFF_LEG_TRAUMA        ) return "leg trauma";
        if ( vector & AFF_HEART_TRAUMA      ) return "heart trauma";
        if ( vector & AFF_TAIL_TRAUMA       ) return "tail trauma";
        if ( vector & AFF_TORSO_TRAUMA      ) return "torso trauma";
        if ( vector & AFF_BONUS_DAMAGE      ) return "extra damage";
        if ( vector & AFF_BONUS_ATTACK      ) return "extra attack";
        if ( vector & AFF_BONUS_RESILIENCE  ) return "extra resilience";
        if ( vector & AFF_BONUS_EXOTIC      ) return "exotic reduction";
        if ( vector & AFF_BONUS_INITIATE    ) return "initiation bonus";
        if ( vector & AFF_MINDLESS          ) return "mindlessness";
        if ( vector & AFF_STENCH            ) return "carrion stench";

        return "some unknown effect";
}



/* Keep the condition separate from permanent stats and ordinary spell affects. */
int drained_stack_count(const CHAR_DATA *ch)
{
        if (!ch || ch->deleted || IS_UNDEAD(ch)
        ||  (IS_NPC(ch) && IS_SET(ch->act, ACT_OBJECT)))
                return 0;
        return URANGE(0, ch->drained_stacks, DRAINED_MAX_STACKS);
}

int drained_stat_penalty(const CHAR_DATA *ch)
{
        return drained_stack_count(ch) * DRAINED_ROLL_PER_STACK;
}

int effective_max_hit(const CHAR_DATA *ch)
{
        int stacks = drained_stack_count(ch);

        if (!ch)
                return 0;
        if (stacks == 0)
                return ch->max_hit;
        return (int)UMAX(1LL, (long long)ch->max_hit
            * (100 - stacks * DRAINED_PERCENT_PER_STACK) / 100);
}

int effective_max_mana(const CHAR_DATA *ch)
{
        int stacks = drained_stack_count(ch);

        if (!ch)
                return 0;
        if (stacks == 0)
                return ch->max_mana;
        return (int)UMAX(0LL, (long long)ch->max_mana
            * (100 - stacks * DRAINED_PERCENT_PER_STACK) / 100);
}

void clear_drained_condition(CHAR_DATA *ch)
{
        if (!ch)
                return;
        ch->drained_stacks = 0;
        ch->drained_recovery = 0;
        ch->drained_updated = current_time;
        ch->drained_next_stack = 0;
}

/* Losing a ceiling never heals or kills; ordinary attack damage can still kill. */
void clamp_drained_resources(CHAR_DATA *ch)
{
        if (drained_stack_count(ch) == 0)
                return;
        if (ch->hit > aggravated_healing_limit(ch))
                ch->hit = aggravated_healing_limit(ch);
        if (ch->mana > effective_max_mana(ch))
                ch->mana = effective_max_mana(ch);
}

void update_drained_condition(CHAR_DATA *ch, time_t now, bool offline)
{
        long long elapsed;
        int earned, recovered, before;

        if (!ch || ch->deleted)
                return;
        if (drained_stack_count(ch) == 0)
        {
                clear_drained_condition(ch);
                ch->drained_updated = now;
                return;
        }

        ch->drained_stacks = drained_stack_count(ch);
        ch->drained_recovery = URANGE(
            0, ch->drained_recovery, DRAINED_RECOVERY_SECONDS - 1);
        if (ch->drained_updated <= 0 || ch->drained_updated > now)
                ch->drained_updated = now;
        elapsed = (long long)now - (long long)ch->drained_updated;
        ch->drained_updated = now;

        if (!offline && ch->fighting)
                elapsed = 0;
        /* No condition can need more credit than all five stacks together. */
        elapsed = UMIN(elapsed,
            (long long)DRAINED_RECOVERY_SECONDS * DRAINED_MAX_STACKS);
        earned = (int)elapsed;
        if (!offline && (ch->position == POS_RESTING
                      || ch->position == POS_SLEEPING))
                earned *= 2;

        before = ch->drained_stacks;
        earned += ch->drained_recovery;
        recovered = UMIN(before, earned / DRAINED_RECOVERY_SECONDS);
        ch->drained_stacks -= recovered;
        ch->drained_recovery = ch->drained_stacks > 0
            ? earned % DRAINED_RECOVERY_SECONDS : 0;
        if (recovered > 0 && !offline)
        {
                if (ch->drained_stacks == 0)
                        send_to_char("Your life force is fully restored.\n\r", ch);
                else
                        send_to_char("Some of your drained strength returns.\n\r", ch);
        }
        /* A lower stack count raises ceilings without refilling either bar. */
        clamp_drained_resources(ch);
}

bool add_drained_stack(CHAR_DATA *ch)
{
        if (!ch || ch->deleted || !ch->in_room || ch->position == POS_DEAD
        ||  ch->hit <= 0 || IS_UNDEAD(ch) || is_noncorporeal_player(ch)
        ||  (IS_NPC(ch) && IS_SET(ch->act, ACT_OBJECT))
        ||  get_resistance_result(ch, RES_DRAIN) == RES_RESULT_IMMUNE)
                return FALSE;

        update_drained_condition(ch, current_time, FALSE);
        if (ch->drained_stacks >= DRAINED_MAX_STACKS
        ||  ch->drained_next_stack > current_time)
                return FALSE;

        ch->drained_stacks++;
        ch->drained_recovery = 0;
        ch->drained_updated = current_time;
        ch->drained_next_stack = current_time + DRAINED_STACK_COOLDOWN;
        clamp_drained_resources(ch);
        send_to_char("Your life force weakens. You feel Drained.\n\r", ch);
        return TRUE;
}

void show_drained_condition(CHAR_DATA *viewer, CHAR_DATA *victim)
{
        char buf[MAX_STRING_LENGTH];
        int stacks = drained_stack_count(victim);
        int seconds, rate;

        if (stacks == 0)
                return;
        snprintf(buf, sizeof(buf),
            "{WDrained:{x %d/%d stacks; HP/mana ceilings -%d%%, hitroll/damroll -%d.\n\r",
            stacks, DRAINED_MAX_STACKS,
            stacks * DRAINED_PERCENT_PER_STACK, drained_stat_penalty(victim));
        send_to_char(buf, viewer);
        if (victim->fighting)
                send_to_char("Recovery is paused while fighting.\n\r", viewer);
        else
        {
                rate = victim->position == POS_RESTING
                    || victim->position == POS_SLEEPING ? 2 : 1;
                seconds = (DRAINED_RECOVERY_SECONDS
                    - URANGE(0, victim->drained_recovery,
                             DRAINED_RECOVERY_SECONDS - 1) + rate - 1) / rate;
                snprintf(buf, sizeof(buf),
                    "Next stack recovers in about %d seconds at the current rate.\n\r",
                    seconds);
                send_to_char(buf, viewer);
        }
}

/* A worn symbol helps; holding one gives turning a little more force. */
int holy_focus_turn_bonus(CHAR_DATA *ch)
{
        const int slots[] = {WEAR_NECK_1, WEAR_NECK_2, WEAR_HOLD};
        OBJ_DATA *obj;
        int i, bonus = 0;

        if (!ch || ch->deleted || IS_UNDEAD(ch)
        ||  is_noncorporeal_player(ch))
                return 0;

        for (i = 0; i < (int)(sizeof(slots) / sizeof(slots[0])); i++)
        {
                obj = get_eq_char(ch, slots[i]);
                if (!obj || obj->deleted
                ||  !IS_OBJ_STAT(obj, ITEM_HOLY_FOCUS)
                ||  IS_OBJ_STAT(obj, ITEM_CURSED))
                        continue;
                bonus = UMAX(bonus, slots[i] == WEAR_HOLD ? 10 : 5);
        }

        return bonus;
}

int holy_focus_save_bonus(CHAR_DATA *ch, CHAR_DATA *source)
{
        if (!source || source->deleted || source == ch || !IS_UNDEAD(source))
                return 0;
        return holy_focus_turn_bonus(ch) > 0 ? 5 : 0;
}

/*
 * Return ascii name of player act bit vectors. Used by mstat. --Owl 21/3/22
 */

char *pact_bit_name (unsigned long int vector)
{
        if ( vector & PLR_IS_NPC        ) return "is_npc";
        if ( vector & PLR_BOUGHT_PET    ) return "bought_pet";
        if ( vector & PLR_QUESTOR       ) return "questor";
        if ( vector & PLR_AUTOEXIT      ) return "autoexit";
        if ( vector & PLR_AUTOLOOT      ) return "autoloot";
        if ( vector & PLR_AUTOSAC       ) return "autosac";
        if ( vector & PLR_BLANK         ) return "blank";
        if ( vector & PLR_BRIEF         ) return "brief";
        if ( vector & PLR_LEADER        ) return "leader";
        if ( vector & PLR_COMBINE       ) return "combine";
        if ( vector & PLR_PROMPT        ) return "prompt";
        if ( vector & PLR_TELNET_GA     ) return "telnet_ga";
        if ( vector & PLR_HOLYLIGHT     ) return "holylight";
        if ( vector & PLR_WIZINVIS      ) return "wisinvis";
        if ( vector & PLR_FALLING       ) return "falling";
        if ( vector & PLR_SILENCE       ) return "silenced";
        if ( vector & PLR_NO_EMOTE      ) return "no_emote";
        if ( vector & PLR_TARGETMODE    ) return "targetmode";
        if ( vector & PLR_NO_TELL       ) return "no_tell";
        if ( vector & PLR_NOTELL        ) return "notell";
        if ( vector & PLR_LOG           ) return "logged";
        if ( vector & PLR_DENY          ) return "denied";
        if ( vector & PLR_FREEZE        ) return "frozen";
        if ( vector & PLR_GUIDE         ) return "guide";
        if ( vector & PLR_AUTOLEVEL     ) return "autolevel";
        if ( vector & PLR_ANSI          ) return "ansi";
        if ( vector & PLR_VT100         ) return "vt100";
        if ( vector & PLR_AFK           ) return "afk";
        if ( vector & PLR_AUTOWIELD     ) return "autowield";
        if ( vector & PLR_AUTOCOIN      ) return "autocoin";
        if ( vector & PLR_AUTOSPLIT     ) return "autosplit";

        return "none";
}

/*
 * Return ascii name of a mob's act bit vector. Used by mstat. --Owl 12/3/22
 */

char *act_bit_name (unsigned long int vector)
{
        if ( vector & ACT_IS_NPC                ) return "is_npc";
        if ( vector & ACT_SENTINEL              ) return "sentinel";
        if ( vector & ACT_SCAVENGER             ) return "scavenger";
        if ( vector & ACT_QUESTMASTER           ) return "questmaster";
        if ( vector & ACT_AGGRESSIVE            ) return "aggressive";
        if ( vector & ACT_STAY_AREA             ) return "stay_area";
        if ( vector & ACT_WIMPY                 ) return "wimpy";
        if ( vector & ACT_PET                   ) return "pet";
        if ( vector & ACT_NO_QUEST              ) return "no_quest";
        if ( vector & ACT_PRACTICE              ) return "practice";
        if ( vector & ACT_REGENERATOR           ) return "regenerator";
        if ( vector & ACT_NOCHARM               ) return "no_charm";
        if ( vector & ACT_IS_HEALER             ) return "healer";
        if ( vector & ACT_PRIEST_SERVICES       ) return "priest_services";
        if ( vector & ACT_UNDEAD_HEALER         ) return "undead_healing";
        if ( vector & ACT_AQUATIC               ) return "aquatic";
        if ( vector & ACT_IS_FAMOUS             ) return "famous";
        if ( vector & ACT_LOSE_FAME             ) return "lose_fame";
        if ( vector & ACT_WIZINVIS_MOB          ) return "wizinvis";
        if ( vector & ACT_MOUNTABLE             ) return "mount";
        if ( vector & ACT_TINKER                ) return "tinker";
        if ( vector & ACT_BANKER                ) return "banker";
        if ( vector & ACT_IDENTIFY              ) return "identify";
        if ( vector & ACT_DIE_IF_MASTER_GONE    ) return "die_if_master_gone";
        if ( vector & ACT_CLAN_GUARD            ) return "clan_guard";
        if ( vector & ACT_NO_SUMMON             ) return "no_summon";
        if ( vector & ACT_NO_EXPERIENCE         ) return "no_experience";
        if ( vector & ACT_NO_HEAL               ) return "no_heal";
        if ( vector & ACT_UNKILLABLE            ) return "unkillable";
        if ( vector & ACT_NO_FIGHT              ) return "cannot_fight";
        if ( vector & ACT_INVULNERABLE          ) return "invulnerable";
        if ( vector & ACT_OBJECT                ) return "objectlike";
        if ( vector & ACT_BLINK                 ) return "can_blink";
        if ( vector & ACT_UNDEAD                ) return "undead";
        if ( vector & ACT_FEAR_AURA             ) return "fear_aura";

        return "none";
}

/*
 * ASCII name for body_form flags, used in mstat --Owl 9/2/22
 *
 */
char* body_form_name (unsigned long int vector)
{
        switch (vector)
        {
                case BODY_NO_HEAD:          return "no_head";
                case BODY_NO_EYES:          return "no_eyes";
                case BODY_NO_ARMS:          return "no_arms";
                case BODY_NO_LEGS:          return "no_legs";
                case BODY_NO_HEART:         return "no_heart";
                case BODY_NO_SPEECH:        return "no_speech";
                case BODY_NO_CORPSE:        return "no_corpse";
                case BODY_HUGE:             return "huge";
                case BODY_INORGANIC:        return "inorganic";
                case BODY_BLOODLESS:        return "bloodless";
                case BODY_ANALGIC:          return "analgic";
                case BODY_SOULLESS:         return "soulless";
                case BODY_HAS_TAIL:         return "has_tail";

                case PART_HEAD:                 return "head";
                case PART_MANY_HEAD:            return "many_heads";
                case PART_ARMS:                 return "arms";
                case PART_MANY_ARMS:            return "many_arms";
                case PART_2_LEGS:               return "two_legs";
                case PART_4_LEGS:               return "four_legs";
                case PART_3_LEGS:               return "three_legs";
                case PART_MOUTH:                return "mouth";
                case PART_MANY_LEGS:            return "many_legs";
                case PART_HEART:                return "heart";
                case PART_BRAINS:               return "brains";
                case PART_GUTS:                 return "guts";
                case PART_HANDS:                return "hands";
                case PART_FEET:                 return "feet";
                case PART_FINGERS:              return "fingers";
                case PART_EAR:                  return "ear";
                case PART_EYE:                  return "eye";
                case PART_LONG_TONGUE:          return "long_tongue";
                case PART_EYESTALKS:            return "eyestalks";
                case PART_TENTACLES:            return "tentacles";
                case PART_FINS:                 return "fins";
                case PART_WINGS:                return "wings";
                case PART_TAIL:                 return "tail";
                case PART_SCALES:               return "scales";

                case PART_CLAWS:                return "claws";
                case PART_FANGS:                return "fangs";
                case PART_HORNS:                return "horns";
                case PART_TUSKS:                return "tusks";
                case PART_TAILATTACK:           return "tail";
                case PART_SHARPSCALES:          return "sharp_scales";
                case PART_BEAK:                 return "beak";
                case PART_HAUNCH:               return "haunch";
                case PART_HOOVES:               return "hooves";
                case PART_PAWS:                 return "paws";
                case PART_FORELEGS:             return "forelegs";
                case PART_FEATHERS:             return "feathers";
                case PART_HUSK_SHELL:           return "husk_shell";
                case PART_TRUNK:                return "trunk";

                default: return "none";
        }
}

char* created_name( int created)
{
        switch (created)
        {
                case CREATED_PRE_DD5:           return "pre DD5 code";
                case CREATED_NO_RANDOMISER:     return "no randomiser applied";
                case CREATED_STRONG_RANDOMISER: return "the strong randomiser";
                case CREATED_WEAK_RANDOMISER:   return "the _weak_ randomiser";
                case CREATED_SKILL:             return "a skill (e.g. construct)";
                case CREATED_FICKLE_RANDOMISER: return "randomly chosen randomisation";
                default:                        return "pre dd5 code";
        }
}

char* resist_name (unsigned long int vector)
{
        switch (vector)
        {
                case RES_FIRE:          return "fire";
                case RES_COLD:          return "cold";
                case RES_ELECTRICITY:   return "electricity";
                case RES_ENERGY:        return "energy";
                case RES_BLUNT:         return "blunt";
                case RES_PIERCE:        return "piercing";
                case RES_SLASH:         return "slash";
                case RES_ACID:          return "acid";
                case RES_POISON:        return "poison";
                case RES_DRAIN:         return "drain";
                case RES_SLEEP:         return "sleep";
                case RES_CHARM:         return "charm";
                case RES_HOLD:          return "hold";
                case RES_NONMAGIC:      return "non_magic";
                case RES_MAGIC:         return "magic";
                case RES_PARALYSIS:     return "paralysis";
                case RES_PSYCHIC:       return "psychic";
                case RES_HOLY:          return "holy";
                case RES_DARK:          return "dark";
                case RES_CURSE:         return "curse";
                case RES_SONIC:         return "sonic";
                case RES_WATER:         return "water";
                case RES_COLD_IRON:     return "cold_iron";
                case RES_SILVER:        return "silver";

                default:                return "(unknown)";
        }
}

/*
 * ASCII name for room flags, used in rstat --Owl 10/2/22
 *
*/

char* room_flag_name (unsigned long int vector)
{
        switch (vector)
        {
                case ROOM_DARK:             return "dark";
                case ROOM_NO_MOB:           return "no_mob";
                case ROOM_INDOORS:          return "indoors";
                case ROOM_VAULT:            return "vault";
                case ROOM_CRAFT:            return "craft";
                case ROOM_SPELLCRAFT:       return "spellcraft";
                case ROOM_PRIVATE:          return "private";
                case ROOM_SAFE:             return "safe";
                case ROOM_SOLITARY:         return "solitary";
                case ROOM_PET_SHOP:         return "pet_shop";
                case ROOM_NO_RECALL:        return "no_recall";
                case ROOM_CONE_OF_SILENCE:  return "cone_of_silence";
                case ROOM_PLAYER_KILLER:    return "player_killer";
                case ROOM_HEALING:          return "healing";
                case ROOM_FREEZING:         return "freezing";
                case ROOM_BURNING:          return "burning";
                case ROOM_NO_MOUNT:         return "no_mount";
                case ROOM_TOXIC:            return "toxic";
                case ROOM_NO_WEATHER:       return "no_weather";
                case ROOM_NO_UNDEAD:        return "no_undead";
                case ROOM_NO_GATEWAY:       return "no_gateway";
                case ROOM_NO_DROP:          return "no_drop";

                default: return "(unknown)";
        }
}


/*
 * ASCII name for area flags, used in rstat --Owl 10/2/22
 *
*/

char* area_flag_name (unsigned long int vector)
{
        if ( vector & AREA_FLAG_SCHOOL          ) return "school";
        if ( vector & AREA_FLAG_NO_QUEST        ) return "no_quest";
        if ( vector & AREA_FLAG_HIDDEN          ) return "hidden";
        if ( vector & AREA_FLAG_SAFE            ) return "safe";
        if ( vector & AREA_FLAG_NO_TELEPORT     ) return "no_teleport";
        if ( vector & AREA_FLAG_NO_MAGIC        ) return "no_magic";
        return "none";
}

/*
* ASCII name for wear flags, used in ostat --Owl 12/2/22
*
*/
char* wear_flag_name (int vector)
{
        if ( vector & ITEM_TAKE             ) return "take";
        if ( vector & ITEM_WEAR_FINGER      ) return "finger";
        if ( vector & ITEM_WEAR_NECK        ) return "neck";
        if ( vector & ITEM_WEAR_BODY        ) return "body";
        if ( vector & ITEM_WEAR_HEAD        ) return "head";
        if ( vector & ITEM_WEAR_LEGS        ) return "legs";
        if ( vector & ITEM_WEAR_FEET        ) return "feet";
        if ( vector & ITEM_WEAR_HANDS       ) return "hands";
        if ( vector & ITEM_WEAR_ARMS        ) return "arms";
        if ( vector & ITEM_WEAR_SHIELD      ) return "shield";
        if ( vector & ITEM_WEAR_ABOUT       ) return "about";
        if ( vector & ITEM_WEAR_WAIST       ) return "waist";
        if ( vector & ITEM_WEAR_WRIST       ) return "wrist";
        if ( vector & ITEM_WIELD            ) return "wield";
        if ( vector & ITEM_HOLD             ) return "hold";
        if ( vector & ITEM_FLOAT            ) return "float";
        if ( vector & ITEM_WEAR_POUCH       ) return "pouch";
        if ( vector & ITEM_RANGED_WEAPON    ) return "ranged";
        return "none";
}

/*
* ASCII name for wear location, used in ostat --Owl 12/2/22
*
*/

char* wear_location_name (int wearloc_num)
{
        /* These values are used in #RESETS. */

        if (wearloc_num == WEAR_NONE)           return "none";
        if (wearloc_num == WEAR_LIGHT)          return "light";
        if (wearloc_num == WEAR_FINGER_L)       return "left_finger";
        if (wearloc_num == WEAR_FINGER_R)       return "right_finger";
        if (wearloc_num == WEAR_NECK_1)         return "neck_1";
        if (wearloc_num == WEAR_NECK_2)         return "neck_2";
        if (wearloc_num == WEAR_BODY)           return "on_body";
        if (wearloc_num == WEAR_HEAD)           return "head";
        if (wearloc_num == WEAR_LEGS)           return "legs";
        if (wearloc_num == WEAR_FEET)           return "feet";
        if (wearloc_num == WEAR_HANDS)          return "hands";
        if (wearloc_num == WEAR_ARMS)           return "arms";
        if (wearloc_num == WEAR_SHIELD)         return "shield";
        if (wearloc_num == WEAR_ABOUT)          return "about_body";
        if (wearloc_num == WEAR_WAIST)          return "waist";
        if (wearloc_num == WEAR_WRIST_L)        return "left_wrist";
        if (wearloc_num == WEAR_WRIST_R)        return "right_wrist";
        if (wearloc_num == WEAR_WIELD)          return "wield";
        if (wearloc_num == WEAR_HOLD)           return "hold";
        if (wearloc_num == WEAR_DUAL)           return "dual_wield";
        if (wearloc_num == WEAR_FLOAT)          return "float";
        if (wearloc_num == WEAR_POUCH)          return "pouch";
        if (wearloc_num == WEAR_RANGED_WEAPON)  return "ranged";

        return "NO WEAR LOCATION NUM";

}

/*
* ASCII name for sector flags, used in rstat --Owl 10/2/22
*
*/
char* sector_name (int sector_num)
{
        if (sector_num == SECT_INSIDE)                  return "inside";
        if (sector_num == SECT_CITY)                    return "city";
        if (sector_num == SECT_FIELD)                   return "field";
        if (sector_num == SECT_FOREST)                  return "forest";
        if (sector_num == SECT_HILLS)                   return "hills";
        if (sector_num == SECT_MOUNTAIN)                return "mountain";
        if (sector_num == SECT_WATER_SWIM)              return "water_swim";
        if (sector_num == SECT_WATER_NOSWIM)            return "water_noswim";
        if (sector_num == SECT_UNDERWATER)              return "underwater";
        if (sector_num == SECT_AIR)                     return "air";
        if (sector_num == SECT_DESERT)                  return "desert";
        if (sector_num == SECT_SWAMP)                   return "swamp";
        if (sector_num == SECT_UNDERWATER_GROUND)       return "underwater_ground";
        if (sector_num == SECT_MAX)                     return "max";

        return "NO SECTOR NUM";
}

/*
* ASCII name for character races, used in mstat --Owl 23/04/22
*
*/

char* race_name (int race_num)
{
        if (race_num == RACE_NONE)              return "none";
        if (race_num == RACE_HUMAN)             return "human";
        if (race_num == RACE_ELF)               return "elf";
        if (race_num == RACE_WILD_ELF)          return "wild elf";
        if (race_num == RACE_ORC)               return "orc";
        if (race_num == RACE_GIANT)             return "giant";
        if (race_num == RACE_SATYR)             return "satyr";
        if (race_num == RACE_OGRE )             return "ogre";
        if (race_num == RACE_GOBLIN)            return "goblin";
        if (race_num == RACE_HALF_DRAGON)       return "half dragon";
        if (race_num == RACE_HALFLING)          return "halfling";
        if (race_num == RACE_DWARF)             return "dwarf";
        if (race_num == RACE_CENTAUR)           return "centaur";
        if (race_num == RACE_DROW)              return "drow";
        if (race_num == RACE_TROLL)             return "troll";
        if (race_num == RACE_ALAGHI)            return "alaghi";
        if (race_num == RACE_HOBGOBLIN)         return "hobgoblin";
        if (race_num == RACE_YUAN_TI)           return "yuan-ti";
        if (race_num == RACE_FAE)               return "fae";
        if (race_num == RACE_SAHUAGIN)          return "sahuagin";
        if (race_num == RACE_TIEFLING)          return "tiefling";
        if (race_num == RACE_JOTUN)             return "jotun";
        if (race_num == RACE_GENASI)            return "genasi";
        if (race_num == RACE_ILLITHID)          return "illithid";
        if (race_num == RACE_GRUNG)             return "grung";

        return "NO RACE NUM";
}

/*
* ASCII name for character size, used in mstat --Owl 25/3/24
*
*/

char* race_size_name (int ch_size)
{
        if (ch_size == 0)   return "small";
        if (ch_size == 1)   return "medium";
        if (ch_size == 2)   return "large";

        return "unknown";
}

/*
 * Return ascii name of anti-class vector - brutus
 */
char *extra_class_name (unsigned long int extra_flags)
{
        if ( extra_flags & ITEM_ANTI_MAGE)          return "Mage";
        if ( extra_flags & ITEM_ANTI_CLERIC)        return "Cleric";
        if ( extra_flags & ITEM_ANTI_THIEF)         return "Thief";
        if ( extra_flags & ITEM_ANTI_WARRIOR)       return "Warrior";
        if ( extra_flags & ITEM_ANTI_PSIONIC)       return "Psionic";
        if ( extra_flags & ITEM_ANTI_BRAWLER)       return "Brawler";
        if ( extra_flags & ITEM_ANTI_SHAPE_SHIFTER) return "Shape Shifter";
        if ( extra_flags & ITEM_ANTI_RANGER)        return "Ranger";
        if ( extra_flags & ITEM_ANTI_SMITHY)        return "Smithy";
        return "none";
}

/* return text string for position --Owl 9/2/22*/

char *position_name (int position)
{
        if (position == POS_DEAD)       return "dead";
        if (position == POS_MORTAL)     return "mortally wounded";
        if (position == POS_INCAP)      return "incapacitated";
        if (position == POS_STUNNED)    return "stunned";
        if (position == POS_SLEEPING)   return "sleeping";
        if (position == POS_RESTING)    return "resting";
        if (position == POS_FIGHTING)   return "fighting";
        if (position == POS_STANDING)   return "standing";

        return "NO POSITION";
}


/* return class and subclass names  - geoff */
char *full_class_name (int class)
{
        if (class == CLASS_MAGE)            return "Mage";
        if (class == CLASS_CLERIC)          return "Cleric";
        if (class == CLASS_THIEF)           return "Thief";
        if (class == CLASS_WARRIOR)         return "Warrior";
        if (class == CLASS_PSIONICIST)      return "Psionic";
        if (class == CLASS_BRAWLER)         return "Brawler";
        if (class == CLASS_SHAPE_SHIFTER)   return "Shape Shifter";
        if (class == CLASS_RANGER)          return "Ranger";
        if (class == CLASS_SMITHY)          return "Smithy";

        return "none";
}


char *full_sub_class_name (int sub_class)
{
        if (sub_class == SUB_CLASS_NECROMANCER)         return "Necromancer";
        if (sub_class == SUB_CLASS_WARLOCK)             return "Warlock";
        if (sub_class == SUB_CLASS_TEMPLAR)             return "Templar";
        if (sub_class == SUB_CLASS_DRUID)               return "Druid";
        if (sub_class == SUB_CLASS_NINJA)               return "Ninja";
        if (sub_class == SUB_CLASS_BOUNTY)              return "Bounty Hunter";
        if (sub_class == SUB_CLASS_THUG)                return "Thug";
        if (sub_class == SUB_CLASS_KNIGHT)              return "Knight";
        if (sub_class == SUB_CLASS_INFERNALIST)         return "Infernalist";
        if (sub_class == SUB_CLASS_WITCH)               return "Witch";
        if (sub_class == SUB_CLASS_WEREWOLF)            return "Werewolf";
        if (sub_class == SUB_CLASS_VAMPIRE)             return "Vampire";
        if (sub_class == SUB_CLASS_MONK)                return "Monk";
        if (sub_class == SUB_CLASS_MARTIAL_ARTIST)      return "Martial Artist";
        if (sub_class == SUB_CLASS_BARBARIAN)           return "Barbarian";
        if (sub_class == SUB_CLASS_BARD)                return "Bard";
        if (sub_class == SUB_CLASS_ENGINEER)            return "Engineer";
        if (sub_class == SUB_CLASS_RUNESMITH)           return "Runesmith";

        return "none";
}


/* Return ascii name for character levels. */
char *extra_level_name (CHAR_DATA *ch)
{
        switch (get_trust(ch))
        {
            case L_HER: return "Hero";
            case L_BUI: return "Builder";
            case L_APP: return "Apprentice";
            case L_JUN: return "Junior";
            case L_SEN: return "Senior";
            case L_DIR: return "God's Gopher";
            case L_IMM: return "The Boss";

            default: return "nothing special";
        }
}


const char *character_form_name(CHAR_DATA *ch)
{
        if (ch->sub_class == SUB_CLASS_VAMPIRE && ch->form != FORM_BAT)
                return is_affected(ch, gsn_mist_walk) ? "mist" : "normal";
        return extra_form_name(ch->form);
}

char *extra_form_name (int form)
{
        if ( form == FORM_NORMAL          ) return "normal";
        if ( form == FORM_CHAMELEON       ) return "chameleon";
        if ( form == FORM_HAWK            ) return "hawk";
        if ( form == FORM_CAT             ) return "cat";
        if ( form == FORM_SNAKE           ) return "snake";
        if ( form == FORM_SCORPION        ) return "scorpion";
        if ( form == FORM_SPIDER          ) return "spider";
        if ( form == FORM_BEAR            ) return "bear";
        if ( form == FORM_TIGER           ) return "tiger";
        if ( form == FORM_HYDRA           ) return "hydra";
        if ( form == FORM_WOLF            ) return "wolf";
        if ( form == FORM_DIREWOLF        ) return "direwolf";
        if ( form == FORM_PHOENIX         ) return "phoenix";
        if ( form == FORM_DEMON           ) return "demon";
        if ( form == FORM_DRAGON          ) return "dragon";
        if ( form == FORM_FLY             ) return "fly";
        if ( form == FORM_GRIFFIN         ) return "griffin";
        if ( form == FORM_BAT             ) return "bat";

        return "none";
}


int extra_form_int (char *name)
{
        int form = -1;

        if (!strncmp(name, "normal", strlen(name)))     form = FORM_NORMAL;
        if (!strncmp(name, "chameleon", strlen(name)))  form = FORM_CHAMELEON;
        if (!strncmp(name, "hawk", strlen(name)))       form = FORM_HAWK;
        if (!strncmp(name, "cat", strlen(name)))        form = FORM_CAT;
        if (!strncmp(name, "snake", strlen(name)))      form = FORM_SNAKE;
        if (!strncmp(name, "scorpion", strlen(name)))   form = FORM_SCORPION;
        if (!strncmp(name, "spider", strlen(name)))     form = FORM_SPIDER;
        if (!strncmp(name, "bear", strlen(name)))       form = FORM_BEAR;
        if (!strncmp(name, "tiger", strlen(name)))      form = FORM_TIGER;
        if (!strncmp(name, "hydra", strlen(name)))      form = FORM_HYDRA;
        if (!strncmp(name, "wolf", strlen(name)))       form = FORM_WOLF;
        if (!strncmp(name, "direwolf", strlen(name)))   form = FORM_DIREWOLF;
        if (!strncmp(name, "phoenix", strlen(name)))    form = FORM_PHOENIX;
        if (!strncmp(name, "demon", strlen(name)))      form = FORM_DEMON;
        if (!strncmp(name, "dragon", strlen(name)))     form = FORM_DRAGON;
        if (!strncmp(name, "fly", strlen(name)))        form = FORM_FLY;
        if (!strncmp(name, "griffin", strlen(name)))    form = FORM_GRIFFIN;
        if (!strncmp(name, "bat", strlen(name)))        form = FORM_BAT;

        return form;
}


/*
 * Return ascii name of extra flags vector.
 */
char *extra_bit_name (unsigned long int extra_flags)
{
        switch (extra_flags)
        {
            case ITEM_GLOW:                 return "glow";
            case ITEM_HUM:                  return "hum";
            case ITEM_EGO:                  return "ego";
            case ITEM_ANTI_RANGER:          return "anti_ranger";
            case ITEM_EVIL:                 return "evil";
            case ITEM_INVIS:                return "invis";
            case ITEM_MAGIC:                return "magic";
            case ITEM_NODROP:               return "no_drop";
            case ITEM_BLESS:                return "blessed";
            case ITEM_ANTI_GOOD:            return "anti_good";
            case ITEM_ANTI_EVIL:            return "anti_evil";
            case ITEM_ANTI_NEUTRAL:         return "anti_neutral";
            case ITEM_NOREMOVE:             return "no_remove";
            case ITEM_INVENTORY:            return "inventory";
            case ITEM_POISONED:             return "poisoned";
            case ITEM_ANTI_MAGE:            return "anti_mage";
            case ITEM_ANTI_CLERIC:          return "anti_cleric";
            case ITEM_ANTI_THIEF:           return "anti_thief";
            case ITEM_ANTI_WARRIOR:         return "anti_warrior";
            case ITEM_ANTI_PSIONIC:         return "anti_psionic";
            case ITEM_VORPAL:               return "vorpal";
            case ITEM_TRAP:                 return "trapped";
            case ITEM_DONATED:              return "donated";
            case ITEM_BLADE_THIRST:         return "blade_thirst";
            case ITEM_SHARP:                return "sharp";
            case ITEM_FORGED:               return "forged";
            case ITEM_BODY_PART:            return "body_part";
            case ITEM_LANCE:                return "lance";
            case ITEM_ANTI_BRAWLER:         return "anti_brawler";
            case ITEM_ANTI_SHAPE_SHIFTER:   return "anti_shifter";
            case ITEM_BOW:                  return "bow";
            case ITEM_UNDEAD:               return "undead";
            case ITEM_BLOODLESS:            return "bloodless";
            case ITEM_SOULLESS:             return "soulless";
            case ITEM_HOLY_FOCUS:           return "holy_focus";
            case ITEM_COLD_IRON:            return "cold_iron";
            case ITEM_SILVER:               return "silver";
            case ITEM_ANTI_SMITHY:          return "anti_smithy";
            case ITEM_CURSED:               return "cursed";
            case ITEM_RUNE:                 return "rune";
            case ITEM_DONOT_RANDOMISE:      return "pure";
            case ITEM_WEAK_RANDOMISE:       return "steady";
            case ITEM_FICKLE:               return "fickle";
            case ITEM_DEPLOYED:             return "deployed";

            default: return "(unknown)";
        }
}


CHAR_DATA *get_char( CHAR_DATA *ch )
{
        if ( !ch->pcdata )
                return ch->desc->original;
        else
                return ch;
}


bool longstring( CHAR_DATA *ch, char *argument )
{
        if ( strlen( argument) > 60 )
        {
                send_to_char( "No more than 60 characters in this field.\n\r", ch );
                return TRUE;
        }
        else
                return FALSE;
}


bool authorized (CHAR_DATA *ch, int gsn)
{
        /* Thought Wizinvis mobs should have access to imm commands etc. Change if problem --Owl 06.10.23 */
        if (IS_SET(ch->act, ACT_WIZINVIS_MOB))
                return TRUE;

        if (IS_NPC(ch))
        {
                send_to_char( "You are not authorized to use this command.\n\r", ch );
                return FALSE;
        }
        else
        if (ch->pcdata->learned[gsn] < 100)
        {
                send_to_char( "You are not authorized to use this command.\n\r", ch );
                return FALSE;
        }
        else
                return TRUE;
}


bool settle_shutdown_auction(void)
{
        CHAR_DATA *seller;
        CHAR_DATA *buyer;

        if (!auction || !auction->item)
                return TRUE;

        seller = auction->seller;
        buyer = auction->buyer;
        if (!cancel_auction("the game is shutting down", TRUE, NULL))
                return FALSE;

        /* Save both parties, including linkdead characters. */
        if (seller && !seller->deleted)
                save_char_obj(seller);
        if (buyer && buyer != seller && !buyer->deleted)
                save_char_obj(buyer);

        return TRUE;
}

void end_of_game( void )
{
        DESCRIPTOR_DATA *d;
        DESCRIPTOR_DATA *d_next;

        for ( d = descriptor_list; d; d = d_next )
        {
                d_next = d->next;
                if ( d->connected == CON_PLAYING )
                {
                        if ( d->character->position == POS_FIGHTING )
                                interpret( d->character, "save" );
                        else
                                interpret( d->character, "quit" );
                }
        }

        save_fame_table();
        save_all_clan_tables();
        save_wanted_table();
        save_infamy_table();
}


int form_skill_allow(CHAR_DATA *ch, int sn)
{
        return form_skill_allow_in_form(ch, sn, ch->form);
}

int form_skill_allow_in_form(CHAR_DATA *ch, int sn, int form)
{
        int iter;

        /* Ugly vampire and werewolf skill hacks - Anonymous */
        if (ch->sub_class == SUB_CLASS_VAMPIRE)
        {
                for (iter = 0; iter < MAX_VAMPIRE_GAG; iter++)
                        if (*vampire_gag_table[iter].skill == sn)
                                return 0;
        }

        if (ch->sub_class == SUB_CLASS_WEREWOLF)
        {
                for (iter = 0; iter < MAX_VAMPIRE_GAG-4; iter++)
                        if (*vampire_gag_table[iter].skill == sn)
                                return 0;
        }

        /* if in normal form return  */
        if (form == FORM_NORMAL)
                return 1;

        if (IS_RACE_ONE(ch) == sn || IS_RACE_TWO(ch) == sn)
                return 1;

        /* for each skill in table, if current form can do then return true */
        for (iter = 0; iter < MAX_FORM_SKILL; iter++)
        {
                if (*form_skill_table[iter].skill == sn)
                {
                        if (form_skill_table[iter].form == FORM_ALL)
                                return 1;

                        if (form == form_skill_table[iter].form)
                                return 1;
                }
        }

        /* cannot do in current form */
        return 0;
}


void generate_stats (CHAR_DATA *ch)
{

        /*
         * Shade - 9.3.22
         *
         * Make it a bit friendlier to new players and reduce randomisation, ensure base stats aren't too bad.
         *
         */
        int sum = 0;

        while (sum < 66)
        {
                /* initial random number 11 -> 15 */
                ch->pcdata->perm_str = number_range(11, 15);
                ch->pcdata->perm_int = number_range(11, 15);
                ch->pcdata->perm_wis = number_range(11, 15);
                ch->pcdata->perm_dex = number_range(11, 15);
                ch->pcdata->perm_con = number_range(11, 15);
                sum = ch->pcdata->perm_str + ch->pcdata->perm_int + ch->pcdata->perm_wis + ch->pcdata->perm_dex + ch->pcdata->perm_con;
        }

        /* racial modification */
        ch->pcdata->perm_str += race_table[ch->race].str_bonus;
        ch->pcdata->perm_int += race_table[ch->race].int_bonus;
        ch->pcdata->perm_wis += race_table[ch->race].wis_bonus;
        ch->pcdata->perm_dex += race_table[ch->race].dex_bonus;
        ch->pcdata->perm_con += race_table[ch->race].con_bonus;

        /* class stats modification */
        ch->pcdata->perm_str += class_table[ch->class].class_stats[0];
        ch->pcdata->perm_int += class_table[ch->class].class_stats[1];
        ch->pcdata->perm_wis += class_table[ch->class].class_stats[2];
        ch->pcdata->perm_dex += class_table[ch->class].class_stats[3];
        ch->pcdata->perm_con += class_table[ch->class].class_stats[4];
}


/*
 * Returns value 0 - 9 based on directional text.
 */
int get_dir( char *txt )
{
        int edir;
        char c1;

        if ( !str_cmp( txt, "somewhere" ) )
                return 10;

        c1 = txt[0];

        if ( c1 == '\0' )
                return 0;

        edir = 0;

        switch ( c1 )
        {
            case 'n':
            case '0':
                edir = 0;
                break;

            case 'e':
            case '1':
                edir = 1;
                break;

            case 's':
            case '2':
                edir = 2;
                break;

            case 'w':
            case '3':
                edir = 3;
                break;

            case 'u':
            case '4':
                edir = 4;
                break;

            case 'd':
            case '5':
                edir = 5;
                break;

            case '?':
                edir = 10;
                break;
        }

        return edir;
}


int mana_cost (CHAR_DATA *ch, int sn)
{
        if (IS_NPC(ch))
                return 0;

        if (IS_RACE_ONE(ch) == sn || IS_RACE_TWO(ch) == sn)
                return skill_table[sn].min_mana; /* reduced default cost - Shade 17.3.22 */

        /*
         * Shade 17.3.22
         *
         * Defensive spells for low level casters are costly.  Reduce the cost of those and utility spells
         */

        if (skill_table[sn].target == TAR_CHAR_OFFENSIVE_SINGLE || skill_table[sn].target == TAR_CHAR_OFFENSIVE)
                return UMAX (skill_table[sn].min_mana, 60 - ch->pcdata->learned[sn]);
        else
                return UMAX (skill_table[sn].min_mana, 45 - ch->pcdata->learned[sn]);

}


int direct_cast_mana_cost(CHAR_DATA *ch, int sn)
{
        if (ch->level >= LEVEL_IMMORTAL)
                return 1;

        if (IS_NPC(ch))
                return 0;

        /* Keep the racial direct-cast discount separate from crafting costs. */
        if (ch->race == RACE_TIEFLING
            && !str_cmp(skill_table[sn].name, "abyssal hand"))
                return 25;

        return mana_cost(ch, sn);
}


int get_phys_penalty (CHAR_DATA *ch)
{
        return (30 - ((get_curr_str(ch) + get_curr_dex(ch) + (get_curr_int(ch) * 2)) / 4));
}


int get_int_penalty (CHAR_DATA *ch)
{
        return (30 - ((get_curr_wis(ch) + (get_curr_int(ch)) * 2) / 3));
}

/*
  14k42 = 14 * 1000 + 14 * 100 + 2 * 10 = 14420
  Of course, it only pays off to use that notation when you can skip many 0's.
  There is not much point in writing 66k666 instead of 66666, except maybe
  when you want to make sure that you get 66,666.
  More than 3 (in case of 'k') or 6 ('m') digits after 'k'/'m' are automatically
  disregarded. Example:
  14k1234 = 14,123
  If the number contains any other characters than digits, 'k' or 'm', the
  function returns 0. It also returns 0 if 'k' or 'm' appear more than
  once.
  the pointer to buffer stuff is not really necessary, but originally I
  modified the buffer, so I had to make a copy of it. What the hell, it
  works :) (read: it seems to work :)
*/
int advatoi( const char *s )
{
    int number = 0;
    int multiplier = 0;
    int digit;

    if (!s)
        return 0;

    /* Reject values outside the existing int result before arithmetic. */
    while (isdigit((unsigned char)*s))
    {
        digit = *s++ - '0';
        if (number > (INT_MAX - digit) / 10)
            return 0;
        number = number * 10 + digit;
    }

    switch (UPPER(*s))
    {
        case 'K': multiplier = 1000; ++s; break;
        case 'M': multiplier = 1000000; ++s; break;
        case '\0': break;
        default: return 0;
    }

    if (multiplier)
    {
        if (number > INT_MAX / multiplier)
            return 0;
        number *= multiplier;
    }

    while (isdigit((unsigned char)*s) && multiplier > 1)
    {
        multiplier /= 10;
        digit = (*s++ - '0') * multiplier;
        if (number > INT_MAX - digit)
            return 0;
        number += digit;
    }

    /* Extra suffix digits retain their documented ignored precision. */
    while (isdigit((unsigned char)*s))
        ++s;

    return *s == '\0' ? number : 0;
}


/* Magical travel and carried-curse detection follow ITEM_CURSED into bags. */
bool obj_contains_cursed_item(const OBJ_DATA *obj)
{
        const OBJ_DATA *content;

        if (!obj || obj->deleted)
                return FALSE;

        if (IS_OBJ_STAT(obj, ITEM_CURSED))
                return TRUE;

        for (content = obj->contains; content; content = content->next_content)
        {
                if (obj_contains_cursed_item(content))
                        return TRUE;
        }

        return FALSE;
}

/* Detect cursed flags and curse spells only in type-specific spell slots. */
bool obj_is_cursed(const OBJ_DATA *obj)
{
        int first_spell;
        int slot;

        if (IS_OBJ_STAT(obj, ITEM_NODROP)
        ||  IS_OBJ_STAT(obj, ITEM_NOREMOVE)
        ||  obj_contains_cursed_item(obj))
                return TRUE;

        switch (obj->item_type)
        {
        case ITEM_SCROLL:
        case ITEM_POTION:
        case ITEM_PILL:
        case ITEM_PAINT:
        case ITEM_SMOKEABLE:
                first_spell = 1;
                break;

        case ITEM_WAND:
        case ITEM_STAFF:
        case ITEM_COMBAT_PULSE:
        case ITEM_DEFENSIVE_PULSE:
                first_spell = 3;
                break;

        default:
                return FALSE;
        }

        for (slot = first_spell; slot <= 3; slot++)
        {
                if (obj->value[slot] == gsn_curse
                ||  obj->value[slot] == gsn_hex
                ||  obj->value[slot] == gsn_prayer_weaken)
                        return TRUE;
        }

        return FALSE;
}

/* EOF handler.c */

