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
#include <ctype.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"
#include "exploration.h"

/* An activation owns one decision, even when it applies several spell effects. */
static MAGIC_ACTIVATION_DATA *magic_activation;

void begin_magic_activation(MAGIC_ACTIVATION_DATA *activation, CHAR_DATA *caster)
{
        activation->previous = magic_activation;
        activation->caster = caster;
        activation->checked = FALSE;
        activation->blocked = FALSE;
        magic_activation = activation;
}

void end_magic_activation(MAGIC_ACTIVATION_DATA *activation)
{
        magic_activation = activation->previous;
}

bool antimagic_blocks_activation(CHAR_DATA *caster, unsigned long int res_types)
{
        CHAR_DATA *source, *best = NULL;
        MAGIC_ACTIVATION_DATA *activation = magic_activation;
        int chance = 0, value;
        bool blocked;

        if (!caster || caster->deleted || caster->hit <= 0 || caster->position == POS_DEAD || !caster->in_room
        || !(res_types & RES_MAGIC))
                return FALSE;

        if (activation && activation->caster == caster && activation->checked)
                return activation->blocked;

        for (source = caster->in_room->people; source; source = source->next_in_room)
        {
                value = creature_trait_value(source, CREATURE_TRAIT_ANTIMAGIC_GAZE_PERCENT);
                if (value <= 0)
                        continue;
                if (source == caster || !IS_NPC(source) || source->deleted
                || source->hit <= 0 || source->fighting != caster
                || !IS_AWAKE(source) || source->wait > 0
                || IS_SET(source->act, ACT_NO_FIGHT)
                || IS_AFFECTED(source, AFF_CHARM | AFF_HOLD | AFF_DAZED
                    | AFF_BLIND | AFF_EYE_TRAUMA | AFF_HEAD_TRAUMA
                    | AFF_NON_CORPOREAL)
                || !HAS_HEAD(source) || !HAS_EYES(source)
                || !can_see(source, caster) || is_safe(source, caster)
                || get_contact_resistance_result(source, caster, RES_MAGIC)
                    == RES_RESULT_IMMUNE)
                        continue;
                if (value > chance)
                {
                        chance = value;
                        best = source;
                }
        }

        /* Several eyes cannot turn one activation into several saving rolls. */
        blocked = best && number_percent() <= URANGE(0, chance, 100);
        if (activation && activation->caster == caster)
        {
                activation->checked = TRUE;
                activation->blocked = blocked;
        }
        if (blocked)
        {
                act("$n's central eye flashes, unravelling your magic!", best, NULL, caster, TO_VICT);
                act("Your central eye unravels $N's magic.", best, NULL, caster, TO_CHAR);
                act("$n's central eye flashes and $N's magic fizzles.", best, NULL, caster, TO_NOTVICT);
        }
        return blocked;
}

/* Keep the original function pointer: some native powers use a condition's SN. */
bool cast_native_spell(SPELL_FUN *spell, int sn, int level, CHAR_DATA *caster, void *target)
{
        if (!spell || sn < 0 || sn >= MAX_SKILL)
                return FALSE;
        if (antimagic_blocks_activation(caster, skill_table[sn].res_type))
                return FALSE;
        (*spell)(sn, level, caster, target);
        return TRUE;
}

/* Unmaking is ordinary energy damage; it never invokes Disintegrate. */
void spell_unmaking_ray(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;
        level = URANGE(1, level, MAX_LEVEL);
        dam = level + number_range(level, 2 * level);
        if (saves_resistance_effect(ch, level, victim, RES_MAGIC | RES_ENERGY))
                dam /= 2;
        damage_with_resistance_types(ch, victim, dam, sn, FALSE, RES_MAGIC | RES_ENERGY);
}

/* A cure removes this condition without releasing the victim's own prey. */
static void clear_creature_grips(CHAR_DATA *victim)
{
        AFFECT_DATA *af;
        for (af = victim->affected; af; af = af->next)
                if (!af->deleted && (af->type == gsn_mimic_glue || af->type == gsn_tentacle_grip))
                        affect_remove(victim, af);
}

/* Movement and death release only this creature's grips, not another hold. */
void release_creature_grips(CHAR_DATA *source)
{
        CHAR_DATA *victim;
        if (!source)
                return;
        clear_creature_grips(source);
        if (!source->target_id || !source->in_room)
                return;
        for (victim = source->in_room->people; victim; victim = victim->next_in_room)
                if (!victim->deleted && victim != source)
                {
                        affect_strip_source_sn(victim, gsn_mimic_glue,
                            AFFECT_SOURCE_CREATURE, source->target_id);
                        affect_strip_source_sn(victim, gsn_tentacle_grip,
                            AFFECT_SOURCE_CREATURE, source->target_id);
                }
}
#include "webgate.h"
#include "sound.h"

/*
 * Local functions.
 */
void say_spell(CHAR_DATA *ch, int sn);
bool is_safe(CHAR_DATA *ch, CHAR_DATA *victim);
bool skill_cannot_be_dispelled(int sn);
bool is_only_whitespace(const char *str);
static bool saves_spell_with_bonus(CHAR_DATA *source, int level,
                                  CHAR_DATA *victim, int bonus);
static bool spell_status_already_present(
        CHAR_DATA *ch,
        CHAR_DATA *victim,
        int sn,
        unsigned long int bit,
        bool notify);

/* Award recipient-based support only after a spell produces a benefit. */
static bool credit_group_support(CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!ch || !victim || ch->deleted || victim->deleted
        ||  IS_NPC(ch) || !ch->pcdata || ch == victim
        ||  is_noncorporeal_player(ch)
        ||  is_noncorporeal_player(victim)
        ||  !is_same_group(ch, victim))
        {
                return FALSE;
        }

        ch->pcdata->group_support_bonus += 1;
        return TRUE;
}

static bool holy_burns_prevent_healing(CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!has_holy_burns(victim))
                return FALSE;

        send_to_char("Your holy burns keep your wounds from healing.\n\r", victim);
        if (ch != victim)
                act("$N's holy burns keep $S wounds from healing.", ch, NULL, victim, TO_CHAR);
        return TRUE;
}

/* Dark restoration uses the same wound ceiling as every other HP heal. */
int restore_undead_energy(
        CHAR_DATA *ch, CHAR_DATA *victim, int amount, bool shifts_alignment)
{
        int healed;

        if (!IS_UNDEAD(victim)
        ||  !action_character_in_room(ch, ch ? ch->in_room : NULL,
                                     action_deaths(ch))
        ||  !action_character_in_room(victim, ch->in_room,
                                     action_deaths(victim))
        ||  is_noncorporeal_player(ch) || is_noncorporeal_player(victim))
                return 0;

        if (holy_burns_prevent_healing(ch, victim))
                return 0;

        healed = heal_hit_points(victim, amount);
        if (healed <= 0)
        {
                send_to_char("The dark energy cannot restore any more of your strength.\n\r",
                             victim);
                return 0;
        }

        update_pos(victim);
        credit_group_support(ch, victim);
        send_to_char("The dark energy restores some of your strength.\n\r", victim);
        if (ch != victim)
                act("Your dark magic restores some of $N's strength.",
                    ch, NULL, victim, TO_CHAR);
        if (shifts_alignment)
        {
                ch->alignment = UMAX(-1000, ch->alignment - 200);
                check_worn_alignment(ch);
        }
        return healed;
}

/* The recall discount expires with the rest of the spell's own affects. */
static void give_undead_boon(
        int sn, int level, CHAR_DATA *ch, CHAR_DATA *victim, bool hex)
{
        AFFECT_DATA af;
        int bonus = UMAX(1, level / (hex ? 6 : 8));

        if (!action_character_in_room(ch, ch ? ch->in_room : NULL,
                                     action_deaths(ch))
        ||  !action_character_in_room(victim, ch->in_room,
                                     action_deaths(victim))
        ||  is_noncorporeal_player(ch) || is_noncorporeal_player(victim))
                return;
        if (is_affected(victim, sn))
        {
                send_to_char("That magic is already affecting them.\n\r", ch);
                return;
        }

        memset(&af, 0, sizeof(af));
        af.type = sn;
        af.duration = hex ? UMAX(1, level / 6) : 6 + level;
        af.location = APPLY_HITROLL;
        af.modifier = bonus;
        affect_to_char(victim, &af);
        if (hex)
        {
                af.location = APPLY_DAMROLL;
                affect_to_char(victim, &af);
                af.location = APPLY_AC;
                af.modifier = -UMAX(1, level / 2);
                affect_to_char(victim, &af);
                af.location = APPLY_SAVING_BREATH;
                af.modifier = -bonus;
                affect_to_char(victim, &af);
        }
        af.location = APPLY_SAVING_SPELL;
        af.modifier = -bonus;
        affect_to_char(victim, &af);

        /* This ordinary affect expires with the rest of the boon. */
        af.location = APPLY_NONE;
        af.modifier = hex ? 50 : 25;
        affect_to_char(victim, &af);
        credit_group_support(ch, victim);
        send_to_char("Dark power strengthens you and eases the strain of recall.\n\r",
                     victim);
        if (ch != victim)
                act("Your dark magic strengthens $N.", ch, NULL, victim, TO_CHAR);
}

/* Holy penalties do not carry a dark curse's recall-blocking flag. */
static void afflict_undead_with_holy_magic(
        int sn, int level, CHAR_DATA *ch, CHAR_DATA *victim, bool prayer)
{
        AFFECT_DATA af;
        int penalty = prayer ? UMAX(1, level / 6) : 1;

        if (!action_character_in_room(ch, ch ? ch->in_room : NULL,
                                     action_deaths(ch))
        ||  !action_character_in_room(victim, ch->in_room,
                                     action_deaths(victim))
        ||  is_noncorporeal_player(ch) || is_noncorporeal_player(victim))
                return;
        if (ch == victim || (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
        ||  is_safe(ch, victim))
                return;
        if (is_affected(victim, sn))
                return;
        if (saves_resistance_effect(ch, level, victim, skill_table[sn].res_type))
        {
                send_to_char("The holy power fails to take hold.\n\r", ch);
                return;
        }

        memset(&af, 0, sizeof(af));
        af.type = sn;
        af.duration = UMAX(1, level / (prayer ? 6 : 8));
        af.location = APPLY_HITROLL;
        af.modifier = -penalty;
        affect_to_char(victim, &af);
        if (prayer)
        {
                af.location = APPLY_DAMROLL;
                affect_to_char(victim, &af);
                af.location = APPLY_AC;
                af.modifier = UMAX(1, level / 2);
                affect_to_char(victim, &af);
                af.location = APPLY_SAVING_BREATH;
                af.modifier = penalty;
                affect_to_char(victim, &af);
        }
        af.location = APPLY_SAVING_SPELL;
        af.modifier = penalty;
        affect_to_char(victim, &af);
        send_to_char("The holy power weighs painfully upon your undead body.\n\r",
                     victim);
        if (ch != victim)
                act("Your holy magic weakens $N.", ch, NULL, victim, TO_CHAR);
}

bool spell_benefits_undead(int sn, CHAR_DATA *victim)
{
        SPELL_FUN *spell;

        if (!IS_UNDEAD(victim) || sn < 0 || sn >= MAX_SKILL)
                return FALSE;
        spell = skill_table[sn].spell_fun;
        return spell_restores_undead(sn, victim)
            || spell == spell_curse || spell == spell_hex;
}

bool spell_afflicts_undead(int sn, CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!IS_UNDEAD(victim) || sn < 0 || sn >= MAX_SKILL)
                return FALSE;
        return skill_table[sn].spell_fun == spell_bless
            || (skill_table[sn].spell_fun == spell_prayer && victim != ch);
}


/* Automatic helpers and paid healers should never turn help into an attack. */
bool helpful_spell_harms_target(int sn, CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!victim || sn < 0 || sn >= MAX_SKILL)
                return TRUE;
        return restorative_spell_harms_undead(sn, victim)
            || spell_afflicts_undead(sn, ch, victim);
}

/* A combat caster can help itself or an ally instead of restoring its foe. */
bool try_undead_support_spell(int sn, CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int pass;

        if (!ch || !IS_NPC(ch) || !action_character_alive(ch, 0))
                return FALSE;
        for (pass = 0; pass < 2; pass++)
        {
                for (victim = pass ? ch->in_room->people : ch; victim;
                     victim = pass ? victim->next_in_room : NULL)
                {
                        if (!action_character_in_room(victim, ch->in_room,
                                                      action_deaths(victim))
                        ||  !spell_benefits_undead(sn, victim)
                        ||  is_noncorporeal_player(victim)
                        ||  victim == ch->fighting || victim->fighting == ch
                        ||  (victim != ch && !is_same_group(ch, victim)))
                                continue;
                        if (spell_restores_undead(sn, victim))
                        {
                                if ((IS_NPC(victim) && IS_SET(victim->act, ACT_NO_HEAL))
                                ||  has_holy_burns(victim)
                                ||  victim->hit >= aggravated_healing_limit(victim))
                                        continue;
                        }
                        else if (is_affected(victim, sn))
                                continue;

                        sound_spell_sfx(ch, sn, "cast");
                        cast_native_spell(skill_table[sn].spell_fun,
                            sn, URANGE(1, ch->level, MAX_LEVEL), ch, victim);
                        return TRUE;
                }
        }
        return FALSE;
}


/*
 * Lookup a skill by name.
 */
int skill_lookup(const char *name)
{
        int sn;

        for (sn = 0; sn < MAX_SKILL; sn++)
        {
                if (!skill_table[sn].name)
                        break;

                if (LOWER(name[0]) == LOWER(skill_table[sn].name[0]) && !str_prefix(name, skill_table[sn].name))
                        return sn;
        }

        return -1;
}


/*
 * Check whether applying a status spell would be redundant.
 *
 * Ordinary cast copies are identified by spell/source ownership.  NPC
 * intrinsic AFF_* flags are also treated as already providing the status.
 *
 * Form, equipment and set providers are deliberately not considered here;
 * those sources may continue to coexist with an ordinary spell affect.
 */
static bool spell_status_already_present(
        CHAR_DATA *ch,
        CHAR_DATA *victim,
        int sn,
        unsigned long int bit,
        bool notify)
{
        char buf[MAX_STRING_LENGTH];

        if (!victim || sn < 0 || !bit)
                return FALSE;

        /* Any source of flame already protects this character. */
        if (!(bit == AFF_FLAMING && active_fireshield(victim) >= 0)
        &&  !is_affected_source(
                victim,
                sn,
                AFFECT_SOURCE_NONE,
                0)
        &&  !(IS_NPC(victim)
        &&    IS_SET(victim->intrinsic_affected_by, bit)))
        {
                return FALSE;
        }

        if (!notify || !ch)
                return TRUE;

        if (victim == ch)
        {
                send_to_char(
                    "<193>You are already affected by that spell.<0>\n\r",
                    ch);
        }
        else
        {
                sprintf(
                    buf,
                    "<193>%s is already affected by that spell.<0>\n\r",
                    capitalize_initial(
                        IS_NPC(victim)
                            ? victim->short_descr
                            : victim->name));

                send_to_char(buf, ch);
        }

        return TRUE;
}

/* Keep early duplicate checks aligned with each spell's source handling. */
static bool self_cast_already_affected(CHAR_DATA *ch, int sn)
{
        SPELL_FUN *spell;

        spell = skill_table[sn].spell_fun;

        /* Prayer checks each group member so an affected caster can recast it. */
        if (spell == spell_prayer)
                return FALSE;

        if (spell == spell_fireshield)
                return active_fireshield(ch) >= 0;

        if (spell == spell_detect_hidden
        ||  spell == spell_detect_invis
        ||  spell == spell_fly
        ||  spell == spell_infravision
        ||  spell == spell_invis
        ||  spell == spell_pass_door
        ||  spell == spell_protection
        ||  spell == spell_protect_vs_evil
        ||  spell == spell_protect_vs_good
        ||  spell == spell_protect_vs_undead
        ||  spell == spell_sanctuary
        ||  spell == spell_biofeedback
        ||  spell == spell_deter
        ||  spell == spell_ectoplasmic_form
        ||  spell == spell_levitation
        ||  spell == spell_globe
        ||  spell == spell_breathe_water)
        {
                return is_affected_source(
                    ch, sn, AFFECT_SOURCE_NONE, 0);
        }

        return is_affected(ch, sn);
}

void do_attack(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];
        int value;

        if (IS_NPC(ch))
                return;

        if (ch->pcdata->learned[gsn_second_spell] < 10)
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        argument = one_argument(argument, arg);

        if (!is_number(arg))
        {
                send_to_char("Please enter either 1, 2, 3 or 4 magic attacks per round.\n\r", ch);
                return;
        }

        value = atoi(arg);
        if (value < 1 || value > 4)
        {
                send_to_char(
                    "You may set your magic attacks to 1, 2, 3 or 4 per round.\n\r", ch);
                return;
        }

        if (value == 3 && !CAN_DO(ch, gsn_third_spell))
        {
                send_to_char("You don't know how to cast 3 spells per round.\n\r", ch);
                return;
        }

        if (value == 4 && !CAN_DO(ch, gsn_fourth_spell))
        {
                send_to_char("You don't know how to cast 4 spells per round.\n\r", ch);
                return;
        }

        ch->pcdata->spell_attacks = value;
        sprintf(buf, "Spells cast per round is set at %d.\n\r", value);
        send_to_char(buf, ch);
        return;
}

/*
 * Utter mystical words for an sn.
 */
void say_spell(CHAR_DATA *ch, int sn)
{
        CHAR_DATA *rch;
        char *pName;
        char words[MAX_STRING_LENGTH];
        char incantation[sizeof(words) + sizeof("$n utters the words, ''.")];
        int iSyl;
        int length;

        struct syl_type
        {
                char *old;
                char *new;
        };

        static const struct syl_type syl_table[] =
            {
                {" ", " "},
                {"ar", "abra"},
                {"au", "kada"},
                {"bless", "fido"},
                {"blind", "nose"},
                {"bur", "mosa"},
                {"cu", "judi"},
                {"de", "oculo"},
                {"en", "unso"},
                {"light", "dies"},
                {"lo", "hi"},
                {"mor", "zak"},
                {"move", "sido"},
                {"ness", "lacri"},
                {"ning", "illa"},
                {"per", "duda"},
                {"ra", "gru"},
                {"re", "candus"},
                {"son", "sabru"},
                {"tect", "infra"},
                {"tri", "cula"},
                {"ven", "nofo"},
                {"a", "a"},
                {"b", "b"},
                {"c", "q"},
                {"d", "e"},
                {"e", "z"},
                {"f", "y"},
                {"g", "o"},
                {"h", "p"},
                {"i", "u"},
                {"j", "y"},
                {"k", "t"},
                {"l", "r"},
                {"m", "w"},
                {"n", "i"},
                {"o", "a"},
                {"p", "s"},
                {"q", "d"},
                {"r", "f"},
                {"s", "g"},
                {"t", "h"},
                {"u", "j"},
                {"v", "z"},
                {"w", "x"},
                {"x", "n"},
                {"y", "l"},
                {"z", "k"},
                {"", ""}};

        words[0] = '\0';

        for (pName = skill_table[sn].name; *pName != '\0'; pName += length)
        {
                for (iSyl = 0;
                     (length = strlen(syl_table[iSyl].old)) != 0;
                     iSyl++)
                {

                        if (!str_prefix(syl_table[iSyl].old, pName))
                        {
                                strcat(words, syl_table[iSyl].new);
                                break;
                        }
                }

                if (length == 0)
                        length = 1;
        }

        sprintf(incantation, "$n utters the words, '%s'.", words);
        sprintf(words, "$n utters the words, '%s'.", skill_table[sn].name);

        /* Wisinvis and non-talking mobs shouldn't audibly cast --Owl 6/10/23 */
        if (!IS_SET(ch->act, ACT_WIZINVIS_MOB) && CAN_SPEAK(ch))
        {
                for (rch = ch->in_room->people; rch; rch = rch->next_in_room)
                {
                        if (rch == ch)
                                continue;
                        if (can_hear(rch))
                        {
                                /* You can recognise a spell even if your current form can't cast it. */
                                bool known = !IS_NPC(rch) && rch->pcdata && rch->pcdata->learned[sn] > 0;
                                act(known ? words : incantation, ch, NULL, rch, TO_VICT);
                        }
                        else if (can_see(rch, ch))
                                act("$n appears to be casting a spell.", ch, NULL, rch, TO_VICT);
                }
        }
}

/*
 * Innate PC traits are derived from current identity, never copied into
 * the NPC runtime masks or stored as removable AFFECT_DATA.
 */
unsigned long int pc_innate_resists(CHAR_DATA *ch)
{
        if (!ch || IS_NPC(ch))
                return 0;

        switch (ch->race)
        {
        case RACE_ELF:
        case RACE_DROW:
        case RACE_WILD_ELF:
                return RES_SLEEP | RES_CHARM;

        case RACE_ILLITHID:
                return RES_PSYCHIC;

        case RACE_DUERGAR:
                return RES_PARALYSIS;

        default:
                return 0;
        }
}

unsigned long int pc_innate_vulnerabilities(CHAR_DATA *ch)
{
        unsigned long int types = 0;

        if (!ch || IS_NPC(ch))
                return 0;

        switch (ch->race)
        {
        case RACE_FAE:
                types |= RES_COLD_IRON | RES_SILVER;
                break;

        case RACE_TIEFLING:
                types |= RES_COLD_IRON;
                break;

        case RACE_TROLL:
                types |= RES_FIRE | RES_ACID;
                break;

        default:
                break;
        }

        if (ch->sub_class == SUB_CLASS_WEREWOLF
        ||  ch->sub_class == SUB_CLASS_VAMPIRE)
                types |= RES_SILVER;

        if (ch->class == CLASS_SHAPE_SHIFTER && ch->form == FORM_DEMON)
                types |= RES_SILVER;

        return types;
}

/*
 * NPCs retain their resolved live masks and immunity rules.
 * PCs use only the selected innate traits; they gain no immunity here.
 * Existing PC skills, equipment and spell defences remain separate.
 */
RESISTANCE_RESULT get_resistance_result(
    CHAR_DATA *victim,
    unsigned long int res_types)
{
        unsigned long int resists;
        unsigned long int vulnerabilities;
        bool resistant;
        bool vulnerable;

        if (!victim)
                return RES_RESULT_NORMAL;

        res_types &= RES_VALID_MASK;

        if (res_types == 0)
                return RES_RESULT_NORMAL;

        if (IS_NPC(victim))
        {
                if ((victim->immunes & res_types) != 0)
                        return RES_RESULT_IMMUNE;

                resists = victim->resists;
                vulnerabilities = victim->vulnerabilities;
        }
        else
        {
                resists = pc_innate_resists(victim);
                vulnerabilities = pc_innate_vulnerabilities(victim);
        }

        resistant = (resists & res_types) != 0;
        vulnerable = (vulnerabilities & res_types) != 0;

        if (resistant && vulnerable)
                return RES_RESULT_NORMAL;

        if (resistant)
                return RES_RESULT_RESISTANT;

        if (vulnerable)
                return RES_RESULT_VULNERABLE;

        return RES_RESULT_NORMAL;
}

/*
 * Resolve an explicitly identified physical contact.
 *
 * Phase reachability is separate from stored resistance masks.
 * Daylight may update a live spectral phase; stored masks stay unchanged.
 */
RESISTANCE_RESULT get_contact_resistance_result(
    CHAR_DATA *ch, CHAR_DATA *victim, unsigned long int res_types)
{
        return get_object_contact_resistance_result(ch, victim, res_types, NULL);
}

RESISTANCE_RESULT get_object_contact_resistance_result(
    CHAR_DATA *ch, CHAR_DATA *victim, unsigned long int res_types,
    const OBJ_DATA *source)
{
        GHOST_PHASE attacker_phase;
        GHOST_PHASE target_phase;
        RESISTANCE_RESULT result;
        unsigned long int material_vulnerability;
        bool phase_material_exception = FALSE;

        if (!ch || !victim || ch->deleted || victim->deleted)
                return RES_RESULT_IMMUNE;

        /* Resolve daylight before testing incoming or outgoing phase contact. */
        update_creature_sunlight(ch);
        update_creature_sunlight(victim);

        /* PC phase storage is not a player incorporeality mechanism. */
        attacker_phase = IS_NPC(ch) ? ch->ghost_phase : GHOST_PHASE_NONE;
        target_phase = IS_NPC(victim) ? victim->ghost_phase : GHOST_PHASE_NONE;

        if (attacker_phase < GHOST_PHASE_NONE
        ||  attacker_phase > GHOST_PHASE_SEMI_MATERIAL
        ||  target_phase < GHOST_PHASE_NONE
        ||  target_phase > GHOST_PHASE_SEMI_MATERIAL)
        {
                return RES_RESULT_IMMUNE;
        }

        /* Fully ethereal and unphased contacts cannot reach each other. */
        if ((attacker_phase == GHOST_PHASE_ETHEREAL
          && target_phase == GHOST_PHASE_NONE)
        ||  (target_phase == GHOST_PHASE_ETHEREAL
          && attacker_phase == GHOST_PHASE_NONE))
        {
                return RES_RESULT_IMMUNE;
        }

        res_types &= RES_VALID_MASK;

        material_vulnerability =
            IS_NPC(victim)
                ? victim->vulnerabilities
                    & res_types
                    & (RES_SILVER | RES_COLD_IRON)
                : 0;

        /* Untyped physical contact must not bypass a phased target's barrier. */
        if (target_phase != GHOST_PHASE_NONE
        && !(res_types & (RES_MAGIC | RES_NONMAGIC)))
        {
                res_types |= RES_NONMAGIC;
        }

        if (IS_NPC(victim)
        &&  (victim->immunes & RES_NONMAGIC)
        &&  (res_types & RES_NONMAGIC))
        {
                /*
                 * A material the creature is specifically vulnerable to can
                 * penetrate its ordinary nonmagical-weapon immunity.
                 */
                if (target_phase == GHOST_PHASE_NONE)
                {
                        /* Some corporeal creatures admit silver without taking bonus damage. */
                        if (material_vulnerability
                        || ((res_types & RES_SILVER)
                         && creature_trait_value(victim,
                                CREATURE_TRAIT_SILVER_BYPASSES_NONMAGIC) > 0))
                                res_types &= ~(unsigned long int)RES_NONMAGIC;
                }
                else if (attacker_phase != GHOST_PHASE_NONE)
                {
                        res_types &= ~(unsigned long int)RES_NONMAGIC;
                }
                else if (target_phase == GHOST_PHASE_SEMI_MATERIAL
                     && !(res_types & RES_MAGIC)
                     && ((res_types & RES_SILVER)
                      || material_vulnerability))
                {
                        res_types &= ~(unsigned long int)RES_NONMAGIC;
                        phase_material_exception = TRUE;
                }
        }

        /* A blessed weapon gets through nonmagical defences even if cursed.
         * Keep the damage kind, material and any other defences intact. */
        if ((res_types & RES_NONMAGIC) && IS_NPC(victim)
            && ((victim->immunes | victim->resists) & RES_NONMAGIC)
            && is_blessed_weapon(source))
                res_types &= ~(unsigned long int)RES_NONMAGIC;

        result = get_resistance_result(victim, res_types);

        if (!phase_material_exception || result == RES_RESULT_IMMUNE)
                return result;

        /*
         * Mundane material contact through a semi-material target still
         * carries the phase resistance. A matching vulnerability cancels it.
         */
        if (victim->vulnerabilities & res_types)
                return RES_RESULT_NORMAL;

        return RES_RESULT_RESISTANT;
}

/* Apply a previously resolved response once, without querying the target. */
int apply_resistance_result_to_damage(int dam, RESISTANCE_RESULT result)
{
        int extra;

        if (dam <= 0)
                return dam;

        switch (result)
        {
        case RES_RESULT_IMMUNE:
                return 0;

        case RES_RESULT_RESISTANT:
                return UMAX(1, dam / 2);

        case RES_RESULT_VULNERABLE:
                extra = dam / 2;
                return dam > INT_MAX - extra ? INT_MAX : dam + extra;

        case RES_RESULT_NORMAL:
        default:
                return dam;
        }
}

/* Compatibility wrapper for callers without physical-contact context. */
int apply_resistance_to_damage(CHAR_DATA *victim, int dam,
                               unsigned long int res_types)
{
        if (dam <= 0)
                return dam;

        return apply_resistance_result_to_damage(
            dam, get_resistance_result(victim, res_types));
}

/*
 * Resolve a saving throw for a status effect carrying one or more RES_* types.
 *
 * Resistance and vulnerability modify the effective casting level rather than
 * creating a second independent saving throw.
 */
bool saves_supernatural_effect(CHAR_DATA *source, int level,
                                CHAR_DATA *victim, unsigned long int res_types,
                                int effect_types)
{
        RESISTANCE_RESULT resistance = get_resistance_result(victim, res_types);
        if (res_types & RES_DRAIN)
                effect_types |= SUPERNATURAL_DRAIN;
        if (res_types & RES_CHARM)
                effect_types |= SUPERNATURAL_CONTROL;

        if ((effect_types & SUPERNATURAL_FEAR)
        && creature_trait_value(victim, CREATURE_TRAIT_FEAR_IMMUNITY) > 0)
                return TRUE;
        if (resistance == RES_RESULT_IMMUNE)
                return TRUE;
        if (creature_resists_status(victim, res_types))
                return TRUE;

        switch (resistance)
        {
        case RES_RESULT_IMMUNE:
                return TRUE;

        case RES_RESULT_RESISTANT:
                level = UMAX(
                    1,
                    level - RESISTANCE_SAVE_LEVEL_SHIFT);
                break;

        case RES_RESULT_VULNERABLE:
                level = UMIN(
                    MAX_LEVEL,
                    level + RESISTANCE_SAVE_LEVEL_SHIFT);
                break;

        case RES_RESULT_NORMAL:
        default:
                break;
        }

        return saves_spell_with_bonus(
            source, level, victim,
            supernatural_defence_bonus(victim, effect_types));
}

bool saves_resistance_effect(CHAR_DATA *source, int level,
                             CHAR_DATA *victim, unsigned long int res_types)
{
        return saves_supernatural_effect(source, level, victim, res_types, 0);
}

/*
 * Compatibility helper for existing immunity checks.
 */
bool is_immune_to(CHAR_DATA *victim, unsigned long int damtype)
{
        return get_resistance_result(victim, damtype) == RES_RESULT_IMMUNE;
}

/*
 * Check the actual opponent. Being evil and undead does not make
 * the same protection count twice.
 */
bool alignment_protection_applies(CHAR_DATA *warded,
                                   CHAR_DATA *opponent)
{
        if (!warded
        ||  !opponent
        ||  warded->deleted
        ||  opponent->deleted
        ||  warded == opponent)
        {
                return FALSE;
        }

        if ((IS_EVIL(opponent) || IS_UNDEAD(opponent))
        &&  is_affected(warded, gsn_protect_vs_evil))
        {
                return TRUE;
        }

        return IS_GOOD(opponent)
            && is_affected(warded, gsn_protect_vs_good);
}

/*
 * This only discourages fresh automatic aggression. It does not
 * stop an existing fight or interfere with a servant's orders.
 */
bool undead_protection_blocks_aggression(CHAR_DATA *mob,
                                         CHAR_DATA *victim)
{
        AFFECT_DATA *paf;
        RESISTANCE_RESULT resistance;
        int power = 0;
        int rank;

        if (!mob
        ||  !victim
        ||  mob->deleted
        ||  victim->deleted
        ||  gsn_protect_vs_undead <= 0
        ||  gsn_protect_vs_undead >= MAX_SKILL
        ||  mob == victim
        ||  !IS_NPC(mob)
        ||  !IS_UNDEAD(mob)
        ||  !mob->in_room
        ||  victim->in_room != mob->in_room)
        {
                return FALSE;
        }

        /* Fighting back and pursuing a known enemy are still allowed. */
        if (mob->fighting
        ||  victim->fighting == mob
        ||  mob->hunting == victim)
        {
                return FALSE;
        }

        if (mob->master
        ||  IS_AFFECTED(mob, AFF_CHARM)
        ||  is_same_group(mob, victim)
        ||  IS_SET(mob->act,
                   ACT_OBJECT | ACT_CLAN_GUARD
                       | ACT_UNKILLABLE | ACT_INVULNERABLE))
        {
                return FALSE;
        }

        /*
         * A ward keeps its casting strength in modifier. If several
         * sources supply it, use the strongest one rather than add them.
         */
        for (paf = victim->affected; paf; paf = paf->next)
        {
                if (paf->deleted
                ||  paf->type != gsn_protect_vs_undead
                ||  paf->location != APPLY_NONE)
                {
                        continue;
                }

                power = UMAX(power, paf->modifier);
        }

        if (power <= 0)
                return FALSE;

        rank = rank_sn(mob);

        /* This ordinary ward does not switch off major encounters. */
        if (rank >= NPC_BOSS)
                return FALSE;

        if (is_mindless(mob))
                power += UNDEAD_PROTECTION_MINDLESS_BONUS;

        if (rank == NPC_RARE)
                power -= UNDEAD_PROTECTION_RARE_PENALTY;
        else if (rank == NPC_ELITE)
                power -= UNDEAD_PROTECTION_ELITE_PENALTY;

        resistance = get_resistance_result(
            mob, RES_MAGIC | RES_HOLY);

        switch (resistance)
        {
        case RES_RESULT_IMMUNE:
                return FALSE;

        case RES_RESULT_RESISTANT:
                power -= RESISTANCE_SAVE_LEVEL_SHIFT;
                break;

        case RES_RESULT_VULNERABLE:
                power += RESISTANCE_SAVE_LEVEL_SHIFT;
                break;

        default:
                break;
        }

        return mob->level <= power;
}

/*
 * Compute a saving throw.
 * Negative applies make saving throw better.
 */
/* These are werewolf instincts, so changing form does not switch them off. */
int supernatural_defence_bonus(CHAR_DATA *victim, int effect_types)
{
        int bonus = 0;
        bool player_werewolf;
        if (!victim)
                return 0;
        player_werewolf = !IS_NPC(victim)
            && victim->sub_class == SUB_CLASS_WEREWOLF;
        /* An effect uses its strongest matching benefit, never their sum. */
        if (effect_types & SUPERNATURAL_FEAR)
                bonus = UMAX(player_werewolf ? 15 : 0, creature_trait_value(victim,
                    CREATURE_TRAIT_FEAR_SAVE_BONUS_PERCENT));
        if (effect_types & SUPERNATURAL_DRAIN)
                bonus = UMAX(bonus, UMAX(player_werewolf ? 10 : 0, creature_trait_value(victim,
                    CREATURE_TRAIT_DRAIN_SAVE_BONUS_PERCENT)));
        if (effect_types & SUPERNATURAL_CONTROL)
                bonus = UMAX(bonus, UMAX(player_werewolf ? 10 : 0, creature_trait_value(victim,
                    CREATURE_TRAIT_CONTROL_SAVE_BONUS_PERCENT)));
        return URANGE(0, bonus, 100);
}

/* Lower an existing attack threshold without adding another roll. */
int supernatural_defence_threshold(CHAR_DATA *victim, int threshold,
                                   int minimum, int effect_types)
{
        int bonus = supernatural_defence_bonus(victim, effect_types);

        if ((effect_types & SUPERNATURAL_FEAR)
        && creature_trait_value(victim, CREATURE_TRAIT_FEAR_IMMUNITY) > 0)
                return 0;

        /* Leave immunity and any already lower threshold alone. */
        if (bonus == 0 || threshold <= minimum)
                return threshold;
        return UMAX(minimum, threshold - bonus);
}

static bool saves_spell_with_bonus(CHAR_DATA *source, int level,
                                  CHAR_DATA *victim, int bonus)
{
        int wisdom = get_curr_wis(victim);
        int base = wisdom + get_curr_int(victim);
        int save;

        if (IS_NPC(victim))
        {
                int int_loss = mob_spell_stat_loss(victim, APPLY_INT);
                int wis_loss = mob_spell_stat_loss(victim, APPLY_WIS);
                int spell_penalty = mob_spell_stat_penalty(
                    UMAX(int_loss, wis_loss));
                int lamia_penalty = 2 * (13 - wisdom);

                /* The larger mental penalty wins; Lamia Touch is in base. */
                base = 2 * base - UMAX(0, spell_penalty - lamia_penalty);

                if (victim->level > 80)
                        base += 10;
                else if (victim->level > 50)
                        base += 5;
        }

        save = base + ((victim->level - level) * 4)
                    - (victim->saving_throw / 4);

        /* The recipient's protection makes resisting this source easier. */
        if (alignment_protection_applies(victim, source))
                save += ALIGNMENT_PROTECTION_SAVE_BONUS;

        /* The source's protection helps its attacks get through. */
        if (alignment_protection_applies(source, victim))
                save -= ALIGNMENT_PROTECTION_SAVE_BONUS;

        save += holy_focus_save_bonus(victim, source) + bonus
            + creature_trait_value(victim, CREATURE_TRAIT_SPELL_SAVE_BONUS_PERCENT);
        save = URANGE(5, save, 95);

        return number_percent() < save;
}

bool saves_spell(CHAR_DATA *source, int level, CHAR_DATA *victim)
{
        return saves_spell_with_bonus(source, level, victim, 0);
}
/*
 * The kludgy global is for spells who want more stuff from command line.
 */
char *target_name;

/*
 * uGlY!!
 */
int spell_attack_number;

static void chain_lightning_first_hit(int sn, int level, CHAR_DATA *ch,
                                      CHAR_DATA *victim);
static void elemental_breath_hit(int sn, int level, CHAR_DATA *ch,
                                 CHAR_DATA *victim, int divisor, bool resist);

/*
 * Only a reviewed damage callback can produce an immune contact. A spell
 * with an elemental status but no damage must still stop at immunity.
 */
static bool has_immune_elemental_packet(CHAR_DATA *victim, int sn)
{
        unsigned long int types = skill_table[sn].res_type;
        SPELL_FUN *spell = skill_table[sn].spell_fun;

        if (!victim || !IS_NPC(victim)
        ||  !(((types & RES_ELECTRICITY)
              && (creature_trait_value(victim, CREATURE_TRAIT_ELECTRICITY_HEALING_PERCENT) > 0
               || creature_trait_value(victim, CREATURE_TRAIT_ELECTRICITY_SLOW_TICKS) > 0))
          || ((types & RES_FIRE)
              && creature_trait_value(victim, CREATURE_TRAIT_FIRE_HEALING_PERCENT) > 0)
          || ((types & (RES_FIRE | RES_COLD))
              && creature_trait_value(victim, CREATURE_TRAIT_FIRE_COLD_SLOW_TICKS) > 0)))
                return FALSE;

        return spell == spell_inner_fire || spell == spell_burning_hands
            || spell == spell_fireball || spell == spell_flamestrike
            || spell == spell_lightning_bolt || spell == spell_shocking_grasp
            || spell == spell_lightning_breath || spell == spell_control_flames
            || spell == spell_hells_fire || spell == spell_runic_flames
            || spell == spell_runic_frost || spell == spell_runic_bolts
            /* An immune target already resists Chill Touch's strength drain. */
            || (spell == spell_chill_touch && !IS_UNDEAD(victim))
            || spell == spell_chain_lightning || spell == spell_fire_breath
            || spell == spell_frost_breath || spell == spell_steam_breath;
}

static void cast_immune_elemental_packet(int sn, int level, CHAR_DATA *ch,
                                        CHAR_DATA *victim)
{
        SPELL_FUN *spell = skill_table[sn].spell_fun;

        /* Keep the immune cast to its target and protect its inventory. */
        if (spell == spell_chain_lightning)
                chain_lightning_first_hit(sn, level, ch, victim);
        else if (spell == spell_fire_breath || spell == spell_steam_breath)
                elemental_breath_hit(sn, level, ch, victim,
                    spell == spell_steam_breath ? 7 : 8,
                    has_elemental_resistance(victim, gsn_resist_heat));
        else if (spell == spell_frost_breath)
                elemental_breath_hit(sn, level, ch, victim, 8,
                    has_elemental_resistance(victim, gsn_resist_cold));
        else
                (*spell)(sn, level, ch, victim);
}

/* Check before charging for a cast, and again for spells from items. */
static bool can_create_disc(CHAR_DATA *ch)
{
        if (IS_NPC(ch) || ch->sub_class != SUB_CLASS_WARLOCK
        ||  !has_pre_req(ch, gsn_floating_disc))
        {
                send_to_char("Only a Warlock trained in Mana Craft can create a floating disc.\n\r", ch);
                return FALSE;
        }

        OBJ_DATA *floating = get_eq_char(ch, WEAR_FLOAT);
        if (floating)
        {
                act("$p is already floating beside you.", ch, floating, NULL, TO_CHAR);
                return FALSE;
        }
        return TRUE;
}

static void do_cast_activation(CHAR_DATA *ch, char *argument);
/* Roll once for spoken casting, before any extra spell attacks.
 * Psionic powers and the two silent voice illusions have no recitation.
 * Item activations and innate monster powers don't call this check. */
bool mispronounced_spell(CHAR_DATA *ch, int sn)
{
        if (can_hear(ch) || !CAN_SPEAK(ch)
            || (!IS_NPC(ch) && (ch->level > LEVEL_HERO || ch->class == CLASS_PSIONICIST))
            || sn == gsn_ventriloquate || sn == gsn_create_sound
            || (sn >= 0 && sn < MAX_SKILL && skill_table[sn].res_type == RES_PSYCHIC)
            || number_percent() > 10)
                return FALSE;

        send_to_char("Unable to hear your own voice, you stumble over the words of the spell.\n\r", ch);
        return TRUE;
}

void do_cast(CHAR_DATA *ch, char *argument)
{
        MAGIC_ACTIVATION_DATA activation;
        begin_magic_activation(&activation, ch);
        do_cast_activation(ch, argument);
        end_magic_activation(&activation);
}
static void do_cast_activation(CHAR_DATA *ch, char *argument)
{
        void *vo;
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        char buf[MAX_INPUT_LENGTH];
        int mana;
        int sn;
        int drunk_random;
        bool miscast;
        bool undead_helpful = FALSE;
        bool undead_harmful = FALSE;
        ROOM_INDEX_DATA *cast_room;
        int caster_deaths = action_deaths(ch);
        int victim_deaths;

        if (!action_character_alive(ch, caster_deaths))
                return;
        cast_room = ch->in_room;

        if (IS_AFFECTED(ch, AFF_DAZED))
        {
                send_to_char("You see STARS. You are dazed.\n\r", ch);
                return;
        }

        if (IS_NPC(ch) && IS_AFFECTED(ch, AFF_CHARM))
                return;

        if (!IS_NPC(ch) && (ch->pcdata->spell_attacks < 1 || ch->pcdata->spell_attacks > 4))
                ch->pcdata->spell_attacks = 1;

        target_name = one_argument(argument, arg1);
        one_argument(target_name, arg2);

        if (arg1[0] == '\0')
        {
                send_to_char("Cast which what where?\n\r", ch);
                return;
        }

        sn = skill_lookup(arg1);

        /*
                Added below 23/09/18 to stop crashes caused by fake spellcasting
                --Owl
        */
        if (sn == -1)
        {
                send_to_char("That spell doesn't exist.\n\r", ch);
                return;
        }

        if (!IS_NPC(ch) && !CAN_DO(ch, sn))
        {
                send_to_char("You fail miserably.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("You cannot cast in your current form.\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
        {
                send_to_char("An anti-magic field prevents any casting here.\n\r", ch);
                act("$n's attempt to cast fizzles out.", ch, NULL, NULL, TO_ROOM);
                return;
        }

        if (ch->position < skill_table[sn].minimum_position)
        {
                send_to_char("You can't concentrate enough.\n\r", ch);
                return;
        }

        if (!IS_NPC(ch))
        {
                if (ch->pcdata->condition[COND_DRUNK] > 0)
                {
                        drunk_random = number_range(1, MAX_DRUNK);

                        if (drunk_random < ch->pcdata->condition[COND_DRUNK])
                        {
                                send_to_char("You slur the words to the spell.  It fizzles out.\n\r", ch);
                                act("$n slurs the words to a spell and it fizzles out.", ch, NULL, NULL, TO_ROOM);
                                return;
                        }
                }
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                if (number_percent() <= 50)
                {
                        WAIT_STATE(ch, 8);
                        send_to_char("You struggle to recall the incantation, due to your brain injury.\n\r", ch);
                        act("$n starts to cast a spell, then looks confused and stops.", ch, NULL, NULL, TO_ROOM);
                        return;
                }
        }

        if (sn == gsn_floating_disc && !can_create_disc(ch))
                return;

        /* A refused gateway costs neither the stone nor the travel mana. */
        char *travel_argument = target_name;
        if (gateway_spell(sn) && !gateway_cast(ch, sn, travel_argument, FALSE))
                return;

        /* mana calc */
        mana = direct_cast_mana_cost(ch, sn);
        if (sn == gsn_nexus && !str_cmp(arg2, "pattern") && ch->level < LEVEL_IMMORTAL)
                mana = 400;

        /*
         * Locate targets.
         */
        victim = NULL;
        obj = NULL;
        vo = NULL;

        switch (skill_table[sn].target)
        {
        default:
                bug("Do_cast: bad target for sn %d.", sn);
                return;

        case TAR_IGNORE:
                break;

        case TAR_CHAR_OFFENSIVE:
        case TAR_CHAR_OFFENSIVE_SINGLE:

                WAIT_STATE(ch, 2); /* Not too much spam thanks */

                if (arg2[0] == '\0')
                {
                        if (!(victim = ch->fighting))
                        {
                                send_to_char("Cast the spell on whom?\n\r", ch);
                                return;
                        }
                }
                else
                {
                        if (!(victim = get_char_room(ch, arg2)))
                        {
                                send_to_char("They aren't here.\n\r", ch);
                                return;
                        }
                }

                undead_helpful = spell_benefits_undead(sn, victim);
                if (undead_helpful)
                {
                        /* Use the usual player-to-player limits for helpful magic. */
                        if (!IS_NPC(victim) && !IS_NPC(ch) && victim->level > 10
                        &&  abs(ch->level - victim->level) > 10
                        &&  ch->level < LEVEL_HERO + 1)
                        {
                                send_to_char("The gods prevent you casting a spell on them.\n\r", ch);
                                return;
                        }
                        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
                        {
                                send_to_char("Not in their current form.\n\r", ch);
                                return;
                        }
                }
                else
                {
                        if (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
                        {
                                send_to_char("You can't do that on your own follower.\n\r", ch);
                                return;
                        }

                        if (ch == victim)
                        {
                                send_to_char("You think about attacking yourself, but decide against it.\n\r", ch);
                                return;
                        }

                        if (is_safe(ch, victim))
                                return;

                        if (IS_SET(ch->in_room->room_flags, ROOM_PLAYER_KILLER))
                        {
                                sprintf(buf, "$n casts %s at $N.", skill_table[sn].name);
                                arena_commentary(buf, ch, victim);
                        }
                }

                vo = (void *)victim;
                break;

        case TAR_CHAR_DEFENSIVE:
                if (arg2[0] == '\0')
                        victim = ch;
                else if (!(victim = get_char_room(ch, arg2)))
                {
                        send_to_char("They aren't here.\n\r", ch);
                        return;
                }

                undead_harmful = spell_afflicts_undead(sn, ch, victim);
                if (undead_harmful)
                {
                        if (ch == victim
                        ||  (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim))
                        {
                                send_to_char("You can't use that magic on them.\n\r", ch);
                                return;
                        }
                        if (is_safe(ch, victim))
                                return;
                        if (IS_SET(ch->in_room->room_flags, ROOM_PLAYER_KILLER))
                        {
                                sprintf(buf, "$n casts %s at $N.", skill_table[sn].name);
                                arena_commentary(buf, ch, victim);
                        }
                }
                else if (arg2[0] != '\0' && !IS_NPC(victim) && !IS_NPC(ch)
                &&  victim->level > 10 && abs(ch->level - victim->level) > 10
                &&  ch->level < LEVEL_HERO + 1)
                {
                        send_to_char("The gods prevent you casting a spell on them.\n\r", ch);
                        return;
                }

                if (arg2[0] != '\0' && IS_AFFECTED(victim, AFF_NON_CORPOREAL))
                {
                        send_to_char("Not in their current form.\n\r", ch);
                        return;
                }
                if (ch == victim && self_cast_already_affected(ch, sn))
                {
                        sprintf(buf, "<193>You are already affected by '%s'.<0>\n\r",
                                skill_table[sn].name);
                        send_to_char(buf, ch);
                        sound_spell_sfx_delay(ch, sn, "wearoff", 2);
                        return;
                }

                vo = (void *)victim;
                break;

        case TAR_CHAR_SELF:
                if (arg2[0] != '\0' && !is_name(arg2, ch->name))
                {
                        send_to_char("You cannot cast this spell on another.\n\r", ch);
                        return;
                }

                if (self_cast_already_affected(ch, sn))
                {
                        int active = skill_table[sn].spell_fun == spell_fireshield
                                   ? active_fireshield(ch) : sn;
                        sprintf(buf, "<193>You are already affected by '%s'.<0>\n\r",
                                skill_table[active].name);
                        send_to_char(buf, ch);
                        sound_spell_sfx_delay( ch, sn, "wearoff", 2 );
                        return;
                }

                vo = (void *)ch;
                break;

        case TAR_OBJ_INV:
                if (arg2[0] == '\0')
                {
                        send_to_char("What inventory item should the spell be cast upon?\n\r", ch);
                        return;
                }

                if (!(obj = get_obj_carry(ch, arg2)))
                {
                        send_to_char("You are not carrying that.\n\r", ch);
                        return;
                }

                vo = (void *)obj;
                break;

        case TAR_OBJ_ROOM:
                if (arg2[0] == '\0')
                {
                        send_to_char("What object in the room should the spell be cast upon?\n\r", ch);
                        return;
                }

                obj = get_obj_list(ch, arg2, ch->in_room->contents);
                if (!obj)
                {
                        act("I see no object '$T' in this room.", ch, NULL, arg2, TO_CHAR);
                        return;
                }

                vo = (void *)obj;
                break;
        }

        victim_deaths = action_deaths(victim);

        if (ch->mana < mana && ch->level < LEVEL_IMMORTAL)
        {
                send_to_char("You don't have enough mana.\n\r", ch);
                return;
        }

        miscast = mispronounced_spell(ch, sn);
        if (!miscast && sn != gsn_ventriloquate && sn != gsn_create_sound)
        {
                say_spell(ch, sn);
        }

        WAIT_STATE(ch, skill_table[sn].beats);

        if (miscast || (!IS_NPC(ch) && ch->level <= LEVEL_HERO
            && number_percent() > (65 + (ch->pcdata->learned[sn] / 3))
            && ch->pcdata->learned[sn] > 0))
        {
                if (!undead_helpful && (skill_table[sn].target == TAR_CHAR_OFFENSIVE
                ||  skill_table[sn].target == TAR_CHAR_OFFENSIVE_SINGLE
                ||  undead_harmful))
                        damage(ch, victim, 0, sn, FALSE);
                else if (!miscast)
                        send_to_char("You fail to correctly recite the spell!\n\r", ch);

                if (!action_character_alive(ch, caster_deaths))
                        return;
                ch->mana -= mana / 2;
        }

        /* successfully cast */
        else
        {
                int chance;

                spell_attack_number = 1;
                ch->mana -= mana;

                if (ch->level >= LEVEL_IMMORTAL && (ch->mana < 1))
                {
                        ch->mana = 1;
                }

                /*
                 * Preserve the existing pre-cast immunity behaviour for direct
                 * offensive casting, except that reactive constructs still
                 * receive one real damage packet from eligible spells.
                 */
                if (!undead_helpful
                &&  (skill_table[sn].target == TAR_CHAR_OFFENSIVE
                ||   skill_table[sn].target == TAR_CHAR_OFFENSIVE_SINGLE
                ||   undead_harmful)
                &&  get_resistance_result(victim, skill_table[sn].res_type)
                    == RES_RESULT_IMMUNE)
                {
                        if (has_immune_elemental_packet(victim, sn))
                        {
                                if (antimagic_blocks_activation(ch, skill_table[sn].res_type))
                                        return;

                                cast_immune_elemental_packet(
                                    sn, URANGE(1, ch->level, MAX_LEVEL), ch, victim);
                                if (action_character_alive(ch, caster_deaths))
                                        sound_spell_sfx(ch, sn, "cast");
                                return;
                        }

                        send_to_char(
                            "{WThey are immune to this spell's effects!{x\n\r\n\r",
                            ch);

                        /*
                         * Kick off combat even if the spell is ineffective.
                         */
                        if (victim->master != ch
                        &&  victim != ch
                        &&  IS_AWAKE(victim)
                        &&  !victim->fighting)
                        {
                                multi_hit(victim, ch, TYPE_UNDEFINED);
                        }

                        return;
                }


                if ( sn == gsn_summon_demon
                &&   ch->class == CLASS_SHAPE_SHIFTER
                &&   ch->form != FORM_DEMON )
                {
                        send_to_char("What do you think you are, a demon?\n\r", ch);
                        return;
                }

                if (antimagic_blocks_activation(ch, skill_table[sn].res_type))
                        return;
                if (gateway_spell(sn))
                {
                        if (!action_character_in_room(ch, cast_room, caster_deaths)
                        || !gateway_cast(ch, sn, travel_argument, TRUE))
                        {
                                ch->mana += mana;
                                return;
                        }
                }
                else
                        (*skill_table[sn].spell_fun)(sn, URANGE(1, ch->level, MAX_LEVEL), ch, vo);
                if (!action_character_alive(ch, caster_deaths))
                        return;
                sound_spell_sfx( ch, sn, "cast" );

                if (!undead_helpful && !undead_harmful
                &&  skill_table[sn].target == TAR_CHAR_OFFENSIVE)
                {
                        if (!action_character_in_room(ch, cast_room, caster_deaths)
                        ||  !action_character_in_room(victim, cast_room, victim_deaths)
                        ||  ch->position < POS_FIGHTING)
                                return;

                        /* check for AFF_BONUS_ATTACK */

                        if (!IS_NPC(ch) && IS_AFFECTED(ch, AFF_BONUS_ATTACK))
                        {
                                /* No mana cost, should always succeed */

                                spell_attack_number = 2;

                                /* sound_spell_sfx( ch, sn, "cast" ); */
                                (*skill_table[sn].spell_fun)(sn, URANGE(1, ch->level, MAX_LEVEL), ch, vo);

                                if (ch->fighting != victim
                                ||  !action_character_in_room(ch, cast_room, caster_deaths)
                                ||  !action_character_in_room(victim, cast_room, victim_deaths)
                                ||  ch->position < POS_FIGHTING)
                                        return;
                        }

                        /* 2nd spell */

                        if (IS_NPC(ch) || ch->pcdata->spell_attacks < 2)
                                return;

                        if (ch->mana < mana && ch->level < LEVEL_IMMORTAL)
                        {
                                send_to_char("You don't have enough mana for a second cast.\n\r", ch);
                                return;
                        }

                        chance = 50 + (ch->pcdata->learned[gsn_second_spell] / 2);

                        if (IS_AFFECTED(ch, AFF_SLOW))
                                chance /= 2;

                        if ((number_percent() > (94 + ((ch->class == CLASS_CLERIC
                                                            ? get_curr_wis(ch)
                                                            : get_curr_int(ch)) -
                                                       25))) ||
                            (number_percent() > chance))
                                return;

                        ch->mana -= mana;

                        if (ch->level >= LEVEL_IMMORTAL && (ch->mana < 1))
                        {
                                ch->mana = 1;
                        }

                        spell_attack_number = 2;

                        /* sound_spell_sfx( ch, sn, "cast" ); */
                        (*skill_table[sn].spell_fun)(sn, URANGE(1, ch->level, MAX_LEVEL), ch, vo);

                        if (ch->fighting != victim
                        ||  !action_character_in_room(ch, cast_room, caster_deaths)
                        ||  !action_character_in_room(victim, cast_room, victim_deaths)
                        ||  ch->position < POS_FIGHTING)
                                return;

                        /* 3rd spell  - must have succeeded in second spell to have a
                         * chance at a third spell - geoff */

                        if (ch->pcdata->spell_attacks < 3)
                                return;

                        if (ch->mana < mana && ch->level < LEVEL_IMMORTAL)
                        {
                                send_to_char("You don't have enough mana for a third cast.\n\r", ch);
                                return;
                        }

                        chance = 40 + (ch->pcdata->learned[gsn_third_spell] / 2);

                        if (IS_AFFECTED(ch, AFF_SLOW))
                                chance /= 2;

                        if ((number_percent() > (94 + ((ch->class == CLASS_CLERIC
                                                            ? get_curr_wis(ch)
                                                            : get_curr_int(ch)) -
                                                       25))) ||
                            (number_percent() > chance))
                                return;

                        ch->mana -= mana;

                        if (ch->level >= LEVEL_IMMORTAL && (ch->mana < 1))
                        {
                                ch->mana = 1;
                        }

                        spell_attack_number = 3;

                        /* sound_spell_sfx( ch, sn, "cast" ); */
                        (*skill_table[sn].spell_fun)(sn, URANGE(1, ch->level, MAX_LEVEL), ch, vo);

                        if (ch->fighting != victim
                        ||  !action_character_in_room(ch, cast_room, caster_deaths)
                        ||  !action_character_in_room(victim, cast_room, victim_deaths)
                        ||  ch->position < POS_FIGHTING)
                                return;

                        /* 4th spell  - must have succeeded in third spell to have a
                         * chance at a fourth spell  */

                        if (ch->pcdata->spell_attacks < 4)
                                return;

                        if (ch->mana < mana && ch->level < LEVEL_IMMORTAL)
                        {
                                send_to_char("You don't have enough mana for a fourth cast.\n\r", ch);
                                return;
                        }

                        chance = 30 + (ch->pcdata->learned[gsn_fourth_spell] / 2);

                        if (IS_AFFECTED(ch, AFF_SLOW))
                                chance /= 2;

                        if ((number_percent() > (94 + ((ch->class == CLASS_CLERIC
                                                            ? get_curr_wis(ch)
                                                            : get_curr_int(ch)) -
                                                       25))) ||
                            (number_percent() > chance))
                                return;

                        ch->mana -= mana;

                        if (ch->level >= LEVEL_IMMORTAL && (ch->mana < 1))
                        {
                                ch->mana = 1;
                        }

                        spell_attack_number = 4;

                        /* sound_spell_sfx( ch, sn, "cast" ); */
                        (*skill_table[sn].spell_fun)(sn, URANGE(1, ch->level, MAX_LEVEL), ch, vo);

                        if (ch->fighting != victim
                        ||  !action_character_in_room(ch, cast_room, caster_deaths)
                        ||  !action_character_in_room(victim, cast_room, victim_deaths))
                                return;
                }
        } /* End successful cast */

        if (!undead_helpful
        &&  (skill_table[sn].target == TAR_CHAR_OFFENSIVE || sn == gsn_deafness || undead_harmful)
        &&  action_character_in_room(ch, cast_room, caster_deaths)
        &&  action_character_in_room(victim, cast_room, victim_deaths)
        &&  victim->master != ch && victim != ch && IS_AWAKE(victim) && !victim->fighting)
        {
                multi_hit(victim, ch, TYPE_UNDEFINED);
        }
}

/*
 * Cast spells at targets using a magical object.
 */
void obj_cast_spell(int sn, int level, CHAR_DATA *ch, CHAR_DATA *victim, OBJ_DATA *obj)
{
        void *vo;
        bool undead_helpful = FALSE;
        bool undead_harmful = FALSE;
        CHAR_DATA *effect_target = NULL;
        ROOM_INDEX_DATA *cast_room;
        int caster_deaths = action_deaths(ch);
        int victim_deaths;

        if (!action_character_alive(ch, caster_deaths))
                return;
        cast_room = ch->in_room;

        if (sn <= 0)
                return;

        if (gateway_spell(sn))
        {
                send_to_char("You must weave this magic yourself.\n\r", ch);
                return;
        }

        if (sn >= MAX_SKILL || skill_table[sn].spell_fun == 0)
        {
                bug("Obj_cast_spell: bad sn %d.", sn);
                return;
        }

        switch (skill_table[sn].target)
        {
        default:
                bug("Obj_cast_spell: bad target for sn %d.", sn);
                return;

        case TAR_IGNORE:
                vo = NULL;
                break;

        case TAR_CHAR_OFFENSIVE:
        case TAR_CHAR_OFFENSIVE_SINGLE:
                if (!victim)
                        victim = ch->fighting;

                undead_helpful = spell_benefits_undead(sn, victim);
                if (undead_helpful)
                {
                        if (!IS_NPC(ch) && !IS_NPC(victim) && victim->level > 10
                        &&  abs(ch->level - victim->level) > 10
                        &&  ch->level < LEVEL_HERO + 1)
                        {
                                send_to_char("The gods prevent your magic from affecting them.\n\r", ch);
                                return;
                        }
                }
                else
                {
                        if (!victim || (!IS_NPC(victim) && !IS_NPC(ch) && ch != victim))
                        {
                                send_to_char("You can't do that.\n\r", ch);
                                return;
                        }
                        if (victim != ch && is_safe(ch, victim))
                                return;
                }
                vo = (void *)victim;
                break;

        case TAR_CHAR_DEFENSIVE:
                if (!victim)
                        victim = ch;
                undead_harmful = spell_afflicts_undead(sn, ch, victim);
                if (undead_harmful)
                {
                        if (victim == ch
                        ||  (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
                        ||  (!IS_NPC(ch) && !IS_NPC(victim)))
                        {
                                send_to_char("You can't do that.\n\r", ch);
                                return;
                        }
                        if (is_safe(ch, victim))
                                return;
                }
                else
                {
                        /* Healing items must not bypass the ban on player attacks. */
                        if (victim != ch && !IS_NPC(ch) && !IS_NPC(victim)
                        &&  restorative_spell_harms_undead(sn, victim))
                        {
                                send_to_char("You can't do that.\n\r", ch);
                                return;
                        }
                        if (!IS_NPC(ch) && !IS_NPC(victim) && victim->level > 10
                        &&  abs(ch->level - victim->level) > 10
                        &&  ch->level < LEVEL_HERO + 1)
                        {
                                send_to_char("The gods prevent your magic from affecting them.\n\r", ch);
                                return;
                        }
                }
                vo = (void *)victim;
                break;

        case TAR_CHAR_SELF:
                vo = (void *)ch;
                break;

        case TAR_OBJ_INV:
                if (!obj)
                {
                        send_to_char("You can't do that.\n\r", ch);
                        return;
                }
                vo = (void *)obj;
                break;
        }

        switch (skill_table[sn].target)
        {
        case TAR_CHAR_OFFENSIVE:
        case TAR_CHAR_OFFENSIVE_SINGLE:
        case TAR_CHAR_DEFENSIVE:
                effect_target = victim;
                break;
        case TAR_CHAR_SELF:
                effect_target = ch;
                break;
        default:
                break;
        }
        victim_deaths = action_deaths(effect_target);
        if (effect_target && !action_character_alive(effect_target, victim_deaths))
                return;

        target_name = "";
        if (antimagic_blocks_activation(ch, skill_table[sn].res_type))
                return;
        (*skill_table[sn].spell_fun)(sn, level, ch, vo);
        if (!action_character_alive(ch, caster_deaths))
                return;
        sound_spell_sfx_delay( ch, sn, "cast", 15 );

        if (!undead_helpful
        &&  (skill_table[sn].target == TAR_CHAR_OFFENSIVE || sn == gsn_deafness || undead_harmful)
        &&  action_character_in_room(ch, cast_room, caster_deaths)
        &&  action_character_in_room(victim, cast_room, victim_deaths)
        &&  victim->master != ch && ch != victim && IS_AWAKE(victim))
        {
                CHAR_DATA *vch;

                for (vch = ch->in_room->people; vch; vch = vch->next_in_room)
                {
                        if (vch->deleted)
                                continue;

                        if (victim == vch && !victim->fighting)
                        {
                                multi_hit(victim, ch, TYPE_UNDEFINED);
                                break;
                        }
                }
        }

        return;
}

/*
 * Spell functions.
 */

void spell_acid_blast(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 8);

        if (has_elemental_resistance(victim, gsn_resist_acid) || saves_spell(ch, level, victim))
                dam /= 2;

        if (spell_attack_number == 1)
        {
                if (!IS_NPC(ch))
                {
                        act("Hot acid streams from your fingertips towards $N!", ch, NULL, victim, TO_CHAR);
                        act("Hot acid streams from $n's fingertips towards $N!", ch, NULL, victim, TO_NOTVICT);
                }
                else
                {
                        act("Hot acid streams from you towards $N!", ch, NULL, victim, TO_CHAR);
                        act("Hot acid streams from $n towards $N!", ch, NULL, victim, TO_NOTVICT);
                }
        }

        if (sn == gsn_breathe)
                damage_with_resistance_types(
                    ch, victim, dam, sn, FALSE,
                    skill_table[sn].res_type | RES_ACID);
        else
                damage(ch, victim, dam, sn, FALSE);
}

void spell_inner_fire(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        /* dam is 3-8 per level */

        dam = dice(level, 6);
        dam += 2 * level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        if (spell_attack_number == 1 && (ch != victim))
        {
                if (IS_INORGANIC(victim))
                {
                        act("$N begins to smoulder!", ch, NULL, victim, TO_CHAR);
                        act("$N begins to smoulder!", ch, NULL, victim, TO_ROOM);
                }
                else
                {
                        act("$N's flesh begins to smoulder!", ch, NULL, victim, TO_CHAR);
                        act("$N's flesh begins to smoulder!", ch, NULL, victim, TO_ROOM);
                }
        }

        damage(ch, victim, dam, sn, FALSE);
}

void spell_synaptic_blast(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        if (reject_mindless_target(ch, victim))
                return;

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("Your brain isn't working well enough to use this spell.\n\r", ch);
                return;
        }

        /* dam is 5-12 per level */

        dam = dice(level, 8);
        dam += 4 * level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        if (spell_attack_number == 1)
        {
                if (ch == victim)
                {
                        send_to_char("You clutch your head in agony!\n\r", ch);
                }
                else
                {
                        act("$N clutches $S head in agony!", ch, NULL, victim, TO_CHAR);
                }
                act("$N clutches $S head in agony!", ch, NULL, victim, TO_NOTVICT);
        }

        damage(ch, victim, dam, sn, FALSE);
        return;
}

void spell_prismatic_spray(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 8);
        dam += 3 * level;

        if (saves_spell(ch, level, victim))
                dam /= 1.5;

        if (spell_attack_number == 1)
        {
                act("A spray of multi-coloured light shoots from $n's hand!", ch, NULL, NULL, TO_ROOM);
                act("You send forth a stream of <11>elemental<0> death!", ch, NULL, NULL, TO_CHAR);
        }

        damage(ch, victim, dam, sn, FALSE);
}

void spell_holy_word(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4);
        dam += level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        if (IS_EVIL(ch))
                dam /= 2;

        /* Evil and undead share one bonus, even when both apply. */
        if (IS_EVIL(victim) || IS_UNDEAD(victim))
                dam *= 2;

        if (spell_attack_number == 1 && (ch != victim))
        {
                act("You call upon the power of $D to smite $N!", ch, NULL, victim, TO_CHAR);
                act("$c calls upon the power of their god to smite $N!", ch, NULL, victim, TO_NOTVICT);
        }

        damage(ch, victim, dam, sn, FALSE);
}

void spell_unholy_word(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        if (IS_UNDEAD(victim))
        {
                level = URANGE(1, level, MAX_LEVEL);
                dam = 2 * level;
                if (IS_GOOD(ch))
                        dam /= 2;
                restore_undead_energy(ch, victim, dam, FALSE);
                return;
        }

        dam = dice(level, 4);
        dam += level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        if (IS_GOOD(ch))
                dam /= 2;

        if (IS_GOOD(victim))
                dam *= 2;

        if (spell_attack_number == 1 && (ch != victim))
        {
                act("You call upon the power of $D to smite $N!", ch, NULL, victim, TO_CHAR);
                act("$c calls upon the power of their god to smite $N!", ch, NULL, victim, TO_NOTVICT);
        }

        damage(ch, victim, dam, sn, FALSE);
        return;
}

void spell_armor(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = UMAX(24, level);
        af.location = APPLY_AC;
        af.modifier = -20;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        if (ch != victim)
        {
                send_to_char("They are now protected.\n\r", ch);
                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  is_same_group(ch, victim))
                {
                        ch->pcdata->group_support_bonus += 1;
                }
        }

        send_to_char("You feel someone protecting you.\n\r", victim);
}

void spell_astral_vortex(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim;
        CHAR_DATA *mount = NULL;
        CHAR_DATA *rch;
        ROOM_INDEX_DATA *location;
        OBJ_DATA *pobj;
        OBJ_DATA *pobj_next;

        if (!ch || ch->deleted || !ch->in_room)
                return;

        for (pobj = ch->carrying; pobj; pobj = pobj_next)
        {
                pobj_next = pobj->next_content;

                if (pobj->deleted)
                        continue;

                if (obj_contains_cursed_item(pobj))
                {
                        send_to_char("You are carrying a cursed item that prevents magical travel.\n\r", ch);
                        return;
                }
        }

        victim = get_char_world(ch, target_name);
        if (!victim || victim->deleted || !victim->in_room)
        {
                send_to_char("You failed.\n\r", ch);
                return;
        }

        location = victim->in_room;

        if ((!IS_NPC(ch) && ch->fighting)
        ||  ch->rider
        ||  IS_SET(location->room_flags, ROOM_PRIVATE)
        ||  IS_SET(location->room_flags, ROOM_SOLITARY)
        ||  IS_SET(location->room_flags, ROOM_NO_RECALL)
        ||  IS_SET(ch->in_room->room_flags, ROOM_NO_RECALL)
        ||  IS_SET(location->room_flags, ROOM_SAFE)
        ||  IS_SET(location->area->area_flags, AREA_FLAG_SAFE)
        ||  victim->level >= level + 3
        ||  victim == ch)
        {
                send_to_char("You failed.\n\r", ch);
                return;
        }

        /* Cast as the rider, and make sure the mount is really here. */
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
                        return;
                }
        }

        if (mount && IS_SET(location->room_flags, ROOM_NO_MOUNT))
        {
                send_to_char("Your mount cannot enter that room.\n\r", ch);
                return;
        }

        /* Check whoever is travelling, not the person at the destination. */
        if (!room_allows_travel(ch, location))
        {
                send_to_char("That room will not let you through.\n\r", ch);
                return;
        }

        act("$n creates a magical vortex and is suddenly sucked through it.",
            ch, NULL, victim, TO_ROOM);
        act("You focus your energies on $N, a magical vortex appears into which you step.",
            ch, NULL, victim, TO_CHAR);

        if (mount)
                act_move("$n disappears into the vortex.", mount, NULL, NULL, TO_ROOM);

        stop_fighting(ch, TRUE);
        if (mount)
                stop_fighting(mount, TRUE);

        GMCPSetArrival(ch->desc,
                       ch->in_room->vnum,
                       location->vnum,
                       -1,
                       "astral_vortex");

        exploration_move(ch, location, TRIP_TELEPORT, -1);

        if (mount)
        {
                char_from_room(mount);
                char_to_room(mount, location);
                act_move("$n emerges from the vortex.", mount, NULL, NULL, TO_ROOM);
        }

        act("A vortex appears overhead and $n is thrown from it.",
            ch, NULL, victim, TO_ROOM);
        do_look(ch, "auto");
        return;
}

void spell_bless(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_UNDEAD(victim))
        {
                afflict_undead_with_holy_magic(
                    sn, URANGE(1, level, MAX_LEVEL), ch, victim, FALSE);
                return;
        }

        if (victim->position == POS_FIGHTING || is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = 6 + level;
        af.location = APPLY_HITROLL;
        af.modifier = level / 8;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        af.location = APPLY_SAVING_SPELL;
        af.modifier = 0 - level / 8;
        affect_to_char(victim, &af);

        if (ch != victim)
        {
                send_to_char("They are surrounded by righteousness.\n\r", ch);
                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  is_same_group(ch, victim))
                {
                        ch->pcdata->group_support_bonus += 1;
                }
        }

        send_to_char("<229>You feel righteous.<0>\n\r", victim);

        return;
}

/* Hearing is independent of speech, visible ears and channel preferences. */
bool can_hear(const CHAR_DATA *ch)
{
        return ch && !IS_AFFECTED(ch, AFF_DEAF);
}

/* A concussive blast wears off in rounds. The spell lasts for ticks. */
bool deafness_is_brief(const AFFECT_DATA *af)
{
        return af && !af->deleted && af->type == gsn_deafness
            && af->source_type == AFFECT_SOURCE_CREATURE
            && af->duration >= 0 && af->bitvector == AFF_DEAF;
}

static bool curable_deafness(const AFFECT_DATA *af)
{
        return deafness_is_brief(af)
            || (!af->deleted && af->type == gsn_deafness
                && af->duration >= 0 && af->source_type == AFFECT_SOURCE_NONE
                && af->bitvector == AFF_DEAF);
}

bool hearing_can_be_restored(CHAR_DATA *ch)
{
        AFFECT_DATA *af;

        if (!ch || can_hear(ch) || (IS_NPC(ch) && IS_SET(ch->intrinsic_affected_by, AFF_DEAF)))
                return FALSE;
        bool found = FALSE;
        for (af = ch->affected; af; af = af->next)
        {
                if (af->deleted || !(affect_effective_bits(ch, af) & AFF_DEAF))
                        continue;
                if (!curable_deafness(af))
                        return FALSE;
                found = TRUE;
        }
        return found;
}

static void restore_hearing(CHAR_DATA *ch)
{
        AFFECT_DATA *af, *next;

        for (af = ch->affected; af; af = next)
        {
                next = af->next;
                if (curable_deafness(af))
                        affect_remove(ch, af);
        }
        if (can_hear(ch))
                send_to_char("The sounds of the world return to you.\n\r", ch);
}

static bool susceptible_to_deafness(CHAR_DATA *victim)
{
        return can_hear(victim) && !victim->deleted
            && !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT));
}

static void lose_hearing(CHAR_DATA *victim, int duration, int source)
{
        AFFECT_DATA af = {0};

        af.type = gsn_deafness;
        af.duration = duration;
        af.location = APPLY_NONE;
        af.bitvector = AFF_DEAF;
        affect_to_char_source(victim, &af, source, 0);
        send_to_char("A high ringing fills your ears and drowns out the world.\n\r", victim);
}

void deafen_briefly(CHAR_DATA *victim)
{
        int rounds = 2;

        if (!susceptible_to_deafness(victim))
                return;
        switch (get_resistance_result(victim, RES_SONIC))
        {
        case RES_RESULT_IMMUNE:     return;
        case RES_RESULT_RESISTANT:  rounds = 1; break;
        case RES_RESULT_VULNERABLE: rounds = 3; break;
        default: break;
        }
        lose_hearing(victim, rounds, AFFECT_SOURCE_CREATURE);
}

/* A blocked impact or a fresh life after death must never leave ringing ears. */
void concussive_damage(CHAR_DATA *ch, CHAR_DATA *victim, int dam, int sn, int chance)
{
        int before = victim->hit;
        int deaths = action_deaths(victim);
        ROOM_INDEX_DATA *room = victim->in_room;

        damage(ch, victim, dam, sn, FALSE);
        if (chance > 0 && action_character_in_room(victim, room, deaths)
            && victim->hit < before && number_percent() <= chance)
                deafen_briefly(victim);
}

void spell_deafness(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = vo;

        if (!susceptible_to_deafness(victim))
        {
                send_to_char("Your target has no hearing to dull.\n\r", ch);
                return;
        }
        if (saves_resistance_effect(ch, level, victim, skill_table[sn].res_type))
        {
                send_to_char("The ringing in your ears quickly subsides.\n\r", victim);
                if (ch != victim)
                        act("$N resists your spell.", ch, NULL, victim, TO_CHAR);
                return;
        }
        lose_hearing(victim, URANGE(1, 1 + level / 40, 3), AFFECT_SOURCE_NONE);
        if (ch != victim)
                act("Your deafening pulse leaves $N reeling in silence.", ch, NULL, victim, TO_CHAR);
}

void spell_cure_deafness(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = vo;

        if (!hearing_can_be_restored(victim))
        {
                if (victim == ch && can_hear(victim))
                        return;
                send_to_char(can_hear(victim) ? "There is no deafness to cure.\n\r"
                    : "This spell can't restore that hearing.\n\r", ch);
                return;
        }
        restore_hearing(victim);
        if (ch != victim && can_hear(victim))
        {
                act("You restore $N's hearing.", ch, NULL, victim, TO_CHAR);
                credit_group_support(ch, victim);
        }
}

void spell_blindness(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_NPC(victim) && !HAS_EYES(victim))
        {
                act("You can't blind $N, $E doesn't have any eyes!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_AFFECTED(victim, AFF_BLIND))
        {
                send_to_char("They are already blinded.\n\r", ch);
                return;
        }

        if (saves_spell(ch, level, victim))
        {
                if (ch != victim)
                {
                        send_to_char("They resist your spell!\n\r", ch);
                }
                else
                {
                        send_to_char("You resist a blindness spell!\n\r", ch);
                }
                /* Shade 12.2.22 */
                /* Make a save initiate combat and do a minor amount of damage */
                damage(ch, victim, number_range(1, ch->level / 2), gsn_blindness, FALSE);
                return;
        }

        af.type = sn;
        af.duration = 2 + (level / 10);
        af.location = APPLY_HITROLL;
        af.modifier = -4;
        af.bitvector = AFF_BLIND;
        affect_to_char(victim, &af);

        send_to_char("You are blinded!\n\r", victim);
        act("{W$C is blinded!{x", ch, NULL, victim, TO_NOTVICT);
        damage(ch, victim, number_range(1, ch->level / 2) + 10, gsn_blindness, FALSE);

        check_group_bonus(ch, victim);

        return;
}

void spell_burning_hands(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = number_range(10, 20) + dice(UMIN(level, 30), 3);

        if (has_elemental_resistance(victim, gsn_resist_heat) || saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_call_lightning(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        ROOM_INDEX_DATA *room;
        int deaths = action_deaths(ch);
        int dam;

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;

        if (!IS_OUTSIDE(ch) || ch->in_room->sector_type == SECT_UNDERWATER || ch->in_room->sector_type == SECT_UNDERWATER_GROUND)
        {
                send_to_char("You can't be indoors or underwater.\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_NO_WEATHER) || weather_info.sky < SKY_RAINING)
        {
                send_to_char("You need bad weather.\n\r", ch);
                return;
        }

        send_to_char("God's {Ylightning{x strikes your foes!\n\r", ch);
        act("$n calls God's lightning to strike $s foes!", ch, NULL, NULL, TO_ROOM);

        for (vch = char_list; vch; vch = vch->next)
        {
                if (!action_character_in_room(ch, room, deaths))
                        break;
                if (vch->deleted || !vch->in_room)
                        continue;

                if (!mob_interacts_players(vch))
                        continue;

                if (vch->in_room == room && vch != ch && (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch)))
                {
                        dam = dice(level, 8);

                        bool saved = has_elemental_resistance(vch, gsn_resist_lightning)
                            || saves_spell(ch, level, vch);
                        concussive_damage(ch, vch, saved ? dam / 2 : dam, sn, saved ? 0 : 10);
                        continue;
                }

                if (vch->in_room->area == room->area && (vch->in_room->sector_type != SECT_UNDERWATER) && (vch->in_room->sector_type != SECT_UNDERWATER_GROUND) && IS_OUTSIDE(vch) && IS_AWAKE(vch) && !IS_SET(vch->in_room->room_flags, ROOM_NO_WEATHER))
                        send_to_char("{YLightning{x flashes in the sky.\n\r", vch);
        }
}

void spell_cause_light(int sn, int level, CHAR_DATA *ch, void *vo)
{
        damage(ch, (CHAR_DATA *)vo, dice(1, 8) + level / 3, sn, FALSE);
}

void spell_cause_critical(int sn, int level, CHAR_DATA *ch, void *vo)
{
        damage(ch, (CHAR_DATA *)vo, dice(3, 8) + level - 6, sn, FALSE);
}

void spell_cause_serious(int sn, int level, CHAR_DATA *ch, void *vo)
{
        damage(ch, (CHAR_DATA *)vo, dice(2, 8) + level / 2, sn, FALSE);
}

static void chain_lightning_first_hit(int sn, int level, CHAR_DATA *ch,
                                      CHAR_DATA *victim)
{
        int dam;

        act("A lightning bolt leaps from $n's hand and arcs to $N.",
            ch, NULL, victim, TO_ROOM);
        act("A lightning bolt leaps from your hand and arcs to $N.",
            ch, NULL, victim, TO_CHAR);
        act("A lightning bolt leaps from $n's hand and hits you!",
            ch, NULL, victim, TO_VICT);

        dam = dice(level, 6);

        if (has_elemental_resistance(victim, gsn_resist_lightning) || saves_spell(ch, level, victim))
                dam /= 3;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_chain_lightning(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        CHAR_DATA *tmp_vict, *last_vict, *next_vict;
        bool found;
        int dam;

        chain_lightning_first_hit(sn, level, ch, victim);

        if (!victim->in_room || victim->in_room != ch->in_room)
                return;

        last_vict = victim;
        level -= 4;

        while (level > 0)
        {
                found = FALSE;

                for (tmp_vict = ch->in_room->people;
                     tmp_vict && level > 0;
                     tmp_vict = next_vict)
                {
                        next_vict = tmp_vict->next_in_room;

                        if (!is_safe(ch, tmp_vict) && tmp_vict != last_vict)
                        {
                                found = TRUE;
                                last_vict = tmp_vict;
                                act("The bolt arcs to $n!", tmp_vict, NULL, NULL, TO_ROOM);
                                act("The bolt hits you!", tmp_vict, NULL, NULL, TO_CHAR);
                                dam = dice(level, 6);

                                if (has_elemental_resistance(tmp_vict, gsn_resist_lightning) || saves_spell(ch, level, tmp_vict))
                                        dam /= 3;

                                damage(ch, tmp_vict, dam, sn, FALSE);
                                level -= 4;

                                if (!tmp_vict->in_room || tmp_vict->in_room != ch->in_room)
                                        return;
                        }
                } /* end target searching loop */

                if (!found) /* no target found, hit the caster */
                {
                        act("The bolt arcs to $n... whoops!", ch, NULL, NULL, TO_ROOM);
                        send_to_char("You are struck by your own lightning!\n\r", ch);
                        dam = dice(level, 6);

                        if (has_elemental_resistance(ch, gsn_resist_lightning) || saves_spell(ch, level, ch))
                                dam /= 3;

                        damage(ch, ch, dam, sn, FALSE);
                        return;
                }
        }
}

void spell_change_sex(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        af.type = sn;
        af.duration = 10 * level;
        af.location = APPLY_SEX;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects do not have a sex.\n\r", ch);
                return;
        }

        do
        {
                af.modifier = number_range(0, 2) - victim->sex;
        } while (af.modifier == 0);

        af.bitvector = 0;
        affect_to_char(victim, &af);
        credit_group_support(ch, victim);

        if (ch != victim)
                send_to_char("Ok.\n\r", ch);

        send_to_char("<81>You <217>fee<15>l dif<217>fer<81>ent<0>.\n\r", victim);
        return;
}

void spell_charm_person(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (reject_mindless_target(ch, victim))
                return;

        /* return;  Re-enabled 22/09/2018.  I too like to live dangerously. --Owl */

        if (victim == ch)
        {
                send_to_char("You like yourself even better!\n\r", ch);
                return;
        }

        if (!IS_NPC(victim))
        {
                send_to_char("You cannot charm other players.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && (IS_SET(victim->act, ACT_OBJECT)))
        {
                send_to_char("You cannot charm objects.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_CHARM) || IS_SET(victim->act, ACT_NOCHARM) || IS_AFFECTED(ch, AFF_CHARM) || level < victim->level || ch->mount == victim || victim->rider || IS_SET(victim->act, ACT_BANKER) || IS_SET(victim->act, ACT_CLAN_GUARD) || !mob_interacts_players(victim) || mob_is_quest_target(victim) || saves_resistance_effect(ch,level,victim,skill_table[sn].res_type))
        {
                send_to_char("Your charm failed.\n\r", ch);
                return;
        }

        if (victim->master)
                stop_follower(victim);

        add_follower(victim, ch);
        af.type = sn;
        af.duration = number_fuzzy(level / 4);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_CHARM;
        affect_to_char(victim, &af);

        send_to_char("Ok.\n\r", ch);
        act("Isn't $n just so nice?", ch, NULL, victim, TO_VICT);

        SET_BIT(victim->act, ACT_NO_EXPERIENCE);
}

void spell_chill_touch(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        int dam;

        dam = number_range(10, 20) + level;

        if (IS_UNDEAD(victim))
        {
                int healed;

                if (!ch || ch->deleted || victim->deleted
                ||  !ch->in_room || ch->in_room != victim->in_room
                ||  ch->position == POS_DEAD || victim->position == POS_DEAD
                ||  is_noncorporeal_player(ch)
                ||  is_noncorporeal_player(victim))
                        return;

                healed = heal_hit_points(victim, dam);
                if (healed <= 0)
                {
                        send_to_char(
                            "The cold magic washes over you without restoring any strength.\n\r",
                            victim);
                        return;
                }

                update_pos(victim);
                credit_group_support(ch, victim);
                send_to_char("The cold magic restores some of your strength.\n\r", victim);
                if (ch != victim)
                        act("Your cold magic restores some of $N's strength.",
                            ch, NULL, victim, TO_CHAR);
                return;
        }

        if (!has_elemental_resistance(victim, gsn_resist_cold)
        &&  !saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type)
        &&  (!IS_NPC(victim)
        ||   (MAKES_CORPSE(victim) && !IS_INORGANIC(victim))))
        {
                af.type = sn;
                af.duration = 6;
                af.location = APPLY_STR;
                af.modifier = -2;
                af.bitvector = 0;
                affect_join(victim, &af);

                if (ch != victim)
                {
                        act("You drain strength from $N!", ch, NULL, victim, TO_CHAR);
                        act("$c drains strength from $N!", ch, NULL, victim, TO_NOTVICT);
                }
                else
                {
                        act("You feel strength drain from you!", ch, NULL, victim, TO_CHAR);
                        act("$c looks suddenly weaker!", ch, NULL, victim, TO_NOTVICT);
                }
        }

        damage(ch, victim, dam, sn, FALSE);
}

void spell_colour_spray(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4) + level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        if (sn == gsn_breathe)
                damage_with_resistance_types(
                    ch, victim, dam, sn, FALSE,
                    skill_table[sn].res_type | RES_ENERGY);
        else
                damage(ch, victim, dam, sn, FALSE);
}

void spell_floating_disc(int sn, int level, CHAR_DATA *ch, void *vo)
{
        if (!can_create_disc(ch))
                return;

        OBJ_INDEX_DATA *index = get_obj_index(OBJ_VNUM_FLOATING_DISC);
        if (!index || index->item_type != ITEM_CONTAINER)
        {
                bug("Floating disc: missing or invalid object %d.", OBJ_VNUM_FLOATING_DISC);
                send_to_char("The disc fails to take shape.\n\r", ch);
                return;
        }

        /* The caster supports the disc, even when using a scroll. */
        int power = URANGE(1, ch->level, LEVEL_HERO);
        OBJ_DATA *disc = create_object(index, 0, "common", CREATED_NO_RANDOMISER);
        disc->cost = 0;
        disc->value[0] = 10 * power;
        disc->value[3] = 5 * power;
        disc->timer = disc->timermax = 2 * power;
        set_obj_owner(disc, ch->name);
        obj_to_char(disc, ch);
        equip_char(ch, disc, WEAR_FLOAT);
        send_to_char("You trace a circle in the air. A black disc of force settles beside you.\n\r", ch);
        act("A black disc of force takes shape beside $n.", ch, NULL, NULL, TO_ROOM);
}

void spell_continual_light(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *light;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_CONTINUAL_LIGHT + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (in_sc_room)
                send_to_char("{MYour use of spellcrafting resources improves the light you create!{x\n\r", ch);

        light = create_object(get_obj_index((in_sc_room) ? OBJ_VNUM_LIGHT_BALL_CRAFT : OBJ_VNUM_LIGHT_BALL), (in_sc_room) ? ch->level : 0, "common", CREATED_NO_RANDOMISER);

        if (in_sc_room)
        {
                set_obj_owner(light, ch->name);
                light->timer = (ch->level * 2 * mod_room_bonus) / 100;
                light->timermax = light->timer;
        }

        obj_to_room(light, ch->in_room);

        act("You twiddle your thumbs and $p appears.", ch, light, NULL, TO_CHAR);
        act("$n twiddles $s thumbs and $p appears.", ch, light, NULL, TO_ROOM);
}

void spell_control_weather(int sn, int level, CHAR_DATA *ch, void *vo)
{
        if (!str_cmp(target_name, "better"))
        {
                weather_info.change += dice(level / 3, 4);
                send_to_char("The weather starts to look a little better.\n\r", ch);
        }
        else if (!str_cmp(target_name, "worse"))
        {
                weather_info.change -= dice(level / 3, 4);
                send_to_char("The weather starts to look a little worse.\n\r", ch);
        }
        else
                send_to_char("Do you want it to get better or worse?\n\r", ch);
}

void spell_create_food(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *mushroom;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_CREATE_FOOD + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (in_sc_room)
                send_to_char("{MYou use spellcrafting resources to make the food extra satiating!{x\n\r", ch);

        mushroom = create_object(get_obj_index(OBJ_VNUM_MUSHROOM), 0, "common", CREATED_NO_RANDOMISER);
        mushroom->value[0] = (in_sc_room) ? 5 + (level * mod_room_bonus) / 100 : 5 + level;
        obj_to_room(mushroom, ch->in_room);

        act("$p suddenly appears.", ch, mushroom, NULL, TO_CHAR);
        act("$p suddenly appears.", ch, mushroom, NULL, TO_ROOM);
        return;
}

void spell_create_spring(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *spring;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_CREATE_SPRING + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (in_sc_room)
                send_to_char("{MYou use spellcrafting resources to give your magical spring more longevity!{x\n\r", ch);

        spring = create_object(get_obj_index(OBJ_VNUM_SPRING), 0, "common", CREATED_NO_RANDOMISER);
        spring->timer = (in_sc_room) ? (level * mod_room_bonus) / 100 : level;
        spring->timermax = spring->timer;
        obj_to_room(spring, ch->in_room);

        act("Water flows from $p.", ch, spring, NULL, TO_CHAR);
        act("Water flows from $p.", ch, spring, NULL, TO_ROOM);
        return;
}

void spell_create_water(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        int water;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_CREATE_WATER + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (obj->item_type != ITEM_DRINK_CON)
        {
                send_to_char("It is unable to hold water.\n\r", ch);
                return;
        }

        if (obj->value[2] != LIQ_WATER && obj->value[1] != 0)
        {
                send_to_char("It contains some other liquid.\n\r", ch);
                return;
        }

        if (in_sc_room)
                send_to_char("{MYour use of spellcrafting resources increases the quantity of water you create!{x\n\r", ch);

        water = UMIN(level * (weather_info.sky >= SKY_RAINING ? 4 : 2), obj->value[0] - obj->value[1]);
        water = (in_sc_room) ? (water * mod_room_bonus) / 100 : water;
        water = (water >= (obj->value[0] - obj->value[1])) ? (obj->value[0] - obj->value[1]) : water;

        if (water > 0)
        {
                if (obj->value[1] == 0)
                        obj->value[3] = 0;

                obj->value[2] = LIQ_WATER;
                obj->value[1] += water;

                if (!is_name("water", obj->name))
                {
                        char buf[MAX_STRING_LENGTH];

                        sprintf(buf, "%s water", obj->name);
                        free_string(obj->name);
                        obj->name = str_dup(buf);
                }
                act("$p is filled.", ch, obj, NULL, TO_CHAR);
        }

        return;
}

/* Count only live ordinary affects, which these remedies can remove. */
static int spell_support_affect_count(CHAR_DATA *victim)
{
        AFFECT_DATA *paf;
        int count = 0;

        for (paf = victim->affected; paf; paf = paf->next)
        {
                if (!paf->deleted
                &&  paf->source_type == AFFECT_SOURCE_NONE)
                {
                        count++;
                }
        }

        return count;
}

void spell_cure_blindness(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_affect_count = spell_support_affect_count(victim);
        unsigned long int old_affected_by = victim->affected_by;

        if (!IS_AFFECTED(victim, AFF_BLIND) && (victim == ch))
        {
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects do not have sight to restore.\n\r", ch);
                return;
        }

        if (!IS_AFFECTED(victim, AFF_BLIND) && (victim != ch))
        {
                send_to_char("They can see just fine.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_EYE_TRAUMA))
        {
                send_to_char(
                    "The eyes are too badly damaged for your spell to be effective.\n\r",
                    ch);
                return;
        }

        affect_strip(victim, gsn_blindness);
        affect_strip(victim, gsn_gouge);
        affect_strip(victim, gsn_dirt);

        affect_strip_raw_bit(
            victim,
            AFF_BLIND);

        if (ch != victim
        &&  (spell_support_affect_count(victim) < old_affect_count
             || (old_affected_by & ~victim->affected_by) != 0))
                credit_group_support(ch, victim);

        if (IS_AFFECTED(victim, AFF_BLIND))
                send_to_char(ch == victim ? "You still can't see.\n\r"
                                          : "They still can't see.\n\r", ch);
        else
                send_to_char(ch == victim ? "Your vision returns!\n\r"
                                          : "You restore their vision.\n\r", ch);
        return;
}

/* Classify the effect, even when a full-health or NO_HEAL target gets no HP. */
bool spell_restores_undead(int sn, CHAR_DATA *victim)
{
        return IS_UNDEAD(victim) && sn >= 0 && sn < MAX_SKILL
            && (skill_table[sn].spell_fun == spell_chill_touch
             || skill_table[sn].spell_fun == spell_energy_drain
             || skill_table[sn].spell_fun == spell_unholy_word);
}

/* Keep the player-vampire exception separate from undead NPC traits. */
static bool is_player_vampire(CHAR_DATA *victim)
{
        return victim && !IS_NPC(victim)
            && victim->sub_class == SUB_CLASS_VAMPIRE;
}

/* Holy HP healing is one quarter weaker for player vampires. */
static long long holy_healing_amount(
        int sn, CHAR_DATA *victim, long long amount)
{
        if (!is_player_vampire(victim) || amount <= 0
        ||  sn < 0 || sn >= MAX_SKILL
        ||  !IS_SET(skill_table[sn].res_type, RES_HOLY))
                return amount;

        /* Round down, but let a positive heal restore at least one HP. */
        return UMAX(1, (amount / 4) * 3 + (amount % 4) * 3 / 4);
}

/* Keep spell items and helpful NPCs in step with these healing spells. */
bool restorative_spell_harms_undead(int sn, CHAR_DATA *victim)
{
        SPELL_FUN *spell;

        if (!IS_UNDEAD(victim) || is_player_vampire(victim)
        ||  sn < 0 || sn >= MAX_SKILL)
                return FALSE;

        spell = skill_table[sn].spell_fun;
        return spell == spell_cure_light
            || spell == spell_cure_serious
            || spell == spell_cure_critical
            || spell == spell_heal
            || spell == spell_power_heal
            || spell == spell_mass_heal
            || spell == spell_mass_power_heal
            || spell == spell_complete_healing
            || spell == spell_regenerate;
}

/*
 * Positive healing restores the living, but burns undead.
 * Returning TRUE means the undead path has handled the spell.
 */
static bool positive_healing_harms_undead(
        int sn, int level, CHAR_DATA *ch, CHAR_DATA *victim, int amount)
{
        if (!IS_UNDEAD(victim) || is_player_vampire(victim))
                return FALSE;

        if (!ch || ch->deleted || victim->deleted
        ||  !ch->in_room || ch->in_room != victim->in_room
        ||  ch->position == POS_DEAD || victim->position == POS_DEAD
        ||  is_noncorporeal_player(ch)
        ||  is_noncorporeal_player(victim))
                return TRUE;

        if (ch != victim)
        {
                if (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
                {
                        send_to_char(
                            "You can't attack your own master.\n\r", ch);
                        return TRUE;
                }

                if (is_safe(ch, victim))
                        return TRUE;
        }

        amount = UMAX(0, amount);
        if (saves_spell(ch, level, victim))
                amount /= 2;

        damage(ch, victim, amount, sn, FALSE);
        return TRUE;
}

void spell_cure_critical(int sn, int level, CHAR_DATA *ch, void *vo)
{
        char wound[100];
        char buf[MAX_STRING_LENGTH];
        int percent;
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int heal;
        int old_hit = victim->hit;
        bool was_confused = IS_AFFECTED(victim, AFF_CONFUSION) != 0;

        heal = 4 + dice(4, 8) + level;

        if (heal > 75)
                heal = 75;

        heal = (int)holy_healing_amount(sn, victim, heal);

        if (positive_healing_harms_undead(sn, level, ch, victim, heal))
                return;

        if (IS_NPC(victim))
        {
                if (IS_SET(victim->act, ACT_NO_HEAL))
                        return;
        }

        if (victim->hit > effective_max_hit(victim))
                return;

        if (holy_burns_prevent_healing(ch, victim))
                return;
        heal_hit_points(victim, heal);

        update_pos(victim);

        if (IS_AFFECTED(victim, AFF_CONFUSION)
        &&  is_affected(victim, gsn_confusion))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_CONFUSION);

                affect_strip(
                    victim,
                    gsn_confusion);

                send_to_char(
                    "You feel less confused.\n\r",
                    victim);
        }

        /*
         * Retain the existing duplicate check exactly as before.
         */
        if (IS_AFFECTED(victim, AFF_CONFUSION)
        &&  is_affected(victim, gsn_confusion))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_CONFUSION);

                affect_strip(
                    victim,
                    gsn_confusion);

                send_to_char(
                    "You feel less confused.\n\r",
                    victim);
        }

        if (ch != victim)
        {
                if (effective_max_hit(victim) > 0)
                        percent = victim->hit * 100 / effective_max_hit(victim);
                else
                        percent = -1;

                if (!IS_INORGANIC(victim))
                {
                        if (percent >= 100)
                                sprintf(wound, "is in excellent condition.");
                        else if (percent >= 90)
                                sprintf(wound, "has a few scratches.");
                        else if (percent >= 75)
                                sprintf(wound, "has some small wounds and bruises.");
                        else if (percent >= 50)
                                sprintf(wound, "has quite a few wounds.");
                        else if (percent >= 30)
                                sprintf(wound, "has some big nasty wounds and scratches.");
                        else if (percent >= 15)
                                sprintf(wound, "looks pretty hurt.");
                        else if (percent >= 0)
                                sprintf(wound, "is in awful condition.");
                        else
                                sprintf(wound, "is bleeding to death!");
                }
                else
                {
                        if (percent >= 100)
                                sprintf(wound, "is in perfect condition.");
                        else if (percent >= 90)
                                sprintf(wound, "is slightly damaged.");
                        else if (percent >= 80)
                                sprintf(wound, "has a few signs of damage.");
                        else if (percent >= 70)
                                sprintf(wound, "has noticeable damage.");
                        else if (percent >= 60)
                                sprintf(wound, "is moderately damaged.");
                        else if (percent >= 50)
                                sprintf(wound, "has taken a lot of damage.");
                        else if (percent >= 40)
                                sprintf(wound, "has very significant damage.");
                        else if (percent >= 30)
                                sprintf(wound, "is very heavily damaged.");
                        else if (percent >= 20)
                                sprintf(wound, "is ruinously damaged.");
                        else if (percent >= 10)
                                sprintf(wound, "is on the brink of destruction.");
                        else
                                sprintf(wound, "is beyond saving.");
                }

                sprintf(
                    buf,
                    "%s %s \n\r",
                    IS_NPC(victim)
                        ? victim->short_descr
                        : victim->name,
                    wound);

                send_to_char(buf, ch);
        }

        if (ch != victim)
        {
                send_to_char("Ok.\n\r", ch);
                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  is_same_group(ch, victim)
                &&  (victim->hit > old_hit
                ||   (was_confused && !IS_AFFECTED(victim, AFF_CONFUSION))))
                {
                        ch->pcdata->group_support_bonus += 1;
                }
        }

        send_to_char("You feel better!\n\r", victim);
}

void spell_cure_light(int sn, int level, CHAR_DATA *ch, void *vo)
{
        char wound[100];
        char buf[MAX_STRING_LENGTH];
        int percent;
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int heal;
        int old_hit = victim->hit;

        heal = 4 + dice(1, 8) + level / 2;

        if (heal > 35)
                heal = 35;

        heal = (int)holy_healing_amount(sn, victim, heal);

        if (positive_healing_harms_undead(sn, level, ch, victim, heal))
                return;

        if (IS_NPC(victim))
        {
                if (IS_SET(victim->act, ACT_NO_HEAL))
                {
                        return;
                }
        }

        if (victim->hit > effective_max_hit(victim))
                return;

        if (holy_burns_prevent_healing(ch, victim))
                return;
        heal_hit_points(victim, heal);
        update_pos(victim);

        if (ch != victim)
        {
                if (effective_max_hit(victim) > 0)
                        percent = victim->hit * 100 / effective_max_hit(victim);
                else
                        percent = -1;

                if (!IS_INORGANIC(victim))
                {
                        if (percent >= 100)
                                sprintf(wound, "is in excellent condition.");
                        else if (percent >= 90)
                                sprintf(wound, "has a few scratches.");
                        else if (percent >= 75)
                                sprintf(wound, "has some small wounds and bruises.");
                        else if (percent >= 50)
                                sprintf(wound, "has quite a few wounds.");
                        else if (percent >= 30)
                                sprintf(wound, "has some big nasty wounds and scratches.");
                        else if (percent >= 15)
                                sprintf(wound, "looks pretty hurt.");
                        else if (percent >= 0)
                                sprintf(wound, "is in awful condition.");
                        else
                                sprintf(wound, "is bleeding to death!");
                }
                else
                {

                        if (percent >= 100)
                                sprintf(wound, "is in perfect condition.");
                        else if (percent >= 90)
                                sprintf(wound, "is slightly damaged.");
                        else if (percent >= 80)
                                sprintf(wound, "has a few signs of damage.");
                        else if (percent >= 70)
                                sprintf(wound, "has noticeable damage.");
                        else if (percent >= 60)
                                sprintf(wound, "is moderately damaged.");
                        else if (percent >= 50)
                                sprintf(wound, "has taken a lot of damage.");
                        else if (percent >= 40)
                                sprintf(wound, "has very significant damage.");
                        else if (percent >= 30)
                                sprintf(wound, "is very heavily damaged.");
                        else if (percent >= 20)
                                sprintf(wound, "is ruinously damaged.");
                        else if (percent >= 10)
                                sprintf(wound, "is on the brink of destruction.");
                        else
                                sprintf(wound, "is beyond saving.");
                }
                sprintf(buf, "%s %s \n\r",
                        IS_NPC(victim) ? victim->short_descr : victim->name, wound);
                send_to_char(buf, ch);
        }

        if (ch != victim)
        {
                send_to_char("Ok.\n\r", ch);
                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  is_same_group(ch, victim)
                &&  victim->hit > old_hit)
                {
                        ch->pcdata->group_support_bonus += 1;
                }
        }

        send_to_char("You feel better!\n\r", victim);
}

void spell_cure_mana(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int restore;

        restore = dice(4, 8);

        if (victim->mana < effective_max_mana(victim))
        {
                victim->mana = UMIN(victim->mana + restore, effective_max_mana(victim));
                update_pos(victim);
        }

        send_to_char("You feel a magical rush.\n\r", victim);
        return;
}

void spell_cure_poison(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_affect_count = spell_support_affect_count(victim);
        unsigned long int old_affected_by = victim->affected_by;
        int old_drunk = IS_NPC(victim)
            ? 0 : victim->pcdata->condition[COND_DRUNK];

        if (!IS_NPC(victim))
        {
                if (!is_affected(victim, gsn_poison)
                &&  !is_affected(victim, gsn_venom)
                &&  !is_affected(victim, gsn_nausea)
                &&  !is_affected(victim, gsn_fleshrot)
                &&  !is_affected(victim, gsn_mummy_rot)
                &&  victim->pcdata->condition[COND_DRUNK] <= 0)
                {
                        return;
                }
        }

        if (IS_NPC(victim))
        {
                if (!is_affected(victim, gsn_poison)
                &&  !is_affected(victim, gsn_venom)
                &&  !is_affected(victim, gsn_nausea)
                &&  !is_affected(victim, gsn_fleshrot)
                &&  !is_affected(victim, gsn_mummy_rot))
                {
                        return;
                }
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "Objects cannot be poisoned or nauseated.\n\r",
                    ch);
                return;
        }

        if (is_affected(victim, gsn_poison))
                affect_strip(victim, gsn_poison);

        if (is_affected(victim, gsn_venom))
                affect_strip(victim, gsn_venom);

        if (is_affected(victim, gsn_nausea))
                affect_strip(victim, gsn_nausea);

        if (is_affected(victim, gsn_mummy_rot))
                affect_strip(victim, gsn_mummy_rot);

        if (is_affected(victim, gsn_fleshrot))
        {
                affect_strip(victim, gsn_fleshrot);
                affect_strip(victim, gsn_blindness);

                affect_strip_raw_bit(
                    victim,
                    AFF_DOT);

                affect_strip_raw_bit(
                    victim,
                    AFF_BLIND);

                if (!is_affected(victim, gsn_target))
                {
                        affect_strip_raw_bit(
                            victim,
                            AFF_EYE_TRAUMA);
                }
        }

        if (!IS_NPC(victim))
        {
                if (victim->pcdata->condition[COND_DRUNK] > 0)
                        send_to_char("You sober up.\n\r", victim);

                victim->pcdata->condition[COND_DRUNK] = 0;
        }

        if (ch != victim)
        {
                act(
                    "You purge the illness from $M.",
                    ch,
                    NULL,
                    victim,
                    TO_CHAR);

                if (spell_support_affect_count(victim) < old_affect_count
                ||  (old_affected_by & ~victim->affected_by) != 0
                ||  (!IS_NPC(victim)
                &&   victim->pcdata->condition[COND_DRUNK] < old_drunk))
                {
                        credit_group_support(ch, victim);
                }
        }

        send_to_char(
            "<229>A w<228>ar<227>m f<226>ee<220>li<226>ng "
            "<227>ru<228>ns <229>th<228>ro<227>ug<226>h "
            "y<220>ou<226>r b<227>od<228>y.<0>\n\r",
            victim);

        act(
            "$N looks better.",
            ch,
            NULL,
            victim,
            TO_NOTVICT);
}

void spell_stabilise(int sn, int level, CHAR_DATA *ch, void *vo)
{
        /*
         * This idea with this spell is that it removes all a player's
         * magical body-based transformations.  Given to healer spec so players
         * have a way of getting rid of 'AFF_SLOW' in particular.  Note that like
         * "slow," this spell should not affect effects provided by the bonus
         * system, which are essentially kinds of "meta" spells/effects.
         */

        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_affect_count = spell_support_affect_count(victim);
        unsigned long int old_affected_by = victim->affected_by;
        bool was_blinking = !IS_NPC(victim) && victim->pcdata->blink;

        if (is_affected(victim, gsn_haste))
                affect_strip(victim, gsn_haste);

        if (is_affected(victim, gsn_quicken))
                affect_strip(victim, gsn_quicken);

        if (is_affected(victim, gsn_slow))
                affect_strip(victim, gsn_slow);

        if (is_affected(victim, gsn_ectoplasmic_form))
                affect_strip(victim, gsn_ectoplasmic_form);

        if (is_affected(victim, gsn_pass_door))
                affect_strip(victim, gsn_pass_door);

        if (is_affected(victim, gsn_change_sex))
                affect_strip(victim, gsn_change_sex);

        if (is_affected(victim, gsn_stone_skin))
                affect_strip(victim, gsn_stone_skin);

        if (is_affected(victim, gsn_flesh_armor))
                affect_strip(victim, gsn_flesh_armor);

        if (is_affected(victim, gsn_adrenaline_control))
                affect_strip(victim, gsn_adrenaline_control);

        if (is_affected(victim, gsn_bark_skin))
                affect_strip(victim, gsn_bark_skin);

        if (is_affected(victim, gsn_displacement))
                affect_strip(victim, gsn_displacement);

        if (is_affected(victim, gsn_chameleon_power))
        {
                affect_strip(victim, gsn_chameleon_power);

                affect_strip_raw_bit(
                    victim,
                    AFF_HIDE);
        }

        if (is_affected(victim, gsn_invis))
        {
                affect_strip(victim, gsn_invis);

                affect_strip_raw_bit(
                    victim,
                    AFF_INVISIBLE);
        }

        if (is_affected(victim, gsn_mist_walk))
        {
                affect_strip(victim, gsn_mist_walk);

                affect_strip_raw_bit(
                    victim,
                    AFF_NON_CORPOREAL);
        }

        if (is_affected(victim, gsn_astral_sidestep))
        {
                affect_strip(victim, gsn_astral_sidestep);

                affect_strip_raw_bit(
                    victim,
                    AFF_NON_CORPOREAL);
        }

        if (is_affected(victim, gsn_fleshrot))
        {
                affect_strip(victim, gsn_fleshrot);
                affect_strip(victim, gsn_blindness);

                affect_strip_raw_bit(
                    victim,
                    AFF_DOT);

                affect_strip_raw_bit(
                    victim,
                    AFF_BLIND);

                if (!is_affected(victim, gsn_target))
                {
                        affect_strip_raw_bit(
                            victim,
                            AFF_EYE_TRAUMA);
                }
        }

        /*
         * DON'T include fly form (or any other forms). Pure shifters are
         * already 'stabilised' in their forms.
         */

        if (!IS_NPC(victim))
                victim->pcdata->blink = FALSE;

        affect_strip_raw_bit(
            victim,
            AFF_SLOW);

        affect_strip_raw_bit(
            victim,
            AFF_PASS_DOOR);

        if (ch != victim)
        {
                if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
                {
                        act(
                            "You magically stabilise $N's structure.",
                            ch,
                            NULL,
                            victim,
                            TO_CHAR);
                }
                else
                {
                        act(
                            "You magically stabilise $N's body.",
                            ch,
                            NULL,
                            victim,
                            TO_CHAR);
                }

                if (spell_support_affect_count(victim) < old_affect_count
                ||  (old_affected_by & ~victim->affected_by) != 0
                ||  (was_blinking && !victim->pcdata->blink))
                {
                        credit_group_support(ch, victim);
                }
        }

        send_to_char(
            "Your body returns to its natural state.\n\r",
            victim);

        act(
            "$C returns to $S natural state.",
            ch,
            NULL,
            victim,
            TO_NOTVICT);
}

void spell_cure_serious(int sn, int level, CHAR_DATA *ch, void *vo)
{
        char wound[100];
        char buf[MAX_STRING_LENGTH];
        int percent;
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int heal;
        int old_hit = victim->hit;

        heal = 4 + dice(3, 8) + level / 2;

        if (heal > 50)
                heal = 50;

        heal = (int)holy_healing_amount(sn, victim, heal);

        if (positive_healing_harms_undead(sn, level, ch, victim, heal))
                return;

        if (IS_NPC(victim))
        {
                if (IS_SET(victim->act, ACT_NO_HEAL))
                {
                        return;
                }
        }

        if (victim->hit > effective_max_hit(victim))
                return;

        if (holy_burns_prevent_healing(ch, victim))
                return;
        heal_hit_points(victim, heal);
        update_pos(victim);

        if (ch != victim)
        {
                if (effective_max_hit(victim) > 0)
                        percent = victim->hit * 100 / effective_max_hit(victim);
                else
                        percent = -1;

                if (!IS_INORGANIC(victim))
                {
                        if (percent >= 100)
                                sprintf(wound, "is in excellent condition.");
                        else if (percent >= 90)
                                sprintf(wound, "has a few scratches.");
                        else if (percent >= 75)
                                sprintf(wound, "has some small wounds and bruises.");
                        else if (percent >= 50)
                                sprintf(wound, "has quite a few wounds.");
                        else if (percent >= 30)
                                sprintf(wound, "has some big nasty wounds and scratches.");
                        else if (percent >= 15)
                                sprintf(wound, "looks pretty hurt.");
                        else if (percent >= 0)
                                sprintf(wound, "is in awful condition.");
                        else
                                sprintf(wound, "is bleeding to death!");
                }
                else
                {
                        if (percent >= 100)
                                sprintf(wound, "is in perfect condition.");
                        else if (percent >= 90)
                                sprintf(wound, "is slightly damaged.");
                        else if (percent >= 80)
                                sprintf(wound, "has a few signs of damage.");
                        else if (percent >= 70)
                                sprintf(wound, "has noticeable damage.");
                        else if (percent >= 60)
                                sprintf(wound, "is moderately damaged.");
                        else if (percent >= 50)
                                sprintf(wound, "has taken a lot of damage.");
                        else if (percent >= 40)
                                sprintf(wound, "has very significant damage.");
                        else if (percent >= 30)
                                sprintf(wound, "is very heavily damaged.");
                        else if (percent >= 20)
                                sprintf(wound, "is ruinously damaged.");
                        else if (percent >= 10)
                                sprintf(wound, "is on the brink of destruction.");
                        else
                                sprintf(wound, "is beyond saving.");
                }
                sprintf(buf, "%s %s \n\r",
                        IS_NPC(victim) ? victim->short_descr : victim->name, wound);
                send_to_char(buf, ch);
        }

        if (ch != victim)
        {
                send_to_char("Ok.\n\r", ch);
                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  is_same_group(ch, victim)
                &&  victim->hit > old_hit)
                {
                        ch->pcdata->group_support_bonus += 1;
                }
        }

        send_to_char("You feel better!\n\r", victim);
        return;
}

/* Repair existing trauma only: no aggravated healing or inventory recreation. */
int repair_regeneration_trauma(CHAR_DATA *victim, int max_categories)
{
        int repaired = 0;

        if (!victim || max_categories <= 0)
                return 0;

        if (repaired < max_categories
        &&  IS_AFFECTED(victim, AFF_EYE_TRAUMA))
        {
                affect_strip(victim, gsn_blindness);
                affect_strip(victim, gsn_gouge);
                affect_strip(victim, gsn_dirt);
                affect_strip(victim, gsn_eye_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_EYE_TRAUMA);

                affect_strip_raw_bit(
                    victim,
                    AFF_BLIND);

                send_to_char(
                    "Your eyes are miraculously healed.\n\r",
                    victim);

                act(
                    "$n's eyes are miraculously healed.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
                repaired++;
        }

        if (repaired < max_categories
        &&  IS_AFFECTED(victim, AFF_HEAD_TRAUMA))
        {
                affect_strip(victim, gsn_head_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_HEAD_TRAUMA);

                send_to_char(
                    "You instantly recover from your brain injury.\n\r",
                    victim);

                act(
                    "$n instantly recovers from $n brain injury.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
                repaired++;
        }

        if (repaired < max_categories
        &&  IS_AFFECTED(victim, AFF_ARM_TRAUMA))
        {
                affect_strip(victim, gsn_arm_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_ARM_TRAUMA);

                send_to_char(
                    "Your arms are restored to peak condition.\n\r",
                    victim);

                act(
                    "$n's arms are restored to peak condition.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
                repaired++;
        }

        if (repaired < max_categories
        &&  IS_AFFECTED(victim, AFF_LEG_TRAUMA))
        {
                affect_strip(victim, gsn_leg_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_LEG_TRAUMA);

                send_to_char(
                    "Your legs are instantaneously renewed.\n\r",
                    victim);

                act(
                    "$n's legs are instantaneously renewed.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
                repaired++;
        }

        if (repaired < max_categories
        &&  IS_AFFECTED(victim, AFF_HEART_TRAUMA))
        {
                affect_strip(victim, gsn_heart_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_HEART_TRAUMA);

                affect_strip_raw_bit(
                    victim,
                    AFF_DOT);

                send_to_char(
                    "Your heart stops bleeding and is immediately healed.\n\r",
                    victim);

                act(
                    "$n's heart is immediately healed.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
                repaired++;
        }

        if (repaired < max_categories
        &&  IS_AFFECTED(victim, AFF_TAIL_TRAUMA))
        {
                affect_strip(victim, gsn_tail_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_TAIL_TRAUMA);

                send_to_char(
                    "Your tail reclaims its full functionality.\n\r",
                    victim);

                act(
                    "$n's tail reclaims its full functionality.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
                repaired++;
        }

        if (repaired < max_categories
        &&  IS_AFFECTED(victim, AFF_TORSO_TRAUMA))
        {
                affect_strip(victim, gsn_torso_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_TORSO_TRAUMA);

                affect_strip_raw_bit(
                    victim,
                    AFF_DOT);

                send_to_char(
                    "Your grievously-wounded torso is magically repaired.\n\r",
                    victim);

                act(
                    "$n's grievously-wounded torso is magically repaired.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
                repaired++;
        }

        return repaired;
}

void spell_regenerate(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_affect_count = spell_support_affect_count(victim);
        unsigned long int old_affected_by = victim->affected_by;
        int repaired;

        if (positive_healing_harms_undead(
                sn, level, ch, victim, UMAX(1, level)))
                return;
        if (holy_burns_prevent_healing(ch, victim))
                return;

        if (IS_NPC(victim))
        {
                if (IS_SET(victim->act, ACT_NO_HEAL))
                {
                        send_to_char(
                            "Your spell has no effect on them.\n\r",
                            ch);
                        return;
                }
        }

        if (ch != victim)
        {
                send_to_char("Ok.\n\r", ch);
        }

        repaired = repair_aggravated_damage(victim, UMAX(1, level));
        if (repaired > 0)
                send_to_char("Your deeper wounds begin to regenerate.\n\r", victim);

        repair_regeneration_trauma(victim, 7);

        /* Regrow control after physical gas; ordinary spell paralysis stays. */
        {
                AFFECT_DATA *af, *next;
                for (af = victim->affected; af; af = next)
                {
                        next = af->next;
                        if (!af->deleted && af->type == gsn_paralysis
                        && af->duration >= 0
                        && af->source_type == AFFECT_SOURCE_CREATURE)
                                affect_remove(victim, af);
                }
        }

        if (repaired > 0
        ||  spell_support_affect_count(victim) < old_affect_count
        ||  (old_affected_by & ~victim->affected_by) != 0)
        {
                credit_group_support(ch, victim);
        }

        return;
}

void spell_curse(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_UNDEAD(victim))
        {
                give_undead_boon(sn, URANGE(1, level, MAX_LEVEL), ch, victim, FALSE);
                return;
        }

        if (IS_AFFECTED(victim, AFF_CURSE)
        ||  saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                if (ch == victim)
                {
                        send_to_char("Dark energy washes over you, but fades harmlessly away.\n\r", ch);
                        return;
                }
                else
                {
                        send_to_char("The air thickens with malevolence, but clears without effect.\n\r", ch);
                        return;
                }
        }

        af.type = sn;
        af.duration = level / 8;
        af.location = APPLY_HITROLL;
        af.modifier = -1;
        af.bitvector = AFF_CURSE;
        affect_to_char(victim, &af);

        af.location = APPLY_SAVING_SPELL;
        af.modifier = 1;
        affect_to_char(victim, &af);

        if (ch != victim)
        {
                send_to_char("You curse your target's existence.\n\r", ch);
        }

        send_to_char("You feel unclean.\n\r", victim);
        return;
}

void spell_detect_evil(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_DETECT_EVIL))
                return;

        af.type = sn;
        af.duration = level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_DETECT_EVIL;
        affect_to_char(victim, &af);

        send_to_char("<124>You are now aware of the presence of evil.<0>\n\r", victim);

        return;
}

void spell_detect_good(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_DETECT_GOOD))
                return;

        af.type = sn;
        af.duration = level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_DETECT_GOOD;
        affect_to_char(victim, &af);

        send_to_char("<11>You now detect the presence of good.<0>\n\r", victim);

        return;
}

void spell_detect_hidden(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                gsn_detect_hidden,
                AFF_DETECT_HIDDEN,
                TRUE))
        {
                return;
        }

        af.type = gsn_detect_hidden;
        af.duration = level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_DETECT_HIDDEN;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("They now detect hidden.\n\r", ch);

        send_to_char("Your awareness improves.\n\r", victim);
        return;
}

void spell_detect_invis(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                gsn_detect_invis,
                AFF_DETECT_INVIS,
                TRUE))
        {
                return;
        }

        af.type = gsn_detect_invis;
        af.duration = level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_DETECT_INVIS;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("They can now see invisible things.\n\r", ch);

        send_to_char("Your eyes tingle.\n\r", victim);
        return;
}

void spell_detect_sneak(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, gsn_detect_sneak))
                return;

        af.type = gsn_detect_sneak;
        af.duration = level / 2;
        af.location = APPLY_NONE;
        af.modifier = -1;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("They now detect sneak.\n\r", ch);

        send_to_char("You feel highly observant.\n\r", victim);
        return;
}

void spell_detect_magic(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_DETECT_MAGIC))
                return;

        af.type = sn;
        af.duration = level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_DETECT_MAGIC;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("They are now sensitive to magic.\n\r", ch);

        send_to_char("<33>The magic around you arouses your senses.<0>\n\r", victim);
        return;
}

void spell_detect_curse(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_DETECT_CURSE))
                return;

        af.type = sn;
        af.duration = level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_DETECT_CURSE;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("They now have an affinity for the accursed.\n\r", ch);

        send_to_char("You feel an affinity for the accursed.\n\r", victim);
        return;
}

void spell_detect_poison(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;

        if (obj->item_type == ITEM_DRINK_CON || obj->item_type == ITEM_FOOD)
        {
                if (obj->value[3] != 0)
                        send_to_char("You smell poisonous fumes.\n\r", ch);
                else
                        send_to_char("It looks very delicious.\n\r", ch);
        }
        else
        {
                send_to_char("It doesn't look poisoned.\n\r", ch);
        }

        return;
}

/*
 * Attempt to dispel one raw/intrinsic AFF_* provider.
 *
 * This preserves the historical distinction between raw flags ordinary
 * players may dispel and those restricted to immortals.
 */
static bool dispel_raw_affect(
        CHAR_DATA *ch,
        CHAR_DATA *victim,
        int level,
        unsigned long int bit,
        bool immortal_only,
        const char *victim_message,
        const char *room_message)
{
        if (!affect_bit_has_raw_source(victim, bit))
                return FALSE;

        if (immortal_only)
        {
                if (!IS_IMMORTAL(ch))
                        return FALSE;
        }
        else if (!IS_IMMORTAL(ch)
        &&       saves_spell(ch, level, victim))
        {
                return FALSE;
        }

        affect_strip_raw_bit(victim, bit);

        if (victim_message && victim_message[0] != '\0')
                send_to_char(victim_message, victim);

        if (room_message && room_message[0] != '\0')
        {
                act(
                    room_message,
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
        }

        return TRUE;
}

static void apply_dispel_magic(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA *paf;

        if (!IS_NPC(ch) && !IS_NPC(victim))
        {
                /*
                 * Defensive/self/immortal dispel: remove ordinary
                 * AFFECT_SOURCE_NONE effects only.
                 */
                if (victim == ch || ch->level > LEVEL_HERO)
                {
                        for (paf = victim->affected; paf; paf = paf->next)
                        {
                                if (paf->deleted)
                                        continue;

                                if (paf->source_type != AFFECT_SOURCE_NONE)
                                        continue;

                                if ((paf->duration < 0)
                                &&  ch->level < LEVEL_IMMORTAL)
                                {
                                        continue;
                                }

                                if (effect_is_prayer(paf)
                                &&  ch->level < L_IMM)
                                {
                                        continue;
                                }

                                if (paf->type == gsn_mount && ch->mount)
                                        continue;

                                if (skill_cannot_be_dispelled(paf->type)
                                &&  ch->level < LEVEL_IMMORTAL)
                                {
                                        continue;
                                }

                                affect_remove(victim, paf);
                        }

                        if (ch == victim)
                        {
                                act(
                                    "<15>You have removed all magic effects from yourself.<0>",
                                    ch,
                                    NULL,
                                    NULL,
                                    TO_CHAR);

                                act(
                                    "$c has removed all magic effects from $mself.",
                                    ch,
                                    NULL,
                                    NULL,
                                    TO_ROOM);
                        }
                        else
                        {
                                act(
                                    "<15>You have removed all magic effects from $N.<0>",
                                    ch,
                                    NULL,
                                    victim,
                                    TO_CHAR);

                                act(
                                    "$c has removed all magic effects from you.",
                                    ch,
                                    NULL,
                                    victim,
                                    TO_VICT);

                                act(
                                    "$c has removed all magic effects from $N.",
                                    ch,
                                    NULL,
                                    victim,
                                    TO_NOTVICT);
                        }
                }
                else
                {
                        arena_commentary(
                            "$n casts dispel magic at $N.",
                            ch,
                            victim);

                        for (paf = victim->affected; paf; paf = paf->next)
                        {
                                if (paf->deleted)
                                        continue;

                                if (paf->source_type != AFFECT_SOURCE_NONE)
                                        continue;

                                if (paf->duration < 0)
                                        continue;

                                if (effect_is_prayer(paf))
                                        continue;

                                if (paf->type == gsn_mount && ch->mount)
                                        continue;

                                if (skill_cannot_be_dispelled(paf->type))
                                        continue;

                                send_to_char(
                                    "You attempt to dispel magical effects.\n\r",
                                    ch);

                                send_to_char(
                                    "You feel a strange sensation.\n\r",
                                    victim);

                                if (!fireshield_fades(victim, paf->type))
                                {
                                        send_to_char(
                                            skill_table[paf->type].msg_off,
                                            victim);

                                        send_to_char("\n\r", victim);

                                        act(
                                            "$n is no longer affected by '$t'.",
                                            victim,
                                            skill_table[paf->type].name,
                                            NULL,
                                            TO_ROOM);
                                }

                                affect_strip(victim, paf->type);
                                break;
                        }
                }

                return;
        }

        /*
         * Either caster or victim is an NPC.
         */
        send_to_char(
            "You attempt to dispel magical effects.\n\r",
            ch);

        send_to_char(
            "You feel a strange sensation.\n\r",
            victim);

        /*
         * First try an ordinary spell affect.
         *
         * Form, equipment and set-owned AFFECT_DATA remain attached to their
         * providers and are not directly dispelled here.
         */
        for (paf = victim->affected; paf; paf = paf->next)
        {
                if (paf->deleted)
                        continue;

                if (paf->source_type != AFFECT_SOURCE_NONE)
                        continue;

                if (paf->duration < 0)
                        continue;

                if (effect_is_prayer(paf)
                &&  !IS_IMMORTAL(ch))
                {
                        continue;
                }

                if (paf->type == gsn_mount && victim->mount)
                        continue;

                if (skill_cannot_be_dispelled(paf->type))
                        continue;

                if (!saves_spell(ch, level, victim)
                ||  IS_IMMORTAL(ch))
                {
                        if (!fireshield_fades(victim, paf->type))
                        {
                                send_to_char(
                                    skill_table[paf->type].msg_off,
                                    victim);

                                send_to_char("\n\r", victim);

                                act(
                                    "$n is no longer affected by '$t'.",
                                    victim,
                                    skill_table[paf->type].name,
                                    NULL,
                                    TO_ROOM);
                        }

                        affect_strip(victim, paf->type);
                        return;
                }
        }

        /*
         * Prayer of Protection historically prevents ordinary casters from
         * dispelling Sanctuary, Globe and Fireshield through the raw fallback.
         */
        if (is_affected(victim, gsn_prayer_protection)
        &&  !IS_IMMORTAL(ch))
        {
                return;
        }

        /*
         * Raw/intrinsic effects ordinary casters may dispel.
         */
        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_SANCTUARY,
                FALSE,
                "<250>The white aura around your body fades.<0>\n\r",
                "<250>The white aura around $n's body fades.<0>"))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_GLOBE,
                FALSE,
                "<208>The globe around your body dissipates.<0>\n\r",
                "<208>The globe around $n's body fades.<0>"))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_FLAMING,
                FALSE,
                "<88>The flames around your body fizzle out.<0>\n\r",
                "<88>The flames around $n's body fade.<0>"))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_PROTECT,
                FALSE,
                "<214>You feel less protected.<0>\n\r",
                "$n looks more vulnerable."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_INVISIBLE,
                FALSE,
                "You are no longer invisible.\n\r",
                "$n fades back into existence."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_FAERIE_FIRE,
                FALSE,
                "You are no longer surrounded by a pink outline.\n\r",
                "The pink outline around $n's body disappears."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_POISON,
                FALSE,
                "You are no longer sick.\n\r",
                "$n no longer looks sick."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_CURSE,
                FALSE,
                "You are no longer cursed.\n\r",
                "$n is no longer accursed."))
        {
                return;
        }

        /*
         * Everything below here preserves the old immortal-only behaviour.
         */
        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_BATTLE_AURA,
                TRUE,
                "The silvery glow around you fades.\n\r",
                "$n seems less ready for battle."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_HOLD,
                TRUE,
                "You are no longer entrapped.\n\r",
                "$n is released from $s confinement."))
        {
                return;
        }

        if (IS_AFFECTED(victim, AFF_SWALLOWED)
        &&  IS_IMMORTAL(ch))
        {
                strip_swallow(victim);
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_NO_RECALL,
                TRUE,
                "You can recall again.\n\r",
                "$n is no longer prevented from recalling."))
        {
                return;
        }

        if (!IS_AFFECTED(victim, AFF_EYE_TRAUMA)
        &&  affect_bit_has_raw_source(victim, AFF_BLIND)
        &&  IS_IMMORTAL(ch))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_BLIND);

                if (HAS_EYES(victim))
                {
                        send_to_char(
                            "You can see!\n\r",
                            victim);

                        act(
                            "$n's vision has returned.",
                            victim,
                            NULL,
                            NULL,
                            TO_ROOM);
                }
                else
                {
                        send_to_char(
                            "You are no longer affected by AFF_BLIND.\n\r",
                            victim);

                        act(
                            "The AFF_BLIND effect is stripped from $n.",
                            victim,
                            NULL,
                            NULL,
                            TO_ROOM);
                }

                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_CHARM,
                TRUE,
                "You feel more self-confident.\n\r",
                "$n's mind is no longer under the dominion of another."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_FLYING,
                TRUE,
                "You feel the pull of gravity slowly return.\n\r",
                "$n seems to be affected by gravity once more."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DAZED,
                TRUE,
                "You recover.\n\r",
                "$n recovers."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_SLEEP,
                TRUE,
                "You wake up!\n\r",
                "$n wakes up!"))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_HIDE,
                TRUE,
                "You are no longer hiding.\n\r",
                "$n emerges from $s hiding place."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_PASS_DOOR,
                TRUE,
                "You become tangible.\n\r",
                "$n solidifies."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_MEDITATE,
                TRUE,
                "You awaken from your trance.\n\r",
                "$n awakens from $s trance."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETER,
                TRUE,
                "You feel less intimidating.\n\r",
                "$n seems less intimidating."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_SNEAK,
                TRUE,
                "You feel less stealthy.\n\r",
                "$n stops sneaking about."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_SWIM,
                TRUE,
                "You suddenly forget how to swim!\n\r",
                "$n forgets how to swim!"))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_PRAYER_PLAGUE,
                TRUE,
                "You are no longer affected by the plague prayer.\n\r",
                "$n seems a LOT less sickly."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_NON_CORPOREAL,
                TRUE,
                "You return to your corporeal form.\n\r",
                "$n returns to $s corporeal form."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETECT_EVIL,
                TRUE,
                "<124>The red in your vision disappears.<0>\n\r",
                "<124>$n can no longer detect evil.<0>"))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETECT_INVIS,
                TRUE,
                "You no longer see invisible objects.\n\r",
                "$n can no longer see invisible objects."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETECT_GOOD,
                TRUE,
                "<222>The yellow in your vision disappears.<0>\n\r",
                "<222>$n can no longer detect goodness.<0>"))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETECT_MAGIC,
                TRUE,
                "<27>The blue in your vision disappears.<0>\n\r",
                "<27>$n can no longer detect magic.<0>"))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETECT_HIDDEN,
                TRUE,
                "You feel less aware of your surroundings.\n\r",
                "$n seems less aware of $s surroundings."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETECT_TRAPS,
                TRUE,
                "You feel less perspicacious.\n\r",
                "$n seems less perspicacious."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETECT_CURSE,
                TRUE,
                "You no longer feel an affinity for the accursed.\n\r",
                "$n seems less attuned to the accursed."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_DETECT_SNEAK,
                TRUE,
                "You feel less observant.\n\r",
                "$n seems less observant."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_INFRARED,
                TRUE,
                "<197>You no longer see in the dark.<0>\n\r",
                "$n can no longer see in the dark."))
        {
                return;
        }

        if (dispel_raw_affect(
                ch,
                victim,
                level,
                AFF_CONFUSION,
                TRUE,
                "You feel less confused.\n\r",
                "$n no longer looks quite so confused."))
        {
                return;
        }

        if (affect_bit_has_raw_source(victim, AFF_EYE_TRAUMA)
        &&  IS_IMMORTAL(ch))
        {
                affect_strip(
                    victim,
                    gsn_eye_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_EYE_TRAUMA);

                send_to_char(
                    "Your eyes are miraculously healed!\n\r",
                    victim);

                act(
                    "$n's eyes are miraculously healed!",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);

                return;
        }

        if (affect_bit_has_raw_source(victim, AFF_HEAD_TRAUMA)
        &&  IS_IMMORTAL(ch))
        {
                affect_strip(
                    victim,
                    gsn_head_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_HEAD_TRAUMA);

                send_to_char(
                    "Your brain injury is miraculously healed!\n\r",
                    victim);

                act(
                    "$n's brain injury is miraculously healed!",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);

                return;
        }

        if (affect_bit_has_raw_source(victim, AFF_ARM_TRAUMA)
        &&  IS_IMMORTAL(ch))
        {
                affect_strip(
                    victim,
                    gsn_arm_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_ARM_TRAUMA);

                send_to_char(
                    "Your arms are miraculously healed!\n\r",
                    victim);

                act(
                    "$n's arms are miraculously healed!",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);

                return;
        }

        if (affect_bit_has_raw_source(victim, AFF_LEG_TRAUMA)
        &&  IS_IMMORTAL(ch))
        {
                affect_strip(
                    victim,
                    gsn_leg_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_LEG_TRAUMA);

                send_to_char(
                    "Your legs are miraculously healed!\n\r",
                    victim);

                act(
                    "$n's legs are miraculously healed!",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);

                return;
        }

        if (affect_bit_has_raw_source(victim, AFF_HEART_TRAUMA)
        &&  IS_IMMORTAL(ch))
        {
                affect_strip(
                    victim,
                    gsn_heart_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_HEART_TRAUMA);

                send_to_char(
                    "Your heart stops bleeding and is miraculously healed!\n\r",
                    victim);

                act(
                    "$n's heart is miraculously healed!",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);

                return;
        }

        if (affect_bit_has_raw_source(victim, AFF_TAIL_TRAUMA)
        &&  IS_IMMORTAL(ch))
        {
                affect_strip(
                    victim,
                    gsn_tail_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_TAIL_TRAUMA);

                send_to_char(
                    "Your tail is miraculously healed!\n\r",
                    victim);

                act(
                    "$n's tail is miraculously healed!",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);

                return;
        }

        if (affect_bit_has_raw_source(victim, AFF_TORSO_TRAUMA)
        &&  IS_IMMORTAL(ch))
        {
                affect_strip(
                    victim,
                    gsn_torso_trauma);

                affect_strip_raw_bit(
                    victim,
                    AFF_TORSO_TRAUMA);

                send_to_char(
                    "Your torso is miraculously healed!\n\r",
                    victim);

                act(
                    "$n's torso is miraculously healed!",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);

                return;
        }

        send_to_char(
            "Your spell was ineffective.\n\r",
            ch);

        return;
}

void spell_dispel_magic(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_affect_count = spell_support_affect_count(victim);
        unsigned long int old_affected_by = victim->affected_by;

        apply_dispel_magic(sn, level, ch, vo);

        if (spell_support_affect_count(victim) < old_affect_count
        ||  (old_affected_by & ~victim->affected_by) != 0)
        {
                credit_group_support(ch, victim);
        }
}

void spell_dispel_evil(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        if (!IS_NPC(ch) && IS_EVIL(ch))
        {
                send_to_char("You are too EVIL to cast this.\n\r", ch);
                return;
        }

        /* Good or neutral alignment does not shelter an undead target. */
        if (IS_GOOD(victim) && !IS_UNDEAD(victim))
        {
                act("God protects $N.", ch, NULL, victim, TO_ROOM);
                return;
        }

        if (IS_NEUTRAL(victim) && !IS_UNDEAD(victim))
        {
                act("$N does not seem to be affected.", ch, NULL, victim, TO_CHAR);
                return;
        }

        dam = dice(level, 4) + level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
        return;
}

void spell_earthquake(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        ROOM_INDEX_DATA *room;
        int deaths = action_deaths(ch);

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;

        send_to_char("The earth trembles beneath your feet!\n\r", ch);
        act("$c makes the earth tremble and shiver!", ch, NULL, NULL, TO_ROOM);

        for (vch = char_list; vch; vch = vch->next)
        {
                if (!action_character_in_room(ch, room, deaths))
                        break;
                if (vch->deleted || !vch->in_room)
                        continue;

                if (vch->in_room == room)
                {
                        if (vch == ch->mount || is_group_members_mount(vch, ch) || is_same_group(vch, ch))
                                continue;

                        if (!mob_interacts_players(vch))
                                continue;

                        if (vch != ch && (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch)))
                        {
                                if (IS_NPC(vch) && vch->rider && is_safe(ch, vch))
                                        continue;

                                damage(ch, vch, dice(level, 4) + level, sn, FALSE);
                        }

                        continue;
                }

                if (vch->in_room->area == room->area)
                {
                        send_to_char("The earth trembles and shivers.\n\r", vch);
                        if (!IS_NPC(vch) && IS_AWAKE(vch) && number_percent() < 50)
                        {
                                send_to_char("The tremor causes you to lose your equilibrium.\n\r", vch);
                                vch->position = POS_RESTING;
                                update_pos(vch);
                        }
                }
        }
}

void spell_enchant_weapon(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        AFFECT_DATA *paf;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_ENCHANT_WEAPON + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (obj->wear_loc != WEAR_NONE || obj->item_type != ITEM_WEAPON
            || object_is_magical(obj) || obj->affected)
        {
                send_to_char("That item cannot be enchanted.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You've forgotten how to enchant objects.\n\r", ch);
                return;
        }

        if (!affect_free)
        {
                paf = alloc_perm(sizeof(*paf));
        }
        else
        {
                paf = affect_free;
                affect_free = affect_free->next;
        }

        if (in_sc_room)
                send_to_char("{MYour use of spellcrafting resources increases the power of your enchantment!{x\n\r", ch);

        paf->type = sn;
        paf->duration = -1;
        paf->location = APPLY_HITROLL;
        paf->modifier = (in_sc_room) ? ((level * mod_room_bonus) / (5 * 100)) : level / 5;
        paf->bitvector = 0;
        paf->next = obj->affected;
        obj->affected = paf;

        if (!affect_free)
        {
                paf = alloc_perm(sizeof(*paf));
        }
        else
        {
                paf = affect_free;
                affect_free = affect_free->next;
        }

        paf->type = sn;
        paf->duration = -1;
        paf->location = APPLY_DAMROLL;
        paf->modifier = (in_sc_room) ? ((level * mod_room_bonus) / (10 * 100)) : level / 10;
        paf->bitvector = 0;
        paf->next = obj->affected;
        obj->affected = paf;
        obj->level = UMAX(ch->level, obj->level + 1);

        if (IS_GOOD(ch))
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_EVIL);
                act("<45>$p glows blue.<0>", ch, obj, NULL, TO_CHAR);
        }
        else if (IS_EVIL(ch))
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_GOOD);

                act("<160>$p glows red.<0>", ch, obj, NULL, TO_CHAR);
        }
        else
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_EVIL);
                SET_BIT(obj->extra_flags, ITEM_ANTI_GOOD);
                act("<227>$p glows yellow.<0>", ch, obj, NULL, TO_CHAR);
        }

        SET_BIT(obj->extra_flags, ITEM_MAGIC);
}

/*
 * Drain XP, MANA, HP.
 * Caster gains HP.
 */
void spell_energy_drain(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        ROOM_INDEX_DATA *room;
        int source_deaths, victim_deaths;
        int dam;

        if (IS_UNDEAD(victim))
        {
                level = URANGE(1, level, MAX_LEVEL);
                restore_undead_energy(ch, victim, 3 * level + 30, TRUE);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects have no life force to drain.\n\r", ch);
                return;
        }
        if (saves_resistance_effect(
                ch, level, victim, skill_table[sn].res_type))
        {
                damage(ch, victim, 0, sn, FALSE);
                return;
        }

        room = ch->in_room;
        source_deaths = action_deaths(ch);
        victim_deaths = action_deaths(victim);
        send_to_char("{RYou drain life force from your victim!\n\r{x", ch);
        ch->alignment = UMAX(-1000, ch->alignment - 200);
        check_worn_alignment(ch);
        if (!action_character_in_room(ch, room, source_deaths)
        ||  !action_character_in_room(victim, room, victim_deaths))
                return;

        dam = UMAX(1, level / 2);
        if (IS_NPC(ch)
        &&  (mob_has_special(ch, spec_lookup("spec_wight"))
          || mob_has_special(ch, spec_lookup("spec_wraith"))
          || mob_has_special(ch, spec_lookup("spec_spectre"))))
        {
                /* Keep the existing small scar component on these creatures. */
                damage_with_aggravated_component(
                    ch, victim, dam, sn, FALSE, 100, 2, 5);
        }
        else
                damage(ch, victim, dam, sn, FALSE);

        if (action_character_in_room(ch, room, source_deaths)
        &&  action_character_in_room(victim, room, victim_deaths))
                add_drained_stack(victim);
        return;
}

void spell_entrapment(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_safe(ch, victim))
                return;

        if (victim->fighting
        ||  saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                send_to_char("Your entrapment fails.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_HOLD))
        {
                send_to_char("They are already held.\n\r", ch);
                return;
        }

        af.type = sn;
        af.duration = level / 20;

        af.location = APPLY_HITROLL;
        af.modifier = -8;
        af.bitvector = AFF_HOLD;
        affect_to_char(victim, &af);

        af.location = APPLY_MOVE;
        af.modifier = (ch->level * -5);
        af.bitvector = AFF_NO_RECALL;
        affect_to_char(victim, &af);

        act("You successfully immobilise $N in your stasis field.", ch, NULL, victim, TO_CHAR);
        act("A stasis field surrounds you, preventing you from moving.",
            ch, NULL, victim, TO_VICT);
        act("A stasis field forms around $N, preventing $m from moving.",
            ch, NULL, victim, TO_ROOM);

        check_group_bonus(ch, victim);

        return;
}

void spell_fireball(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 6);

        if (has_elemental_resistance(victim, gsn_resist_heat) || saves_spell(ch, level, victim))
                dam /= 2;

        if (spell_attack_number == 1)
        {
                act("You conjure a fireball and hurl it towards $N!", ch, NULL, victim, TO_CHAR);
                act("$c conjures a fireball and hurls it towards $N!", ch, NULL, victim, TO_NOTVICT);
        }

        if (sn == gsn_breathe)
                damage_with_resistance_types(
                    ch, victim, dam, sn, FALSE,
                    skill_table[sn].res_type | RES_FIRE);
        else
                damage(ch, victim, dam, sn, FALSE);
}

/* Use the class version for old saves, training and crafting. Cast uses the spell's own name. */
int class_fireshield(CHAR_DATA *ch, int sn)
{
        if (sn != gsn_fireshield || IS_NPC(ch))
                return sn;

        if (ch->sub_class == SUB_CLASS_INFERNALIST)
                return gsn_malefic_immolation;

        if (ch->class == CLASS_CLERIC && ch->sub_class == SUB_CLASS_NONE)
                return gsn_seraphic_mantle;

        return sn;
}

/*
 * There is one flame shield. A later equipment or form provider stays
 * attached to its source so it can take over when the cast spell ends.
 */
int active_fireshield(CHAR_DATA *ch)
{
        AFFECT_DATA *paf;

        if (!IS_AFFECTED(ch, AFF_FLAMING))
                return -1;

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted || !(paf->bitvector & AFF_FLAMING))
                        continue;
                if (paf->type == gsn_seraphic_mantle || paf->type == gsn_malefic_immolation)
                        return paf->type;
        }

        return gsn_fireshield;
}

bool fireshield_provider_hidden(CHAR_DATA *ch, AFFECT_DATA *paf)
{
        return paf->type == gsn_fireshield
            && paf->source_type != AFFECT_SOURCE_NONE
            && active_fireshield(ch) != gsn_fireshield;
}

const char *affect_status_name(CHAR_DATA *ch, AFFECT_DATA *paf)
{
        if (paf->type == gsn_seraphic_mantle || paf->type == gsn_malefic_immolation)
                return skill_table[paf->type].name;

        return affect_bit_name_nice(affect_effective_bits(ch, paf));
}

bool fireshield_fades(CHAR_DATA *ch, int sn)
{
        const char *room;

        if (sn == gsn_seraphic_mantle)
                room = "<203>The sacred flames around $n rise and fade.<0>";
        else if (sn == gsn_malefic_immolation)
                room = "<88>The flames surrounding $n slither back into $s shadow.<0>";
        else
                return FALSE;

        send_to_char(skill_table[sn].msg_off, ch);
        send_to_char("\n\r", ch);
        act(room, ch, NULL, NULL, TO_ROOM);
        return TRUE;
}

void spell_fireshield(int sn, int level, CHAR_DATA *ch, void *vo)
{
        AFFECT_DATA af;
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (spell_status_already_present(ch, victim, sn, AFF_FLAMING, TRUE))
                return;

        af.type = sn;
        af.duration = number_fuzzy(level / 12);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_FLAMING;
        affect_to_char(victim, &af);

        if (sn == gsn_seraphic_mantle)
        {
                send_to_char("<203>A mantle of sacred flame descends upon you.<0>\n\r", victim);
                act("<203>$c is wreathed in the sacred flames of the seraphim.<0>", victim, NULL, NULL, TO_ROOM);
        }
        else if (sn == gsn_malefic_immolation)
        {
                send_to_char("<88>Writhing tendrils of black flame coil about your flesh.<0>\n\r", victim);
                act("<88>$c's shadow erupts into black flames that hungrily envelop $m.<0>", victim, NULL, NULL, TO_ROOM);
        }
        else
        {
                send_to_char("<196>A flaming aura forms around you!<0>\n\r", victim);
                act("<196>The air around $n's form bursts into flame!<0>", victim, NULL, NULL, TO_ROOM);
        }
}

void spell_flamestrike(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4);
        dam += level * 2;

        if (has_elemental_resistance(victim, gsn_resist_heat) || saves_spell(ch, level, victim))
                dam /= 2;

        if (spell_attack_number == 1)
        {
                act("You channel holy fire from $D!", ch, NULL, victim, TO_CHAR);
                act("$c channels holy fire from $s god!", ch, NULL, victim, TO_NOTVICT);
        }

        damage(ch, victim, dam, sn, FALSE);
}

void spell_faerie_fire(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_FAERIE_FIRE) && (ch != victim))
        {
                send_to_char("They are already surrounded by a pink outline.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_FAERIE_FIRE) && (ch == victim))
        {
                return;
        }

        af.type = sn;
        af.duration = level;
        af.location = APPLY_AC;
        af.modifier = 2 * level;
        af.bitvector = AFF_FAERIE_FIRE;
        affect_to_char(victim, &af);

        send_to_char("<168>You are surrounded by a pink outline.<0>\n\r", victim);
        act("<168>$n is surrounded by a pink outline.<0>", victim, NULL, NULL, TO_ROOM);

        check_group_bonus(ch, victim);

        return;
}

void spell_faerie_fog(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *ich;
        bool was_concealed;

        send_to_char(
            "You conjure a cloud of {Mpurple smoke{x!\n\r",
            ch);

        act(
            "$n conjures a cloud of purple smoke.",
            ch,
            NULL,
            NULL,
            TO_ROOM);

        for (ich = ch->in_room->people; ich; ich = ich->next_in_room)
        {
                if (!mob_interacts_players(ich))
                        continue;

                if (ich == ch || saves_spell(ch, level, ich))
                        continue;

                was_concealed =
                    IS_AFFECTED(ich, AFF_HIDE)
                    || IS_AFFECTED(ich, AFF_INVISIBLE)
                    || IS_AFFECTED(ich, AFF_SNEAK);

                /*
                 * Ordinary spell/skill providers are stripped normally.
                 */
                affect_strip(ich, gsn_hide);
                affect_strip(ich, gsn_chameleon_power);
                affect_strip(ich, gsn_invis);
                affect_strip(ich, gsn_mass_invis);
                affect_strip(ich, gsn_sneak);
                affect_strip(ich, gsn_shadow_form);

                /*
                 * Faerie Fog historically reveals raw/intrinsic stealth too.
                 * Explicit form/equipment/set AFFECT_DATA providers survive.
                 */
                affect_strip_raw_bit(
                    ich,
                    AFF_HIDE);

                affect_strip_raw_bit(
                    ich,
                    AFF_INVISIBLE);

                affect_strip_raw_bit(
                    ich,
                    AFF_SNEAK);

                if (was_concealed
                &&  !IS_AFFECTED(ich, AFF_HIDE)
                &&  !IS_AFFECTED(ich, AFF_INVISIBLE)
                &&  !IS_AFFECTED(ich, AFF_SNEAK))
                {
                        act(
                            "$n is revealed!",
                            ich,
                            NULL,
                            NULL,
                            TO_ROOM);

                        send_to_char(
                            "You are revealed!\n\r",
                            ich);
                }
        }

        return;
}

void spell_fly(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                gsn_fly,
                AFF_FLYING,
                TRUE))
        {
                return;
        }

        af.type = gsn_fly;
        af.duration = level + 3;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_FLYING;
        affect_to_char(victim, &af);

        if (IS_SET(victim->act, PLR_FALLING))
        {
                send_to_char("Your descent slows and stops--you are no longer falling!\n\r", victim);
                act("$n stops falling and rises back into the air.", victim, NULL, NULL, TO_ROOM);
                REMOVE_BIT(victim->act, PLR_FALLING);
        }
        else
        {
                send_to_char("The sensation of gravity leaves your body.\n\r", victim);
                act("$n seems no longer to be affected by gravity.", victim, NULL, NULL, TO_ROOM);
        }

        if (ch != victim)
                credit_group_support(ch, victim);

        return;
}

/*
 * Check the finished template before a summoning spell creates anything.
 */
static MOB_INDEX_DATA *summon_template_for_room(CHAR_DATA *ch, int mob_vnum)
{
        MOB_INDEX_DATA *index;

        if (!ch || ch->deleted || !ch->in_room)
                return NULL;

        index = get_mob_index(mob_vnum);
        if (!index)
        {
                bug("Summoning: missing mobile vnum %d.", mob_vnum);
                send_to_char("The summoning fails; no creature appears.\n\r", ch);
                return NULL;
        }

        if (!room_allows_spawn(index, ch->in_room))
        {
                send_to_char(IS_SET(index->act, ACT_AQUATIC) && !room_is_water(ch->in_room)
                    ? "That creature needs water. The summoning fails.\n\r"
                    : "The room's ward prevents the summoning.\n\r", ch);
                return NULL;
        }

        return index;
}

void spell_gate(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA     *gch;
        CHAR_DATA     *mob;
        MOB_INDEX_DATA *pMobIndex;
        int            mob_vnum;
        int            npccount = 0;
        int            pccount = 0;

        if (!ch || ch->deleted || !ch->in_room)
                return;

        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
        {
                if (IS_NPC(gch) && !IS_AFFECTED(gch, AFF_CHARM))
                        npccount++;

                if (!IS_NPC(gch)
                ||  (IS_NPC(gch) && IS_AFFECTED(gch, AFF_CHARM)))
                        pccount++;
        }

        switch (ch->in_room->sector_type)
        {
        case SECT_DESERT:
                mob_vnum = MOB_VNUM_DESERT_DJINN;

                if (CAN_SPEAK(ch))
                        do_say(ch, "{YCome forth, spirit of the scorching wastes!{x");
                break;

        case SECT_WATER_SWIM:
        case SECT_WATER_NOSWIM:
        case SECT_UNDERWATER:
        case SECT_UNDERWATER_GROUND:
                mob_vnum = MOB_VNUM_WATER_GUARDIAN;

                if (CAN_SPEAK(ch))
                        do_say(ch, "{CCome forth, spirit of the fathomless waters!{x");
                break;

        case SECT_AIR:
                mob_vnum = MOB_VNUM_AIR_SPIRIT;

                if (CAN_SPEAK(ch))
                        do_say(ch, "{WCome forth, spirit of the howling winds!{x");
                break;

        default:
                mob_vnum = MOB_VNUM_VAMPIRE;

                if (CAN_SPEAK(ch))
                        do_say(ch, "{RCome brothers! Join me in this glorious bloodbath!{x");
                break;
        }

        /* The spoken call can run a mob program, so check the current room. */
        pMobIndex = summon_template_for_room(ch, mob_vnum);
        if (!pMobIndex)
                return;

        mob = create_mobile(pMobIndex);

        /*
         * Tweaked slightly to make spell a little more dangerous.
         * 9/4/15 --Owl
         */
        mob->level = ch->level - 7;
        mob->max_hit = mob->level * 8
                     + number_range(mob->level * mob->level / 4,
                                    mob->level * mob->level);
        mob->hit = effective_max_hit(mob);

        char_to_room(mob, ch->in_room);
        return;
}

/*
 * Spell for mega1.are from Glop/Erkenbrand.
 */
void spell_general_purpose(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 6);

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
        return;
}

void spell_giant_strength(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("An object has no strength for you to increase.\n\r", ch);
                return;
        }

        if (is_affected(victim, gsn_giant_strength) || is_affected(victim, gsn_enhanced_strength))
                return;

        af.type = sn;
        af.duration = level;
        af.location = APPLY_STR;
        af.modifier = 1 + (level >= 18) + (level >= 25);
        af.bitvector = 0;
        affect_to_char(victim, &af);

        if (ch != victim)
        {
                send_to_char("You strengthen them.\n\r", ch);
                credit_group_support(ch, victim);
        }

        send_to_char("You feel stronger.\n\r", victim);
        return;
}

void spell_harm(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        if (saves_spell(ch, level, victim))
                dam = 50;
        else
                dam = 100;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_heal(int sn, int level, CHAR_DATA *ch, void *vo)
{
        char wound[100];
        char buf[MAX_STRING_LENGTH];
        int percent;

        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int heal = (int)holy_healing_amount(sn, victim, 100);
        int old_hit = victim->hit;
        bool was_confused = IS_AFFECTED(victim, AFF_CONFUSION) != 0;

        if (positive_healing_harms_undead(sn, level, ch, victim, heal))
                return;

        if (IS_NPC(victim))
        {
                if (IS_SET(victim->act, ACT_NO_HEAL))
                        return;
        }

        if (victim == ch->fighting)
                return;

        if (victim->hit > effective_max_hit(victim))
                return;

        if (holy_burns_prevent_healing(ch, victim))
                return;
        heal_hit_points(victim, heal);

        update_pos(victim);

        if (IS_AFFECTED(victim, AFF_CONFUSION)
        &&  is_affected(victim, gsn_confusion))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_CONFUSION);

                affect_strip(
                    victim,
                    gsn_confusion);

                send_to_char(
                    "You feel less confused.\n\r",
                    victim);
        }

        if (IS_AFFECTED(victim, AFF_CONFUSION)
        &&  is_affected(victim, gsn_confusion))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_CONFUSION);

                affect_strip(
                    victim,
                    gsn_confusion);

                send_to_char(
                    "You feel less confused.\n\r",
                    victim);
        }

        if (ch != victim)
        {
                if (effective_max_hit(victim) > 0)
                        percent = victim->hit * 100 / effective_max_hit(victim);
                else
                        percent = -1;

                if (!IS_INORGANIC(victim))
                {
                        if (percent >= 100)
                                sprintf(wound, "is in excellent condition.");
                        else if (percent >= 90)
                                sprintf(wound, "has a few scratches.");
                        else if (percent >= 75)
                                sprintf(wound, "has some small wounds and bruises.");
                        else if (percent >= 50)
                                sprintf(wound, "has quite a few wounds.");
                        else if (percent >= 30)
                                sprintf(wound, "has some big nasty wounds and scratches.");
                        else if (percent >= 15)
                                sprintf(wound, "looks pretty hurt.");
                        else if (percent >= 0)
                                sprintf(wound, "is in awful condition.");
                        else
                                sprintf(wound, "is bleeding to death!");
                }
                else
                {
                        if (percent >= 100)
                                sprintf(wound, "is in perfect condition.");
                        else if (percent >= 90)
                                sprintf(wound, "is slightly damaged.");
                        else if (percent >= 80)
                                sprintf(wound, "has a few signs of damage.");
                        else if (percent >= 70)
                                sprintf(wound, "has noticeable damage.");
                        else if (percent >= 60)
                                sprintf(wound, "is moderately damaged.");
                        else if (percent >= 50)
                                sprintf(wound, "has taken a lot of damage.");
                        else if (percent >= 40)
                                sprintf(wound, "has very significant damage.");
                        else if (percent >= 30)
                                sprintf(wound, "is very heavily damaged.");
                        else if (percent >= 20)
                                sprintf(wound, "is ruinously damaged.");
                        else if (percent >= 10)
                                sprintf(wound, "is on the brink of destruction.");
                        else
                                sprintf(wound, "is beyond saving.");
                }

                sprintf(
                    buf,
                    "%s %s \n\r",
                    IS_NPC(victim)
                        ? victim->short_descr
                        : victim->name,
                    wound);

                send_to_char(buf, ch);
                send_to_char("Ok.\n\r", ch);

                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  is_same_group(ch, victim)
                &&  (victim->hit > old_hit
                ||   (was_confused && !IS_AFFECTED(victim, AFF_CONFUSION))))
                {
                        ch->pcdata->group_support_bonus += 1;
                }
        }
        send_to_char(
            "<229>A w<228>ar<227>m f<226>ee<220>li<226>ng "
            "<227>fi<228>ll<229>s y<228>ou<227>r b<226>od"
            "<220>y.<0>\n\r",
            victim);

        return;
}

void spell_power_heal(int sn, int level, CHAR_DATA *ch, void *vo)
{
        char wound[100];
        char buf[MAX_STRING_LENGTH];
        int percent;

        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int heal = (int)holy_healing_amount(sn, victim, 300);
        int old_hit = victim->hit;
        bool was_confused = IS_AFFECTED(victim, AFF_CONFUSION) != 0;

        if (positive_healing_harms_undead(sn, level, ch, victim, heal))
                return;

        if (IS_NPC(victim))
        {
                if (IS_SET(victim->act, ACT_NO_HEAL))
                        return;
        }

        if (victim == ch->fighting)
                return;

        if (victim->hit > effective_max_hit(victim))
                return;

        if (holy_burns_prevent_healing(ch, victim))
                return;
        heal_hit_points(victim, heal);

        update_pos(victim);

        if (IS_AFFECTED(victim, AFF_CONFUSION)
        &&  is_affected(victim, gsn_confusion))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_CONFUSION);

                affect_strip(
                    victim,
                    gsn_confusion);

                send_to_char(
                    "You feel less confused.\n\r",
                    victim);
        }

        if (IS_AFFECTED(victim, AFF_CONFUSION)
        &&  is_affected(victim, gsn_confusion))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_CONFUSION);

                affect_strip(
                    victim,
                    gsn_confusion);

                send_to_char(
                    "You feel less confused.\n\r",
                    victim);
        }

        if (ch != victim)
        {
                if (effective_max_hit(victim) > 0)
                        percent = victim->hit * 100 / effective_max_hit(victim);
                else
                        percent = -1;

                if (!IS_INORGANIC(victim))
                {
                        if (percent >= 100)
                                sprintf(wound, "is in excellent condition.");
                        else if (percent >= 90)
                                sprintf(wound, "has a few scratches.");
                        else if (percent >= 75)
                                sprintf(wound, "has some small wounds and bruises.");
                        else if (percent >= 50)
                                sprintf(wound, "has quite a few wounds.");
                        else if (percent >= 30)
                                sprintf(wound, "has some big nasty wounds and scratches.");
                        else if (percent >= 15)
                                sprintf(wound, "looks pretty hurt.");
                        else if (percent >= 0)
                                sprintf(wound, "is in awful condition.");
                        else
                                sprintf(wound, "is bleeding to death!");
                }
                else
                {
                        if (percent >= 100)
                                sprintf(wound, "is in perfect condition.");
                        else if (percent >= 90)
                                sprintf(wound, "is slightly damaged.");
                        else if (percent >= 80)
                                sprintf(wound, "has a few signs of damage.");
                        else if (percent >= 70)
                                sprintf(wound, "has noticeable damage.");
                        else if (percent >= 60)
                                sprintf(wound, "is moderately damaged.");
                        else if (percent >= 50)
                                sprintf(wound, "has taken a lot of damage.");
                        else if (percent >= 40)
                                sprintf(wound, "has very significant damage.");
                        else if (percent >= 30)
                                sprintf(wound, "is very heavily damaged.");
                        else if (percent >= 20)
                                sprintf(wound, "is ruinously damaged.");
                        else if (percent >= 10)
                                sprintf(wound, "is on the brink of destruction.");
                        else
                                sprintf(wound, "is beyond saving.");
                }

                sprintf(
                    buf,
                    "%s %s \n\r",
                    IS_NPC(victim)
                        ? victim->short_descr
                        : victim->name,
                    wound);

                send_to_char(buf, ch);
        }

        if (ch != victim)
        {
                send_to_char("Ok.\n\r", ch);
                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  is_same_group(ch, victim)
                &&  (victim->hit > old_hit
                ||   (was_confused && !IS_AFFECTED(victim, AFF_CONFUSION))))
                {
                        ch->pcdata->group_support_bonus += 1;
                }
        }

        send_to_char(
            "A pulse of energy surges through your body.\n\r",
            victim);

        return;
}

/*
 * Ignores pickproofs, but can't unlock containers. -- Altrag 17/2/96
 */
void spell_knock(int sn, int level, CHAR_DATA *ch, void *vo)
{
        char arg[MAX_STRING_LENGTH];
        EXIT_DATA *pexit;
        EXIT_DATA *pexit_rev;
        ROOM_INDEX_DATA *to_room;
        int door;

        one_argument(target_name, arg);

        if (arg[0] == '\0')
        {
                send_to_char("What do you want to try and unlock?\n\r", ch);
                return;
        }

        /*
         * shouldn't know why it didn't work, and shouldn't work on pickproof
         * exits.  -Thoric
         */

        if ((door = find_door(ch, arg)) >= 0)
        {
                pexit = ch->in_room->exit[door];

                if (!IS_SET(pexit->exit_info, EX_CLOSED) || !IS_SET(pexit->exit_info, EX_LOCKED) || IS_SET(pexit->exit_info, EX_BASHPROOF))
                {
                        send_to_char("The door resists your magic.\n\r", ch);
                        return;
                }

                REMOVE_BIT(pexit->exit_info, EX_LOCKED);
                send_to_char("Your magic bursts the lock open.\n\r", ch);

                if ((to_room = pexit->to_room) && (pexit_rev = to_room->exit[directions[door].reverse]) && pexit_rev->to_room == ch->in_room)
                        REMOVE_BIT(pexit_rev->exit_info, EX_LOCKED);
                return;
        }
}

/*
 * Spell for mega1.are from Glop/Erkenbrand.
 */
void spell_high_explosive(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 6);

        bool saved = saves_spell(ch, level, victim);
        concussive_damage(ch, victim, saved ? dam / 2 : dam, sn, saved ? 0 : 15);
        return;
}

void spell_identify(int sn, int level, CHAR_DATA *ch, void *vo)
{
        /*
         *  Rewritten by Gezhp, 2000
         */

        OBJ_DATA *obj = (OBJ_DATA *)vo;
        AFFECT_DATA *paf;
        int j, list[50];
        unsigned long int i, k;
        char buf[MAX_STRING_LENGTH];
        char tmp[MAX_STRING_LENGTH];
        OBJSET_INDEX_DATA *pObjSetIndex;
        int p_qu;
        int p_ab;
        int p_sp;

        const char *type[MAX_ITEM_TYPE + 1] =
            {
                "something strange", "a light source", "a scroll",
                "a wand", "a staff", "a weapon",
                "a digging implement", "something strange", "treasure",
                "a piece of armour", "a potion", "something strange",
                "a piece of furniture", "a piece of trash", "something strange",
                "a container", "something strange", "a drink container",
                "a key", "food", "money",
                "something strange", "a boat", "a corpse",
                "a corpse", "a fountain", "a pill",
                "some climbing equipment", "some paint",
                "something strange", "an anvil", "an auction ticket",
                "a special clan artefact", "a magical portal",
                "some poison powder", "a lockpick", "a musical instrument",
                "an armourer's hammer", "some mithril", "a whetstone",
                "a crafting tool", "a magical crafting tool", "a turret module",
                "a forge", "an arrestor unit", "a driver unit",
                "a reflector unit", "a shield unit",
                "a defensive turret module", "a turret", "a combat pulse",
                "a defensive pulse", "a pipe", "a pipe cleaner",
                "a smokeable substance", "remains"};

        const char *extras[MAX_BITS] =
            {
                "glows faintly", "emits a low humming noise",
                "?", "?", "is evil",
                "is invisible", "has a magical aura", "cannot be dropped",
                "has been blessed", "?", "?",
                "?",
                "cannot be removed", "?", "is coated in poison",
                "?", "?", "?",
                "?", "?", "is a vorpal weapon",
                "?", "?", "is bloodthirsty",
                "has been sharpened", "has been forged", "is a body part",
                "can be used as a lance", "?",
                "?", "can be used as a bow", "has an undead nature",
                "is made wholly or partly of cold iron",
                "is made wholly or partly of silver", "?",
                "?", "?", "?",
                "?", "?", "contains no usable blood",
                "contains no harvestable soul", "serves as a holy focus", "?",
                "?", "?", "?",
                "?", "?", "?",
                "?", "?", "?",
                "?", "?", "?",
                "?", "?", "?",
                "?", "?", "is cursed",
                "?", "?"};

        const long unsigned int class_restrictions[MAX_CLASS] =
            {
                ITEM_ANTI_MAGE, ITEM_ANTI_CLERIC, ITEM_ANTI_THIEF,
                ITEM_ANTI_WARRIOR, ITEM_ANTI_PSIONIC, ITEM_ANTI_SHAPE_SHIFTER,
                ITEM_ANTI_BRAWLER, ITEM_ANTI_RANGER, ITEM_ANTI_SMITHY};

        const int align_restriction_bits[3] =
            {
                ITEM_ANTI_GOOD, ITEM_ANTI_NEUTRAL, ITEM_ANTI_EVIL};

        const char *align_restriction_names[3] =
            {
                "good", "neutral", "evil"};

        const char *pipe_quality_description[8] =
            {
                "appalling", "very poor", "subpar",
                "mediocre", "decent", "superior",
                "exceptional", "absolute masterwork"};

        const char *pipe_abrasiveness_description[7] =
            {
                "silken", "mellow", "balanced",
                "hearty", "gritty", "coarse",
                "very abrasive"};

        const char *pipe_speed_description[5] =
            {
                "speedy", "rapid", "brisk",
                "deliberate", "languid"};

        const char *wear_slots[18] =
            {
                "?", "is worn on the fingers",
                "is worn about the neck", "is worn on the body",
                "is worn on the head", "is worn on the legs",
                "is worn on the feet", "is worn on the hands",
                "is worn on the arms", "is used as a shield",
                "is worn about the body", "is worn around the waist",
                "is worn on the wrist", "?",
                "is held in the hands", "floats about your head",
                "is worn as a belt pouch", "?"};

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You can't remember how to identify objects.\n\r", ch);
                return;
        }

        /*
         *  Name and type
         */

        sprintf(buf, "You determine that {W%s{x is %s.\n\r",
                obj->short_descr,
                (obj->item_type < 0 || obj->item_type >= MAX_ITEM_TYPE + 1)
                    ? "something strange"
                    : type[obj->item_type]);
        send_paragraph_to_char(buf, ch, 4);

        /*
         *  Wear position if sensible
         */
        for (j = 1, i = 2; j < 18; j++, i *= 2)
        {
                if ((obj->wear_flags & i) && strcmp(wear_slots[j], "?"))
                {
                        sprintf(buf, "It %s.\n\r", wear_slots[j]);
                        send_to_char(buf, ch);
                        break;
                }
        }

        /*
         *  Any extra flags
         */
        i = 0;
        for (j = 0, k = 1; j < MAX_BITS; j++, k *= 2)
        {
                if ((k == ITEM_MAGIC ? object_is_magical(obj) : (k & obj->extra_flags))
                    && strcmp(extras[j], "?"))
                        list[i++] = j;
        }
        if (i)
        {
                sprintf(buf, "{cIt");
                for (j = 0; j < i; j++)
                {
                        if (j == i - 1 && j)
                                strcat(buf, " and");
                        else if (j)
                                strcat(buf, ",");
                        sprintf(tmp, " %s", extras[list[j]]);
                        strcat(buf, tmp);
                }
                strcat(buf, ".{x\n\r");
                send_paragraph_to_char(buf, ch, 4);
        }

        /*
         *  Any alignment restrictions
         */
        i = 0;
        for (j = 0; j < 3; j++)
        {
                if (align_restriction_bits[j] & obj->extra_flags)
                        list[i++] = j;
        }
        if (i)
        {
                sprintf(buf, "{cIt cannot be equipped by those of");
                for (j = 0; j < i; j++)
                {
                        if (j == i - 1 && j)
                                strcat(buf, " or");
                        else if (j)
                                strcat(buf, ",");
                        sprintf(tmp, " %s", align_restriction_names[list[j]]);
                        strcat(buf, tmp);
                }
                strcat(buf, " alignment.{x\n\r");
                send_paragraph_to_char(buf, ch, 4);
        }

        /*
         *  Any class restrictions
         */
        i = 0;
        for (j = 0; j < MAX_CLASS; j++)
        {
                if (class_restrictions[j] & obj->extra_flags)
                {
                        list[i++] = j;
                }
        }

        if (i)
        {
                sprintf(buf, "{cIt cannot be used by those of the");
                for (j = 0; j < i; j++)
                {
                        if (j == i - 1 && j)
                                strcat(buf, " or");
                        else if (j)
                                strcat(buf, ",");
                        strcat(buf, " ");
                        strcat(buf, full_class_name(list[j]));
                }
                sprintf(tmp, " class%s.{x\n\r",
                        (i == 1) ? "" : "es");
                strcat(buf, tmp);
                send_paragraph_to_char(buf, ch, 4);
        }

        if IS_SET (obj->extra_flags, ITEM_EGO)
        {
                sprintf(buf, "Specialist enhancements:");
                if (IS_SET(obj->ego_flags, EGO_ITEM_BLOODLUST))
                        strcat(buf, " Bloodlust");
                if (IS_SET(obj->ego_flags, EGO_ITEM_SOUL_STEALER))
                        strcat(buf, " Soul stealer");
                if (IS_SET(obj->ego_flags, EGO_ITEM_FIREBRAND))
                        strcat(buf, " Firebrand");
                if (IS_SET(obj->ego_flags, EGO_ITEM_IMBUED))
                        strcat(buf, " Imbued");
                if (IS_SET(obj->ego_flags, EGO_ITEM_BALANCED))
                        strcat(buf, " Balanced");
                if (IS_SET(obj->ego_flags, EGO_ITEM_BATTLE_TERROR))
                        strcat(buf, " Battle terror");
                if (IS_SET(obj->ego_flags, EGO_ITEM_TURRET))
                        strcat(buf, " Engineer's turret");
                if (IS_SET(obj->ego_flags, EGO_ITEM_TURRET_MODULE))
                        strcat(buf, " Turret module");
                if (IS_SET(obj->ego_flags, EGO_ITEM_CHAINED))
                        strcat(buf, " Chain Attached");
                if (IS_SET(obj->ego_flags, EGO_ITEM_STRENGTHEN))
                        strcat(buf, " Strengthened");
                if (IS_SET(obj->ego_flags, EGO_ITEM_EMPOWERED))
                        strcat(buf, " Empowered");
                if (IS_SET(obj->ego_flags, EGO_ITEM_SERRATED))
                        strcat(buf, " Serrated");
                if (IS_SET(obj->ego_flags, EGO_ITEM_ENGRAVED))
                        strcat(buf, " Engraved");

                strcat(buf, "\n\r");
                send_paragraph_to_char(buf, ch, 4);
        }

        sprintf(buf, "It weighs {W%d{x lbs, is worth {W%d{x copper coins and is level {W%d{x.\n\r",
                obj->weight,
                obj->cost,
                obj->level);
        send_paragraph_to_char(buf, ch, 4);

        /*
         *  Material composition if available
         */
        if (obj->material && obj->material[0] != '\0')
        {
                sprintf(buf, "{cIt is made of {W%s{c.{x\n\r", obj->material);
                send_paragraph_to_char(buf, ch, 4);
        }

        /*
         *  Magnetic property if material contains ferromagnetic elements
         */
        if (is_magnetic(obj))
        {
                sprintf(buf, "{cIt is {Wmagnetic{c.{x\n\r");
                send_paragraph_to_char(buf, ch, 4);
        }

        /*
         *  Item type specific information
         */
        switch (obj->item_type)
        {
        case ITEM_PILL:
        case ITEM_PAINT:
        case ITEM_SCROLL:
        case ITEM_POTION:
                i = 0;
                for (j = 1; j < 4; j++)
                {
                        if (obj->value[j] >= 0 && obj->value[j] < MAX_SKILL)
                                list[i++] = obj->value[j];
                }
                if (i)
                {
                        sprintf(buf, "It contains %slevel {W%d{X spell%s of",
                                (i == 1) ? "a " : "",
                                obj->value[0],
                                (i == 1) ? "" : "s");

                        for (j = 0; j < i; j++)
                        {
                                if (j == i - 1 && j)
                                        strcat(buf, " and");
                                else if (j)
                                        strcat(buf, ",");
                                sprintf(tmp, " '{C%s{x'", skill_table[list[j]].name);
                                strcat(buf, tmp);
                        }
                        strcat(buf, ".\n\r");
                        send_paragraph_to_char(buf, ch, 4);
                }
                break;

        case ITEM_SMOKEABLE:
                i = 0;
                for (j = 1; j < 4; j++)
                {
                        if (obj->value[j] >= 0 && obj->value[j] < MAX_SKILL)
                                list[i++] = obj->value[j];
                }
                if (i)
                {

                        sprintf(buf, "It contains %sspell%s of",
                                (i == 1) ? "a " : "",
                                (i == 1) ? "" : "s");

                        for (j = 0; j < i; j++)
                        {
                                if (j == i - 1 && j)
                                        strcat(buf, " and");
                                else if (j)
                                        strcat(buf, ",");
                                sprintf(tmp, " '{C%s{x'", skill_table[list[j]].name);
                                strcat(buf, tmp);
                        }
                        strcat(buf, ".\n\r");
                        send_paragraph_to_char(buf, ch, 4);

                        sprintf(buf, "You estimate it has {W%d{x use%s left",
                                obj->value[0],
                                (obj->value[0] > 1) ? "s" : "");

                        strcat(buf, ".\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }
                break;

        case ITEM_PIPE_CLEANER:

                if ((obj->value[0] <= 0) ||
                    (obj->value[2] <= 0))
                {
                        sprintf(buf, "It is currently {Wuseless{x, and {Wneeds to be repaired{x by a tinker.");
                }
                else if (((obj->value[2] * 100) / obj->value[3]) < 86)
                {
                        sprintf(buf, "You estimate it has {W%d{x use%s remaining. It would {Wbenefit{x from a tinker's attention.",
                                obj->value[0],
                                (obj->value[0] > 1) ? "s" : "");
                }
                else
                {
                        sprintf(buf, "You estimate it has {W%d{x use%s remaining. It is in {Wgood working order{x.",
                                obj->value[0],
                                (obj->value[0] > 1) ? "s" : "");
                }
                strcat(buf, "\n\r");
                send_paragraph_to_char(buf, ch, 0);
                break;

        case ITEM_WAND:
        case ITEM_STAFF:
        case ITEM_COMBAT_PULSE:
        case ITEM_DEFENSIVE_PULSE:
                if (obj->value[2] == 1 && obj->value[1] == 1)
                        sprintf(buf, "It contains {W1{x charge of level {W%d{x",
                                obj->value[0]);
                else
                        sprintf(buf, "It contains {W%d{x out of {W%d{x charges of level {W%d{x",
                                obj->value[2], obj->value[1], obj->value[0]);

                j = 0;
                if (obj->value[3] >= 0 && obj->value[3] < MAX_SKILL)
                {
                        j++;
                        strcat(buf, " '{C");
                        strcat(buf, skill_table[obj->value[3]].name);
                        strcat(buf, "{x'");
                }

                strcat(buf, ".\n\r");
                if (j)
                        send_paragraph_to_char(buf, ch, 4);
                break;

        case ITEM_WEAPON:
                sprintf(buf, "This weapon does between {W%d{x and {W%d{x base points of damage.\n\r",
                        obj->value[1],
                        obj->value[2]);
                send_paragraph_to_char(buf, ch, 4);
                break;

        case ITEM_PIPE:

                /* max_benefit / quality */

                if (obj->value[1] < 31)
                {
                        p_qu = 0;
                }
                else if (obj->value[1] < 66)
                {
                        p_qu = 1;
                }
                else if (obj->value[1] < 96)
                {
                        p_qu = 2;
                }
                else if (obj->value[1] < 111)
                {
                        p_qu = 3;
                }
                else if (obj->value[1] < 136)
                {
                        p_qu = 4;
                }
                else if (obj->value[1] < 161)
                {
                        p_qu = 5;
                }
                else if (obj->value[1] < 200)
                {
                        p_qu = 6;
                }
                else
                {
                        p_qu = 7;
                }

                /* abrasiveness / thirst effect */

                if (obj->value[2] < 31)
                {
                        p_ab = 0;
                }
                else if (obj->value[2] < 56)
                {
                        p_ab = 1;
                }
                else if (obj->value[2] < 86)
                {
                        p_ab = 2;
                }
                else if (obj->value[2] < 116)
                {
                        p_ab = 3;
                }
                else if (obj->value[2] < 151)
                {
                        p_ab = 4;
                }
                else if (obj->value[2] < 186)
                {
                        p_ab = 5;
                }
                else
                {
                        p_ab = 6;
                }

                /* speed / wait state using pipe applies */

                if (obj->value[3] < 9)
                {
                        p_sp = 0;
                }
                else if (obj->value[3] < 13)
                {
                        p_sp = 1;
                }
                else if (obj->value[3] < 19)
                {
                        p_sp = 2;
                }
                else if (obj->value[3] < 25)
                {
                        p_sp = 3;
                }
                else
                {
                        p_sp = 4;
                }

                sprintf(buf, "It is of {W%s{x quality, and provides a {W%s{x, {W%s{x smoking experience.\n\r",
                        pipe_quality_description[p_qu],
                        pipe_abrasiveness_description[p_ab],
                        pipe_speed_description[p_sp]);
                send_paragraph_to_char(buf, ch, 0);

                if (obj->value[0] <= 0)
                {
                        sprintf(buf, "It is {Yuseless{x in its current condition, and {Yrequires cleaning or repair{x.\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }
                else if ((obj->value[0] == obj->value[1]) || (((obj->value[0] * 100) / obj->value[1]) >= 99))
                {
                        sprintf(buf, "It is in {Yperfect working order{x.\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }
                else if (((obj->value[0] * 100) / obj->value[1]) < 11)
                {
                        sprintf(buf, "It would {Ystrongly benefit{x from cleaning or repair.\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }
                else if (((obj->value[0] * 100) / obj->value[1]) < 26)
                {
                        sprintf(buf, "It would {Ysubstantially benefit{x from cleaning or repair.\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }
                else if (((obj->value[0] * 100) / obj->value[1]) < 51)
                {
                        sprintf(buf, "It would {Ydefinitely benefit{x from cleaning or repair.\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }
                else if (((obj->value[0] * 100) / obj->value[1]) < 76)
                {
                        sprintf(buf, "It would {Ybenefit{x from cleaning or repair.\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }
                else if (((obj->value[0] * 100) / obj->value[1]) < 86)
                {
                        sprintf(buf, "It would {Ybenefit somewhat{x from cleaning or repair.\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }
                else if (((obj->value[0] * 100) / obj->value[1]) < 98)
                {
                        sprintf(buf, "It would {Ybarely benefit{x from cleaning or repair.\n\r");
                        send_paragraph_to_char(buf, ch, 0);
                }

                break;

        case ITEM_ARMOR:
                sprintf(buf, "It has an armour class of {W%d{x.\n\r", obj->value[0]);
                send_to_char(buf, ch);
                break;
        }

        if (obj->how_created < CREATED_NO_RANDOMISER)
        {
                for (paf = obj->pIndexData->affected; paf; paf = paf->next)
                {
                        if (paf->location != APPLY_NONE && paf->modifier != 0 && strcmp(affect_loc_name(paf->location), "(unknown)"))
                        {
                                if (paf->location == APPLY_CRIT || paf->location == APPLY_SWIFTNESS)
                                        sprintf(buf, "It improves {Y%s{x by {Y%d%%{x.\n\r",
                                                affect_loc_name(paf->location), paf->modifier);
                                else if (paf->location == APPLY_RESIST_ACID
                                     ||  paf->location == APPLY_RESIST_COLD
                                     ||  paf->location == APPLY_RESIST_HEAT
                                     ||  paf->location == APPLY_RESIST_LIGHTNING)
                                        sprintf(buf, "It modifies {Y%s{x by {Y%+d{x.\n\r",
                                                affect_loc_name(paf->location), paf->modifier);
                                else if (paf->location < APPLY_SANCTUARY)
                                        sprintf(buf, "It modifies {Y%s{x by {Y%d{x.\n\r",
                                                affect_loc_name(paf->location), paf->modifier);
                                else
                                        sprintf(buf, "It gives the wearer {Y%s{x.\n\r",
                                                affect_loc_name(paf->location));
                                send_to_char(buf, ch);
                        }
                }
        }

        if (obj->how_created >= CREATED_NO_RANDOMISER)
        {
                for (paf = obj->affected; paf; paf = paf->next)
                {
                        if (paf->location != APPLY_NONE && paf->modifier != 0 && strcmp(affect_loc_name(paf->location), "(unknown)"))
                        {
                                if (paf->location == APPLY_CRIT || paf->location == APPLY_SWIFTNESS)
                                        sprintf(buf, "It improves {Y%s{x by {Y%d%%{x.\n\r",
                                                affect_loc_name(paf->location), paf->modifier);
                                else if (paf->location == APPLY_RESIST_ACID
                                     ||  paf->location == APPLY_RESIST_COLD
                                     ||  paf->location == APPLY_RESIST_HEAT
                                     ||  paf->location == APPLY_RESIST_LIGHTNING)
                                        sprintf(buf, "It modifies {Y%s{x by {Y%+d{x.\n\r",
                                                affect_loc_name(paf->location), paf->modifier);
                                else if (paf->location < APPLY_SANCTUARY)
                                        sprintf(buf, "It modifies {Y%s{x by {Y%d{x.\n\r",
                                                affect_loc_name(paf->location), paf->modifier);
                                else
                                        sprintf(buf, "It gives the wearer {Y%s{x.\n\r",
                                                affect_loc_name(paf->location));
                                send_to_char(buf, ch);
                        }
                }
        }

        /* 2nd pass at sets - Brutus */

        if ((pObjSetIndex = objects_objset(obj->pIndexData->vnum)))
        {
                int count;
                count = 0;
                sprintf(buf, "{W-=-=-=-=-=-=-=-=-=-=-=-=-=-=-={x\n\r");
                send_to_char(buf, ch);
                sprintf(buf, "This is part of a %s set.\n\r",
                        objset_type(pObjSetIndex->vnum));
                send_to_char(buf, ch);
                sprintf(buf, "%s", pObjSetIndex->description);
                send_to_char(buf, ch);
                sprintf(buf, "<560>Its set bonuses are:<0>\n\r");

                for (paf = pObjSetIndex->affected; paf; paf = paf->next)
                {
                        count++;
                        sprintf(buf, "Equip {W%d{x items to provide {Y%s{x by {Y%d{x\n\r",
                                objset_bonus_num_pos(pObjSetIndex->vnum, count),
                                affect_loc_name(paf->location),
                                paf->modifier);
                        send_to_char(buf, ch);
                }
        }
        obj->identified = TRUE;

        /* Send GMCP updates to web client so identified status appears immediately */
        if (ch)
        {
                WEB_DESCRIPTOR_DATA *web_desc;
                extern WEB_DESCRIPTOR_DATA *web_descriptor_list;

                /* Find web descriptor for this character */
                for (web_desc = web_descriptor_list; web_desc; web_desc = web_desc->next)
                {
                        if (web_desc->mud_desc && web_desc->mud_desc->character == ch)
                        {
                                webgate_send_char_inventory(web_desc, ch);
                                webgate_send_char_equipment(web_desc, ch);
                                break;
                        }
                }
        }
}

void spell_infravision(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                gsn_infravision,
                AFF_INFRARED,
                TRUE))
        {
                return;
        }

        af.type = gsn_infravision;
        af.duration = 2 + level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_INFRARED;
        affect_to_char(victim, &af);

        send_to_char("<124>Your eyes glow red.<0>\n\r", victim);
        act("$n's eyes glow red.\n\r", ch, NULL, NULL, TO_ROOM);
        return;
}

void spell_clairvoyance(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, gsn_clairvoyance))
                return;

        af.type = gsn_clairvoyance;
        af.duration = 2 + (level / 2);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<217>Your extrasensory awareness increases.<0>\n\r", victim);
        act("$n concentrates and briefly closes $n eyes.\n\r", ch, NULL, NULL, TO_ROOM);
        return;
}

void spell_invis(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                sn,
                AFF_INVISIBLE,
                TRUE))
        {
                return;
        }

        send_to_char("<51>Yo<45>u f<39>ad<33>e o<27>ut <21>of <20>ex<19>is<18>te<17>nce.<0>\n\r", victim);
        act("$n fades out of existence.", victim, NULL, NULL, TO_ROOM);

        af.type = sn;
        af.duration = 2 + level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_INVISIBLE;
        affect_to_char(victim, &af);

        if (ch != victim)
                credit_group_support(ch, victim);

        return;
}

void spell_know_alignment(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        char *msg;
        int ap;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects don't have a moral character.\n\r", ch);
                return;
        }

        ap = victim->alignment;

        if (ap > 700)
                msg = "$N has an aura as white as the driven snow.";
        else if (ap > 350)
                msg = "$N is of excellent moral character.";
        else if (ap > 100)
                msg = "$N is often kind and thoughtful.";
        else if (ap > -100)
                msg = "$N doesn't have a firm moral commitment.";
        else if (ap > -350)
                msg = "$N lies to $S friends.";
        else if (ap > -700)
                msg = "$N shows no remorse for $S actions, regardless of whom $E hurts.";
        else if (ap > -700)
                msg = "$N shows no remorse for $S actions, regardless of whom $E hurts.";
        else
                msg = "I'd rather just not say anything at all about $N.";

        act(msg, ch, NULL, victim, TO_CHAR);
        return;
}

void spell_dark_ritual(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;

        if (obj->item_type != ITEM_CORPSE_NPC)
        {
                send_to_char("There do not appear to be any fresh corpses about...\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You cannot remember how to perform the complex ritual.\n\r", ch);
                return;
        }

        extract_obj(obj);
        ch->alignment = UMAX(-1000, ch->alignment - ch->level * 2);
        check_worn_alignment(ch);

        act("You make a ritual sacrifice to $D and their favour fills you with ecstasy!\n\r",
            ch, NULL, NULL, TO_CHAR);
        act("$n sacrifices a corpse to $D... a dark cloud surrounds the body and it smoulders and burns!",
            ch, NULL, NULL, TO_ROOM);
}

void spell_lightning_bolt(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4) + level;

        if (has_elemental_resistance(victim, gsn_resist_lightning) || saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_locate_object(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj;
        OBJ_DATA *in_obj;
        char buf[MAX_INPUT_LENGTH * 15];
        bool found;
        char arg2[MAX_INPUT_LENGTH];

        one_argument(target_name, arg2);

        if (arg2[0] == '\0')
        {
                send_to_char("What are you attempting to locate?\n\r", ch);
                return;
        }

        if (arg2[1] == '\0')
        {
                send_to_char("Can you be a bit more specific?\n\r", ch);
                return;
        }

        found = FALSE;

        for (obj = object_list; obj; obj = obj->next)
        {
                if (!multi_keyword_match(arg2, obj->name) || !can_see_obj(ch, obj) || obj->item_type == ITEM_CORPSE_NPC || obj->item_type == ITEM_REMAINS || IS_SET(obj->extra_flags, ITEM_BODY_PART))
                        continue;

                for (in_obj = obj; in_obj->in_obj; in_obj = in_obj->in_obj)
                        ;

                if (in_obj->carried_by)
                {
                        if (!IS_NPC(in_obj->carried_by) && IS_SET(in_obj->carried_by->act, PLR_WIZINVIS))
                                continue;

                        if (IS_NPC(in_obj->carried_by) && IS_SET(in_obj->carried_by->act, ACT_WIZINVIS_MOB))
                                continue;

                        sprintf(buf, "%s carried by %s.\n\r",
                                obj->short_descr, PERS(in_obj->carried_by, ch));
                }
                else
                {
                        sprintf(buf, "%s in %s.\n\r",
                                obj->short_descr, !in_obj->in_room ? "somewhere" : in_obj->in_room->name);
                }

                buf[0] = UPPER(buf[0]);
                send_to_char(buf, ch);
                found = TRUE;
        }

        if (!found)
                send_to_char("Nothing like that in hell, earth, or heaven.\n\r", ch);
}

void spell_magic_missile(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;
        int missiles;
        int i;
        char buf[MAX_STRING_LENGTH];

        missiles = UMIN((ch->level + 1) / 2, 10);
        dam = 0;

        for (i = 0; i < missiles; i++)
                dam += number_range(2, 5);

        if (missiles == 1)
        {
                act("You launch a magic missile at $N!", ch, NULL, victim, TO_CHAR);
                act("$c launches a magic missile at $N!", ch, NULL, victim, TO_NOTVICT);
        }
        else
        {
                sprintf(buf, "You launch a volley of %d magic missiles at $N!", missiles);
                act(buf, ch, NULL, victim, TO_CHAR);

                sprintf(buf, "$c launches a volley of %d magic missiles at $N!", missiles);
                act(buf, ch, NULL, victim, TO_NOTVICT);
        }

        damage(ch, victim, dam, sn, FALSE);
}

void spell_mass_invis(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *gch;
        AFFECT_DATA af;
        bool support_credited = FALSE;

        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
        {
                if (!is_same_group(gch, ch))
                        continue;

                if (spell_status_already_present(
                        ch,
                        gch,
                        sn,
                        AFF_INVISIBLE,
                        FALSE))
                {
                        continue;
                }

                send_to_char(
                    "{cYou slowly fade out of existence.{x\n\r",
                    gch);

                act(
                    "$n slowly fades out of existence.",
                    gch,
                    NULL,
                    NULL,
                    TO_ROOM);

                af.type = sn;
                af.duration = 24;
                af.location = APPLY_NONE;
                af.modifier = 0;
                af.bitvector = AFF_INVISIBLE;

                affect_to_char(gch, &af);

                if (!support_credited)
                        support_credited = credit_group_support(ch, gch);
        }

        send_to_char("Ok.\n\r", ch);
        return;
}

void spell_null(int sn, int level, CHAR_DATA *ch, void *vo)
{
        send_to_char("That's not a spell!\n\r", ch);
        return;
}

void spell_pass_door(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                sn,
                AFF_PASS_DOOR,
                TRUE))
        {
                return;
        }

        af.type = sn;
        af.duration = number_fuzzy(level / 4);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_PASS_DOOR;
        affect_to_char(victim, &af);

        send_to_char("<230>You become translucent.<0>\n\r", victim);
        act("$n becomes translucent.", victim, NULL, NULL, TO_ROOM);
        return;
}

void spell_poison(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af, *paf;

        if (is_affected(victim, gsn_prayer_plague))
                return;

        if (!can_be_poisoned(victim))
        {
                send_to_char("Their body cannot be poisoned.\n\r", ch);
                return;
        }

         /*
         * Preserve the existing PC Resist Toxin and Bonus Exotic checks.
         * Message suppression must not determine whether resistance succeeds.
         */
        if (!IS_NPC(victim)
        &&  (number_percent()
             < victim->pcdata->learned[gsn_resist_toxin]
        ||   is_affected(victim, gsn_bonus_exotic)))
        {
                if (victim->gag < 2)
                {
                        sound_combat_resist_toxin_sfx(victim);
                        send_to_char(
                            "<46>Yo<47>u r<48>es<49>is<48>t t<47>he "
                            "<46>po<47>is<48>on <49>su<48>rg<47>in<46>g "
                            "t<47>hr<48>ou<49>gh <48>yo<47>ur "
                            "<46>ve<47>in<48>s.<0>\n\r",
                            victim);
                }

                return;
        }

        /*
         * Apply the generic mob-type resistance rule after any existing
         * player-specific resistance skill.
         */
        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                if (ch != victim)
                        send_to_char(
                            "{GYour poison is resisted.{x\n\r",
                            ch);

                if (victim->gag < 2)
                        send_to_char(
                            "{GYou resist the poison.{x\n\r",
                            victim);

                return;
        }

        /*
         * Tinkered with by Gezhp:
         * Let's limit the amount of strength that poison can reduce;
         * some of the modifiers and durations I've seen are rediculous
         */

        af.type = sn;
        af.duration = 2 + level / 5;
        af.location = APPLY_STR;
        af.modifier = -2;
        af.bitvector = AFF_POISON;

        for (paf = victim->affected; paf; paf = paf->next)
        {
                if (!paf->deleted
                &&  paf->type == sn
                &&  paf->source_type == AFFECT_SOURCE_NONE)
                {
                        af.duration = level / 10;
                        if (paf->modifier <= -20)
                        {
                                af.modifier = 0;
                                af.duration = 0;
                        }
                        break;
                }
        }

        affect_join(victim, &af);

        if (ch != victim)
                send_to_char("You successfully poison your victim.\n\r", ch);

        send_to_char("<154>You feel very sick.<0>\n\r", victim);
        return;
}

/*
 * Similar to trap, abyssal hand etc, but short-lived and useable during combat.
 * Mostly intended for mob use.
 * --Owl 29/3/24
 */
void spell_paralysis(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_HOLD))
                return;

        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                if (ch != victim)
                        send_to_char(
                            "Your paralysis is resisted.\n\r",
                            ch);

                if (victim->gag < 2)
                        send_to_char(
                            "You resist the paralysis.\n\r",
                            victim);

                return;
        }

        af.type = sn;
        af.duration = 1 + level / 15;
        af.location = APPLY_DEX;
        af.modifier = -5;
        af.bitvector = AFF_HOLD;
        affect_join(victim, &af);

        af.location = APPLY_MOVE;
        af.modifier = (ch->level * -10);
        af.bitvector = AFF_NO_RECALL;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("You successfully paralyse your victim.\n\r", ch);

        send_to_char("<14>You cannot move, you are paralysed!<0>\n\r", victim);
}

static void spell_alignment_protection(int sn,
                                       CHAR_DATA *ch,
                                       CHAR_DATA *victim,
                                       bool against_evil,
                                       bool award_support)
{
        AFFECT_DATA af;

        if (!ch
        ||  !victim
        ||  ch->deleted
        ||  victim->deleted
        ||  sn < 0
        ||  sn >= MAX_SKILL)
        {
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "That protection is meant for a creature.\n\r",
                    ch);
                return;
        }

        /*
         * Leave independently supplied protection alone. We only
         * prevent another ordinary timed copy of this spell.
         */
        if (is_affected_source(
                victim, sn, AFFECT_SOURCE_NONE, 0))
        {
                if (victim == ch)
                {
                        send_to_char(
                            "That protection is already working for you.\n\r",
                            ch);
                }
                else
                {
                        act("$N already has that protection.",
                            ch, NULL, victim, TO_CHAR);
                }

                return;
        }

        memset(&af, 0, sizeof(af));
        af.type = sn;
        af.duration = ALIGNMENT_PROTECTION_DURATION;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        if (award_support)
                credit_group_support(ch, victim);

        if (against_evil)
        {
                send_to_char(
                    "You are warded against evil creatures and the undead.\n\r",
                    victim);
                act("$n is warded against evil creatures and the undead.",
                    victim, NULL, NULL, TO_ROOM);
        }
        else
        {
                send_to_char(
                    "You are warded against good-aligned creatures.\n\r",
                    victim);
                act("$n is warded against good-aligned creatures.",
                    victim, NULL, NULL, TO_ROOM);
        }

        if (ch != victim)
                send_to_char("Your protection settles around them.\n\r", ch);
}

void spell_protect_vs_evil(int sn, int level, CHAR_DATA *ch, void *vo)
{
        (void)level;

        spell_alignment_protection(
            sn, ch, (CHAR_DATA *)vo, TRUE, TRUE);
}

void spell_protect_vs_good(int sn, int level, CHAR_DATA *ch, void *vo)
{
        (void)level;

        spell_alignment_protection(
            sn, ch, (CHAR_DATA *)vo, FALSE, TRUE);
}

static void spell_mass_alignment_protection(CHAR_DATA *ch,
                                            bool against_evil)
{
        CHAR_DATA *gch;
        CHAR_DATA *gch_next;
        int protection_sn;
        bool added_protection = FALSE;
        CHAR_DATA *support_recipient = NULL;

        if (!ch || ch->deleted || !ch->in_room)
                return;

        protection_sn = against_evil
            ? gsn_protect_vs_evil
            : gsn_protect_vs_good;

        if (protection_sn <= 0 || protection_sn >= MAX_SKILL)
                return;

        for (gch = ch->in_room->people; gch; gch = gch_next)
        {
                gch_next = gch->next_in_room;

                if (gch->deleted || !is_same_group(gch, ch))
                        continue;

                if (IS_NPC(gch) && IS_SET(gch->act, ACT_OBJECT))
                        continue;

                /* Leave an existing timed ward and its remaining time alone. */
                if (is_affected_source(
                        gch, protection_sn, AFFECT_SOURCE_NONE, 0))
                {
                        continue;
                }

                /*
                 * Use the normal ward's identity so single and mass
                 * casts give the same protection without stacking.
                 */
                spell_alignment_protection(
                    protection_sn, ch, gch, against_evil, FALSE);

                added_protection = TRUE;

                if (gch != ch && !is_noncorporeal_player(gch))
                        support_recipient = gch;
        }

        /* One award for a cast that adds a ward to another group member. */
        credit_group_support(ch, support_recipient);

        if (!added_protection)
        {
                send_to_char(
                    "There's no new protection to add to your group here.\n\r",
                    ch);
        }
}

void spell_mass_protect_vs_evil(int sn, int level,
                                 CHAR_DATA *ch, void *vo)
{
        (void)sn;
        (void)level;
        (void)vo;

        spell_mass_alignment_protection(ch, TRUE);
}

void spell_mass_protect_vs_good(int sn, int level,
                                 CHAR_DATA *ch, void *vo)
{
        (void)sn;
        (void)level;
        (void)vo;

        spell_mass_alignment_protection(ch, FALSE);
}

void spell_protect_vs_undead(int sn, int level,
                             CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (!ch
        ||  !victim
        ||  ch->deleted
        ||  victim->deleted
        ||  sn <= 0
        ||  sn >= MAX_SKILL)
        {
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "That ward is meant for a creature.\n\r",
                    ch);
                return;
        }

        if (is_affected_source(
                victim, sn, AFFECT_SOURCE_NONE, 0))
        {
                if (victim == ch)
                {
                        send_to_char(
                            "You are already warded against the undead.\n\r",
                            ch);
                }
                else
                {
                        act("$N already has a ward against the undead.",
                            ch, NULL, victim, TO_CHAR);
                }

                return;
        }

        memset(&af, 0, sizeof(af));
        af.type = sn;
        af.duration = UNDEAD_PROTECTION_DURATION;
        af.location = APPLY_NONE;

        /* Keep the casting level here; APPLY_NONE changes no stats. */
        af.modifier = UMAX(1, level);
        af.bitvector = 0;

        affect_to_char(victim, &af);

        credit_group_support(ch, victim);

        send_to_char(
            "You are warded against the undead.\n\r",
            victim);

        act("$n is warded against the undead.",
            victim, NULL, NULL, TO_ROOM);

        if (ch != victim)
                send_to_char("Your ward settles around them.\n\r", ch);
}

void spell_ward_against_undead(int sn, int level, CHAR_DATA *ch, void *vo)
{
        ROOM_INDEX_DATA *room;
        CHAR_DATA *wch;
        CHAR_DATA *wch_next;
        int duration;

        (void)sn;
        (void)level;
        (void)vo;

        if (!ch || ch->deleted || !ch->in_room)
                return;

        room = ch->in_room;
        duration = UNDEAD_ROOM_WARD_BASE_DURATION
                 + URANGE(1, ch->level, MAX_LEVEL) / UNDEAD_ROOM_WARD_LEVEL_STEP;

        if (room->undead_ward_ticks >= duration)
        {
                send_to_char("This region's ward already lasts at least that long.\n\r", ch);
        }
        else
        {
                if (room_has_undead_ward(room))
                {
                        send_to_char("<75>You renew this area's ward against the undead.<0>\n\r", ch);
                        act("$n renews this area's ward against the undead.",
                            ch, NULL, NULL, TO_ROOM);
                }
                else
                {
                        send_to_char("<75>You create a ward against the undead here.<0>\n\r", ch);
                        act("$n wards this area against the undead.",
                            ch, NULL, NULL, TO_ROOM);
                }

                /* Keep the longer remaining ward; never add durations or change flags. */
                room->undead_ward_ticks = duration;
        }

        /* Room movement can rearrange people, so walk the global character list. */
        for (wch = char_list; wch; wch = wch_next)
        {
                wch_next = wch->next;
                if (!wch->deleted && wch->in_room == room)
                        undead_ward_repel_mobile(wch);
        }
}

void spell_protection(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                sn,
                AFF_PROTECT,
                TRUE))
        {
                return;
        }

        af.type = sn;
        af.duration = 24;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_PROTECT;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("Ok.\n\r", ch);

        send_to_char("You feel protected.\n\r", victim);
}

void spell_refresh(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_move = victim->move;

        if (victim->move > victim->max_move)
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects do not tire.\n\r", ch);
                return;
        }

        victim->move = UMIN(victim->move + number_range(level * 3 / 2, level * 5 / 2),
                            victim->max_move);

        if (ch != victim)
        {
                send_to_char("Ok.\n\r", ch);
                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  victim->move > old_move
                &&  is_same_group(ch, victim))
                {
                        ch->pcdata->group_support_bonus += 1;
                }
        }

        send_to_char("You feel less tired.\n\r", victim);
}

void spell_remove_curse(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj;
        OBJ_DATA *obj_next;
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int iWear;
        int yesno = 0;
        bool helped = FALSE;

        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
                return;

        if (IS_SET(victim->in_room->room_flags, ROOM_NO_DROP))
        {
                send_to_char("<39>A powerful enchantment stops you attempting to remove cursed items here.<0>\n\r", victim);
                return;
        }

        if (victim->fighting)
                return;

        if (is_affected(victim, gsn_curse))
        {
                helped = is_affected_source(
                    victim, gsn_curse, AFFECT_SOURCE_NONE, 0);
                affect_strip(victim, gsn_curse);
                send_to_char("Your curse has lifted.\n\r", victim);
                yesno = 1;
        }

        if (ch != victim && yesno)
        {
                send_to_char("Ok.\n\r", ch);
        }

        for (iWear = 0; iWear < MAX_WEAR; iWear++)
        {
                if (!(obj = get_eq_char(victim, iWear)))
                        continue;

                if (IS_SET(obj->extra_flags, ITEM_CURSED))
                {
                        REMOVE_BIT(obj->extra_flags, ITEM_CURSED);
                        helped = TRUE;
                        act("{WYou notice $p flash brightly.{x", victim, obj, NULL, TO_CHAR);
                        yesno = 1;
                }

                if ((IS_SET(obj->extra_flags, ITEM_NOREMOVE)) || (IS_SET(obj->extra_flags, ITEM_NODROP)))
                {
                        unequip_char(victim, obj);
                        obj_from_char(obj);
                        obj_to_room(obj, victim->in_room);
                        helped = TRUE;
                        act("You toss $p away.", victim, obj, NULL, TO_CHAR);
                        act("$n tosses $p away.", victim, obj, NULL, TO_ROOM);
                        yesno = 1;
                }
        }

        for (obj = victim->carrying; obj; obj = obj_next)
        {
                obj_next = obj->next_content;

                if (IS_SET(obj->extra_flags, ITEM_CURSED))
                {
                        REMOVE_BIT(obj->extra_flags, ITEM_CURSED);
                        helped = TRUE;
                        act("{WYou notice $p flash brightly.{x", victim, obj, NULL, TO_CHAR);
                        yesno = 1;
                }

                if ((IS_SET(obj->extra_flags, ITEM_NOREMOVE)) || (IS_SET(obj->extra_flags, ITEM_NODROP)))
                {
                        obj_from_char(obj);
                        obj_to_room(obj, victim->in_room);
                        helped = TRUE;
                        act("You toss $p away.", victim, obj, NULL, TO_CHAR);
                        act("$n tosses $p away.", victim, obj, NULL, TO_ROOM);
                }
        }

        if (helped)
                credit_group_support(ch, victim);
}

void spell_sanctuary(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                sn,
                AFF_SANCTUARY,
                TRUE))
        {
                if (victim == ch)
                {
                        sound_spell_sfx_delay(
                            ch,
                            sn,
                            "wearoff",
                            2);
                }

                return;
        }

        af.type = sn;
        af.duration = number_fuzzy(level / 8);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_SANCTUARY;
        affect_to_char(victim, &af);

        send_to_char("<15>You are surrounded by a white aura.<0>\n\r", victim);
        act("<15>$c is surrounded by a white aura.<0>", victim, NULL, NULL, TO_ROOM);

        if (!IS_NPC(ch)
        &&  !is_noncorporeal_player(ch)
        &&  !is_noncorporeal_player(victim)
        &&  ch != victim
        &&  is_same_group(ch, victim))
        {
                ch->pcdata->group_support_bonus += 1;
        }

        return;
}

void spell_sense_traps(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        char buf[MAX_STRING_LENGTH];

        if (IS_AFFECTED(victim, AFF_DETECT_TRAPS))
        {
                if (victim == ch)
                {
                        sprintf(buf, "<193>You are already affected by 'sense traps'.<0>\n\r");
                        sound_spell_sfx_delay( ch, sn, "wearoff", 2 );
                        send_to_char(buf, ch);
                }
                else
                {
                        sprintf(buf, "<193>%s is already affected by that spell.<0>\n\r",
                                IS_NPC(victim) ? victim->short_descr : victim->name);
                }
                return;
        }

        af.type = sn;
        af.duration = level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_DETECT_TRAPS;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("Ok.\n\r", ch);

        send_to_char("You become more astute in your observations.\n\r", victim);
        return;
}

void spell_shield(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        char buf[MAX_STRING_LENGTH];

        if (is_affected(victim, sn))
        {
                if (victim == ch)
                {
                        sprintf(buf, "<193>You are already affected by a force shield.<0>\n\r");
                        sound_spell_sfx_delay( ch, sn, "wearoff", 2 );
                        send_to_char(buf, ch);
                }
                else
                {
                        sprintf(buf, "<193>%s is already affected by a force shield.<0>\n\r",
                                IS_NPC(victim) ? victim->short_descr : victim->name);
                }
                return;
        }

        af.type = sn;
        af.duration = 8 + level;
        af.location = APPLY_AC;
        af.modifier = -20;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("You are surrounded by a force shield.\n\r", victim);
        act("$n is surrounded by a force shield.", victim, NULL, NULL, TO_ROOM);

        if (!IS_NPC(ch)
        &&  !is_noncorporeal_player(ch)
        &&  !is_noncorporeal_player(victim)
        &&  ch != victim
        &&  is_same_group(ch, victim))
        {
                ch->pcdata->group_support_bonus += 1;
        }

        return;
}

void spell_shocking_grasp(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = number_range(10, 20) + 2 * level;

        if (has_elemental_resistance(victim, gsn_resist_lightning))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_sleep(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_SLEEP))
        {
                send_to_char("They are already sleeping.\n\r", ch);
                return;
        }

        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                send_to_char("The sleep spell is resisted!\n\r", ch);
                /* Shade 12.2.22 */
                /* Make a save initiate combat and do a minor amount of damage */
                damage(ch, victim, number_range(1, ch->level / 4), gsn_sleep, FALSE);
                return;
        }

        af.type = sn;
        af.duration = 4 + number_range(level / 6, level / 4);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_SLEEP;
        affect_to_char(victim, &af);

        if (IS_AWAKE(victim))
        {
                send_to_char("You feel very sleepy... zzzZZZzzz\n\r", victim);

        }

        check_group_bonus(ch, victim);
        force_sleep(victim, ch);
}

void spell_stone_skin(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_STONE_SKIN + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (is_affected(victim, sn))
                return;

        if (in_sc_room)
                send_to_char("{MUsing spellcrafting reagents increases the hardness of your petrified skin!{x\n\r", ch);

        af.type = sn;
        af.duration = level;
        af.location = APPLY_AC;
        af.modifier = (in_sc_room) ? -((40 * mod_room_bonus) / 100) : -40;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<240>Your skin turns to stone.<0>\n\r", victim);
        act("$n's skin turns to <240>stone<0>.", victim, NULL, NULL, TO_ROOM);
        return;
}

void spell_summon(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim;

        if (!(victim = get_char_world(ch, target_name)) || victim == ch || !victim->in_room || IS_SET(victim->in_room->room_flags, ROOM_SAFE) || IS_SET(ch->in_room->room_flags, ROOM_SAFE) || IS_SET(victim->in_room->area->area_flags, AREA_FLAG_SAFE) || IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE) || IS_SET(victim->in_room->room_flags, ROOM_PRIVATE) || IS_SET(victim->in_room->room_flags, ROOM_SOLITARY) || IS_SET(victim->in_room->room_flags, ROOM_NO_RECALL) || IS_AFFECTED(victim, AFF_CURSE) || victim->level >= level + 3 || victim->fighting || victim->in_room->area != ch->in_room->area || victim->rider || mob_is_quest_target(victim) || (victim->in_room->area->low_level == -4 && victim->in_room->area->high_level == -4) || (IS_NPC(victim) && (IS_SET(victim->act, ACT_MOUNTABLE) || IS_SET(victim->act, ACT_NO_SUMMON) || saves_spell(ch, level, victim))))
        {
                send_to_char("You failed.\n\r", ch);
                return;
        }

        if (tournament_action_illegal(ch, TOURNAMENT_OPTION_NOSUMMON))
        {
                send_to_char("You may not summon during this tournament.\n\r", ch);
                return;
        }

        if (!mounted_travel_ready(victim)
        ||  (victim->mount && IS_SET(ch->in_room->room_flags, ROOM_NO_MOUNT)))
        {
                send_to_char("They cannot travel with their mount.\n\r", ch);
                return;
        }

        if (!room_allows_travel(victim, ch->in_room))
        {
                send_to_char("That room will not let them through.\n\r", ch);
                return;
        }

        act("$c disappears suddenly.", victim, NULL, NULL, TO_ROOM);
        act("$c has summoned you!", ch, NULL, victim, TO_VICT);
        GMCPSetArrival(victim->desc,
                       victim->in_room->vnum,
                       ch->in_room->vnum,
                       -1,
                       "summon");
        exploration_move(victim, ch->in_room, TRIP_TELEPORT, -1);
        act("$c arrives suddenly.", victim, NULL, NULL, TO_ROOM);
        arena_commentary("$N is summoned by $n.", ch, victim);

        if (victim->mount)
        {
                act("$c disappears suddenly.", victim->mount, NULL, NULL, TO_ROOM);
                char_from_room(victim->mount);
                char_to_room(victim->mount, victim->in_room);
        }

        do_look(victim, "auto");
        return;
}

void spell_summon_familiar(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        MOB_INDEX_DATA *index;
        int mob_vnum;
        char buf[MAX_STRING_LENGTH];
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        if (!ch || ch->deleted || !ch->in_room)
                return;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_SUMMON_FAMILIAR + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (((ch->in_room->sector_type == SECT_UNDERWATER) || (ch->in_room->sector_type == SECT_UNDERWATER_GROUND)) && ((ch->race != RACE_SAHUAGIN) && (ch->race != RACE_GRUNG) && (ch->form != FORM_SNAKE)))
        {
                send_to_char("You can't summon a familiar underwater.\n\r", ch);
                return;
        }

        if (!IS_OUTSIDE(ch))
        {
                send_to_char("You can't summon a familiar indoors.\n\r", ch);
                return;
        }

        if (ch->level < 25)
                mob_vnum = MOB_VNUM_PONY;

        else if (ch->level < 50)
                mob_vnum = MOB_VNUM_HORSE;

        else if (ch->level < 75)
                mob_vnum = MOB_VNUM_PEGASUS;

        else
                mob_vnum = MOB_VNUM_SILVER;

        index = summon_template_for_room(ch, mob_vnum);
        if (!index)
                return;

        victim = create_mobile(index);

        if (in_sc_room)
                send_to_char("{MThe use of spellcrafting reagents increases the hardiness of your familiar!\n\r{x", ch);

        victim->max_hit = (in_sc_room) ? (victim->max_hit * mod_room_bonus) / 100 : victim->max_hit;
        victim->hit = effective_max_hit(victim);

        sprintf(buf, "You raise your hands and the form of %s appears before you.\n\r",
                victim->short_descr);
        send_to_char(buf, ch);
        act("The form of $N slowly solidifies before $n", ch, NULL, victim, TO_ROOM);

        char_to_room(victim, ch->in_room);
        add_follower(victim, ch);
        SET_BIT(victim->act, ACT_NO_EXPERIENCE);
}

void spell_summon_demon(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *mob;
        MOB_INDEX_DATA *index;
        int mob_vnum;
        char buf[MAX_STRING_LENGTH];
        int count;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        if (!ch || ch->deleted || !ch->in_room)
                return;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_SUMMON_DEMON + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        /*  Check for existing demons a'la 'summon avatar'.  Gezhp  */
        count = 0;

        for (mob = char_list; mob; mob = mob->next)
        {
                if (mob->deleted)
                        continue;

                if (IS_NPC(mob) && mob->master == ch && (mob->pIndexData->vnum == MOB_VNUM_LESSER || mob->pIndexData->vnum == MOB_VNUM_DEMON))
                        count++;
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You sweat and strain, but cannot remember the complex summoning spell.\n\r", ch);
                return;
        }

        if (count > 5)
        {
                send_to_char("You draw a pentagram and invoke your spell, but no demon appears.\n\r", ch);
                return;
        }

        mob_vnum = (ch->class == CLASS_SHAPE_SHIFTER)
                 ? MOB_VNUM_LESSER : MOB_VNUM_DEMON;
        index = summon_template_for_room(ch, mob_vnum);
        if (!index)
                return;

        mob = create_mobile(index);

        if (in_sc_room)
                send_to_char("{MThe use of spellcrafting resources increases the power of your demon!\n\r{x", ch);

        if (ch->class == CLASS_SHAPE_SHIFTER)
        {
                mob->level = (in_sc_room) ? ((ch->level * mod_room_bonus) / 100) - 10 : ch->level - 10;
                if (mob->level > ch->level)
                        mob->level = ch->level;
                mob->max_hit = (in_sc_room) ? ((mob->level * mod_room_bonus) / 100) * 10 + number_range(mob->level * mob->level / 4, (mob->level * ((mob->level * mod_room_bonus) / 100))) : mob->level * 10 + number_range(mob->level * mob->level / 4, mob->level * mob->level);
                mob->hit = effective_max_hit(mob);
        }
        else
        {
                mob->level = (in_sc_room) ? ((ch->level * mod_room_bonus) / 100) - 10 : ch->level - 10;
                if (mob->level > ch->level)
                        mob->level = ch->level;
                mob->max_hit = (in_sc_room) ? ((mob->level * mod_room_bonus) / 100) * 8 + number_range(mob->level * mob->level / 4, (mob->level * ((mob->level * mod_room_bonus) / 100))) : mob->level * 8 + number_range(mob->level * mob->level / 4, mob->level * mob->level);
                mob->hit = effective_max_hit(mob);
        }

        sprintf(buf, "You outline a pentagram before you and the form of %s rises "
                     "from its centre!\n\r",
                mob->short_descr);
        send_to_char(buf, ch);
        act("The form of $N slowly rises before $n!", ch, NULL, mob, TO_ROOM);

        char_to_room(mob, ch->in_room);
        add_follower(mob, ch);

        SET_BIT(mob->act, ACT_NO_EXPERIENCE);
}

void spell_summon_avatar(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        CHAR_DATA *target = (CHAR_DATA *)vo;
        CHAR_DATA *rch;
        MOB_INDEX_DATA *index;
        int count;
        char buf[MAX_STRING_LENGTH];

        if (!ch || ch->deleted || !ch->in_room)
                return;

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        /*
         * Modified by Gezhp to limit number of avatars summoned.
         * Avatars are flagged ACT_DIE_IF_MASTER_GONE, so disappear
         * when master is no longer in room.
         */

        count = 0;

        for (rch = char_list; rch; rch = rch->next)
        {
                if (rch->deleted)
                        continue;

                if (IS_NPC(rch) && rch->master == ch && rch->pIndexData->vnum == MOB_VNUM_WOLF)
                        count++;
        }

        if (count > 5)
        {
                send_to_char("You call to your brethren, but none answer.\n\r", ch);
                return;
        }

        index = summon_template_for_room(ch, MOB_VNUM_WOLF);
        if (!index)
                return;

        target = ch->fighting;
        victim = create_mobile(index);
        char_to_room(victim, ch->in_room);

        sprintf(buf, "You call to your brethren to aid you in battle, a %s enters the fray.\n\r",
                victim->name);
        send_to_char(buf, ch);

        act("The form of a $d emerges from the shadows to aid $n",
            ch, NULL, victim->name, TO_ROOM);

        add_follower(victim, ch);
        change_fighting(target, victim);
        do_rescue(victim, ch->name);

        SET_BIT(victim->act, ACT_NO_EXPERIENCE);
}

void spell_teleport(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        CHAR_DATA *mount = NULL;
        CHAR_DATA *rch;
        ROOM_INDEX_DATA *pRoomIndex = NULL;
        OBJ_DATA *pobj;
        OBJ_DATA *pobj_next;
        int attempts;

        if (!victim || victim->deleted || !victim->in_room)
                return;

        for (pobj = ch->carrying; pobj; pobj = pobj_next)
        {
                pobj_next = pobj->next_content;

                if (pobj->deleted)
                        continue;

                if (obj_contains_cursed_item(pobj))
                {
                        send_to_char("You are carrying a cursed item that prevents magical travel.\n\r", ch);
                        return;
                }
        }

        /* Target the rider rather than pulling a mount out from under them. */
        if (victim->rider
        ||  IS_SET(victim->in_room->room_flags, ROOM_NO_RECALL)
        ||  IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER)
        ||  (!IS_NPC(ch) && victim->fighting)
        ||  (victim != ch
             && (saves_spell(ch, level, victim)
                 || saves_spell(ch, level, victim))))
        {
                send_to_char("You failed.\n\r", ch);
                return;
        }

        /* Take the traveller's mount, not the caster's. */
        if (victim->mount || is_affected(victim, gsn_mount))
        {
                mount = victim->mount;

                for (rch = victim->in_room->people; rch;
                     rch = rch->next_in_room)
                {
                        if (rch == mount)
                                break;
                }

                if (!rch || rch->deleted
                ||  mount->in_room != victim->in_room
                ||  mount->rider != victim
                ||  !is_affected(victim, gsn_mount))
                {
                        send_to_char("You failed.\n\r", ch);
                        return;
                }
        }

        /* Give up safely if the search cannot find a suitable room. */
        for (attempts = 0; attempts < 10000; attempts++)
        {
                pRoomIndex = get_room_index(number_range(0, 65535));

                if (!pRoomIndex
                ||  IS_SET(pRoomIndex->area->area_flags, AREA_FLAG_NO_TELEPORT)
                ||  IS_SET(pRoomIndex->room_flags, ROOM_PLAYER_KILLER)
                ||  IS_SET(pRoomIndex->room_flags, ROOM_NO_RECALL)
                ||  IS_SET(pRoomIndex->room_flags, ROOM_SOLITARY)
                ||  IS_SET(pRoomIndex->room_flags, ROOM_CONE_OF_SILENCE)
                ||  !room_allows_travel(victim, pRoomIndex))
                        continue;

                if (mount
                && (IS_SET(pRoomIndex->room_flags, ROOM_NO_MOUNT)
                    || IS_SET(pRoomIndex->room_flags, ROOM_PRIVATE)))
                        continue;

                break;
        }

        if (attempts == 10000)
        {
                send_to_char("You failed.\n\r", ch);
                return;
        }

        send_to_char("{cYou slowly fade out of existence.{x\n\r", victim);
        act("{c$c slowly fades out of existence.{x", victim, NULL, NULL, TO_ROOM);
        arena_commentary("$c teleports away.", victim, NULL);

        if (mount)
                act_move("$c fades out of existence.\n\r", mount, NULL, NULL, TO_ROOM);
        else
                send_to_char("\n\r", victim);

        stop_fighting(victim, TRUE);
        if (mount)
                stop_fighting(mount, TRUE);

        GMCPSetArrival(victim->desc,
                       victim->in_room->vnum,
                       pRoomIndex->vnum,
                       -1,
                       "teleport");

        if (is_entered_in_tournament(victim)
        &&  tournament_status == TOURNAMENT_STATUS_RUNNING
        &&  is_still_alive_in_tournament(victim))
        {
                disqualify_tournament_entrant(victim, "left the Arena");
                check_for_tournament_winner();
        }

        exploration_move(victim, pRoomIndex, TRIP_TELEPORT, -1);

        if (mount)
        {
                char_from_room(mount);
                char_to_room(mount, pRoomIndex);
                act_move("$c fades into existence.\n\r", mount, NULL, NULL, TO_ROOM);
        }

        act("{c$c slowly fades into existence.{x", victim, NULL, NULL, TO_ROOM);
        do_look(victim, "auto");
        send_to_char("\n\r{cYou slowly fade into existence.{x\n\r", victim);
        return;
}

void spell_banish(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        CHAR_DATA *mount = NULL;
        CHAR_DATA *rider = NULL;
        CHAR_DATA *companion = NULL;
        CHAR_DATA *traveller;
        ROOM_INDEX_DATA *room;
        OBJ_DATA *obj;
        int attempts;

        if (!victim || victim->deleted || victim == ch
        ||  !victim->in_room
        ||  victim->in_room != ch->in_room)
                return;

        /* A mounted pair travels together, whichever member was addressed. */
        if (victim->rider || victim->mount || is_affected(victim, gsn_mount))
        {
                if (victim->rider)
                {
                        mount = victim;
                        rider = victim->rider;
                        companion = rider;
                }
                else
                {
                        rider = victim;
                        mount = victim->mount;
                        companion = mount;
                }

                /* Refuse stale or broken riding links without splitting them. */
                for (traveller = victim->in_room->people; traveller;
                     traveller = traveller->next_in_room)
                {
                        if (traveller == companion)
                                break;
                }

                if (!traveller || traveller->deleted || companion == ch
                ||  companion->in_room != victim->in_room
                ||  !IS_NPC(mount) || IS_NPC(rider)
                ||  rider->mount != mount || mount->rider != rider
                ||  !is_affected(rider, gsn_mount))
                        return;
        }

        /* Include the accompanying target without repeating player chat. */
        if (companion
        &&  ((IS_NPC(victim) && is_safe(ch, victim))
             || is_safe(ch, companion)))
                return;

        for (traveller = victim; traveller;
             traveller = traveller == victim ? companion : NULL)
        {
                for (obj = traveller->carrying; obj; obj = obj->next_content)
                {
                        if (!obj->deleted
                        &&  obj_contains_cursed_item(obj))
                                goto failed;
                }

                if (IS_AFFECTED(traveller, AFF_NO_RECALL))
                        goto failed;
        }

        if (IS_SET(victim->in_room->room_flags, ROOM_NO_RECALL)
        ||  IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER)
        ||  IS_SET(victim->in_room->area->area_flags,
                   AREA_FLAG_NO_TELEPORT)
        ||  saves_spell(ch, level, victim)
        ||  (companion && saves_spell(ch, level, companion)))
                goto failed;

        /* Find a room that allows the whole travelling pair. */
        for (attempts = 0; attempts < 10000; attempts++)
        {
                room = get_room_index(number_range(0, 65535));

                if (!room
                ||  IS_SET(room->area->area_flags, AREA_FLAG_NO_TELEPORT)
                ||  IS_SET(room->room_flags, ROOM_PLAYER_KILLER)
                ||  IS_SET(room->room_flags, ROOM_NO_RECALL)
                ||  IS_SET(room->room_flags, ROOM_SOLITARY)
                ||  IS_SET(room->room_flags, ROOM_CONE_OF_SILENCE)
                ||  !room_allows_travel(victim, room))
                        continue;

                if (mount
                && (IS_SET(room->room_flags, ROOM_NO_MOUNT)
                ||  IS_SET(room->room_flags, ROOM_PRIVATE)))
                        continue;

                break;
        }

        if (attempts == 10000)
                goto failed;

        act("<14>You banish $N in a flash of blue-white light!<0>",
            ch, NULL, victim, TO_CHAR);
        act("<14>$c banishes you in a flash of blue-white light!<0>",
            ch, NULL, victim, TO_VICT);
        act("<14>$c banishes $N in a flash of blue-white light!<0>",
            ch, NULL, victim, TO_NOTVICT);

        stop_fighting(victim, TRUE);
        if (companion)
        {
                act("<14>$c banishes you in a flash of blue-white light!<0>",
                    ch, NULL, companion, TO_VICT);
                stop_fighting(companion, TRUE);
                GMCPSetArrival(companion->desc,
                        companion->in_room->vnum,
                        room->vnum,
                        -1,
                        "banish");
        }

        GMCPSetArrival(victim->desc,
                victim->in_room->vnum,
                room->vnum,
                -1,
                "banish");

        exploration_move(victim, room, TRIP_TELEPORT, -1);

        if (companion)
        {
                exploration_move(companion, room, TRIP_TELEPORT, -1);
        }

        act("{C$c is hurled into being.{x", victim, NULL, NULL, TO_ROOM);
        do_look(victim, "auto");
        send_to_char("\n\r{CYou are hurled back into being.{x\n\r", victim);
        if (companion)
        {
                do_look(companion, "auto");
                send_to_char("\n\r{CYou are hurled back into being.{x\n\r",
                             companion);
        }
        return;

failed:
        act("{cYour attempt to banish $N fails.{x",
            ch, NULL, victim, TO_CHAR);
        act("{c$c's magic tears at you but fails to banish you!{x",
            ch, NULL, victim, TO_VICT);
        damage(ch, victim, UMAX(1, level / 4), sn, FALSE);
}

void spell_ventriloquate(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        char buf1[MAX_STRING_LENGTH];
        char buf2[MAX_STRING_LENGTH];
        char speaker[MAX_INPUT_LENGTH];

        target_name = one_argument(target_name, speaker);

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You seem to have forgotten how to do that.\n\r", ch);
                return;
        }

        /*
         * Shade 22.3.22 - minor fixes
         */

        sprintf(buf1, "{W%s says '%s'{x\n\r", speaker, target_name);
        sprintf(buf2, "{WSomeone makes %s say '%s'{x\n\r", speaker, target_name);
        buf1[2] = UPPER(buf1[2]);

        for (vch = ch->in_room->people; vch; vch = vch->next_in_room)
        {
                /* if ( !is_name( speaker, vch->name ) ) */
                if (vch != ch && can_hear(vch))
                        send_to_char(
                            (creature_trait_value(vch, CREATURE_TRAIT_ILLUSION_IMMUNITY) > 0
                             || saves_spell(ch, level, vch)) ? buf2 : buf1, vch);
                else
                        send_to_char(buf1, ch);
        }

        return;
}

void spell_weaken(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "It has no physical strength to remove.\n\r",
                    ch);
                return;
        }

        if (is_affected(victim, sn)
        ||  saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                return;
        }

        af.type = sn;
        af.duration = level / 2;
        af.location = APPLY_STR;
        af.modifier = -4;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        if (ch != victim)
                send_to_char("You drain their strength.\n\r", ch);

        send_to_char("You feel weaker.\n\r", victim);
}

void spell_word_of_recall(int sn, int level, CHAR_DATA *ch, void *vo)
{
        if (!ch->fighting)
                do_recall((CHAR_DATA *)vo, "");
}

/*
 * NPC spells.
 */
void spell_acid_breath(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj_lose;
        OBJ_DATA *obj_next;
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;
        int hpch;
        bool resist = FALSE;

        if (has_elemental_resistance(victim, gsn_resist_acid))
                resist = TRUE;

        if (number_percent() < 2 * level && !saves_spell(ch, level, victim) && !IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER) && !is_affected(victim, gsn_dragon_shield) && !is_affected(victim, gsn_bonus_exotic))
        {

                for (obj_lose = victim->carrying; obj_lose; obj_lose = obj_next)
                {
                        int iWear;
                        obj_next = obj_lose->next_content;

                        if (obj_lose->deleted)
                                continue;

                        if (number_bits(2) != 0)
                                continue;

                        if (resist && number_bits(1))
                                continue;

                        switch (obj_lose->item_type)
                        {
                        case ITEM_ARMOR:
                                if (obj_lose->value[0] > 0)
                                {
                                        act("{Y$p is pitted and etched!{x",
                                            victim, obj_lose, NULL, TO_CHAR);
                                        if ((iWear = obj_lose->wear_loc) != WEAR_NONE)
                                                victim->armor += apply_ac(obj_lose, iWear);
                                        obj_lose->value[0] -= 1;
                                        obj_lose->cost = 0;

                                        if (iWear != WEAR_NONE)
                                                victim->armor -= apply_ac(obj_lose, iWear);
                                }
                                break;

                        case ITEM_CONTAINER:
                                if (obj_lose->pIndexData->vnum == OBJ_VNUM_STEEL_CACHE || is_floating_disc(obj_lose))
                                {
                                        break;
                                }
                                else
                                {
                                        act("{Y$p fumes and dissolves!{x",
                                            victim, obj_lose, NULL, TO_CHAR);
                                        extract_obj(obj_lose);
                                }
                                break;
                        }
                }
        }

        hpch = UMAX(10, ch->hit);
        dam = number_range(hpch / 8 + 1, hpch / 4);

        if (resist || saves_spell(ch, level, victim))
                dam /= 2;

        if (is_affected(victim, gsn_dragon_shield) || is_affected(victim, gsn_bonus_exotic))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

/* Resolve the breath's contact without its separate inventory damage. */
static void elemental_breath_hit(int sn, int level, CHAR_DATA *ch,
                                 CHAR_DATA *victim, int divisor, bool resist)
{
        int hpch = UMAX(10, ch->hit);
        int dam = number_range(hpch / divisor + 1, hpch / 4);

        if (resist || saves_spell(ch, level, victim))
                dam /= 2;

        if (is_affected(victim, gsn_dragon_shield)
        ||  is_affected(victim, gsn_bonus_exotic))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_fire_breath(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj_lose;
        OBJ_DATA *obj_next;
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        bool resist = FALSE;

        if (has_elemental_resistance(victim, gsn_resist_heat))
                resist = TRUE;

        if (number_percent() < 2 * level && !saves_spell(ch, level, victim) && !IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER) && !is_affected(victim, gsn_dragon_shield) && !is_affected(victim, gsn_bonus_exotic))
        {
                for (obj_lose = victim->carrying; obj_lose; obj_lose = obj_next)
                {
                        char *msg;
                        obj_next = obj_lose->next_content;

                        if (obj_lose->deleted)
                                continue;

                        if (number_bits(2) != 0)
                                continue;

                        if (resist && number_bits(1))
                                continue;

                        if (obj_lose->pIndexData->vnum == OBJ_VNUM_STEEL_CACHE || is_floating_disc(obj_lose))
                                continue;

                        switch (obj_lose->item_type)
                        {
                        default:
                                continue;
                        case ITEM_CONTAINER:
                                msg = "{Y$p ignites and burns!{x";
                                break;
                        case ITEM_POTION:
                                msg = "{Y$p bubbles and boils!{x";
                                break;
                        case ITEM_SCROLL:
                                msg = "{Y$p crackles and burns!{x";
                                break;
                        case ITEM_STAFF:
                                msg = "{Y$p smokes and chars!{x";
                                break;
                        case ITEM_WAND:
                                msg = "{Y$p sparks and sputters!{x";
                                break;
                        case ITEM_FOOD:
                                msg = "{Y$p blackens and crisps!{x";
                                break;
                        case ITEM_PILL:
                                msg = "{Y$p melts and drips!{x";
                                break;
                        case ITEM_PIPE:
                                msg = "{Y$p chars and blackens!{x";
                                break;
                        }

                        act(msg, victim, obj_lose, NULL, TO_CHAR);
                        extract_obj(obj_lose);
                }
        }

        elemental_breath_hit(sn, level, ch, victim, 8, resist);
}

void spell_steam_breath(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj_lose;
        OBJ_DATA *obj_next;
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        bool resist = FALSE;

        if (has_elemental_resistance(victim, gsn_resist_heat))
                resist = TRUE;

        if (number_percent() < 2 * level && !saves_spell(ch, level, victim) && !IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER) && !is_affected(victim, gsn_dragon_shield) && !is_affected(victim, gsn_bonus_exotic))
        {
                for (obj_lose = victim->carrying; obj_lose; obj_lose = obj_next)
                {
                        char *msg;
                        obj_next = obj_lose->next_content;

                        if (obj_lose->deleted)
                                continue;

                        if (number_bits(2) != 0)
                                continue;

                        if (resist && number_bits(1))
                                continue;

                        switch (obj_lose->item_type)
                        {
                        default:
                                continue;
                        case ITEM_SCROLL:
                                msg = "{Y$p is soggy and illegible!{x";
                                break;
                        case ITEM_FOOD:
                                msg = "{Y$p is saturated and slushy!{x";
                                break;
                        case ITEM_POISON_POWDER:
                                msg = "{Y$p turns into a watery paste!{x";
                                break;
                        case ITEM_PILL:
                                msg = "{Y$p is sodden and mushy!{x";
                                break;
                        case ITEM_CLIMBING_EQ:
                                msg = "{Y$p is soused and frays!{x";
                                break;
                        case ITEM_PAINT:
                                msg = "{Y$p is drenched and diluted!{x";
                                break;
                        case ITEM_AUCTION_TICKET:
                                msg = "{Y$p is soaked right through!{x";
                                break;
                        case ITEM_SMOKEABLE:
                                msg = "{Y$p becomes waterlogged pulp!{x";
                                break;
                        case ITEM_PIPE_CLEANER:
                                msg = "{Y$p is drenched and dripping!{x";
                                break;
                        }

                        act(msg, victim, obj_lose, NULL, TO_CHAR);
                        extract_obj(obj_lose);
                }
        }

        elemental_breath_hit(sn, level, ch, victim, 7, resist);
}

void spell_frost_breath(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj_lose;
        OBJ_DATA *obj_next;
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        bool resist = FALSE;

        if (has_elemental_resistance(victim, gsn_resist_cold))
                resist = TRUE;

        if (number_percent() < 2 * level && !saves_spell(ch, level, victim) && !IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER) && !is_affected(victim, gsn_dragon_shield) && !is_affected(victim, gsn_bonus_exotic))
        {
                for (obj_lose = victim->carrying; obj_lose; obj_lose = obj_next)
                {
                        char *msg;
                        obj_next = obj_lose->next_content;

                        if (obj_lose->deleted)
                                continue;

                        if (obj_lose->pIndexData->vnum == OBJ_VNUM_STEEL_CACHE || is_floating_disc(obj_lose))
                                continue;

                        if (number_bits(2) != 0)
                                continue;

                        if (resist && number_bits(1))
                                continue;

                        switch (obj_lose->item_type)
                        {
                        default:
                                continue;

                        case ITEM_CONTAINER:
                        case ITEM_DRINK_CON:
                        case ITEM_POTION:
                                msg = "{Y$p freezes and shatters!{x";
                                break;
                        }

                        act(msg, victim, obj_lose, NULL, TO_CHAR);
                        extract_obj(obj_lose);
                }
        }

        elemental_breath_hit(sn, level, ch, victim, 8, resist);
}

void spell_gas_breath(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        ACTION_ROOM_TARGET *targets;
        ROOM_INDEX_DATA *room;
        size_t count;
        size_t i;
        int deaths = action_deaths(ch);
        int dam;
        int hpch;

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;

        targets = action_room_snapshot(room, &count);
        if (!targets)
                return;
        for (i = 0; i < count; i++)
        {
                if (!action_character_in_room(ch, room, deaths))
                        break;
                vch = targets[i].character;
                if (!action_character_in_room(vch, room, targets[i].deaths))
                        continue;

                if (!can_be_poisoned(vch))
                        continue;

                if (!mob_interacts_players(vch))
                        continue;

                if (vch == ch->mount || is_group_members_mount(vch, ch) || is_same_group(vch, ch))
                        continue;

                if (IS_NPC(ch) ? !IS_NPC(vch) : (IS_NPC(vch) || ch->fighting == vch))
                {
                        if (IS_NPC(vch) && vch->rider && is_safe(ch, vch))
                                continue;

                        hpch = UMAX(10, ch->hit);
                        dam = number_range(hpch / 8 + 1, hpch / 4);

                        if (saves_spell(ch, level, vch))
                                dam /= 2;

                        if (is_affected(vch, gsn_dragon_shield) || is_affected(vch, gsn_bonus_exotic))
                                dam /= 2;
                        else
                                spell_nausea(gsn_nausea, level, ch, vch);

                        if (!action_character_in_room(ch, room, deaths)
                        ||  !action_character_in_room(vch, room, targets[i].deaths))
                                continue;
                        damage(ch, vch, dam, sn, FALSE);
                }
        }

        free(targets);
        return;
}

void spell_lightning_breath(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int hpch = UMAX(10, ch->hit);
        int dam = number_range(hpch / 8 + 1, hpch / 4);

        if (has_elemental_resistance(victim, gsn_resist_lightning) || saves_spell(ch, level, victim))
                dam /= 2;

        if (is_affected(victim, gsn_dragon_shield) || is_affected(victim, gsn_bonus_exotic))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

/*
 * Code for Psionicist spells/skills by Thelonius
 */

void spell_adrenaline_control(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = level;
        af.location = APPLY_DEX;
        af.modifier = 2;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        af.location = APPLY_CON;
        affect_to_char(victim, &af);

        send_to_char("You have given yourself an adrenaline rush!\n\r", ch);
        act("$n has given $mself an adrenaline rush!", ch, NULL, NULL, TO_ROOM);
}

void spell_agitation(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        static const int dam_each[] =
            {
                0,
                0, 0, 3, 6, 9, 12, 15, 18, 21, 24,
                24, 24, 25, 25, 26, 26, 26, 27, 27, 27,
                28, 28, 28, 29, 29, 29, 30, 30, 30, 31,
                31, 31, 32, 32, 32, 33, 33, 33, 34, 34,
                34, 35, 35, 35, 36, 36, 36, 37, 37, 37};

        level = UMIN(level, sizeof(dam_each) / sizeof(dam_each[0]) - 1);
        level = UMAX(0, level);
        dam = number_range(dam_each[level] / 2, dam_each[level] * 2);

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
        return;
}

void spell_aura_sight(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        char *msg;
        int ap = victim->alignment;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects don't have a moral character.\n\r", ch);
                return;
        }

        if (ap > 700)
                msg = "$N has an aura as white as the driven snow.";
        else if (ap > 350)
                msg = "$N is of excellent moral character.";
        else if (ap > 100)
                msg = "$N is often kind and thoughtful.";
        else if (ap > -100)
                msg = "$N doesn't have a firm moral commitment.";
        else if (ap > -350)
                msg = "$N lies to $S friends.";
        else if (ap > -700)
                msg = "Don't bring $N home to meet your family.";
        else
                msg = "Uh, check please!";

        act(msg, ch, NULL, victim, TO_CHAR);
}

void spell_awe(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (reject_mindless_target(ch, victim))
                return;

        if (ch == victim)
        {
                send_to_char("You are awestruck by your own brilliance!\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects cannot be awed.\n\r", ch);
                return;
        }

        if (victim->fighting == ch
        &&  !saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                stop_fighting(victim, TRUE);
                act("$N is in AWE of you, and refuses to continue fighting!", ch, NULL, victim, TO_CHAR);
                act("You are in AWE of $n and refuse to continue fighting them!", ch, NULL, victim, TO_VICT);
                act("$N is in AWE of $n, and refuses to continue fighting them!", ch, NULL, victim, TO_NOTVICT);
        }
        else
        {
                send_to_char("You fail to inspire awe in your enemy.\n\r", ch);
                return;
        }
        return;
}

void spell_ballistic_attack(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        static const int dam_each[] =
            {
                0,
                3, 4, 4, 5, 6, 6, 6, 7, 7, 7,
                7, 7, 8, 8, 8, 9, 9, 9, 10, 10,
                10, 11, 11, 11, 12, 12, 12, 13, 13, 13,
                14, 14, 14, 15, 15, 15, 16, 16, 16, 17,
                17, 17, 18, 18, 18, 19, 19, 19, 20, 20};

        level = UMIN(level, sizeof(dam_each) / sizeof(dam_each[0]) - 1);
        level = UMAX(0, level);
        dam = number_range(dam_each[level] / 2, dam_each[level] * 2);

        if (saves_spell(ch, level, victim))
                dam /= 2;

        act("You chuckle as a stone strikes $N.", ch, NULL, victim, TO_CHAR);
        damage(ch, victim, dam, sn, FALSE);
        return;
}

void spell_biofeedback(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                sn,
                AFF_SANCTUARY,
                TRUE))
        {
                return;
        }

        af.type = sn;
        af.duration = number_fuzzy(level / 8);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_SANCTUARY;
        affect_to_char(victim, &af);

        send_to_char("<15>A white aura surrounds you.<0>\n\r", victim);
        act("<15>$c is surrounded by a white aura.<0>", victim, NULL, NULL, TO_ROOM);
        return;
}

void spell_cell_adjustment(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int well_count = 0;

        if (is_affected(victim, gsn_poison)
        ||  is_affected(victim, gsn_venom))
        {
                if (is_affected(victim, gsn_poison))
                        affect_strip(victim, gsn_poison);

                if (is_affected(victim, gsn_venom))
                        affect_strip(victim, gsn_venom);

                send_to_char(
                    "<229>A w<228>ar<227>m f<226>ee<220>li<226>ng "
                    "<227>ru<228>ns <229>th<228>ro<227>ug<226>h "
                    "y<220>ou<226>r b<227>od<228>y.<0>\n\r",
                    victim);

                act(
                    "$N looks better.",
                    ch,
                    NULL,
                    victim,
                    TO_NOTVICT);

                well_count++;
        }

        if (is_affected(victim, gsn_nausea))
        {
                affect_strip(victim, gsn_nausea);

                if (well_count == 0)
                {
                        send_to_char(
                            "<229>A w<228>ar<227>m f<226>ee<220>li<226>ng "
                            "<227>ru<228>ns <229>th<228>ro<227>ug<226>h "
                            "y<220>ou<226>r b<227>od<228>y.<0>\n\r",
                            victim);

                        act(
                            "$N looks better.",
                            ch,
                            NULL,
                            victim,
                            TO_NOTVICT);
                }

                well_count++;
        }

        if (is_affected(victim, gsn_fleshrot))
        {
                affect_strip(victim, gsn_fleshrot);
                affect_strip(victim, gsn_blindness);

                affect_strip_raw_bit(
                    victim,
                    AFF_DOT);

                affect_strip_raw_bit(
                    victim,
                    AFF_BLIND);

                if (!is_affected(victim, gsn_target))
                {
                        affect_strip_raw_bit(
                            victim,
                            AFF_EYE_TRAUMA);
                }

                if (well_count == 0)
                {
                        send_to_char(
                            "<229>A w<228>ar<227>m f<226>ee<220>li<226>ng "
                            "<227>ru<228>ns <229>th<228>ro<227>ug<226>h "
                            "y<220>ou<226>r b<227>od<228>y.<0>\n\r",
                            victim);

                        act(
                            "$N looks better.",
                            ch,
                            NULL,
                            victim,
                            TO_NOTVICT);
                }

                well_count++;
        }

        if (!IS_NPC(victim))
        {
                if (victim->pcdata->condition[COND_DRUNK] > 0)
                {
                        victim->pcdata->condition[COND_DRUNK] = 0;
                        send_to_char("You sober up.\n\r", victim);
                }

                well_count++;
        }

        if (is_affected(victim, gsn_curse))
        {
                affect_strip(victim, gsn_curse);
                send_to_char("Your curse is lifted.\n\r", victim);
                well_count++;
        }

        return;
}

void spell_combat_mind(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (reject_mindless_target(ch, victim))
                return;

        if (is_affected(victim, sn))
        {
                if (victim == ch)
                        send_to_char("You already understand battle tactics.\n\r", victim);
                else
                        act("$N already understands battle tactics.",
                            ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects cannot understand battle tactics.\n\r", ch);
                return;
        }

        af.type = sn;
        af.duration = level + 3;
        af.location = APPLY_HITROLL;
        af.modifier = level / 6;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        af.location = APPLY_AC;
        af.modifier = -level / 2 - 5;
        affect_to_char(victim, &af);

        if (victim != ch)
        {
                send_to_char("You heighten their combat skills.\n\r", ch);
                credit_group_support(ch, victim);
        }

        send_to_char("You gain a keen understanding of battle tactics.\n\r", victim);
        return;
}

void spell_recharge_mana(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        victim->mana = effective_max_mana(victim) - victim->aggro_dam;
        update_pos(victim);

        if (ch != victim)
                send_to_char("Ok.\n\r", ch);
        send_to_char("Ahhhhhh... your mana surges as it flows through your body!\n\r", victim);
        return;
}

void spell_restoration(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (!ch || ch->deleted || !victim || victim->deleted)
                return;
        if (drained_stack_count(victim) == 0
        && !is_affected(victim, gsn_strength_drain))
        {
                send_to_char("There is no drained life force to restore.\n\r", ch);
                return;
        }

        /* The ceilings return, but current HP, mana and movement stay put. */
        clear_drained_condition(victim);
        clear_strength_drain(victim);
        send_to_char("Your life force is fully restored.\n\r", victim);
        if (ch != victim)
        {
                act("You restore $N's life force.", ch, NULL, victim, TO_CHAR);
                act("$N looks more like $S old self.", ch, NULL, victim, TO_NOTVICT);
                credit_group_support(ch, victim);
        }
        else
                act("$n looks more like $s old self.", ch, NULL, NULL, TO_ROOM);
}

void spell_vitalize(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (!IS_NPC(ch))
                return;

        if (drained_stack_count(victim) > 0)
                send_to_char("Your life force is fully restored.\n\r", victim);
        clear_drained_condition(victim);
        clear_strength_drain(victim);
        if (hearing_can_be_restored(victim))
                restore_hearing(victim);

        if (!holy_burns_prevent_healing(ch, victim)
        &&  victim->hit < aggravated_healing_limit(victim))
                victim->hit = aggravated_healing_limit(victim);
        if (victim->mana < effective_max_mana(victim))
                victim->mana = effective_max_mana(victim);
        if (victim->move < victim->max_move)
                victim->move = victim->max_move;

        send_to_char("You feel a massive rush as raw magical energy courses through your body.\n\r", victim);
        return;
}

void spell_complete_healing(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_hit = victim->hit;
        bool was_confused = IS_AFFECTED(victim, AFF_CONFUSION) != 0;

        /* Twice Power Heal's base damage; living healing stays as it was. */
        if (positive_healing_harms_undead(sn, level, ch, victim, 600))
                return;

        if (victim == ch->fighting)
                return;

        if (victim->hit > effective_max_hit(victim))
                return;

        if (IS_NPC(victim))
        {
                if (IS_SET(victim->act, ACT_NO_HEAL))
                        return;
        }

        if (holy_burns_prevent_healing(ch, victim))
                return;

        if (victim->hit < aggravated_healing_limit(victim))
        {
                long long missing = (long long)aggravated_healing_limit(victim) - victim->hit;

                victim->hit = (long long)victim->hit
                            + holy_healing_amount(sn, victim, missing);
        }

        update_pos(victim);

        if (IS_AFFECTED(victim, AFF_CONFUSION)
        &&  is_affected(victim, gsn_confusion))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_CONFUSION);

                affect_strip(
                    victim,
                    gsn_confusion);

                send_to_char(
                    "You feel less confused.\n\r",
                    victim);
        }

        if (IS_AFFECTED(victim, AFF_CONFUSION)
        &&  is_affected(victim, gsn_confusion))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_CONFUSION);

                affect_strip(
                    victim,
                    gsn_confusion);

                send_to_char(
                    "You feel less confused.\n\r",
                    victim);
        }

        if (ch != victim)
        {
                send_to_char("Ok.\n\r", ch);
                if (victim->hit > old_hit
                ||  (was_confused && !IS_AFFECTED(victim, AFF_CONFUSION)))
                {
                        credit_group_support(ch, victim);
                }
        }

        if (is_player_vampire(victim))
        {
                send_to_char(
                    "The holy magic restores some of your strength.\n\r",
                    victim);

                arena_commentary(
                    "$n recovers some strength.",
                    ch,
                    ch);
        }
        else
        {
                send_to_char(
                    "Ahhhhhh... you are completely healed!\n\r",
                    victim);

                arena_commentary(
                    "$n is completely healed.",
                    ch,
                    ch);
        }

        ch->backstab = 0;
}

void spell_control_flames(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        static const int dam_each[] =
            {
                0,
                0, 0, 0, 2, 4, 8, 12, 16, 20, 24,
                28, 32, 35, 38, 40, 42, 44, 45, 45, 45,
                46, 46, 46, 47, 47, 47, 48, 48, 48, 49,
                49, 49, 50, 50, 50, 51, 51, 51, 52, 52,
                52, 53, 53, 53, 54, 54, 54, 55, 55, 55};

        if (!get_eq_char(ch, WEAR_LIGHT))
        {
                send_to_char("You must be carrying a light source.\n\r", ch);
                return;
        }

        level = UMIN(level, sizeof(dam_each) / sizeof(dam_each[0]) - 1);
        level = UMAX(0, level);
        dam = number_range(dam_each[level] / 2, dam_each[level] * 2);

        if (has_elemental_resistance(victim, gsn_resist_heat) || saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_create_sound(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        char buf1[MAX_STRING_LENGTH];
        char buf2[MAX_STRING_LENGTH];
        char speaker[MAX_INPUT_LENGTH];
        char *message;

        message = one_argument(target_name, speaker);
        if (speaker[0] == '\0' || message[0] == '\0')
        {
                send_to_char("Create sound requires a speaker and a message.\n\r", ch);
                return;
        }

        sprintf(buf1, "%s says '%s'.\n\r", speaker, message);
        sprintf(buf2, "Someone makes %s say '%s'.\n\r", speaker, message);
        buf1[0] = UPPER(buf1[0]);

        for (vch = ch->in_room->people; vch; vch = vch->next_in_room)
        {
                if (can_hear(vch) && !is_name(speaker, vch->name))
                        send_to_char(saves_spell(ch, level, vch) ? buf2 : buf1, vch);
        }
        return;
}

void spell_death_field(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        ACTION_ROOM_TARGET *targets;
        ROOM_INDEX_DATA *room;
        size_t count;
        size_t i;
        int deaths = action_deaths(ch);
        int dam;
        int hpch;

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;

        if (!IS_EVIL(ch))
        {
                send_to_char("You are not evil enough to do that!\n\r", ch);
                return;
        }

        send_to_char("A black fog emanates from you!\n\r", ch);
        act("A black fog emanates from $n!", ch, NULL, ch, TO_ROOM);

        targets = action_room_snapshot(room, &count);
        if (!targets)
                return;
        for (i = 0; i < count; i++)
        {
                if (!action_character_in_room(ch, room, deaths))
                        break;
                vch = targets[i].character;
                if (!action_character_in_room(vch, room, targets[i].deaths))
                        continue;

                /* Undead sit this one out; the fog neither hurts nor heals them. */
                if (IS_UNDEAD(vch))
                        continue;

                if (vch == ch->mount || is_group_members_mount(vch, ch) || is_same_group(vch, ch))
                        continue;

                if (!mob_interacts_players(vch))
                        continue;

                if (!IS_NPC(ch) ? IS_NPC(vch) : IS_NPC(vch))
                {
                        hpch = URANGE(10, ch->hit, 999);
                        if (!saves_spell(ch, level, vch) && (level <= vch->level + 5 && level >= vch->level - 5))
                        {
                                dam = 10; /* Enough to compensate for sanct. and prot. */
                                vch->hit = 1;
                                update_pos(vch);
                                send_to_char("The black fog envelops you!\n\r", vch);
                                act("The black fog envelops $N!", ch, NULL, vch, TO_ROOM);
                        }
                        else
                                dam = number_range(hpch / 16 + 1, hpch / 8);

                        damage(ch, vch, dam, sn, FALSE);
                }
        }
        free(targets);
}

void spell_decay(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        int chance;

        if (obj == NULL)
        {
                send_to_char("You don't see anything like that here.\n\r", ch);
                return;
        }

        if (ch->fighting)
        {
                send_to_char("Not while you're fighting!\n\r", ch);
                return;
        }

        if (!IS_SET(obj->extra_flags, ITEM_TRAP))
        {
                send_to_char("It doesn't appear to be trapped.\n\r", ch);
                return;
        }

        chance = (ch->pcdata->learned[gsn_decay] * 2) / 3;

        if (!IS_NPC(ch) && get_curr_int(ch) > 22)
                chance += 10;

        if (number_percent() > chance)
        {
                send_to_char("Your spell has no discernible effect on the trap.\n\r", ch);
                return;
        }

        REMOVE_BIT(obj->extra_flags, ITEM_TRAP);

        obj->trap_dam = 0;
        obj->trap_eff = 0;
        obj->trap_charge = 0;
        send_to_char("<173>The trap mechanism ages thousands of years in an instant--it crumbles into dust!<0>\n\r", ch);
        return;
}

void spell_detonate(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        static const int dam_each[] =
            {
                0,
                0, 0, 0, 0, 0, 5, 10, 15, 20, 25,
                30, 35, 40, 45, 50, 60, 65, 65, 70, 75,
                80, 85, 90, 95, 100, 102, 104, 106, 108, 110,
                113, 114, 116, 118, 120, 122, 124, 126, 128, 130,
                134, 138, 142, 146, 150, 160, 170, 180, 190, 200};

        level = UMIN(level, sizeof(dam_each) / sizeof(dam_each[0]) - 1);
        level = UMAX(0, level);

        dam = dice(level, 6);

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
        return;
}

void spell_deter(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_NPC(ch))
                return;

        if (spell_status_already_present(
                ch,
                victim,
                sn,
                AFF_DETER,
                TRUE))
        {
                return;
        }

        af.type = sn;
        af.duration = number_fuzzy(level / 20);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_DETER;
        affect_to_char(victim, &af);

        credit_group_support(ch, victim);

        if (ch != victim)
                send_to_char("Ok.\n\r", ch);

        act("$n is protected from hostile creatures.", ch, NULL, victim, TO_ROOM);
        act("Hostile creatures no longer attack you.", ch, NULL, victim, TO_CHAR);
}

void spell_disintegrate(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        OBJ_DATA *obj_lose;
        OBJ_DATA *obj_next;

        if (!IS_NPC(victim) && (victim->form == FORM_PHOENIX || IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER)))
                return;

        if (!saves_spell(ch, level, victim))
        {
                for (obj_lose = victim->carrying; obj_lose; obj_lose = obj_next)
                {
                        obj_next = obj_lose->next_content;

                        if (obj_lose->deleted)
                                continue;

                        if (number_bits(2) != 0)
                                continue;

                        act("$p disintegrates!", victim, obj_lose, NULL, TO_CHAR);
                        act("$n's $p disintegrates!", victim, obj_lose, NULL, TO_ROOM);
                        if (is_floating_disc(obj_lose))
                                spill_floating_disc(obj_lose, victim->in_room);
                        extract_obj(obj_lose);
                }
                damage(ch, victim, UMIN(level, victim->hit - 1), sn, FALSE);
        }
        else
        {
                damage(ch, victim, 0, sn, FALSE);
                return;
        }

        if ((IS_NPC(ch) || IS_NPC(victim))
        &&  !(IS_NPC(victim) && IS_SET(victim->act, ACT_UNKILLABLE))
        &&  !saves_spell(ch, level, victim))
        {
                act("You have DISINTEGRATED $N!", ch, NULL, victim, TO_CHAR);
                act("You have been DISINTEGRATED by $n!", ch, NULL, victim, TO_VICT);
                act("$n's spell DISINTEGRATES $N!", ch, NULL, victim, TO_NOTVICT);

                if (!IS_NPC(victim))
                {
                        char buf[MAX_STRING_LENGTH];
                        sprintf(buf, "%s has been DISINTEGRATED by %s at %s!",
                                victim->name,
                                IS_NPC(ch) ? ch->short_descr : ch->name,
                                victim->in_room->name);
                        do_info(victim, buf);
                }

                stop_fighting(victim, TRUE);

                if (IS_NPC(victim))
                        mprog_death_trigger(victim);

                if (victim->mount)
                        strip_mount(victim);

                if (victim->rider)
                        strip_mount(victim->rider);

                if (IS_NPC(victim))
                        extract_char(victim, TRUE);
                else
                        raw_kill(ch, victim, FALSE);
        }
}

void spell_displacement(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = 12 + level;
        af.location = APPLY_AC;
        af.modifier = 4 - level;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<251>Y<250>o<249>u<248>r <247>f<246>o<245>r<244>m <243>s<242>h<243>i<244>m<245>m<246>e<247>r<248>s<249>, <250>a<251>n<250>d <249>y<248>o<247>u <246>a<245>p<244>p<243>e<242>a<243>r <244>d<245>i<246>s<247>p<248>l<249>a<250>c<251>e<250>d<249>.<0>\n\r", victim);
        act("$N shimmers and appears in a different location.",
            ch, NULL, victim, TO_NOTVICT);
        return;
}

void spell_domination(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        return;

        if (victim == ch)
        {
                send_to_char("Dominate yourself?  You're weird.\n\r", ch);
                return;
        }

        if (!IS_NPC(victim))
        {
                send_to_char("You cannot dominate other players.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && (IS_SET(victim->act, ACT_OBJECT)))
        {
                send_to_char("You cannot dominate objects.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_CHARM) || IS_SET(victim->act, ACT_NOCHARM) || IS_AFFECTED(ch, AFF_CHARM) || level < victim->level || ch->mount == victim || victim->rider || IS_SET(victim->act, ACT_BANKER) || IS_SET(victim->act, ACT_CLAN_GUARD) || !mob_interacts_players(victim) || mob_is_quest_target(victim) || saves_resistance_effect(ch, level, victim, skill_table[sn].res_type))
        {
                send_to_char("Your domination failed.\n\r", ch);
                return;
        }

        if (victim->mount)
                return;

        if (victim->master)
                stop_follower(victim);

        add_follower(victim, ch);

        af.type = sn;
        af.duration = number_fuzzy(level / 4);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_CHARM;
        affect_to_char(victim, &af);

        act("Your will dominates $N!", ch, NULL, victim, TO_CHAR);
        act("Your will is dominated by $n!", ch, NULL, victim, TO_VICT);
        return;
}

void spell_ectoplasmic_form(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                sn,
                AFF_PASS_DOOR,
                TRUE))
        {
                return;
        }

        af.type = sn;
        af.duration = number_fuzzy(level / 4);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_PASS_DOOR;
        affect_to_char(victim, &af);

        send_to_char("<230>You turn translucent.<0>\n\r", victim);
        act("$n turns translucent.", victim, NULL, NULL, TO_ROOM);
        return;
}

void spell_ego_whip(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (reject_mindless_target(ch, victim))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "It has no ego to crush.\n\r",
                    ch);
                return;
        }

        if (is_affected(victim, sn)
        ||  saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                return;
        }

        af.type = sn;
        af.duration = level;
        af.location = APPLY_HITROLL;
        af.modifier = -2;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        af.location = APPLY_SAVING_SPELL;
        af.modifier = 2;
        affect_to_char(victim, &af);

        af.location = APPLY_AC;
        af.modifier = level / 2;
        affect_to_char(victim, &af);

        if (ch != victim)
                act("You ridicule $N about $S childhood.", ch, NULL, victim, TO_CHAR);

        send_to_char("Your ego takes a beating.\n\r", victim);
        act("$N's ego is crushed by $n!", ch, NULL, victim, TO_NOTVICT);

        return;
}

void spell_energy_containment(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = level / 2 + 7;
        af.modifier = -level / 4;
        af.location = APPLY_SAVING_SPELL;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("You can now absorb some forms of energy.\n\r", ch);
        return;
}

void spell_enhance_armor(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        AFFECT_DATA *paf;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_ENHANCE_ARMOR + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (obj->wear_loc != WEAR_NONE || obj->item_type != ITEM_ARMOR
            || object_is_magical(obj) || obj->affected)
        {
                send_to_char("That item cannot be enhanced.\n\r", ch);
                return;
        }

        if (!affect_free)
        {
                paf = alloc_perm(sizeof(*paf));
        }
        else
        {
                paf = affect_free;
                affect_free = affect_free->next;
        }

        if (in_sc_room)
                send_to_char("{MYour use of spellcrafting resources increases the power of your enchantment!{x\n\r", ch);

        paf->type = sn;
        paf->duration = -1;
        paf->location = APPLY_AC;
        paf->bitvector = 0;
        paf->next = obj->affected;
        paf->modifier = (in_sc_room) ? -((level * mod_room_bonus) / (8 * 100)) : -level / 8;

        obj->affected = paf;

        if (IS_GOOD(ch))
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_EVIL);
                act("$p glows blue.", ch, obj, NULL, TO_CHAR);
        }
        else if (IS_EVIL(ch))
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_GOOD);
                act("$p glows red.", ch, obj, NULL, TO_CHAR);
        }
        else
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_EVIL);
                SET_BIT(obj->extra_flags, ITEM_ANTI_GOOD);
                act("$p glows yellow.", ch, obj, NULL, TO_CHAR);
        }

        send_to_char("Ok.\n\r", ch);
        return;
}

void spell_enhanced_strength(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, gsn_giant_strength) || is_affected(victim, gsn_enhanced_strength))
                return;

        af.type = sn;
        af.duration = 12 + level;
        af.location = APPLY_STR;
        af.modifier = 1 + (level >= 15) + (level >= 25);
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("Your strength is enhanced!\n\r", victim);
        return;
}

void spell_flesh_armor(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_FLESH_ARMOR + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (is_affected(victim, sn))
                return;

        if (in_sc_room)
                send_to_char("{MYour use of spellcrafting resources increases the toughness of your flesh armor!{x\n\r", ch);

        af.type = sn;
        af.duration = 12 + level;
        af.location = APPLY_AC;
        af.modifier = (in_sc_room) ? -((40 * mod_room_bonus) / 100) : -40;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<75>Your flesh turns to steel.<0>\n\r", victim);
        act("$N's flesh turns to steel.", ch, NULL, victim, TO_NOTVICT);
        return;
}

void spell_inertial_barrier(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *gch;
        AFFECT_DATA af;

        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
        {
                if (!is_same_group(gch, ch))
                        continue;

                if (spell_status_already_present(
                        ch,
                        gch,
                        sn,
                        AFF_PROTECT,
                        FALSE))
                {
                        continue;
                }

                act("An inertial barrier forms around $n.", gch, NULL, NULL, TO_ROOM);
                send_to_char("An inertial barrier forms around you.\n\r", gch);

                af.type = sn;
                af.duration = 12 + level;
                af.modifier = 0;
                af.location = APPLY_NONE;
                af.bitvector = AFF_PROTECT;
                affect_to_char(gch, &af);
        }
        return;
}

void spell_inflict_pain(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (reject_mindless_target(ch, victim))
                return;
        if (!can_experience_pain(victim))
        {
                send_to_char("They are insensible to pain.\n\r", ch);
                return;
        }

        damage(ch, victim, dice(2, 10) + level / 2, sn, FALSE);
        return;
}

void spell_intellect_fortress(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *gch;
        AFFECT_DATA af;

        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
        {
                if (!is_same_group(gch, ch) || is_affected(gch, sn))
                        continue;

                send_to_char("A virtual fortress forms around you.\n\r", gch);
                act("A virtual fortress forms around $N.", gch, NULL, gch, TO_ROOM);

                af.type = sn;
                af.duration = 12 + level;
                af.location = APPLY_AC;
                af.modifier = -40;
                af.bitvector = 0;
                affect_to_char(gch, &af);
        }
        return;
}

void spell_lend_health(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int hpch;

        if (ch == victim)
        {
                send_to_char("Lend health to yourself?  Weird idea.\n\r", ch);
                return;
        }

        if (holy_burns_prevent_healing(ch, victim))
                return;

        hpch = (int)UMIN(100,
            (long long)aggravated_healing_limit(victim) - victim->hit);

        if (hpch < 1)
        {
                act("Nice thought, but $N doesn't need healing.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if ((long long)ch->hit - hpch < 100)
        {
                send_to_char("You aren't healthy enough yourself!\n\r", ch);
                return;
        }

        hpch = heal_hit_points(victim, hpch);
        if (hpch < 1)
        {
                act("Nice thought, but $N doesn't need healing.", ch, NULL, victim, TO_CHAR);
                return;
        }
        ch->hit -= hpch;
        update_pos(victim);
        update_pos(ch);

        act("You lend some of your health to $N.", ch, NULL, victim, TO_CHAR);
        act("$n lends you some of $s health.", ch, NULL, victim, TO_VICT);

        credit_group_support(ch, victim);
}

void spell_levitation(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (spell_status_already_present(
                ch,
                victim,
                gsn_levitation,
                AFF_FLYING,
                TRUE))
        {
                return;
        }

        af.type = sn;
        af.duration = 12 + level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_FLYING;
        affect_to_char(victim, &af);

        if (IS_SET(victim->act, PLR_FALLING))
        {
                send_to_char("You stabilise and come to a halt--you are no longer falling!\n\r", victim);
                act("$n stops falling and rises back into the air.", victim, NULL, NULL, TO_ROOM);
                REMOVE_BIT(victim->act, PLR_FALLING);
        }
        else
        {
                send_to_char("The feeling of weight leaves your body.\n\r", victim);
                act("$n becomes weightless.", victim, NULL, NULL, TO_ROOM);
        }

        return;
}

void spell_mental_barrier(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = 12 + level;
        af.location = APPLY_AC;
        af.modifier = -20;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("You erect a mental barrier around yourself.\n\r", victim);
}

void spell_mind_thrust(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (reject_mindless_target(ch, victim))
                return;

        damage(ch, victim, dice(1, 10) + level / 2, sn, FALSE);
}

void spell_project_force(int sn, int level, CHAR_DATA *ch, void *vo)
{
        damage(ch, (CHAR_DATA *)vo, dice(4, 6) + level, sn, FALSE);
}

void spell_psionic_blast(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        if (reject_mindless_target(ch, victim))
                return;

        dam = number_range(20, 30) + dice(level, 4);

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_psychic_crush(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (reject_mindless_target(ch, victim))
                return;

        damage(ch, victim, dice(3, 5) + level, sn, FALSE);
}

void spell_psychic_drain(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (reject_mindless_target(ch, victim))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "Objects have no strength to drain.\n\r",
                    ch);
                return;
        }

        if (is_affected(victim, sn)
        ||  saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                return;
        }

        af.type = sn;
        af.duration = level / 2;
        af.location = APPLY_STR;
        af.modifier = -1 - (level >= 10) - (level >= 20) - (level >= 30);
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("You feel drained.\n\r", victim);
        act("$n appears drained of strength.", victim, NULL, NULL, TO_ROOM);
        return;
}

void spell_psychic_healing(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int heal;

        heal = dice(3, 6) + 2 * level / 3;

        if (IS_NPC(victim))
        {
                if (IS_SET(victim->act, ACT_NO_HEAL))
                {
                        return;
                }
        }

        if (victim->hit > effective_max_hit(victim))
                return;

        if (holy_burns_prevent_healing(ch, victim))
                return;
        heal_hit_points(victim, heal);
        update_pos(victim);

        send_to_char("You feel better!\n\r", victim);
}

void spell_share_strength(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (victim == ch)
        {
                send_to_char("You can't share strength with yourself.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't share strength with an object.\n\r", ch);
                return;
        }

        if (is_affected(victim, sn))
        {
                act("$N already shares someone's strength.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if ((get_curr_str(ch) <= 5) || (IS_AFFECTED(ch, AFF_TORSO_TRAUMA)))
        {
                send_to_char("You are too weak to share your strength.\n\r", ch);
                return;
        }

        af.type = sn;
        af.duration = level;
        af.location = APPLY_STR;
        af.modifier = 1 + (level >= 20) + (level >= 30);
        af.bitvector = 0;
        affect_to_char(victim, &af);

        credit_group_support(ch, victim);

        af.modifier = -1 - (level >= 20) - (level >= 30);
        affect_to_char(ch, &af);

        act("You share your strength with $N.", ch, NULL, victim, TO_CHAR);
        act("$n shares $s strength with you.", ch, NULL, victim, TO_VICT);
}

void spell_thought_shield(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = 12 + level;
        af.location = APPLY_AC;
        af.modifier = -20;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("You have created a shield around yourself.\n\r", ch);
}

void spell_ultrablast(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        CHAR_DATA *vch_next;
        int dam;
        int hpch;

        for (vch = ch->in_room->people; vch; vch = vch_next)
        {
                vch_next = vch->next_in_room;

                if (vch == ch->mount || is_group_members_mount(vch, ch) || is_same_group(vch, ch))
                        continue;

                if (!mob_interacts_players(vch))
                        continue;

                if (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch))
                {
                        if (reject_mindless_target(ch, vch))
                                continue;

                        hpch = UMAX(10, ch->hit);
                        dam = number_range(hpch / 8 + 1, hpch / 4);

                        if (saves_spell(ch, level, vch))
                                dam /= 1.5;

                        damage(ch, vch, dam, sn, FALSE);
                }
        }
}

void spell_wrath_of_god(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        CHAR_DATA *vch_next;
        int dam;
        int hpch;

        act("You call upon the wrath of $D!", ch, NULL, NULL, TO_CHAR);
        act("$n calls upon $s god to bring death to $s enemies!", ch, NULL, NULL, TO_ROOM);

        for (vch = ch->in_room->people; vch; vch = vch_next)
        {
                vch_next = vch->next_in_room;

                if (!mob_interacts_players(vch))
                        continue;

                if (vch == ch->mount || is_group_members_mount(vch, ch) || is_same_group(vch, ch))
                        continue;

                if (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch))
                {
                        hpch = UMAX(10, ch->hit);
                        dam = number_range(hpch / 8 + 1, hpch / 4);

                        if (saves_spell(ch, level, vch))
                                dam /= 1.5;

                        damage(ch, vch, dam, sn, FALSE);
                }
        }
}

void spell_spiritwrack(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        if (!has_soul(victim))
        {
                send_to_char("There is no soul there for the spirits to torment.\n\r", ch);
                return;
        }

        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                if (ch != victim)
                {
                        send_to_char(
                            "Your victim resists your spirits!\n\r",
                            ch);
                }
                else
                {
                        send_to_char(
                            "You resist the torment of hateful spirits!\n\r",
                            ch);
                }

                return;
        }

        af.type = sn;
        af.duration = level / 5;
        af.location = APPLY_AC;
        af.modifier = level * 2 / 3;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        af.location = APPLY_HITROLL;
        af.modifier = -(level / 2 - 5);
        affect_to_char(victim, &af);

        af.location = APPLY_DAMROLL;
        af.modifier = -(level / 3 - 5);
        affect_to_char(victim, &af);

        if (ch != victim)
        {
                send_to_char("You summon a horde of spirits to torment your victim.\n\r", ch);
                send_to_char("You are disoriented by the spiritual torment inflicted on you.\n\r", victim);
        }
        else
        {
                send_to_char("A horde of spirits inflict spiritual torment on you!\n\r", ch);
        }

        return;
}

void spell_feeblemind(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (reject_mindless_target(ch, victim))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects have no mind for you to enfeeble.\n\r", ch);
                return;
        }

        if (is_affected(victim, sn))
                return;

        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                if (ch != victim)
                {
                        send_to_char(
                            "Your attempt to enfeeble your victim's mind is resisted.\n\r",
                            ch);
                }

                if (victim->gag < 2)
                {
                        send_to_char(
                            "You resist the assault on your mind.\n\r",
                            victim);
                }

                return;
        }

        af.type = sn;
        af.duration = level / 4;
        af.location = APPLY_WIS;
        af.modifier = -4;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        af.location = APPLY_INT;
        af.modifier = -4;
        affect_to_char(victim, &af);

        af.location = APPLY_MANA;
        af.modifier = -level;
        affect_to_char(victim, &af);

        if (ch != victim)
        {
                send_to_char("Your victim turns into a simpleton.\n\r", ch);
        }
        send_to_char("Huh... What?... Where?... You are dazed!\n\r", victim);
        return;
}

void spell_wither(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        ROOM_INDEX_DATA *room = ch->in_room;
        int source_deaths = action_deaths(ch);
        int victim_deaths = action_deaths(victim);
        int dam;
        bool resisted;
        bool immune;

        /* Item and special casts must respect the same immunity as CAST. */
        immune = get_resistance_result(victim, skill_table[sn].res_type)
            == RES_RESULT_IMMUNE;
        dam = dice(level, 8);
        dam += level;
        resisted = saves_supernatural_effect(
            ch, level, victim, 0, SUPERNATURAL_DRAIN);
        if (resisted)
                dam /= 1.5;

        if (spell_attack_number == 1 && ch != victim)
        {
                act("You drain the life essence from your victim!", ch, NULL, NULL, TO_CHAR);
                act("$c drains $N's life essence away!", ch, NULL, victim, TO_NOTVICT);
        }

        /* Drained replaces this spell's former aggravated-damage component. */
        damage(ch, victim, dam, sn, FALSE);
        if (!resisted && !immune
        &&  action_character_in_room(ch, room, source_deaths)
        &&  action_character_in_room(victim, room, victim_deaths))
                add_drained_stack(victim);
}

bool spell_imprint(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        int sp_slot, spells, i, mana;
        char buf[MAX_STRING_LENGTH];

        if (gateway_spell(sn) || skill_table[sn].spell_fun == spell_null)
        {
                send_to_char("That is not a spell.\n\r", ch);
                return FALSE;
        }

        /* Sparse spell slots must preserve every existing enchantment. */
        sp_slot = 0;
        spells = 0;
        for (i = 1; i < 4; i++)
        {
                if (obj->value[i] != -1)
                        spells++;
                else if (sp_slot == 0)
                        sp_slot = i;
        }

        if (sp_slot == 0)
        {
                act("$p cannot contain any more spells.", ch, obj, NULL, TO_CHAR);
                return FALSE;
        }

        /* scribe/brew costs 4 times the normal mana required to cast the spell */

        mana = 4 * mana_cost(ch, sn);

        if (!IS_NPC(ch) && ch->mana < mana)
        {
                send_to_char("You don't have enough mana.\n\r", ch);
                return FALSE;
        }

        if (number_percent() > ch->pcdata->learned[sn])
        {
                send_to_char("You lost your concentration.\n\r", ch);
                ch->mana -= mana / 2;
                return FALSE;
        }

        /* executing the imprinting process */
        ch->mana -= mana;
        obj->value[sp_slot] = sn;

        /* Making it successively harder to pack more spells into potions or
         scrolls - JH */

        switch (spells + 1)
        {
        default:
                bug("sp_slot has more than %d spells.", spells + 1);
                return FALSE;

        case 1:
                if (number_percent() > 80)
                {
                        sprintf(buf, "The magic enchantment has failed --- the %s vanishes.\n\r", item_type_name(obj));
                        send_to_char(buf, ch);
                        extract_obj(obj);
                        return FALSE;
                }
                break;

        case 2:
                if (number_percent() > 60)
                {
                        sprintf(buf, "The magic enchantment has failed --- the %s vanishes.\n\r", item_type_name(obj));
                        send_to_char(buf, ch);
                        extract_obj(obj);
                        return FALSE;
                }
                break;

        case 3:
                if (number_percent() > 40)
                {
                        sprintf(buf, "The magic enchantment has failed --- the %s vanishes.\n\r", item_type_name(obj));
                        send_to_char(buf, ch);
                        extract_obj(obj);
                        return FALSE;
                }
                break;
        }

        /* labeling the item */

        free_string(obj->short_descr);
        sprintf(buf, "a %s of ", item_type_name(obj));

        spells = 0;
        for (i = 1; i < 4; i++)
        {
                if (obj->value[i] != -1)
                {
                        if (spells++ > 0)
                                strcat(buf, ", ");
                        strcat(buf, skill_table[obj->value[i]].name);
                }
        }

        obj->short_descr = str_dup(buf);

        sprintf(buf, "%s %s %s",
                obj->name,
                item_type_name(obj),
                skill_table[sn].name);
        free_string(obj->name);
        obj->name = str_dup(buf);

        sprintf(buf, "You have imbued the %s with a new spell.\n\r", item_type_name(obj));
        send_to_char(buf, ch);

        return TRUE;
}

void OLD_spell_imprint(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        int sp_slot, i, mana;
        char buf[MAX_STRING_LENGTH];

        if (gateway_spell(sn) || skill_table[sn].spell_fun == spell_null)
        {
                send_to_char("That is not a spell.\n\r", ch);
                return;
        }

        for (sp_slot = i = 1; i < 4; i++)
        {
                if (obj->value[i] != -1)
                        sp_slot++;
        }

        if (sp_slot > 1)
        {
                act("$p cannot contain any more spells.", ch, obj, NULL, TO_CHAR);
                return;
        }

        mana = 2 * mana_cost(ch, sn);

        if (ch->mana < mana)
        {
                send_to_char("You don't have enough mana.\n\r", ch);
                return;
        }

        if (number_percent() > ch->pcdata->learned[sn])
        {
                send_to_char("You lose your concentration.\n\r", ch);
                ch->mana -= mana / 2;
                return;
        }

        ch->mana -= mana;
        obj->value[sp_slot] = sn;

        if (number_percent() > (50 + ch->pcdata->learned[sn] / 2))
        {
                sprintf(buf, "The magic enchantment has failed. The %s vanishes!\n\r", item_type_name(obj));
                send_to_char(buf, ch);
                extract_obj(obj);
                return;
        }

        sprintf(buf, "a %s of %s", item_type_name(obj), skill_table[obj->value[1]].name);
        obj->short_descr = str_dup(buf);

        sprintf(buf, "%s %s", obj->name, item_type_name(obj));
        obj->name = str_dup(buf);

        sprintf(buf, "You see a %s of %s here.", item_type_name(obj), skill_table[obj->value[1]].name);
        obj->description = str_dup(buf);

        sprintf(buf, "You have imbued the %s with a new spell.\n\r", item_type_name(obj));
        send_to_char(buf, ch);
}

void spell_prayer(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *gch;
        CHAR_DATA *support_recipient = NULL;
        AFFECT_DATA af;
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You've forgotten the words to the complex prayer.\n\r", ch);
                return;
        }

        if (victim && victim != ch && IS_UNDEAD(victim))
        {
                afflict_undead_with_holy_magic(
                    sn, URANGE(1, level, MAX_LEVEL), ch, victim, TRUE);
                return;
        }

        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
        {
                if (gch->deleted || IS_UNDEAD(gch))
                        continue;
                if (is_affected(gch, gsn_prayer))
                        continue;

                if (is_same_group(gch, ch))
                {
                        af.duration = level / 6;
                        af.bitvector = 0;

                        if (!is_affected(gch, gsn_bless))
                        {
                                af.type = gsn_bless;

                                af.location = APPLY_HITROLL;
                                af.modifier = level / 6;
                                affect_to_char(gch, &af);

                                af.location = APPLY_SAVING_SPELL;
                                af.modifier = 0 - level / 6;
                                affect_to_char(gch, &af);
                        }

                        af.type = gsn_prayer;

                        af.location = APPLY_DAMROLL;
                        af.modifier = level / 6;
                        affect_to_char(gch, &af);

                        af.location = APPLY_AC;
                        af.modifier = -level / 2;
                        affect_to_char(gch, &af);

                        af.location = APPLY_SAVING_BREATH;
                        af.modifier = -level / 6;
                        affect_to_char(gch, &af);

                        if (gch != ch && !gch->deleted
                        &&  !is_noncorporeal_player(gch))
                                support_recipient = gch;

                        send_to_char("You feel _very_ righteous.\n\r", gch);
                }
        }

        credit_group_support(ch, support_recipient);
}

/*
 * Frenzy - Shade, Erazmus
 */
void spell_frenzy(int sn, int level, CHAR_DATA *caster, void *vo)
{
        AFFECT_DATA affects;
        CHAR_DATA *target = (CHAR_DATA *)vo;

        if (IS_NPC(target))
        {
                send_to_char("They are not capable of containing the rage.\n\r", caster);
                return;
        }

        if (is_affected(target, gsn_frenzy))
        {
                if (target == caster)
                        send_to_char("You are already a vessel for your god's rage.\n\r", caster);
                else
                        send_to_char("They are already a vessel for divine rage.\n\r", caster);
                return;
        }

        if (target->fighting)
        {
                send_to_char("You try to get a word in edgewise, but they are busy fighting.\n\r", caster);
                return;
        }

        if (caster->fighting)
        {
                send_to_char("You try in vain to kneel in prayer whilst warding off attacks.\n\r", caster);
                return;
        }

        affects.type = sn;
        affects.bitvector = 0;
        affects.duration = level / 2;

        affects.location = APPLY_HITROLL;
        affects.modifier = (level / 5);
        affect_to_char(target, &affects);

        affects.location = APPLY_DAMROLL;
        affects.modifier = ((level / 8) + 3);
        affect_to_char(target, &affects);

        if (caster->pcdata->learned[gsn_frenzy] > 94 && !is_affected(target, gsn_haste) && !is_affected(target, gsn_quicken))
        {
                affects.location = APPLY_AC;
                affects.modifier = level + 50;
                affect_to_char(target, &affects);

                /* The speed boon cancels Slow instead of stacking with it. */
                if (is_affected(target, gsn_slow)
                ||  IS_AFFECTED(target, AFF_SLOW))
                {
                        affect_strip(target, gsn_slow);
                        affect_strip_raw_bit(target, AFF_SLOW);

                        if (!is_affected(target, gsn_slow)
                        &&  !IS_AFFECTED(target, AFF_SLOW))
                        {
                                act("$c is no longer moving in slow motion.",
                                    target, NULL, NULL, TO_ROOM);
                                send_to_char("You start to move at your normal speed.\n\r",
                                             target);
                        }
                }
                else
                {
                        affects.type = gsn_haste;
                        affects.duration = 24;
                        affects.modifier = 0;
                        affects.location = APPLY_NONE;
                        affect_to_char(target, &affects);
                }
        }

        credit_group_support(caster, target);

        act("$n kneels deep in prayer.  Fires of divine rage burn brightly in $s eyes.",
            caster, NULL, target, TO_ROOM);

        if (target == caster)
                act("Mind and body, you are now a vessel for $D's rage!", caster, NULL, NULL, TO_CHAR);
        else
        {
                act("Mind and body, you are now a vessel for the rage of $n's god.",
                    caster, NULL, target, TO_VICT);
                act("$D is pleased with this one!", caster, NULL, NULL, TO_CHAR);
        }
}

void spell_mass_sanctuary(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *gch;
        CHAR_DATA *support_recipient = NULL;
        AFFECT_DATA af;

        for (gch = ch->in_room->people; gch; gch = gch->next_in_room)
        {
                if (!is_same_group(gch, ch))
                        continue;

                if (spell_status_already_present(
                        ch,
                        gch,
                        sn,
                        AFF_SANCTUARY,
                        FALSE))
                {
                        continue;
                }

                af.type = sn;
                af.duration = number_fuzzy(level / 10);
                af.location = APPLY_NONE;
                af.modifier = 0;
                af.bitvector = AFF_SANCTUARY;
                affect_to_char(gch, &af);

                if (gch != ch && !gch->deleted
                &&  !is_noncorporeal_player(gch))
                        support_recipient = gch;

                send_to_char("<15>You are surrounded by a white aura.<0>\n\r", gch);
                act("<15>$c is surrounded by a white aura.<0>", gch, NULL, NULL, TO_ROOM);
        }

        send_to_char("Ok.\n\r", ch);

        credit_group_support(ch, support_recipient);
}

/* Keep a snapshot so a dying group member cannot break the room walk. */
static void mass_positive_healing(
        int sn,
        int level,
        CHAR_DATA *ch,
        int amount,
        const char *message)
{
        struct mass_healing_target
        {
                CHAR_DATA *character;
                bool helped;
        };
        struct mass_healing_target *targets;
        ROOM_INDEX_DATA *room;
        CHAR_DATA *gch;
        size_t count = 0;
        size_t i;
        int deaths;

        if (!ch || ch->deleted || !ch->in_room
        ||  ch->position == POS_DEAD
        ||  (!IS_NPC(ch) && !ch->pcdata))
                return;

        room = ch->in_room;
        deaths = IS_NPC(ch) ? 0 : ch->pcdata->killed;

        for (gch = room->people; gch; gch = gch->next_in_room)
        {
                if (gch->deleted || gch->position == POS_DEAD
                ||  !is_same_group(gch, ch))
                        continue;

                if (count == (size_t)-1 / sizeof(*targets))
                {
                        bug("Mass_positive_healing: too many targets.", 0);
                        send_to_char("You cannot gather the healing energy.\n\r", ch);
                        return;
                }
                count++;
        }

        if (!count)
                return;

        targets = calloc(count, sizeof(*targets));
        if (!targets)
        {
                bug("Mass_positive_healing: could not allocate targets.", 0);
                send_to_char("You cannot gather the healing energy.\n\r", ch);
                return;
        }

        i = 0;
        for (gch = room->people; gch; gch = gch->next_in_room)
        {
                if (!gch->deleted && gch->position != POS_DEAD
                &&  is_same_group(gch, ch))
                        targets[i++].character = gch;
        }

        for (i = 0; i < count; i++)
        {
                int old_hit;
                bool was_confused;

                if (!action_character_in_room(ch, room, deaths))
                        break;

                gch = targets[i].character;
                if (gch->deleted || gch->position == POS_DEAD
                ||  gch->in_room != room || !is_same_group(gch, ch))
                        continue;

                /* Undead NPCs burn instead, including our own servants. */
                if (positive_healing_harms_undead(
                        sn, level, ch, gch, amount))
                        continue;

                if (IS_NPC(gch) && IS_SET(gch->act, ACT_NO_HEAL))
                        continue;

                old_hit = gch->hit;
                was_confused = IS_AFFECTED(gch, AFF_CONFUSION) != 0;
                heal_hit_points(gch, (int)holy_healing_amount(sn, gch, amount));

                update_pos(gch);

                if (IS_AFFECTED(gch, AFF_CONFUSION)
                &&  is_affected(gch, gsn_confusion))
                {
                        affect_strip_raw_bit(gch, AFF_CONFUSION);
                        affect_strip(gch, gsn_confusion);
                        send_to_char("You feel less confused.\n\r", gch);
                }

                targets[i].helped = gch->hit > old_hit
                    || (was_confused && !IS_AFFECTED(gch, AFF_CONFUSION));
                if (!holy_burns_prevent_healing(ch, gch))
                        send_to_char(message, gch);
        }

        if (action_character_in_room(ch, room, deaths))
        {
                send_to_char("Ok.\n\r", ch);

                /* One useful cast earns one bonus, never one per recipient. */
                for (i = 0; i < count; i++)
                {
                        gch = targets[i].character;
                        if (targets[i].helped && !gch->deleted
                        &&  gch->position != POS_DEAD && gch->in_room == room
                        &&  credit_group_support(ch, gch))
                                break;
                }
        }

        free(targets);
}

void spell_mass_heal(int sn, int level, CHAR_DATA *ch, void *vo)
{
        mass_positive_healing(
            sn, level, ch, 100,
            "<229>A w<228>ar<227>m f<226>ee<220>li<226>ng "
            "<227>fi<228>ll<229>s y<228>ou<227>r b<226>od"
            "<220>y.<0>\n\r");
}

void spell_mass_power_heal(int sn, int level, CHAR_DATA *ch, void *vo)
{
        mass_positive_healing(
            sn, level, ch, 300,
            "A pulse of energy surges through your body.\n\r");
}

void spell_bless_weapon(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        AFFECT_DATA *paf;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_BLESS_WEAPON + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (obj->wear_loc != WEAR_NONE || obj->item_type != ITEM_WEAPON
            || IS_OBJ_STAT(obj, ITEM_BLESS) || obj->affected)
        {
                send_to_char("That item cannot be blessed.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("You've forgotten how the blessing goes.\n\r", ch);
                return;
        }

        if (!affect_free)
        {
                paf = alloc_perm(sizeof(*paf));
        }
        else
        {
                paf = affect_free;
                affect_free = affect_free->next;
        }

        if (in_sc_room)
                send_to_char("{MYour use of divine crafting resources increases the strength of your blessing!{x\n\r", ch);

        paf->type = sn;
        paf->duration = -1;
        paf->location = APPLY_MANA;
        paf->modifier = (in_sc_room) ? (2 * (level * mod_room_bonus / 100)) : 2 * level;
        paf->bitvector = 0;
        paf->next = obj->affected;
        obj->affected = paf;

        if (!affect_free)
        {
                paf = alloc_perm(sizeof(*paf));
        }
        else
        {
                paf = affect_free;
                affect_free = affect_free->next;
        }

        paf->type = sn;
        paf->duration = -1;
        paf->location = APPLY_SAVING_SPELL;
        paf->modifier = (in_sc_room) ? -((level * mod_room_bonus) / (5 * 100)) : -level / 5;
        paf->bitvector = 0;
        paf->next = obj->affected;
        obj->affected = paf;
        obj->level = number_fuzzy(obj->level - 2);

        if (IS_GOOD(ch))
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_EVIL);
                act("<45>$p pulses blue.<0>", ch, obj, NULL, TO_CHAR);
        }
        else if (IS_EVIL(ch))
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_GOOD);
                act("<160>$p pulses red.<0>", ch, obj, NULL, TO_CHAR);
        }
        else
        {
                SET_BIT(obj->extra_flags, ITEM_ANTI_EVIL);
                SET_BIT(obj->extra_flags, ITEM_ANTI_GOOD);
                act("<227>$p pulses yellow.<0>", ch, obj, NULL, TO_CHAR);
        }

        SET_BIT(obj->extra_flags, ITEM_BLESS);

        send_to_char("Ok.\n\r", ch);
        return;
}

void spell_bark_skin(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_BARK_SKIN + obj_spellcraft_bonus;

        if (is_affected(victim, sn))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects do not have skin to transform into bark.\n\r", ch);
                return;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (in_sc_room)
                send_to_char("{MYour bark skin spell is improved by the use of magical components!{x\n\r", victim);

        af.type = sn;
        af.duration = (in_sc_room) ? (2 * (level * mod_room_bonus / 100)) : 2 * level;
        af.location = APPLY_AC;
        af.modifier = (in_sc_room) ? ((-30 * mod_room_bonus) / 100) : -30;
        af.bitvector = 0;

        affect_to_char(victim, &af);

        send_to_char("<58>Your skin turns to bark.<0>\n\r", victim);
        act("$c's skin is transformed into <58>tough tree bark<0>!", victim, NULL, NULL, TO_ROOM);
}

void spell_moonray(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        int dam;

        if (!IS_OUTSIDE(ch) || (ch->in_room->sector_type == SECT_UNDERWATER) || (ch->in_room->sector_type == SECT_UNDERWATER_GROUND))
        {
                send_to_char("You can't be indoors or underwater.\n\r", ch);
                return;
        }

        if (weather_info.sky > SKY_CLOUDY)
        {
                send_to_char("You need clear weather.\n\r", ch);
                return;
        }

        if (weather_info.sunlight == SUN_LIGHT)
        {
                send_to_char("You cannot see the moon.\n\r", ch);
                return;
        }

        dam = dice(level, 9);

        if (weather_info.sunlight == SUN_DARK)
                dam *= 1.5;

        if (weather_info.sky == SKY_CLOUDY)
                dam /= 2;

        if (weather_info.moonlight == MOON_WAXING_CRESCENT || weather_info.moonlight == MOON_WANING_CRESCENT)
                dam *= 1.1;

        if (weather_info.moonlight == MOON_FIRST_QUARTER || weather_info.moonlight == MOON_LAST_QUARTER)
                dam *= 1.2;

        if (weather_info.moonlight == MOON_WAXING_GIBBOUS || weather_info.moonlight == MOON_WANING_GIBBOUS)
                dam *= 1.3;

        if (weather_info.moonlight == MOON_FULL)
                dam *= 1.4;

        send_to_char("A powerful moonbeam blasts the area!\n\r", ch);
        act("$n calls a moonbeam to strike $s foes!", ch, NULL, NULL, TO_ROOM);

        for (vch = char_list; vch; vch = vch->next)
        {
                if (vch->deleted || !vch->in_room)
                        continue;

                if (vch->in_room == ch->in_room)
                {
                        if (vch != ch && (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch)))
                                damage(ch, vch, saves_spell(ch, level, vch) ? dam / 2 : dam, sn, FALSE);
                        continue;
                }

                if (vch->in_room->area == ch->in_room->area && IS_OUTSIDE(vch) && (vch->in_room->sector_type != SECT_UNDERWATER) && (vch->in_room->sector_type != SECT_UNDERWATER_GROUND) && IS_AWAKE(vch) && !IS_SET(vch->in_room->room_flags, ROOM_NO_WEATHER))
                        send_to_char("The moon pulses in the sky.\n\r", vch);
        }
}

void spell_sunray(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        ROOM_INDEX_DATA *room;
        int deaths;
        int dam;
        int racedam;
        AFFECT_DATA af;

        if (!ch || ch->deleted || !ch->in_room
        ||  ch->position == POS_DEAD
        ||  (!IS_NPC(ch) && !ch->pcdata))
                return;

        room = ch->in_room;
        deaths = IS_NPC(ch) ? 0 : ch->pcdata->killed;

        if (!IS_OUTSIDE(ch) || (ch->in_room->sector_type == SECT_UNDERWATER) || (ch->in_room->sector_type == SECT_UNDERWATER_GROUND))
        {
                send_to_char("You can't be indoors or underwater.\n\r", ch);
                return;
        }

        if (weather_info.sky > SKY_CLOUDY && !IS_IMMORTAL(ch))
        {
                send_to_char("You need clear weather.\n\r", ch);
                return;
        }

        if (weather_info.sunlight == SUN_DARK && !IS_IMMORTAL(ch))
        {
                send_to_char("It is too dark to cast this spell.\n\r", ch);
                return;
        }

        dam = dice(level, 9);

        if (weather_info.sunlight == SUN_LIGHT)
                dam *= 1.5;

        if (weather_info.sky == SKY_CLOUDY)
                dam /= 2;

        send_to_char("A sunray fries your foes!\n\r", ch);
        act("$n calls a sunray to toast $s foes!", ch, NULL, NULL, TO_ROOM);

        for (vch = char_list; vch; vch = vch->next)
        {
                if (!action_character_in_room(ch, room, deaths))
                        break;

                if (vch->deleted || !vch->in_room)
                        continue;

                if (vch->in_room == room)
                {
                        if (!IS_NPC(vch) && is_safe(ch, vch))
                                continue;

                        if (!(vch == ch || IS_AFFECTED(vch, AFF_BLIND) || saves_spell(ch, level, vch) || is_same_group(vch, ch))
                            && (!IS_NPC(vch) || HAS_EYES(vch)))
                        {
                                af.type = gsn_blindness;
                                af.duration = 1 + level;
                                af.location = APPLY_HITROLL;
                                af.modifier = -5;
                                af.bitvector = AFF_BLIND;
                                affect_to_char(vch, &af);

                                act("$N is blinded!", ch, NULL, vch, TO_CHAR);
                                act("$N is blinded!", ch, NULL, vch, TO_NOTVICT);
                        }

                        /* if ( vch != ch && ( IS_NPC( ch ) ? !IS_NPC( vch ) : IS_NPC( vch ) ) ) */

                        if ((vch != ch) && !is_same_group(vch, ch))
                        {
                                /* Use the strongest sunlight bonus once, not once per trait. */
                                if (IS_UNDEAD(vch) || vch->race == RACE_ILLITHID)
                                {
                                        racedam = (dam * 2);
                                        damage(ch, vch, saves_spell(ch, level, vch) ? racedam / 2 : racedam, sn, FALSE);
                                        continue;
                                }

                                if (vch->race == RACE_DROW)
                                {
                                        racedam = (dam * 1.25);
                                        damage(ch, vch, saves_spell(ch, level, vch) ? racedam / 2 : racedam, sn, FALSE);
                                        continue;
                                }

                                if (vch->race == RACE_DUERGAR)
                                {
                                        racedam = (dam * 1.2);
                                        damage(ch, vch, saves_spell(ch, level, vch) ? racedam / 2 : racedam, sn, FALSE);
                                        continue;
                                }

                                damage(ch, vch, saves_spell(ch, level, vch) ? dam / 2 : dam, sn, FALSE);
                        }
                        continue;
                }

                if (vch->in_room->area == room->area && IS_OUTSIDE(vch) && (vch->in_room->sector_type != SECT_UNDERWATER) && (vch->in_room->sector_type != SECT_UNDERWATER_GROUND) && IS_AWAKE(vch) && !IS_SET(vch->in_room->room_flags, ROOM_NO_WEATHER))
                        send_to_char("The sun pulses violently in the sky.\n\r", vch);
        }
}

void spell_natures_fury(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        char *msg;
        int dam;

        dam = dice(level, 8);
        dam += 3 * level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        switch (ch->in_room->sector_type)
        {
        case SECT_INSIDE:
        case SECT_CITY:
                dam /= 2;
                msg = "{yThe earth shudders violently below $N!{x";
                break;

        case SECT_WATER_SWIM:
        case SECT_WATER_NOSWIM:
        case SECT_UNDERWATER:
        case SECT_UNDERWATER_GROUND:
        case SECT_SWAMP:
                msg = "{BA huge water spout erupts beneath $N!{x";
                break;

        case SECT_MOUNTAIN:
                msg = "{wHuge boulders crash down the mountainside into $N!{x";
                break;

        case SECT_DESERT:
                msg = "{YA violent sandstorm swirls about $N!{x";
                break;

        default:
                msg = "{WPowerful winds blow $N violently to the ground!{x";
                break;
        }

        if (spell_attack_number == 1)
        {
                act(msg, ch, NULL, victim, TO_CHAR);
                act(msg, ch, NULL, victim, TO_NOTVICT);
        }

        damage(ch, victim, dam, sn, FALSE);
}

void spell_recharge_item(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        bool in_sc_room;
        int obj_spellcraft_bonus;
        int mod_room_bonus;

        in_sc_room = FALSE;
        obj_spellcraft_bonus = get_spellcraft_obj_bonus(ch);
        mod_room_bonus = CRAFT_BONUS_RECHARGE_ITEM + obj_spellcraft_bonus;

        if (IS_SET(ch->in_room->room_flags, ROOM_SPELLCRAFT))
        {
                in_sc_room = TRUE;
        }

        if (obj->item_type != ITEM_WAND && obj->item_type != ITEM_STAFF)
        {
                send_to_char("Only staves and wands may be recharged.\n\r", ch);
                return;
        }

        obj->value[2]++;

        /*
         * increase charge by one, and level and another charge if spell in item
         * is less than half of the caster's level. Craft bonus gives you a shot
         * at not having overcharged items explode, and adding charge capacity to
         * them instead.
         */

        if (obj->level < (level / 2))
        {
                obj->level++;
                obj->value[2]++;

                if (obj->value[0] < obj->level)
                        obj->value[0] = obj->level;

                if (obj->item_type == ITEM_WAND)
                        send_to_char("The wand shudders, then hums softly.\n\r", ch);
                else
                        send_to_char("The staff vibrates, then hums softly.\n\r", ch);
        }
        else
        {
                if (obj->item_type == ITEM_WAND)
                        send_to_char("The wand glows softly.\n\r", ch);
                else
                        send_to_char("The staff glows softly.\n\r", ch);
        }

        if (in_sc_room)
                send_to_char("{CUsing spellcrafting resources makes your item more resistant to overcharging...\n\r{x", ch);

        if (obj->value[2] > obj->value[1] && in_sc_room == FALSE)
        {
                act("It then shudders violently and implodes!", ch, obj, NULL, TO_CHAR);
                extract_obj(obj);
        }

        if (obj->value[2] > obj->value[1] && in_sc_room == TRUE)
        {
                if (number_percent() > (mod_room_bonus - 100))
                {
                        act("... but it still shudders violently and implodes!", ch, obj, NULL, TO_CHAR);
                        extract_obj(obj);
                }
                else
                {
                        if (number_percent() > (mod_room_bonus - 100))
                        {
                                obj->value[1]++;
                                act("You increase its charge capacity!", ch, obj, NULL, TO_CHAR);
                        }
                        else
                        {
                                obj->value[2] = obj->value[1];
                                act("You can't charge it any further!", ch, obj, NULL, TO_CHAR);
                        }
                }
        }
}

void spell_globe(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        int affect_sn;

        if (ch->sub_class == SUB_CLASS_INFERNALIST)
                affect_sn = skill_lookup("dark globe");
        else
                affect_sn = sn;

        if (affect_sn < 0)
        {
                bug("Spell_globe: invalid globe affect.", 0);
                return;
        }

        if (spell_status_already_present(
                ch,
                victim,
                affect_sn,
                AFF_GLOBE,
                TRUE))
        {
                return;
        }

        af.type = affect_sn;
        af.duration = number_fuzzy(level / 6);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_GLOBE;
        affect_to_char(victim, &af);

        if (ch->sub_class == SUB_CLASS_INFERNALIST)
        {
                send_to_char(
                    "<130>You are surrounded by a globe of dark energy.<0>\n\r",
                    victim);

                act(
                    "$n is surrounded by a ominous-looking globe.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
        }
        else
        {
                send_to_char(
                    "<208>You are surrounded by an invulnerable globe.<0>\n\r",
                    victim);

                act(
                    "$n is surrounded by a scintillating globe.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);
        }
}

void spell_dark_globe(int sn, int level, CHAR_DATA *ch, void *vo)
{
        return;
}

void spell_firestorm(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        ACTION_ROOM_TARGET *targets;
        ROOM_INDEX_DATA *room;
        size_t count;
        size_t i;
        int deaths = action_deaths(ch);
        int dam;

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;
        targets = action_room_snapshot(room, &count);
        if (!targets)
                return;

        for (i = 0; i < count; i++)
        {
                if (!action_character_in_room(ch, room, deaths))
                        break;
                vch = targets[i].character;
                if (!action_character_in_room(vch, room, targets[i].deaths))
                        continue;

                if (!mob_interacts_players(vch))
                        continue;

                if (vch == ch->mount || is_group_members_mount(vch, ch) || is_same_group(vch, ch))
                        continue;

                if (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch))
                {
                        dam = dice(level, 6);

                        if (has_elemental_resistance(vch, gsn_resist_heat) || saves_spell(ch, level, vch))
                                dam /= 1.5;

                        damage(ch, vch, dam, sn, FALSE);
                }
        }

        free(targets);
}

void spell_meteor_storm(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        ACTION_ROOM_TARGET *targets;
        ROOM_INDEX_DATA *room;
        size_t count;
        size_t i;
        int deaths = action_deaths(ch);
        int dam;

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;
        targets = action_room_snapshot(room, &count);
        if (!targets)
                return;

        for (i = 0; i < count; i++)
        {
                if (!action_character_in_room(ch, room, deaths))
                        break;
                vch = targets[i].character;
                if (!action_character_in_room(vch, room, targets[i].deaths))
                        continue;

                if (!mob_interacts_players(vch))
                        continue;

                if (vch == ch->mount || is_group_members_mount(vch, ch) || is_same_group(vch, ch))
                        continue;

                if (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch))
                {
                        dam = dice(level, 8);

                        if (saves_spell(ch, level, vch))
                                dam /= 1.5;

                        damage(ch, vch, dam, sn, FALSE);
                }
        }

        free(targets);
        return;
}

void spell_hex(int sn, int level, CHAR_DATA *ch, void *vo)
{
        /*
         * Improved curse spell for witches.  cannot curse a victim already
         * hex'ed, hence the bitvector application :)
         */

        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_UNDEAD(victim))
        {
                give_undead_boon(sn, URANGE(1, level, MAX_LEVEL), ch, victim, TRUE);
                return;
        }

        if (is_affected(victim, sn))
        {
                if (ch == victim)
                {
                        send_to_char("A malicious curse is cast, but you are already defiled.\n\r", ch);
                        return;
                }
                else
                {
                        send_to_char("A foul curse stirs, falters, and fades.\n\r", ch);
                        return;
                }
        }

        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                if (ch == victim)
                {
                        send_to_char("A dark power gathers in the air... and fizzles.\n\r", ch);
                        return;
                }
                else
                {
                        send_to_char("A hideous curse is resisted.\n\r", ch);
                        return;
                }
        }

        af.type = sn;
        af.duration = level;

        /* stops recall as curse does :) */
        af.bitvector = AFF_CURSE;

        af.location = APPLY_HITROLL;
        af.modifier = -level / 2;
        affect_to_char(victim, &af);

        af.location = APPLY_DAMROLL;
        af.modifier = -level / 2;
        affect_to_char(victim, &af);

        af.location = APPLY_STR;
        af.modifier = -level / 4;
        affect_to_char(victim, &af);

        af.location = APPLY_INT;
        af.modifier = -level / 4;
        affect_to_char(victim, &af);

        af.location = APPLY_WIS;
        af.modifier = -level / 4;
        affect_to_char(victim, &af);

        af.location = APPLY_DEX;
        af.modifier = -level / 4;
        affect_to_char(victim, &af);

        af.location = APPLY_CON;
        af.modifier = -level / 4;
        affect_to_char(victim, &af);

        af.location = APPLY_SAVING_SPELL;
        af.modifier = level / 2;
        affect_to_char(victim, &af);

        if (ch != victim)
        {
                if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
                {
                        send_to_char("You lay a powerful curse upon the object.\n\r", ch);
                }
                else
                {
                        send_to_char("You defile their soul.\n\r", ch);
                }
        }

        send_to_char("You feel unbelievably dirty.\n\r", victim);
}

void spell_animate_dead(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        MOB_INDEX_DATA *index;
        CHAR_DATA *victim;
        AFFECT_DATA af;
        int vnum;

        if (!ch || ch->deleted || !ch->in_room)
                return;

        if (!obj || obj->deleted || obj->item_type != ITEM_CORPSE_NPC)
        {
                send_to_char(
                    "There do not appear to be any fresh corpses about.\n\r",
                    ch);
                return;
        }

        /* Preserve the existing caster-level selection thresholds. */
        if (ch->level < 35)
                vnum = MOB_VNUM_SKELETON;
        else if (ch->level < 45)
                vnum = MOB_VNUM_GHOUL;
        else
                vnum = MOB_VNUM_GHOST;

        index = get_mob_index(vnum);

        if (!index)
        {
                bug("Spell_animate_dead: missing mobile %d.", vnum);
                send_to_char(
                    "The animation fails; the corpse is undisturbed.\n\r",
                    ch);
                return;
        }

        if (!room_allows_spawn(index, ch->in_room))
        {
                send_to_char(
                    IS_SET(index->act, ACT_AQUATIC) && !room_is_water(ch->in_room)
                    ? "That creature needs water. The corpse is undisturbed.\n\r"
                    : "The room's ward prevents the animation; the corpse is undisturbed.\n\r",
                    ch);
                return;
        }

        victim = create_mobile(index);

        if (!victim || victim->deleted)
        {
                bug("Spell_animate_dead: could not create mobile %d.", vnum);
                send_to_char(
                    "The animation fails; the corpse is undisturbed.\n\r",
                    ch);
                return;
        }

        /* Preserve the spell's existing level and HP scaling. */
        victim->level = UMAX(ch->level - 10, 1);
        victim->max_hit = victim->level * 8
            + number_range(victim->level * victim->level / 4,
                           victim->level * victim->level);
        victim->hit = effective_max_hit(victim);

        /* These are servants, not a source of farmable rewards. */
        SET_BIT(victim->act, ACT_NO_EXPERIENCE);
        SET_BIT(victim->act, ACT_NO_QUEST);

        /* Consume only after the required mobile has been created. */
        extract_obj(obj);
        char_to_room(victim, ch->in_room);

        if (victim->master)
                stop_follower(victim);

        add_follower(victim, ch);

        /* Necromantic control uses the existing follower/charm machinery. */
        memset(&af, 0, sizeof(af));
        af.type = gsn_charm_person;
        af.duration = level;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_CHARM;
        affect_to_char(victim, &af);

        act("You animate the corpse, raising $N to serve you.",
            ch, NULL, victim, TO_CHAR);
        act("$n animates the corpse, raising $N as a servant.",
            ch, NULL, victim, TO_ROOM);
}

void spell_lore(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;

        /* Updated this 1/7/22. Should ID most typically-not-magical items --Owl */
        if (obj->item_type != ITEM_ARMOR && obj->item_type != ITEM_WEAPON && obj->item_type != ITEM_LIGHT && obj->item_type != ITEM_TREASURE && obj->item_type != ITEM_TRASH && obj->item_type != ITEM_CONTAINER && obj->item_type != ITEM_FURNITURE && obj->item_type != ITEM_DRINK_CON && obj->item_type != ITEM_KEY && obj->item_type != ITEM_FOOD && obj->item_type != ITEM_MONEY && obj->item_type != ITEM_BOAT && obj->item_type != ITEM_CORPSE_PC && obj->item_type != ITEM_CORPSE_NPC && obj->item_type != ITEM_FOUNTAIN && obj->item_type != ITEM_CLIMBING_EQ && obj->item_type != ITEM_ANVIL && obj->item_type != ITEM_MOB && obj->item_type != ITEM_AUCTION_TICKET && obj->item_type != ITEM_POISON_POWDER && obj->item_type != ITEM_LOCK_PICK && obj->item_type != ITEM_INSTRUMENT && obj->item_type != ITEM_ARMOURERS_HAMMER && obj->item_type != ITEM_MITHRIL && obj->item_type != ITEM_DIGGER && obj->item_type != ITEM_WHETSTONE && obj->item_type != ITEM_CRAFT && obj->item_type != ITEM_TURRET_MODULE && obj->item_type != ITEM_TURRET && obj->item_type != ITEM_FORGE && obj->item_type != ITEM_PIPE && obj->item_type != ITEM_PIPE_CLEANER && obj->item_type != ITEM_REMAINS)
        {
                send_to_char("You can't determine this item's properties.\n\r", ch);
                return;
        }

        spell_identify(sn, level, ch, vo);
}

void spell_possession(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (reject_mindless_target(ch, victim))
                return;

        if (!ch->desc)
                return;

        if (ch->desc->original)
        {
                send_to_char("You already possess another.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't possess an object.\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("I mean... okay?\n\r", ch);
                return;
        }

        if (!IS_NPC(victim)
        ||  (ch->level - victim->level) < -5
        ||  saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                send_to_char(
                    "Your possession is resisted--their will is too strong!\n\r",
                    ch);
                return;
        }

        /*
         * Do not overwrite the descriptor of an NPC which is already
         * switched into or possessed.
         */
        if (victim->desc)
        {
                send_to_char(
                    "They are already possessed.\n\r",
                    ch);
                return;
        }

        ch->pcdata->switched = TRUE;
        ch->desc->character = victim;
        ch->desc->original = ch;
        victim->desc = ch->desc;
        ch->desc = NULL;

        send_to_char("You possess your victim's mind--they are under your complete control!\n\r", victim);
        return;
}

void spell_release(int sn, int level, CHAR_DATA *ch, void *vo)
{
        if (!ch->desc)
                return;

        if (!ch->desc->original)
        {
                send_to_char("You haven't possessed anyone.\n\r", ch);
                return;
        }

        send_to_char("You return to your body.\n\r", ch);

        ch->desc->original->pcdata->switched = FALSE;
        ch->desc->character = ch->desc->original;
        ch->desc->original = NULL;
        ch->desc->character->desc = ch->desc;
        ch->desc = NULL;

        return;
}

void spell_demon_flames(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_FAERIE_FIRE))
                return;

        af.type = sn;
        af.duration = level;
        af.location = APPLY_AC;
        af.modifier = 2 * level;
        af.bitvector = AFF_FAERIE_FIRE;
        affect_to_char(victim, &af);

        af.location = APPLY_HITROLL;
        af.modifier = -level / 3;
        af.bitvector = AFF_FAERIE_FIRE;
        affect_to_char(victim, &af),

            send_to_char("Summoned demons breathe on you; you are surrounded by a fiery aura.\n\r", victim);
        act("$c is surrounded by the fiery breath of summoned demons.", victim, NULL, NULL, TO_ROOM);

        check_group_bonus(ch, victim);

        return;
}

void spell_steal_strength(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "Objects have no strength to steal.\n\r",
                    ch);
                return;
        }

        if (is_affected(victim, sn)
        ||  saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                send_to_char(
                    "Your spell has no effect.\n\r",
                    ch);
                return;
        }

        af.type = sn;
        af.duration = level / 2;
        af.location = APPLY_STR;
        af.modifier = -5;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        af.location = APPLY_STR;
        af.modifier = 5;
        af.bitvector = 0;
        affect_to_char(ch, &af);

        if (ch != victim)
                send_to_char("You leech the strength from your enemy; you feel stronger.\n\r", ch);

        send_to_char("You feel the strength leave your body.\n\r", victim);
}

void spell_steal_soul(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *corpse = (OBJ_DATA *)vo;

        if (!corpse || corpse->deleted || !action_character_alive(ch, action_deaths(ch)))
                return;
        if (corpse->item_type != ITEM_CORPSE_NPC)
        {
                send_to_char("You can only do that on fresh corpses.\n\r", ch);
                return;
        }
        if (IS_SET(corpse->extra_flags, ITEM_SOULLESS))
        {
                send_to_char("There is no soul in those remains to steal.\n\r", ch);
                return;
        }

        send_to_char("You leech the soul from the corpse.\n\r", ch);
        act("$n sucks the soul from $p.", ch, corpse, NULL, TO_ROOM);
        if (heal_hit_points(ch, 100) > 0)
        {
                update_pos(ch);
                send_to_char("You feel revitalised!\n\r", ch);
        }
        extract_obj(corpse);
}

void spell_infernal_fury(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        CHAR_DATA *vch_next;
        int dam;
        int hpch;

        if (IS_NPC(ch)
        && !mob_has_special(ch, spec_lookup("spec_orange_grung")))
                return;

        if (!IS_EVIL(ch))
        {
                send_to_char("You are not evil enough to do that!\n\r", ch);
                return;
        }

        send_to_char("You summon {Rinfernal entities{x to aid in your battle!\n\r", ch);
        act("$n calls upon infernal powers to wreak havoc on $s enemies!", ch, NULL, NULL, TO_ROOM);

        for (vch = ch->in_room->people; vch; vch = vch_next)
        {
                vch_next = vch->next_in_room;

                if (vch == ch->mount || is_group_members_mount(vch, ch) || is_same_group(vch, ch))
                        continue;

                if (!mob_interacts_players(vch))
                        continue;

                if (IS_NPC(ch) ? !IS_NPC(vch) : IS_NPC(vch))
                {
                        hpch = UMAX(10, ch->hit);
                        dam = number_range(hpch / 4, hpch / 2);

                        if (saves_spell(ch, level, vch))
                                dam /= 1.5;

                        damage(ch, vch, dam, sn, FALSE);
                }
        }
}

void spell_abyssal_hand(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_AFFECTED(victim, AFF_HOLD))
        {
                send_to_char("They are already held.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                if (ch != victim)
                {
                        send_to_char(
                            "The dark hand fails to secure its grip.\n\r",
                            ch);
                }

                if (victim->gag < 2)
                {
                        send_to_char(
                            "You resist the grasp of the conjured hand.\n\r",
                            victim);
                }

                return;
        }

        af.type = sn;
        af.duration = level / 10;
        af.location = APPLY_HITROLL;
        af.modifier = -8;
        af.bitvector = AFF_HOLD;
        affect_to_char(victim, &af);

        act("A dark hand materialises to grab $N, immobilising $M.", ch, NULL, victim, TO_CHAR);
        act("{RA giant hand grabs you, preventing any chance of escape!{x", ch, NULL, victim, TO_VICT);
        act("Dark mist forms into a hand which grabs $N, preventing $S escape.",
            ch, NULL, victim, TO_NOTVICT);

        check_group_bonus(ch, victim);

        return;
}

void spell_fear(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if (reject_mindless_target(ch, victim))
                return;

        if (ch == victim)
        {
                if (creature_trait_value(victim, CREATURE_TRAIT_FEAR_IMMUNITY) > 0)
                {
                        send_to_char("You remain unmoved.\n\r", ch);
                        return;
                }
                send_to_char("You flee in fear from yourself!\n\r", ch);
                do_flee(ch, "");
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You cannot instill fear in an object.\n\r", ch);
                return;
        }

        if (saves_supernatural_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type,
                SUPERNATURAL_FEAR))
        {
                send_to_char(
                    "You failed.\n\r",
                    ch);
                return;
        }

        send_to_char("Your victim is overcome by fear and attempts to flee!\n\r", ch);

        /* newline added to following for nice formatting after do_look */
        act("$c fills you with abject terror!\n\r", ch, NULL, victim, TO_VICT);

        act("$C is overcome with fear!", ch, NULL, victim, TO_NOTVICT);
        do_flee(victim, "Fear");
}

void spell_astral_sidestep(int sn, int level, CHAR_DATA *ch, void *vo)
{
        AFFECT_DATA af;

        if (IS_NPC(ch))
                return;

        if (ch->pcdata->group_leader == ch)
        {
                send_to_char("You can't lead a group in a non-corporeal form.\n\r", ch);
                return;
        }

        if (is_entered_in_tournament(ch) && tournament_status == TOURNAMENT_STATUS_RUNNING && is_still_alive_in_tournament(ch))
        {
                send_to_char("Not during the tournament!\n\r", ch);
                return;
        }

        if (is_affected(ch, gsn_astral_sidestep))
                return;

        if (is_in_combat(ch))
        {
                send_to_char("You cannot become non-corporeal while fighting.\n\r", ch);
                return;
        }

        af.type = sn;
        af.duration = number_fuzzy(level / 10);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_NON_CORPOREAL;
        affect_to_char(ch, &af);

        act("$n dissolves into the ether.", ch, NULL, NULL, TO_ROOM);
        act("You dematerialise and enter a parallel dimension.", ch, NULL, NULL, TO_CHAR);
}

void spell_gaias_warning(int sn, int level, CHAR_DATA *ch, void *vo)
{
        AFFECT_DATA af;

        if (IS_NPC(ch))
                return;

        if (ch->form != FORM_WOLF && ch->form != FORM_DIREWOLF)
        {
                send_to_char("You must be in wolf form to cast this spell.\n\r", ch);
                return;
        }

        if (is_affected(ch, gsn_gaias_warning))
                return;

        af.type = gsn_gaias_warning;
        af.duration = number_fuzzy(level / 10);
        af.location = APPLY_NONE;
        af.bitvector = 0;
        af.modifier = 0;
        affect_to_char(ch, &af);

        act("You become more aware of the dangers that surround you.", ch, NULL, NULL, TO_CHAR);
}

void spell_resist_magic(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = level / 2 + 7;
        af.modifier = -level / 5;
        af.location = APPLY_SAVING_SPELL;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<93>Yo<129>u f<165>ee<201>l r<165>es<129>is<93>ta<129>nt <165>to <201>ma<165>gi<129>ca<93>l a<129>tt<165>ac<201>ks<165>.<0>\n\r", ch);
}

void spell_haste(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
        {
                if (ch != victim)
                {
                        send_to_char(
                            "They are already hastened.\n\r",
                            ch);
                        return;
                }

                return;
        }

        if (is_affected(victim, gsn_quicken))
        {
                if (ch != victim)
                {
                        send_to_char(
                            "They are already hastened.\n\r",
                            ch);
                        return;
                }

                return;
        }

        if (IS_NPC(victim)
        &&  IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "An object cannot be hastened.\n\r",
                    ch);
                return;
        }

        if (is_affected(victim, gsn_slow))
        {
                affect_strip(
                    victim,
                    gsn_slow);

                affect_strip_raw_bit(
                    victim,
                    AFF_SLOW);

                act(
                    "$c is no longer moving in slow motion.",
                    victim,
                    NULL,
                    NULL,
                    TO_ROOM);

                send_to_char(
                    "You start to move at your normal speed.\n\r",
                    victim);

                if (!IS_NPC(ch)
                &&  !is_noncorporeal_player(ch)
                &&  !is_noncorporeal_player(victim)
                &&  ch != victim
                &&  !is_affected(victim, gsn_slow)
                &&  !IS_AFFECTED(victim, AFF_SLOW)
                &&  is_same_group(ch, victim))
                {
                        ch->pcdata->group_support_bonus += 1;
                }

                return;
        }

        af.type = sn;
        af.duration = level / 2 + 7;
        af.modifier = 0;
        af.location = APPLY_NONE;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        act(
            "$n speeds up.",
            victim,
            NULL,
            NULL,
            TO_ROOM);

        send_to_char(
            "You feel quick.\n\r",
            victim);

        if (!IS_NPC(ch)
        &&  !is_noncorporeal_player(ch)
        &&  !is_noncorporeal_player(victim)
        &&  ch != victim
        &&  is_same_group(ch, victim))
        {
                ch->pcdata->group_support_bonus += 1;
        }
}

void spell_slow(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        int old_affects = spell_support_affect_count(victim);

        if (victim != ch && is_safe(ch, victim))
                return;

        if (is_affected(victim, sn) || IS_AFFECTED(victim, AFF_SLOW))
        {
                if (victim == ch)
                {
                        send_to_char("You can't move any slower!\n\r", ch);
                }
                else
                {
                        act("$N can't get any slower than they are.", ch, NULL, victim, TO_CHAR);
                        damage(ch, victim, 0, TYPE_UNDEFINED, FALSE);
                }
                return;
        }

        if (is_affected(victim, gsn_haste))
        {
                if (victim != ch)
                {
                        if (saves_resistance_effect(
                                ch,
                                level,
                                victim,
                                skill_table[sn].res_type))
                        {
                                send_to_char("Your spell fails to slow them down.\n\r", ch);
                                act("The spell fails to slow $n down.", victim, NULL, NULL, TO_ROOM);
                                damage(ch, victim, number_range(1, ch->level / 2), gsn_slow, FALSE);
                        }
                        else
                        {
                                affect_strip(victim, gsn_haste);
                                if (old_affects
                                    > spell_support_affect_count(victim))
                                {
                                        if (is_same_group(ch, victim))
                                                credit_group_support(ch, victim);
                                        else
                                                check_group_bonus(ch, victim);
                                }
                                act("$c slows down to a normal speed.", victim, NULL, NULL, TO_ROOM);
                                act("You start to move at your normal speed.", ch, NULL, victim, TO_VICT);
                                damage(ch, victim, 0, TYPE_UNDEFINED, FALSE);
                        }
                        return;
                }
                else
                {
                        affect_strip(victim, gsn_haste);
                        send_to_char("You slow down to your normal speed.", ch);
                }

                act("$c slows down to a normal speed.", victim, NULL, NULL, TO_ROOM);
                return;
        }

        if (is_affected(victim, gsn_quicken))
        {
                if (victim != ch)
                {
                        if (saves_resistance_effect(
                                ch,
                                level,
                                victim,
                                skill_table[sn].res_type))
                        {
                                send_to_char("Your spell fails to slow them down.\n\r", ch);
                                act("The spell fails to slow $n down.", victim, NULL, NULL, TO_ROOM);
                                damage(ch, victim, number_range(1, ch->level / 2), gsn_slow, FALSE);
                        }
                        else
                        {
                                affect_strip(victim, gsn_quicken);
                                if (old_affects
                                    > spell_support_affect_count(victim))
                                {
                                        if (is_same_group(ch, victim))
                                                credit_group_support(ch, victim);
                                        else
                                                check_group_bonus(ch, victim);
                                }
                                act("$c slows down to a normal speed.", victim, NULL, NULL, TO_ROOM);
                                act("You start to move at your normal speed.", ch, NULL, victim, TO_VICT);
                                damage(ch, victim, 0, TYPE_UNDEFINED, FALSE);
                        }
                        return;
                }
                else
                {
                        affect_strip(victim, gsn_quicken);
                        send_to_char("You slow down to your normal speed.", ch);
                }

                act("$c slows down to a normal speed.", victim, NULL, NULL, TO_ROOM);
                return;
        }

        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                send_to_char("The spell fails to slow you down.\n\r", victim);
                act("The spell fails to slow $n down.", victim, NULL, NULL, TO_ROOM);
                damage(ch, victim, number_range(1, ch->level / 2), gsn_slow, FALSE);
                return;
        }

        af.type = sn;
        af.duration = level / 2 + 7;
        af.modifier = 0;
        af.location = APPLY_NONE;

        af.bitvector = AFF_SLOW;
        affect_to_char(victim, &af);

        send_to_char("You feel yourself slowing d o  w   n...\n\r", victim);
        act("$c starts to move in slow motion.", victim, NULL, NULL, TO_ROOM);

        check_group_bonus(ch, victim);

        /* Completed non-self casts are hostile, even without damage. */
        if (victim != ch)
                damage(ch, victim, 0, TYPE_UNDEFINED, FALSE);

        return;
}

void spell_animate_weapon(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        OBJ_DATA *obj;

        if (IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
        {
                send_to_char("<39>A powerful enchantment prevents you from magically disarming anyone here.<0>\n\r", ch);
                return;
        }

        if ((obj = get_eq_char(victim, WEAR_DUAL)) && !IS_SET(obj->extra_flags, ITEM_BODY_PART))
        {
                act("You focus on $N's off-hand weapon.", ch, NULL, victim, TO_CHAR);

                if (saves_spell(ch, level, victim))
                {
                        send_to_char("{cThey moved too quickly.{x\n\r", ch);
                        return;
                }

                unequip_char(victim, obj);
                obj_from_char(obj);

                if (IS_NPC(victim))
                        obj_to_char(obj, victim);
                else
                        obj_to_room(obj, victim->in_room);

                act("Your weapon slips from your hands!", ch, NULL, victim, TO_VICT);
                act("$N's weapon slips from $s hands.", ch, NULL, victim, TO_NOTVICT);
                check_group_bonus(ch, victim);

                if (ch != victim)
                        send_to_char("<15>Success!<0>\n\r", ch);

                return;
        }

        if ((obj = get_eq_char(victim, WEAR_WIELD)) != NULL)
        {
                if (IS_SET(obj->extra_flags, ITEM_BODY_PART))
                {
                        act("You cannot disarm $p.", ch, obj, NULL, TO_CHAR);
                        return;
                }

                act("You focus on $N's weapon.", ch, NULL, victim, TO_CHAR);

                if (saves_spell(ch, level, victim))
                {
                        send_to_char("{cThey moved too quickly.{x\n\r", ch);
                        return;
                }

                unequip_char(victim, obj);
                obj_from_char(obj);

                if (IS_NPC(victim))
                        obj_to_char(obj, victim);
                else
                        obj_to_room(obj, victim->in_room);

                act("Your weapon slips from your hands!", ch, NULL, victim, TO_VICT);
                act("$N's weapon slips from $s hands.", ch, NULL, victim, TO_NOTVICT);
                check_group_bonus(ch, victim);

                if (ch != victim)
                        send_to_char("<15>Success!<0>\n\r", ch);
                return;
        }

        send_to_char("They don't have a weapon.\n\r", ch);
        return;
}

/*
 * Magical transport an item from one player's inventory to another
 * player somewhere in the mud.  Ripped from Smaug,  by Istari
 */
void spell_transport(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg3[MAX_INPUT_LENGTH];

        target_name = one_argument(target_name, arg3);

        if (is_only_whitespace(target_name))
        {
                send_to_char("To whom do you wish to transport it?\n\r", ch);
                return;
        }

        if (!(victim = get_char_world(ch, target_name))
        ||  IS_NPC(victim)
        ||  !victim->in_room
        ||  (!IS_NPC(ch) && ch->fighting)
        ||  IS_SET(victim->in_room->room_flags, ROOM_SOLITARY)
        ||  victim->level >= level + 3 || victim == ch)
        {
                send_to_char("Nothing happens.\n\r", ch);
                return;
        }

        if (arg3[0] == '\0')
        {
                send_to_char("What do you wish to transport?\n\r", ch);
                return;
        }

        if (!(obj = get_obj_carry(ch, arg3)))
        {
                send_to_char("You are not carrying that. \n\r", ch);
                return;
        }

        if (!can_drop_obj(ch, obj))
        {
                act("You can't let go of it!", ch, obj, NULL, TO_CHAR);
                return;
        }

        if (victim->carry_number + get_obj_number(obj) > can_carry_n(victim) || victim->carry_weight + victim->coin_weight + get_obj_weight(obj) > can_carry_w(victim))
        {
                act("$p begins to fade... then becomes solid once more.", ch, obj, NULL, TO_CHAR);
                return;
        }

        act("$p slowly dematerialises...", ch, obj, NULL, TO_CHAR);
        act("$p slowly dematerialises from $n's hands..", ch, obj, NULL, TO_ROOM);

        obj_from_char(obj);
        obj_to_char(obj, victim);

        act("$p from $n appears in your hands!", ch, obj, victim, TO_VICT);
        return;
}

/*
 * Keep the spell's existing scope: the caster and every player here.
 */
static bool mass_teleport_traveller(CHAR_DATA *caster, CHAR_DATA *traveller)
{
        return traveller && !traveller->deleted
            && (traveller == caster || !IS_NPC(traveller));
}

void spell_mass_teleport(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *vch;
        CHAR_DATA *vch_next;
        CHAR_DATA *mount;
        CHAR_DATA *rch;
        ROOM_INDEX_DATA *source;
        ROOM_INDEX_DATA *destination = NULL;
        bool caster_found = FALSE;
        int attempts;

        if (!ch || ch->deleted || !ch->in_room)
                return;

        source = ch->in_room;

        /* Check every riding arrangement before choosing a destination. */
        for (vch = source->people; vch; vch = vch->next_in_room)
        {
                if (!mass_teleport_traveller(ch, vch))
                        continue;

                if (vch == ch)
                        caster_found = TRUE;

                if (vch->rider)
                        goto bad_mount;

                if (!vch->mount && !is_affected(vch, gsn_mount))
                        continue;

                mount = vch->mount;

                for (rch = source->people; rch; rch = rch->next_in_room)
                {
                        if (rch == mount)
                                break;
                }

                if (!rch || rch->deleted
                ||  IS_NPC(vch) || !IS_NPC(mount)
                ||  mount->in_room != source
                ||  mount->rider != vch
                ||  !is_affected(vch, gsn_mount))
                        goto bad_mount;
        }

        if (!caster_found)
                return;

        /* Find one room that can take everyone who will travel. */
        for (attempts = 0; attempts < 10000; attempts++)
        {
                destination = get_room_index(number_range(0, 65535));

                if (!destination
                ||  IS_SET(destination->room_flags, ROOM_PRIVATE)
                ||  IS_SET(destination->room_flags, ROOM_NO_RECALL)
                ||  IS_SET(destination->room_flags, ROOM_SOLITARY)
                ||  destination->area != source->area)
                        continue;

                for (vch = source->people; vch; vch = vch->next_in_room)
                {
                        if (!mass_teleport_traveller(ch, vch))
                                continue;

                        if (!room_allows_travel(vch, destination)
                        ||  (vch->mount
                             && IS_SET(destination->room_flags, ROOM_NO_MOUNT)))
                                break;
                }

                if (!vch)
                        break;
        }

        if (attempts == 10000)
        {
                send_to_char("The spell cannot find a room that can take everyone.\n\r", ch);
                return;
        }

        for (vch = source->people; vch; vch = vch_next)
        {
                /*
                 * Find the next actual traveller now. A mount may leave
                 * this list with its rider during the move below.
                 */
                vch_next = vch->next_in_room;
                while (vch_next && !mass_teleport_traveller(ch, vch_next))
                        vch_next = vch_next->next_in_room;

                if (!mass_teleport_traveller(ch, vch))
                        continue;

                mount = vch->mount;

                act("$n slowly dissolves into thin air.", vch, NULL, NULL, TO_ROOM);
                if (mount)
                        act_move("$n slowly dissolves into thin air.", mount, NULL, NULL, TO_ROOM);

                stop_fighting(vch, TRUE);
                if (mount)
                        stop_fighting(mount, TRUE);

                GMCPSetArrival(vch->desc,
                               vch->in_room->vnum,
                               destination->vnum,
                               -1,
                               "mass_teleport");

                exploration_move(vch, destination, TRIP_TELEPORT, -1);

                if (mount)
                {
                        char_from_room(mount);
                        char_to_room(mount, destination);
                        act_move("$n slowly fades into existence.", mount, NULL, NULL, TO_ROOM);
                }

                act("$n slowly fades into existence.", vch, NULL, NULL, TO_ROOM);
                do_look(vch, "auto");
        }

        return;

bad_mount:
        send_to_char("One of the mounts is not ready to travel.\n\r", ch);
        return;
}

void spell_dragon_shield(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = ch->level / 3;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("You feel less vulnerable.\n\r", victim);

        if (ch != victim)
                credit_group_support(ch, victim);
}

/*
 * Check to see if a spell / skill can hit a mob.
 * Shade / Gezhp
 */
bool mob_interacts_players(CHAR_DATA *mob)
{
        if (IS_AFFECTED(mob, AFF_NON_CORPOREAL))
                return FALSE;

        if (!IS_NPC(mob))
                return TRUE;

        if (IS_SET(mob->act, ACT_WIZINVIS_MOB))
                return FALSE;

        if (mob->name[0] == '\0')
                return FALSE;

        if (mob->rider && (IS_SET(mob->in_room->room_flags, ROOM_SAFE) || IS_SET(mob->in_room->area->area_flags, AREA_FLAG_SAFE)))
                return FALSE;

        return TRUE;
}

void spell_breathe_water(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (IS_NPC(victim)
        ||  victim->position == POS_FIGHTING
        ||  victim->race == RACE_SAHUAGIN
        ||  victim->race == RACE_GRUNG
        ||  is_affected_source(
                victim,
                sn,
                AFFECT_SOURCE_NONE,
                0))
        {
                return;
        }

        af.type = sn;
        af.duration = 5 + level / 2;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        victim->pcdata->air_supply = FULL_AIR_SUPPLY;

        send_to_char("Your lungs begin to tingle and pulse.\n\r", victim);

        if (victim != ch)
                send_to_char("Ok.\n\r", ch);
}

void spell_resist_heat(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = 5 + level / 4;
        af.location = APPLY_RESIST_HEAT;
        af.modifier = level / 5;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<196>Yo<160>u f<124>ee<88>l m<124>or<160>e r<196>es<160>is<124>ta<88>nt <124>to <160>he<196>at <160>an<124>d f<88>la<124>me<160>.<0>\n\r", victim);

        if (victim != ch)
                send_to_char("Ok.\n\r", ch);
}

void spell_resist_cold(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = 5 + level / 4;
        af.location = APPLY_RESIST_COLD;
        af.modifier = level / 5;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<51>Yo<87>u f<123>ee<159>l m<195>or<231>e r<195>es<159>is<123>ta<87>nt <51>to <87>co<123>ld <159>an<195>d i<231>ce<195>.<0>\n\r", victim);

        if (victim != ch)
                send_to_char("Ok.\n\r", ch);
}

void spell_resist_lightning(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = 5 + level / 4;
        af.location = APPLY_RESIST_LIGHTNING;
        af.modifier = level / 5;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<15>Yo<255>u f<253>ee<251>l m<249>or<251>e r<255>es<15>is<255>ta<253>nt <251>to <249>el<251>ec<255>tr<15>ic<255>it<251>y.<0>\n\r", victim);

        if (victim != ch)
                send_to_char("Ok.\n\r", ch);
}

void spell_resist_acid(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, sn))
                return;

        af.type = sn;
        af.duration = 5 + level / 4;
        af.location = APPLY_RESIST_ACID;
        af.modifier = level / 5;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("<46>Yo<82>u f<118>ee<154>l m<190>or<226>e r<190>es<154>is<118>ta<82>nt <46>to <82>ac<118>id<154>.<0>\n\r", victim);

        if (victim != ch)
                send_to_char("Ok.\n\r", ch);
}

void spell_hells_fire(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        /* 3-10 */
        dam = dice(level, 8);
        dam += level * 2;

        if (saves_spell(ch, level, victim) || has_elemental_resistance(victim, gsn_resist_heat))
                dam /= 2;

        if (spell_attack_number == 1)
        {
                act("{RFlames{x burst into existence and surround $N!", ch, NULL, victim, TO_NOTVICT);
                act("You summon {Rflames{x from the pits of Hell!", ch, NULL, NULL, TO_CHAR);
        }

        damage(ch, victim, dam, sn, FALSE);
}

void spell_chaos_blast(int sn, int level, CHAR_DATA *ch, void *vo)
{
        /*
         Does factorial damage, somewhat comical opener spell for Infernalists --Owl 1/3/22
        */

        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;
        double factorials[7] = {1.0, 2.0, 6.0, 24.0, 120.0, 720.0, 5040.0};
        int rnd_idx = number_range(0, 6);
        double rnd_factorial = factorials[rnd_idx];
        double fuzz_value;
        int flip = number_bits(1);

        if (victim->hit < effective_max_hit(victim) && IS_NPC(victim) && victim->pIndexData->vnum != BOT_VNUM)
        {
                act("<15>$C is too alert for you to unleash <242>c<251>h<242>a<251>o<242>s<0> <15>energy on $m!<0>",
                    ch, NULL, victim, TO_CHAR);
                return;
        }

        if (!IS_EVIL(ch))
        {
                act("<15>You are not evil enough to summon <242>c<251>h<242>a<251>o<242>s<0><15> energy.<0>",
                    ch, NULL, victim, TO_CHAR);
                return;
        }

        /* better chance of good damage if victim is held, i.e. by abyssal hand */
        if (IS_AFFECTED(victim, AFF_HOLD) &&
            (rnd_idx != 6))
        {
                rnd_idx++;
                rnd_factorial = factorials[rnd_idx];
        }

        fuzz_value = (rnd_factorial / 20) * rng_unit();

        dam = (flip) ? (int)(((rnd_factorial / 100) * level) + fuzz_value) : (int)(((rnd_factorial / 100) * level) - fuzz_value);

        /*fprintf(stderr, "rnd_idx = %d | rnd_factorial = %f | dam = %d | flip = %d | fuzz = %f\r\n", rnd_idx, rnd_factorial, dam, flip, fuzz_value  );*/

        act("Tendrils of <242>c<251>h<242>a<251>o<242>s<0> energy snake from $n's hand!", ch, NULL, NULL, TO_ROOM);
        act("You unleash a blast of pure <242>c<251>h<242>a<251>o<242>s<0> energy!", ch, NULL, NULL, TO_CHAR);

        damage(ch, victim, dam, sn, FALSE);
}

void spell_runic_flames(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4) + level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_runic_frost(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4) + level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_runic_bolts(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4) + level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_runic_stab(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4) + level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_runic_rend(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int dam;

        dam = dice(level, 4) + level;

        if (saves_spell(ch, level, victim))
                dam /= 2;

        damage(ch, victim, dam, sn, FALSE);
}

void spell_runic_mend(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int heal;
        int old_hit = victim->hit;

        heal = 4 + dice(4, 8) + level;

        if (heal > 75)
                heal = 75;

        if (victim->hit > effective_max_hit(victim))
                return;

        if (holy_burns_prevent_healing(ch, victim))
                return;
        if (victim->hit < aggravated_healing_limit(victim))
        {
                victim->hit =
                    UMIN(
                        (long long)victim->hit + heal,
                        aggravated_healing_limit(victim));
        }
        update_pos(victim);

        if (victim->hit > old_hit)
                credit_group_support(ch, victim);

        send_to_char("You feel better!\n\r", victim);
}

void spell_runic_cure(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_affects = spell_support_affect_count(victim);
        unsigned long int old_affected_by = victim->affected_by;
        bool helped = FALSE;

        if ((!is_affected(victim, gsn_poison))
        &&  (!is_affected(victim, gsn_nausea)))
        {
                if (IS_NPC(victim)
                &&  IS_SET(victim->act, ACT_OBJECT))
                {
                        send_to_char(
                            "Objects cannot be poisoned or nauseated.\n\r",
                            ch);
                        return;
                }
        }

        if (is_affected(victim, gsn_poison))
                affect_strip(victim, gsn_poison);

        if (is_affected(victim, gsn_nausea))
                affect_strip(victim, gsn_nausea);

        if (is_affected(victim, gsn_fleshrot))
        {
                affect_strip(victim, gsn_fleshrot);
                affect_strip(victim, gsn_blindness);

                affect_strip_raw_bit(
                    victim,
                    AFF_DOT);

                affect_strip_raw_bit(
                    victim,
                    AFF_BLIND);

                if (!is_affected(victim, gsn_target))
                {
                        affect_strip_raw_bit(
                            victim,
                            AFF_EYE_TRAUMA);
                }
        }

        if (!IS_NPC(victim))
        {
                if (victim->pcdata->condition[COND_DRUNK] > 0)
                {
                        victim->pcdata->condition[COND_DRUNK] = 0;
                        helped = TRUE;
                        send_to_char("You sober up.\n\r", victim);
                }
        }

        if (ch != victim)
        {
                act(
                    "You purge the illness from $M.",
                    ch,
                    NULL,
                    victim,
                    TO_CHAR);

                if (helped
                ||  old_affects > spell_support_affect_count(victim)
                ||  (old_affected_by & ~victim->affected_by) != 0)
                {
                        credit_group_support(ch, victim);
                }
        }

        send_to_char(
            "<229>A w<228>ar<227>m f<226>ee<220>li<226>ng "
            "<227>ru<228>ns <229>th<228>ro<227>ug<226>h "
            "y<220>ou<226>r b<227>od<228>y.<0>\n\r",
            victim);

        act(
            "$N looks better.",
            ch,
            NULL,
            victim,
            TO_NOTVICT);
}

void spell_runic_ward(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_affects = spell_support_affect_count(victim);
        unsigned long int old_affected_by = victim->affected_by;
        bool helped = FALSE;

        if ((!is_affected(victim, gsn_poison))
        &&  (!is_affected(victim, gsn_nausea)))
        {
                return;
        }

        if (IS_NPC(victim)
        &&  IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char(
                    "Objects cannot be poisoned or nauseated.\n\r",
                    ch);
                return;
        }

        if (is_affected(victim, gsn_poison))
                affect_strip(victim, gsn_poison);

        if (is_affected(victim, gsn_nausea))
                affect_strip(victim, gsn_nausea);

        if (is_affected(victim, gsn_fleshrot))
        {
                affect_strip(victim, gsn_fleshrot);
                affect_strip(victim, gsn_blindness);

                affect_strip_raw_bit(
                    victim,
                    AFF_DOT);

                affect_strip_raw_bit(
                    victim,
                    AFF_BLIND);

                if (!is_affected(victim, gsn_target))
                {
                        affect_strip_raw_bit(
                            victim,
                            AFF_EYE_TRAUMA);
                }
        }

        if (!IS_NPC(victim))
        {
                if (victim->pcdata->condition[COND_DRUNK] > 0)
                {
                        victim->pcdata->condition[COND_DRUNK] = 0;
                        helped = TRUE;
                        send_to_char("You sober up.\n\r", victim);
                }
        }

        if (ch != victim)
        {
                act(
                    "You purge the illness from $M.",
                    ch,
                    NULL,
                    victim,
                    TO_CHAR);

                if (helped
                ||  old_affects > spell_support_affect_count(victim)
                ||  (old_affected_by & ~victim->affected_by) != 0)
                {
                        credit_group_support(ch, victim);
                }
        }

        send_to_char(
            "<229>A w<228>ar<227>m f<226>ee<220>li<226>ng "
            "<227>ru<228>ns <229>th<228>ro<227>ug<226>h "
            "y<220>ou<226>r b<227>od<228>y.<0>\n\r",
            victim);

        act(
            "$N looks better.",
            ch,
            NULL,
            victim,
            TO_NOTVICT);
}

/*
 * Psionic skill for getting keys to give players information about what they unlock.
 * -- Owl 30/3/24
 */

void spell_psychometry(int sn, int level, CHAR_DATA *ch, void *vo)
{
        OBJ_DATA *obj = (OBJ_DATA *)vo;
        OBJ_INDEX_DATA *container;
        ROOM_INDEX_DATA *location;
        int door;
        int success = 0;

        if ((obj->item_type != ITEM_KEY) || ((obj->item_type = ITEM_KEY) && (obj->value[0] == 0)))
        {
                send_to_char("You concentrate intensely while handling the item... nothing.\n\r", ch);
                return;
        }
        else
        {
                /* Note if value[0] references a container AND a room this will just return the container.
                   If it opens doors in multiple rooms, it will only check the one value[0] references. */

                if ((container = get_obj_index(obj->value[0])))
                {
                        if (container->value[2] == obj->pIndexData->vnum)
                        {
                                success = 1;
                        }

                        if (success)
                        {
                                send_to_char("\n\r<6>You focus intensely on the object you are touching...\n\r\n\r<0>You see <14>", ch);

                                send_to_char(container->short_descr, ch);

                                act(" <0>in your mind's eye... you concentrate on making the image clearer...<558>\n\r", ch, container, NULL, TO_CHAR);

                                if (!is_only_whitespace(container->description))
                                {
                                        send_to_char(container->description, ch);
                                }
                                else
                                {
                                        send_to_char("You struggle to visualise the object more clearly--it is well-concealed.<559>", ch);
                                }

                                send_to_char("\n\r\n\r<559><0><6>... the vision fades, and you return to your surroundings.<0>\n\r\n\r", ch);

                                return;
                        }
                }

                /* If it got past container check, check if it is the vnum of a room with a door the key unlocks */

                if ((location = get_room_index(obj->value[0])))
                {
                        for (door = 0; door <= 5; door++)
                        {
                                EXIT_DATA *pexit;

                                if ((pexit = location->exit[door]))
                                {
                                        if (pexit->key == obj->pIndexData->vnum)
                                        {
                                                success = 1;
                                        }
                                }
                        }

                        if (success)
                        {
                                send_to_char("\n\r<6>You concentrate as you touch the object, and a location swims into view...<0><558>\n\r\n\r", ch);

                                if (ch->in_room->vnum == obj->value[0])
                                {
                                        send_to_char("<9><556>It's right here!<557><0>\n\r", ch);
                                }
                                else
                                {
                                        ansi_color(GREY, ch);
                                        ansi_color(BOLD, ch);

                                        send_to_char(location->name, ch);
                                        send_to_char("\n\r<558>", ch);

                                        ansi_color(NTEXT, ch);
                                        ansi_color(GREY, ch);

                                        send_to_char("<558>", ch);
                                        send_to_char(location->description, ch);

                                        ansi_color(NTEXT, ch);
                                        ansi_color(NTEXT, ch);
                                }

                                send_to_char("\n\r<559><6>... the vision fades, and you return to your surroundings.<0>\n\r\n\r", ch);

                                return;
                        }
                }
        }

        if (!success)
        {
                send_to_char("You can't get any useful information from the object.\n\r", ch);
                return;
        }
}

void spell_nausea(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        AFFECT_DATA *paf;
        int target_stat = number_range(1, 5);

        if (is_affected(victim, gsn_prayer_plague))
                return;

        if (!can_be_poisoned(victim))
        {
                send_to_char("Their body cannot be affected by that toxin.\n\r", ch);
                return;
        }

        if (!IS_NPC(victim) && (number_percent() < victim->pcdata->learned[gsn_resist_toxin] || is_affected(victim, gsn_bonus_exotic)))
        {
                if (victim->gag < 2)
                {
                        sound_combat_resist_toxin_sfx( victim );
                        send_to_char("<46>Yo<47>u r<48>es<49>is<48>t t<47>he <46>wa<47>ve <48>of <49>na<48>us<47>ea <46>th<47>re<48>at<49>en<48>in<47>g t<46>o o<47>ve<48>rw<49>he<48>lm <47>yo<46>u.<0>\n\r", victim);
                }

                return;
        }

        if (saves_resistance_effect(ch, level, victim, skill_table[sn].res_type))
        {
                send_to_char("Your nausea is resisted.\n\r", ch);
                return;
        }

        af.type = sn;
        af.duration = number_range(2, (2 + (level / 10)));
        af.bitvector = AFF_POISON;

        af.location = target_stat;
        af.modifier = -1;

        for (paf = victim->affected; paf; paf = paf->next)
        {
                if (!paf->deleted
                &&  paf->type == sn
                &&  paf->source_type == AFFECT_SOURCE_NONE)
                {
                        af.duration = number_range(2, (2 + (level / 10)));
                        if (paf->modifier <= -30)
                        {
                                af.modifier = 0;
                                af.duration = 0;
                        }
                        break;
                }
        }

        affect_join(victim, &af);

        if (ch != victim)
                send_to_char("You successfully nauseate your victim.\n\r", ch);

        switch (target_stat)
        {
        case APPLY_STR:
                send_to_char("<154>You feel extremely weak.<0>\n\r", victim);
                break;

        case APPLY_WIS:
                send_to_char("<154>You regret every decision you have ever made.<0>\n\r", victim);
                break;

        case APPLY_CON:
                send_to_char("<154>You hope there's a bathroom nearby.<0>\n\r", victim);
                break;

        case APPLY_INT:
                send_to_char("<154>Your head feels stuffed with wool.<0>\n\r", victim);
                break;

        case APPLY_DEX:
                send_to_char("<154>You trip over your own feet.<0>\n\r", victim);
                break;
        }
        return;
}

void spell_starve(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if ((IS_NPC(victim)) || ((!IS_NPC(victim)) && ((victim->level >= LEVEL_HERO || victim->sub_class == SUB_CLASS_VAMPIRE || IS_AFFECTED(victim, AFF_NON_CORPOREAL)))) || (saves_spell(ch, level, victim)))
        {
                send_to_char("Your victim looks no hungrier than they did.\n\r", ch);
                return;
        }

        if (victim->pcdata->condition[COND_FULL] <= 0)
        {
                send_to_char("Your victim looks no hungrier than they did.\n\r", ch);
                return;
        }
        else
        {
                victim->pcdata->condition[COND_FULL] = 0;
        }

        if (ch != victim)
        {
                send_to_char("You expel all nourishment from your target's body.\n\r", ch);
        }

        send_to_char("<179>You feel sudden pangs of hunger.<0>\n\r", victim);
        return;
}

void spell_parch(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if ((IS_NPC(victim)) || ((!IS_NPC(victim)) && ((victim->level >= LEVEL_HERO || victim->sub_class == SUB_CLASS_VAMPIRE || IS_AFFECTED(victim, AFF_NON_CORPOREAL)))) || (saves_spell(ch, level, victim)))
        {
                send_to_char("Your victim looks no thirstier than they did.\n\r", ch);
                return;
        }

        if (victim->pcdata->condition[COND_THIRST] <= 0)
        {
                send_to_char("Your victim looks no thirstier than they did.\n\r", ch);
                return;
        }
        else
        {
                victim->pcdata->condition[COND_THIRST] = 0;
        }

        if (ch != victim)
        {
                send_to_char("You extract moisture from your target's body.\n\r", ch);
        }

        send_to_char("<111>You suddenly feel terribly thirsty.<0>\n\r", victim);
        return;
}

void spell_inebriate(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;

        if ((IS_NPC(victim)) || ((!IS_NPC(victim)) && ((victim->level >= LEVEL_HERO || victim->sub_class == SUB_CLASS_VAMPIRE || IS_AFFECTED(victim, AFF_NON_CORPOREAL)))) || (saves_spell(ch, level, victim)))
        {
                send_to_char("Your victim looks no more intoxicated than they did.\n\r", ch);
                return;
        }

        if (victim->pcdata->condition[COND_DRUNK] >= (MAX_DRUNK - 8))
        {
                send_to_char("Your victim looks no more intoxicated than they did.\n\r", ch);
                return;
        }
        else
        {
                victim->pcdata->condition[COND_DRUNK] = MAX_DRUNK;
        }

        if (ch != victim)
        {
                send_to_char("You flood your target's bloodstream with alcohol.\n\r", ch);
        }

        send_to_char("<136>You feel suddenly _VERY_ drunk.<0>\n\r", victim);
        return;
}

void spell_glaciation(int sn, int level, CHAR_DATA *ch, void *vo)
{
        ROOM_INDEX_DATA *location;
        char buf[MAX_INPUT_LENGTH];

        if (ch->in_room->sector_type == SECT_DESERT)
        {
                send_to_char("<15>You cannot summon a blizzard in a place this arid.<0>\n\r", ch);
                return;
        }

        location = get_room_index(ch->in_room->vnum);

        if (IS_SET(ch->in_room->room_flags, ROOM_FREEZING))
        {
                send_to_char("<15>It is already freezing here!<0>\n\r", ch);
                return;
        }
        else if (IS_SET(ch->in_room->room_flags, ROOM_BURNING))
        {
                send_to_char("<214>It is too hot here to summon a blizzard!<0>\n\r", ch);
                return;
        }
        else
        {
                location->room_flags += ROOM_FREEZING;

                strcpy(buf, location->description);
                strcat(buf, "\r\n<15>Huge chunks of ice and snow are scattered about.<0>\r\n");
                location->description = str_dup(buf);

                send_to_char("<15>Glacial cold descends upon the area!<0>\n\r", ch);
                act("<15>$c gestures, and the temperature plummets!<0>", ch, NULL, NULL, TO_ROOM);
                return;
        }

        return;
}

void spell_conflagration(int sn, int level, CHAR_DATA *ch, void *vo)
{
        ROOM_INDEX_DATA *location;
        char buf[MAX_INPUT_LENGTH];

        if (ch->in_room->sector_type == SECT_UNDERWATER || ch->in_room->sector_type == SECT_UNDERWATER_GROUND)
        {
                send_to_char("<214>Even magical fire will not burn underwater!<0>\n\r", ch);
                return;
        }

        location = get_room_index(ch->in_room->vnum);

        if (IS_SET(ch->in_room->room_flags, ROOM_BURNING))
        {
                send_to_char("<214>The area is already aflame!<0>\n\r", ch);
                return;
        }
        else if (IS_SET(ch->in_room->room_flags, ROOM_FREEZING))
        {
                send_to_char("<15>It is too cold here to conjure an inferno!<0>\n\r", ch);
                return;
        }
        else
        {
                location->room_flags += ROOM_BURNING;

                strcpy(buf, location->description);
                strcat(buf, "\r\n<214>The area burns with unquenchable flame.<0>\r\n");
                location->description = str_dup(buf);

                send_to_char("<214>The area is consumed by an inferno!<0>\n\r", ch);
                act("<214>$c gestures, and flames erupt everywhere!<0>", ch, NULL, NULL, TO_ROOM);
                return;
        }

        return;
}

void spell_flood(int sn, int level, CHAR_DATA *ch, void *vo)
{
        ROOM_INDEX_DATA *location;
        EXIT_DATA *pexit;
        char buf[MAX_INPUT_LENGTH];

        if (ch->in_room->sector_type == SECT_UNDERWATER || ch->in_room->sector_type == SECT_UNDERWATER_GROUND)
        {
                send_to_char("<79>You can't flood an underwater area!<0>\n\r", ch);
                return;
        }

        location = get_room_index(ch->in_room->vnum);

        /* is there a down exit with no door? if so, make it underwater, otherwise underwater ground */

        if ((pexit = ch->in_room->exit[5]) && (!IS_SET(pexit->exit_info, EX_ISDOOR)))
        {
                /* Down exit with no door */
                send_to_char("<79>The area floods with water!<0>\n\r", ch);
                location->sector_type = SECT_UNDERWATER;
                strcpy(buf, location->description);
                strcat(buf, "\r\n<79>This area has been recently flooded.<0>\r\n");
                location->description = str_dup(buf);
                act("<79>$c gestures and a water spout appears, drenching the area!<0>", ch, NULL, NULL, TO_ROOM);
                return;
        }
        else
        {
                send_to_char("<79>The area floods with water!<0>\n\r", ch);
                location->sector_type = SECT_UNDERWATER_GROUND;
                strcpy(buf, location->description);
                strcat(buf, "\r\n<79>This area has been recently flooded.<0>\r\n");
                location->description = str_dup(buf);
                act("<79>$c gestures and a water spout appears, drenching the area!<0>", ch, NULL, NULL, TO_ROOM);
                return;
        }

        return;
}

void spell_confusion(int sn, int level, CHAR_DATA *ch, void *vo)
{
        /*
         * Confusion spell, intended for mob use.  Causes penalties to wis/int/
         * hitroll and random wandering
         */

        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (reject_mindless_target(ch, victim))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't confuse an object.\n\r", ch);
                return;
        }

        if (is_affected(victim, sn) || IS_AFFECTED(victim, AFF_CONFUSION))
        {
                send_to_char("Your target is already confused.\n\r", ch);
                return;
        }

        /*
         * Use the existing resistance-aware save for both PC and NPC
         * targets. Do not add a second saving throw.
         */
        if (saves_resistance_effect(
                ch,
                level,
                victim,
                skill_table[sn].res_type))
        {
                send_to_char("Your confusion is resisted.\n\r", ch);
                return;
        }

        af.type = sn;
        af.duration = ((level / 4) + 1);
        af.bitvector = AFF_CONFUSION;

        af.location = APPLY_HITROLL;
        af.modifier = -((level / 5) + 1);
        affect_to_char(victim, &af);

        af.location = APPLY_INT;
        af.modifier = -((level / 15) + 1);
        affect_to_char(victim, &af);

        af.location = APPLY_WIS;
        af.modifier = -((level / 15) + 1);
        affect_to_char(victim, &af);

        if (ch != victim)
        {
                send_to_char("You confuse them utterly.\n\r", ch);
        }

        send_to_char("<558>You are extremely confused.<559>\n\r", victim);

        return;
}

void spell_freedom(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        int old_affects = spell_support_affect_count(victim);
        int old_move = victim->move;
        unsigned long int old_affected_by = victim->affected_by;

        if (IS_AFFECTED(victim, AFF_HOLD))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_HOLD);

                send_to_char(
                    "You are free to move again.\n\r",
                    victim);
        }

        if (IS_AFFECTED(victim, AFF_SLOW))
        {
                affect_strip_raw_bit(
                    victim,
                    AFF_SLOW);

                send_to_char(
                    "You feel yourself speed up.\n\r",
                    victim);
        }

        /*
         * Add any new spells that apply AFF_HOLD or AFF_SLOW below.
         */
        affect_strip(victim, gsn_snare);
        affect_strip(victim, gsn_entrapment);
        affect_strip(victim, gsn_trap);
        affect_strip(victim, gsn_paralysis);
        affect_strip(victim, gsn_tenketsu);
        affect_strip(victim, gsn_coil);
        affect_strip(victim, gsn_web);
        affect_strip(victim, gsn_crush);
        clear_creature_grips(victim);
        affect_strip(victim, gsn_abyssal_hand);
        affect_strip(victim, gsn_transfix);
        affect_strip(victim, gsn_howl);
        strip_swallow(victim);
        affect_strip(victim, gsn_swallow);
        affect_strip(victim, gsn_slow);

        if (victim->move < victim->max_move)
        {
                victim->move = victim->max_move;

                send_to_char(
                    "You feel fresh as a daisy.\n\r",
                    victim);
        }

        if (ch != victim)
        {
                send_to_char(
                    "You free them from their bondage.\n\r",
                    ch);
        }

        if (victim->move > old_move
        ||  old_affects > spell_support_affect_count(victim)
        ||  (old_affected_by & ~victim->affected_by) != 0)
        {
                credit_group_support(ch, victim);
        }

        return;
}

void spell_fleshrot(int sn, int level, CHAR_DATA *ch, void *vo)
{

        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;
        int blind_chance;
        int blind_ceiling;
        int dot_dam;
        int killed;
        int caster_deaths = action_deaths(ch);
        ROOM_INDEX_DATA *room = ch ? ch->in_room : NULL;

        bool add_blind = FALSE;
        int duration = (number_fuzzy(level) / 5);
        if (!action_character_in_room(ch, room, caster_deaths)
        ||  !action_character_in_room(victim, room, action_deaths(victim))
        ||  is_noncorporeal_player(victim))
                return;
        blind_chance = number_range(1, 100);

        if (!IS_NPC(ch))
        {
                blind_ceiling = (((ch->level / 10) + 1) + ((ch->pcdata->learned[gsn_fleshrot] / 10) + 1));
        }
        else
        {
                blind_ceiling = (((ch->level / 10) * 2) + 1);
        }

        if (blind_chance < blind_ceiling)
        {
                add_blind = TRUE;
        }

        if (!has_organic_body(victim))
        {
                send_to_char("Your target has no flesh to rot.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && !HAS_EYES(victim))
        {
                add_blind = FALSE;
        }

        if ((is_affected(victim, gsn_poison)) || (is_affected(victim, gsn_nausea)) || (is_affected(victim, sn)) || (is_affected(victim, gsn_prayer_plague)))
        {
                send_to_char("Your target must be in good health for your spell to be effective.\n\r", ch);
                return;
        }

        if (victim->hit < effective_max_hit(victim) && IS_NPC(victim) && victim->pIndexData->vnum != BOT_VNUM)
        {
                send_to_char("Your target must be in good health for your spell to be effective.\n\r", ch);
                return;
        }

        if (!IS_NPC(victim) && (number_percent() < victim->pcdata->learned[gsn_resist_toxin] || is_affected(victim, gsn_bonus_exotic)))
        {
                if (victim->gag < 2)
                {
                        sound_combat_resist_toxin_sfx( victim );
                        send_to_char("<46>Yo<47>u r<48>es<49>is<48>t t<47>he <46>di<47>se<48>as<49>e t<48>ha<47>t a<46>ss<47>ai<48>ls <49>yo<48>ur <47>sy<46>st<47>em<48>.<0>\n\r", victim);
                }

                return;
        }

        if (saves_resistance_effect(ch, level, victim, skill_table[sn].res_type))
        {
                if (ch != victim)
                {
                        send_to_char("Your rotting curse is resisted.\n\r", ch);
                }
                else
                {
                        send_to_char("You resist a rotting curse!\n\r", ch);
                }

                /* Make a save initiate combat and do a minor amount of damage */
                damage(ch, victim, number_range(1, ch->level / 4), gsn_fleshrot, FALSE);
                return;
        }

        dot_dam = (victim->hit / 20);
        if (dot_dam > MAX_DAMAGE)
                dot_dam = MAX_DAMAGE;

        af.type = sn;
        af.duration = duration;

        af.bitvector = AFF_DOT;

        af.location = APPLY_NONE;
        af.modifier = dot_dam;
        affect_to_char(victim, &af);

        act("<49>Malodorous ropes of putrid smoke stream from $n's hands!<0>", ch, NULL, NULL, TO_ROOM);
        act("You inflict a hideous disease upon $N!", ch, NULL, victim, TO_CHAR);
        send_to_char("<107>Your flesh begins to crack and blister!<0>\n\r", victim);
        killed = action_deaths(victim);
        damage_with_aggravated_component(
            ch, victim, number_range(1, ch->level / 2), gsn_fleshrot,
            FALSE, 100, 100, UMIN(5, UMAX(1, level / 20)));

        /* Death must not carry eye damage into a player's new life. */
        if (!action_character_in_room(ch, room, caster_deaths)
        ||  !action_character_in_room(victim, room, killed))
                return;

        if (add_blind)
        {
                af.type = gsn_blindness;
                af.duration = duration;
                af.location = APPLY_HITROLL;
                af.modifier = -4;
                af.bitvector = (AFF_BLIND + AFF_EYE_TRAUMA);
                affect_to_char(victim, &af);

                send_to_char("<49>Your eyes rot away--you are blind!<0>\n\r", victim);
                act("{W$C is blinded!{x", ch, NULL, victim, TO_NOTVICT);
        }
        return;
}

void spell_sense_wisdom(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af;

        if (is_affected(victim, gsn_sense_wisdom))
                return;

        af.type = sn;
        af.duration = 5 + (level / 2);
        af.location = APPLY_WIS;
        af.modifier = 1 + (level >= 25) + (level >= 40);
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char("You are keenly aware of the wisdom of others.\n\r", victim);

        return;
}

static void spell_sonic_blast_victim(int sn, int level, CHAR_DATA *ch, CHAR_DATA *victim)
{
        AFFECT_DATA  af;
        bool         saved;
        bool         can_affect;
        bool         immune;
        int          dam;
        int          confusion_duration;
        int          dot_duration;
        int          dot_dam;
        ROOM_INDEX_DATA *room;
        int caster_deaths;
        int victim_deaths;

        room = ch ? ch->in_room : NULL;
        caster_deaths = action_deaths(ch);
        victim_deaths = action_deaths(victim);
        if (!action_character_in_room(ch, room, caster_deaths)
        ||  !action_character_in_room(victim, room, victim_deaths)
        ||  is_noncorporeal_player(victim))
                return;

        dam = dice(level, 3);
        saved = saves_spell(ch, level, victim);

        immune =
            get_resistance_result(
                victim,
                skill_table[sn].res_type)
            == RES_RESULT_IMMUNE;

        if (saved)
                dam /= 2;

        /*
         * Let damage() handle damage scaling, combat, and the immunity
         * message. Do not apply the damage multiplier again here.
         */
        damage(ch, victim, dam, sn, FALSE);

        /*
         * An immune target must not receive the secondary nausea,
         * ongoing damage, or confusion effects.
         */
        if (saved
        ||  immune
        ||  !action_character_in_room(ch, room, caster_deaths)
        ||  !action_character_in_room(victim, room, victim_deaths))
        {
                return;
        }

        /* Use the existing save. A blast can rattle hearing or confuse. */
        bool deafened = FALSE;
        if (susceptible_to_deafness(victim) && number_bits(1) == 0)
        {
                deafen_briefly(victim);
                deafened = !can_hear(victim);
        }

        can_affect = has_organic_body(victim);

        if ( !can_affect )
                return;

        if ( can_be_poisoned(victim)
        &&   !is_affected(victim, gsn_nausea)
        &&   !is_affected(victim, gsn_prayer_plague) )
        {
                af.type      = gsn_nausea;
                af.duration  = number_range(1, (level / 30));
                af.location  = APPLY_CON;
                af.modifier  = -1;
                af.bitvector = AFF_POISON;
                affect_to_char(victim, &af);

                send_to_char("<154>Your stomach lurches sickeningly from the sonic assault.<0>\n\r", victim);
        }

        if ( !is_affected(victim, sn)
        &&   !IS_AFFECTED(victim, AFF_DOT) )
        {
                dot_duration = URANGE(2, (level / 30), 4);
                dot_dam      = URANGE(1, (level / 4), 30);

                af.type      = sn;
                af.duration  = dot_duration;
                af.location  = APPLY_NONE;
                af.modifier  = dot_dam;
                af.bitvector = AFF_DOT;
                affect_to_char(victim, &af);

                send_to_char("<39>Painful vibrations continue to tear through your body.<0>\n\r", victim);
        }

        if ( !deafened && !is_affected(victim, gsn_confusion)
        &&   !IS_AFFECTED(victim, AFF_CONFUSION) )
        {
                confusion_duration = URANGE(1, level / 30, 3);

                af.type      = gsn_confusion;
                af.duration  = confusion_duration;
                af.bitvector = AFF_CONFUSION;

                af.location  = APPLY_HITROLL;
                af.modifier  = -UMAX(1, level / 8);
                affect_to_char(victim, &af);

                af.location  = APPLY_INT;
                af.modifier  = -1;
                affect_to_char(victim, &af);

                af.location  = APPLY_WIS;
                af.modifier  = -1;
                affect_to_char(victim, &af);

                send_to_char("<558>The sonic blast leaves you reeling and confused.<559>\n\r", victim);
        }

        return;
}

void spell_sonic_blast(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim;
        ACTION_ROOM_TARGET *targets;
        ROOM_INDEX_DATA *room;
        size_t count;
        size_t i;
        int deaths = action_deaths(ch);

        (void)vo;

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;

        if (spell_attack_number == 1)
        {
                act("<39>A thunderous sonic shockwave ripples outward from $n!<0>",
                    ch, NULL, NULL, TO_ROOM);
                act("You project a <39>bone-rattling sonic maelstrom<0>!",
                    ch, NULL, NULL, TO_CHAR);
        }

        targets = action_room_snapshot(room, &count);
        if (!targets)
                return;
        for (i = 0; i < count; i++)
        {
                if (!action_character_in_room(ch, room, deaths))
                        break;
                victim = targets[i].character;
                if (!action_character_in_room(victim, room, targets[i].deaths))
                        continue;

                if (victim == ch)
                        continue;

                if (victim->deleted)
                        continue;

                if (is_same_group(victim, ch))
                        continue;

                spell_sonic_blast_victim(sn, level, ch, victim);
        }
        free(targets);
}
/*
 * Detect the undead nature of an already-visible character.
 * The caller still controls room visibility and scan range.
 */
bool can_detect_undead(CHAR_DATA *viewer, CHAR_DATA *victim)
{
        if (!viewer || !victim || viewer->deleted || victim->deleted)
                return FALSE;

        if (!viewer->in_room || !victim->in_room)
                return FALSE;

        if (gsn_detect_undead <= 0 || gsn_detect_undead >= MAX_SKILL)
                return FALSE;

        return is_affected(viewer, gsn_detect_undead)
                && IS_UNDEAD(victim)
                && can_see(viewer, victim);
}

/*
 * Detect the undead nature of an already-visible object.
 * The caller still controls inventory, equipment and container access.
 */
bool can_detect_undead_obj(CHAR_DATA *viewer, OBJ_DATA *obj)
{
        if (!viewer || !obj || viewer->deleted || obj->deleted)
                return FALSE;

        if (!viewer->in_room)
                return FALSE;

        if (gsn_detect_undead <= 0 || gsn_detect_undead >= MAX_SKILL)
                return FALSE;

        return is_affected(viewer, gsn_detect_undead)
                && IS_OBJ_STAT(obj, ITEM_UNDEAD)
                && can_see_obj(viewer, obj);
}

void spell_detect_undead(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA af = {0};

        if (!ch || !victim || ch->deleted || victim->deleted)
                return;

        if (sn <= 0 || sn >= MAX_SKILL)
                return;

        if (is_affected(victim, sn))
        {
                if (ch == victim)
                        send_to_char("You can already recognise the undead.\n\r", ch);
                else
                        send_to_char("They can already recognise the undead.\n\r", ch);

                return;
        }

        af.type = sn;
        af.duration = UMAX(1, level);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        send_to_char(
                "<63>You develop a sensitivity to undead things.<0>\n\r",
                victim);

        if (ch != victim)
                send_to_char("Ok.\n\r", ch);
}


/*
 * Some affect types cannot be dispelled
 */
bool skill_cannot_be_dispelled(int sn)
{
        if (sn == gsn_holy_burns)
                return TRUE;

        if (sn == gsn_dirt || sn == gsn_coil || sn == gsn_stun || sn == gsn_transfix || sn == gsn_trap || sn == gsn_gouge || sn == gsn_choke || sn == gsn_crush || sn == gsn_howl || sn == gsn_snare || sn == gsn_web || sn == gsn_mount || sn == gsn_battle_aura || sn == gsn_berserk || sn == gsn_warcry || sn == gsn_swallow || sn == gsn_eye_trauma || sn == gsn_head_trauma || sn == gsn_arm_trauma || sn == gsn_leg_trauma || sn == gsn_turn_undead || sn == gsn_heart_trauma || sn == gsn_tail_trauma || sn == gsn_torso_trauma || sn == gsn_swim)
                return TRUE;

        return FALSE;
}

bool is_only_whitespace(const char *str)
{
        while (*str)
        {
                if (!isspace((unsigned char)*str))
                {
                        return 0;
                }
                str++;
        }
        return 1;
}

/* EOF magic.c */
