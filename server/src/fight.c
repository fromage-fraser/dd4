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
#include <string.h>
#include <time.h>
#include "merc.h"
#include "exploration.h"
#include "sound.h"

/*
 * Firebrand still belongs to its original hit. Keep only the fraction that
 * the successful proc added, so regeneration can recognise actual fire harm
 * without creating a second attack or changing the existing weapon damage.
 */
typedef struct firebrand_component FIREBRAND_COMPONENT;
struct firebrand_component
{
        int bonus;
        int total;
};

/* One ordinary hit or one feed owns its blood reaction, never a nested proc. */
typedef struct blood_contact BLOOD_CONTACT;
struct blood_contact
{
        bool melee;
        bool feeding;
        bool processed;
        int amount;
        int *gained;
};

/* Orders already announce combat. An automatic assist should be quiet
 * if the owner isn't allowed to attack. */
enum attack_notice { ATTACK_SILENT, ATTACK_REFUSAL, ATTACK_ANNOUNCE };

/*
 * Local functions.
 */
bool check_blink args((CHAR_DATA * ch, CHAR_DATA *victim));
bool check_dodge args((CHAR_DATA * ch, CHAR_DATA *victim));
bool check_acrobatics args((CHAR_DATA * ch, CHAR_DATA *victim));
bool check_aura_of_fear args((CHAR_DATA * ch, CHAR_DATA *victim));
void check_killer args((CHAR_DATA * ch, CHAR_DATA *victim));
static bool is_safe_internal(CHAR_DATA *ch, CHAR_DATA *victim, enum attack_notice notice);
static bool ordered_attack_is_safe(CHAR_DATA *ch, CHAR_DATA *victim);
bool check_parry args((CHAR_DATA * ch, CHAR_DATA *victim));
void dam_message args((CHAR_DATA * ch, CHAR_DATA *victim, int dam, int dt, bool poison, bool crit, RESISTANCE_RESULT resistance_result));
bool check_shield_block args((CHAR_DATA * ch, CHAR_DATA *victim));
void death_cry args((CHAR_DATA * ch));
static void raw_kill_internal(CHAR_DATA *ch, CHAR_DATA *victim, bool corpse, bool arena);
int xp_compute args((CHAR_DATA * gch, CHAR_DATA *victim));
void make_corpse args((CHAR_DATA * ch));
static OBJ_DATA *disarm_weapon args((CHAR_DATA *victim));
void disarm args((CHAR_DATA * ch, CHAR_DATA *victim));
void trip args((CHAR_DATA * ch, CHAR_DATA *victim));
void use_magical_item args((CHAR_DATA * ch));
bool check_arrestor_unit args((CHAR_DATA * ch, CHAR_DATA *victim, int dt));
bool check_shield_unit args((CHAR_DATA * ch, CHAR_DATA *victim, int dt));
bool check_driver_unit args((CHAR_DATA * ch, CHAR_DATA *victim));
bool remove_bodypart args((CHAR_DATA * ch, int iWear, bool fReplace));
static unsigned long int ordinary_attack_resistance_types args((int dt, OBJ_DATA *weapon));
static unsigned long int one_hit_resistance_types args((CHAR_DATA *ch, int dt, OBJ_DATA *weapon));
static bool blessed_weapon_vs_undead
        args((OBJ_DATA *weapon, CHAR_DATA *victim));
static int blessed_weapon_damage_bonus
        args((int dam, OBJ_DATA *weapon, CHAR_DATA *victim));
static bool one_hit_internal(CHAR_DATA *ch, CHAR_DATA *victim, int dt,
                             bool haste, bool aggravated_bite,
                             int feed_amount, int *feed_gained);
static void group_gain_internal
        args((CHAR_DATA *ch, CHAR_DATA *victim, CHAR_DATA *follower,
              bool solo, bool survivors_only));
static void damage_with_firebrand_component
        args((CHAR_DATA *ch, CHAR_DATA *victim, int dam, int dt, bool poison,
              const FIREBRAND_COMPONENT *firebrand, BLOOD_CONTACT *blood));
static void damage_from_object_internal
        args((CHAR_DATA *ch, CHAR_DATA *victim, int dam, int dt, bool poison,
              OBJ_DATA *source, const FIREBRAND_COMPONENT *firebrand, BLOOD_CONTACT *blood));
static void damage_with_aggravated_component_internal
        args((CHAR_DATA *ch, CHAR_DATA *victim, int dam, int dt, bool poison,
              int chance, int percent, int cap,
              const FIREBRAND_COMPONENT *firebrand, BLOOD_CONTACT *blood));
static void notify_native_hp_loss
        args((CHAR_DATA *victim, int hit_before, int dam,
              unsigned long int res_types));
static void damage_internal args((CHAR_DATA *ch,
                                  CHAR_DATA *victim,
                                  int dam,
                                  int dt,
                                  bool poison,
                                  unsigned long int res_types,
                                  bool natural_contact,
                                  bool physical_contact,
                                  bool forced_fall,
                                  int aggravated_chance,
                                  int aggravated_percent,
                                  int aggravated_cap,
                                  const FIREBRAND_COMPONENT *firebrand,
                                  int *damage_dealt, BLOOD_CONTACT *blood,
                                  const OBJ_DATA *contact_weapon));

/*
 * Death blurb
 */
const char *purgatory_message =
    "Your vision clouds, your senses become dulled.  Strange vapours\n\r"
    "gather about your twitching and bleeding body, and there is the\n\r"
    "sensation of flight.  Dazzling lights flicker within your mind\n\r"
    "and strange whispers are heard from all directions.\n\r\n\r"
    "After an age, your head clears.  You stand bewildered in the hazy\n\r"
    "gloom of the Underworld...\n\r\n\r";

bool is_noncorporeal_player(CHAR_DATA *ch)
{
        return ch && !IS_NPC(ch) && IS_AFFECTED(ch, AFF_NON_CORPOREAL);
}

/* Incoming attacks count even before the target has chosen an opponent. */
bool is_in_combat(CHAR_DATA *ch)
{
        CHAR_DATA *fch;

        if (!ch || ch->deleted || !ch->in_room || ch->position == POS_DEAD)
                return FALSE;

        for (fch = char_list; fch; fch = fch->next)
        {
                if (fch == ch || fch->deleted || fch->in_room != ch->in_room
                ||  fch->position == POS_DEAD)
                        continue;

                if (fch == ch->fighting || fch->fighting == ch)
                        return TRUE;
        }

        return FALSE;
}

/*
 * Control the fights going on.
 * Called periodically by update_handler.
 * Slightly less efficient than Merc 2.2.  Takes 10% of
 * total CPU time.
 */

void state_update(void)
{
        CHAR_DATA *ch;
        /*    char      buf [ MAX_STRING_LENGTH ];

            sprintf(last_function, "entering status_update");
            sprintf(buf, "Entered state_update" );
            bug(buf, 0); */

        for (ch = char_list; ch; ch = ch->next)
        {
                if (!ch->in_room || ch->deleted)
                        continue;

                if ((IS_AFFECTED(ch, AFF_DAZED)) || (IS_AFFECTED(ch, AFF_PRONE)))
                {
                        AFFECT_DATA *paf;

                        for (paf = ch->affected; paf; paf = paf->next)
                        {
                                if ((paf->bitvector == AFF_DAZED) || (paf->bitvector == AFF_PRONE))
                                {
                                        if (paf->deleted)
                                                continue;

                                        if (paf->duration > 0)
                                                paf->duration--;

                                        if (paf->duration <= 0)
                                        {
                                                send_to_char(skill_table[paf->type].msg_off, ch);
                                                send_to_char("\n\r", ch);
                                                act("<15>$c recovers, and re-focuses on the fight.<0>", ch, NULL, NULL, TO_ROOM);
                                                affect_remove(ch, paf);
                                        }

                                        /*
                                                                                if (paf->bitvector == AFF_DAZED)
                                                                                {
                                                                                        if (paf->duration <=0 )
                                                                                        {
                                                                                                REMOVE_BIT(ch->affected_by, AFF_DAZED);
                                                                                                affect_strip(ch, paf->type);
                                                                                                char_update
                                                                                                act("$n recovers, and re-focuses on the fight.", ch, NULL, NULL, TO_ROOM);
                                                                                                act("You regain your senses, and re-focus on the fight at hand.", ch, NULL, NULL, TO_CHAR);
                                                                                        }
                                                                                        if (paf->duration > 0 )
                                                                                        {
                                                                                                act("$n is DAZED, unable to attack or defend themselves.", ch, NULL, NULL, TO_ROOM);
                                                                                                return;
                                                                                        }
                                                                                }
                                                                                else if (paf->bitvector == AFF_PRONE)
                                                                                {
                                                                                        if (paf->duration <=0 )
                                                                                        {
                                                                                                REMOVE_BIT(ch->affected_by, AFF_PRONE);
                                                                                                affect_strip(ch, paf->type);
                                                                                                act("$n is longer vulnerable to attack.", ch, NULL, NULL, TO_ROOM);
                                                                                                act("You clamber back to your feet.", ch, NULL, NULL, TO_CHAR);
                                                                                        }
                                                                                        if (paf->duration > 0 )
                                                                                        {
                                                                                                act("$n is vulnerable, lying PRONE on the ground.", ch, NULL, NULL, TO_ROOM);
                                                                                        }
                                                                                } */
                                }
                        }
                }
        }
        sprintf(last_function, "leaving state_update");
}

/* The companion uses its own turn, so joining never grants an extra attack. */
static void pet_assist(CHAR_DATA *pet, CHAR_DATA *owner)
{
        CHAR_DATA *victim = owner->fighting;

        if (!victim || (owner->pcdata && owner->pcdata->in_bout)
        ||  owner->in_room != pet->in_room || !IS_AWAKE(owner)
        ||  is_noncorporeal_player(owner) || pet->position != POS_STANDING
        ||  pet->desc || pet->wait > 0 || pet->inside
        ||  !IS_AFFECTED(pet, AFF_CHARM)
        ||  IS_AFFECTED(pet, AFF_SLEEP | AFF_HOLD | AFF_DAZED | AFF_SWALLOWED)
        ||  IS_SET(pet->act, ACT_NO_FIGHT) || !mob_interacts_players(pet))
                return;

        if (victim->deleted || victim->in_room != pet->in_room
        ||  victim->position == POS_DEAD || victim == pet
        ||  is_same_group(owner, victim)
        ||  (victim->master && is_same_group(owner, victim->master))
        ||  is_group_members_mount(victim, owner)
        ||  (!IS_NPC(victim) && IS_AFFECTED(victim, AFF_DETER))
        ||  !can_see(pet, victim) || is_safe_internal(owner, victim, ATTACK_SILENT)
        ||  undead_protection_blocks_aggression(pet, victim))
                return;

        act("{W$n comes to your aid!{x", pet, NULL, owner, TO_VICT);
        multi_hit(pet, victim, TYPE_UNDEFINED);
}

void violence_update(void)
{
        CHAR_DATA *ch;
        CHAR_DATA *victim;
        CHAR_DATA *rch;
        bool mobfighting;
        bool grmobfighting;
        int tmp;
        /* char buf2 [ MAX_STRING_LENGTH ];*/

        sprintf(last_function, "entering violence_update");

        /* Update these durations once globally, including idle victims. */
        update_bounded_creature_powers();
        update_combat_affects();

        /* Reconcile passive room exposure before this pulse's attacks. */
        update_stench();

        /* Give visible opponents one chance to face a fear aura. */
        update_fear_auras();

        /* Native recovery also runs for creatures with nobody to fight. */
        update_native_regeneration();

        /* Resolve bounded tail volleys once, before ordinary attacks. */
        update_manticore_volleys();

        /* Native giant throws have one opportunity per combat pulse. */
        update_giant_rocks();

        for (ch = char_list; ch; ch = ch->next)
        {
                if (!ch->in_room || ch->deleted)
                        continue;

                if (is_noncorporeal_player(ch))
                {
                        if (ch->fighting || ch->position == POS_FIGHTING
                        ||  is_in_combat(ch))
                                stop_fighting(ch, TRUE);
                        continue;
                }

                if ((victim = ch->fighting))
                {
                        if (victim->deleted || !victim->in_room
                        ||  is_noncorporeal_player(victim))
                        {
                                stop_fighting(ch, FALSE);
                                continue;
                        }

                        if (IS_AWAKE(ch) && ch->in_room == victim->in_room)
                                multi_hit(ch, victim, TYPE_UNDEFINED);
                        else
                                stop_fighting(ch, FALSE);

                        if (IS_NPC(ch))
                        {
                                mprog_hitprcnt_trigger(ch, victim);
                                mprog_fight_trigger(ch, victim);
                        }

                        continue;
                }

                if (!IS_NPC(ch) && !IS_AWAKE(ch))
                        continue;

                if (IS_AFFECTED(ch, AFF_BLIND) || (IS_NPC(ch) && ch->pIndexData->pShop) || (IS_NPC(ch) && ch->rider))
                        continue;

                CHAR_DATA *owner = pet_owner(ch);
                if (owner)
                {
                        pet_assist(ch, owner);
                        continue;
                }

                /*
                 * Ok. So ch is not fighting anyone.
                 * Is there a fight going on?
                 */

                mobfighting = FALSE;
                grmobfighting = FALSE;

                for (rch = ch->in_room->people; rch; rch = rch->next_in_room)
                {
                        if (rch->deleted || !IS_AWAKE(rch) || (rch == ch)
                        ||  is_noncorporeal_player(rch)
                        ||  !(victim = rch->fighting)
                        ||  victim->deleted || !victim->in_room
                        ||  is_noncorporeal_player(victim))
                                continue;

                        if (IS_NPC(ch) && ch->fighting == NULL && IS_AWAKE(ch) && ch->hunting != NULL)
                        {
                                hunt_victim(ch);
                                continue;
                        }

                        /* group member is fighting an NPC */
                        if (!IS_NPC(ch) && (!IS_NPC(rch) || IS_AFFECTED(rch, AFF_CHARM)) && is_same_group(ch, rch) && IS_NPC(victim))
                        {
                                break;
                        }

                        /* one of our grouped mobs is fighting */
                        if (IS_NPC(rch) && IS_NPC(victim) && is_same_group(ch, rch) && (rch != victim))
                        {
                                mobfighting = TRUE;
                                grmobfighting = TRUE;
                                break;
                        }

                        /* another mob is fighting a player */
                        if (IS_NPC(ch) && IS_NPC(rch) && !IS_NPC(victim))
                        {
                                mobfighting = TRUE;
                                break;
                        }
                }

                if (!victim || !rch)
                        continue;

                /*
                 * Now that someone is fighting, consider fighting another pc
                 * or not at all.
                 */
                if (mobfighting)
                {
                        CHAR_DATA *vch;
                        int number;
                        number = 0;
                        tmp = number_percent();

                        /*sprintf(buf2, "vch: %s rch: %s victim: %s\r\n",
                        vch->short_descr, rch->short_descr, victim->short_descr);*/
                        /* sprintf(buf2, "ch: %s victim: %s\r\n",
                                IS_NPC(ch) ? ch->short_descr : ch->name,
                                victim->short_descr );
                        log_string(buf2);*/

                        if (grmobfighting)
                        {
                                if (undead_protection_blocks_aggression(
                                        ch, victim))
                                {
                                        continue;
                                }

                                /*It's a mob we're grouped with fighting, join in. */
                                if (CAN_SPEAK(ch))
                                {
                                        if (tmp < 33)
                                        {
                                                act("{Y$c shrieks '$C must be DESTROYED!'{x", ch, NULL, victim, TO_NOTVICT);
                                                act("{Y$c shrieks 'You must be DESTROYED!'{x", ch, NULL, victim, TO_VICT);
                                        }
                                        else if (tmp < 66)
                                        {
                                                act("{Y$c screeches 'I will feast on $N's BLOOD!'{x", ch, NULL, victim, TO_NOTVICT);
                                                act("{Y$c screeches 'I will feast on your BLOOD!'{x", ch, NULL, victim, TO_VICT);
                                        }
                                        else
                                        {
                                                act("{Y$c screams 'I demand that $N unhand my comrade!'{x", ch, NULL, victim, TO_NOTVICT | TO_HEARING);
                                                act("{Y$c screams 'Unhand my comrade, fiend!'{x", ch, NULL, victim, TO_VICT | TO_HEARING);
                                        }
                                }
                                else
                                {
                                        if (tmp < 50)
                                        {
                                                act("{Y$c suddenly lunges at $N!{x", ch, NULL, victim, TO_NOTVICT);
                                                act("{Y$c suddenly lunges at you!{x", ch, NULL, victim, TO_VICT);
                                        }
                                        else
                                        {
                                                act("{Y$c rears and leaps at $N!{x", ch, NULL, victim, TO_NOTVICT);
                                                act("{Y$c rears and leaps at you!{x", ch, NULL, victim, TO_VICT);
                                        }
                                }

                                multi_hit(ch, victim, TYPE_UNDEFINED);
                                continue;
                        }

                        /* mob attacks member of pc's group */
                        for (vch = ch->in_room->people;
                             vch;
                             vch = vch->next_in_room)
                        {
                                if (vch->deleted || is_noncorporeal_player(vch))
                                        continue;

                                if (can_see(ch, vch)
                                &&  is_same_group(vch, victim)
                                &&  !undead_protection_blocks_aggression(
                                        ch, vch))
                                {
                                        number++;

                                        if (number_range(1, number) == 1)
                                                victim = vch;
                                }
                        }

                        /* Don't fall back to a protected original target. */
                        if (number == 0)
                                continue;

                        if ((rch->pIndexData != ch->pIndexData && number_bits(3) != 0) || (IS_GOOD(ch) && IS_GOOD(victim)) || victim->level - ch->level > 3 || victim->level - ch->level < -6)
                                continue;

                        if (ch->master && (ch->master == victim))
                                continue;

                        /* Don't attack someone in your own group */
                        if (ch->master && ch->master == victim->master)
                                continue;

                        /* Don't attack yourself! */
                        if (ch == victim)
                                continue;

                        if (!IS_AWAKE(ch) && number_bits(3))
                                continue;

                        if (!IS_NPC(victim) && IS_AFFECTED(victim, AFF_DETER))
                                continue;

                        if ((ch->mount && ch->mount == victim) || (ch->rider && ch->rider == victim) || is_group_members_mount(victim, ch))
                                continue;

                        if (!mob_interacts_players(ch))
                                continue;
                }

                tmp = number_percent();
                if (CAN_SPEAK(ch))
                {
                        if (tmp < 33)
                        {
                                act("{Y$c screams '$N must DIE!'{x", ch, NULL, victim, TO_NOTVICT | TO_HEARING);
                                act("{Y$c screams 'You must DIE!'{x", ch, NULL, victim, TO_VICT | TO_HEARING);
                        }
                        else if (tmp < 66)
                        {
                                act("{Y$c screeches 'I will taste $N's BLOOD!'{x", ch, NULL, victim, TO_NOTVICT);
                                act("{Y$c screeches 'I will taste your BLOOD!'{x", ch, NULL, victim, TO_VICT);
                        }
                        else
                        {
                                act("{Y$c yells '$C, prepare for DEATH!'{x", ch, NULL, victim, TO_NOTVICT | TO_HEARING);
                                act("{Y$c yells 'Prepare for DEATH!'{x", ch, NULL, victim, TO_VICT | TO_HEARING);
                        }
                }
                else
                {
                        if (tmp < 50)
                        {
                                act("{Y$c suddenly attacks $C!{x", ch, NULL, victim, TO_NOTVICT);
                                act("{Y$c suddenly attacks you!{x", ch, NULL, victim, TO_VICT);
                        }
                        else
                        {
                                act("{Y$c rears and strikes at $C!{x", ch, NULL, victim, TO_NOTVICT);
                                act("{Y$c rears and strikes at you!{x", ch, NULL, victim, TO_VICT);
                        }
                }

                multi_hit(ch, victim, TYPE_UNDEFINED);
        }

        sprintf(last_function, "leaving violence_update");
}

/*
 * Do one group of attacks.
 */
void multi_hit(CHAR_DATA *ch, CHAR_DATA *victim, int dt)
{
        int chance;

        if (is_noncorporeal_player(ch) || is_noncorporeal_player(victim))
                return;

        if (ordered_attack_is_safe(ch, victim))
                return;

        if (!IS_NPC(ch))
                ch->pcdata->rounds++;

        /* For ACT_NO_FIGHT mobs -- Owl 3/2/24 */

        if (IS_NPC(ch) && IS_SET(ch->act, ACT_NO_FIGHT))
        {
                return;
        }

        /*
         * These 2 functions are at the top, as I'm about to put a check for dazed things
         * If you are dazed you can't attack, BUT things you have in the room can still go off
         * DOTs and pulse objects - Brutus
         *
         */

        if (IS_AFFECTED(victim, AFF_DOT))
        {
                AFFECT_DATA *paf;
                for (paf = victim->affected; paf; paf = paf->next)
                {
                        if (paf->deleted)
                                continue;

                        if (paf->bitvector == AFF_DOT)
                        {
                                /* A bit brutal/good if it goes off every combat round 29/9/24 --Owl */

                                if (number_percent() < DOT_FREQ)
                                {
                                        damage(victim, victim, paf->modifier, paf->type, FALSE);
                                }
                        }
                }
        }

        /* Engineer pulse objects go off every combat round. */
        if (!IS_NPC(ch))
        {
                OBJ_DATA *pulse;

                for (pulse = ch->in_room->contents; pulse; pulse = pulse->next_content)
                {
                        if ((IS_OBJ_STAT(pulse, ITEM_RUNE))
                        &&  (pulse->item_type == ITEM_COMBAT_PULSE
                        ||   pulse->item_type == ITEM_DEFENSIVE_PULSE))
                        {
                                CHAR_DATA *pulse_victim;

                                pulse_victim = victim;

                                if (skill_table[pulse->value[3]].target == TAR_CHAR_DEFENSIVE)
                                        pulse_victim = ch;

                                if (pulse_victim)
                                {
                                        if (ch == pulse_victim)
                                        {
                                                act("$p pulses.", ch, pulse, pulse_victim, TO_CHAR);
                                                act("$p pulses.", ch, pulse, pulse_victim, TO_NOTVICT);
                                        }
                                        else
                                        {
                                                act("$p pulses and targets $N.", ch, pulse, pulse_victim, TO_CHAR);
                                                act("$p pulses and targets you!", ch, pulse, pulse_victim, TO_VICT);
                                                act("$p pulses and targets $N.", ch, pulse, pulse_victim, TO_NOTVICT);
                                        }
                                }
                                else
                                {
                                        act("You pulse with $p.", ch, pulse, NULL, TO_CHAR);
                                        act("$n pulse with $p.", ch, pulse, NULL, TO_ROOM);
                                }

                                obj_cast_spell(
                                        pulse->value[3],
                                        pulse->value[0],
                                        ch,
                                        pulse_victim,
                                        pulse);

                                if (--pulse->value[2] <= 0)
                                {
                                        act("$p explodes into fragments.", ch, pulse, NULL, TO_CHAR);
                                        act("$p explodes into fragments.", ch, pulse, NULL, TO_ROOM);
                                        extract_obj(pulse);
                                }
                        }
                }
        }

        /*
         * Everything below here is for players -- Brutus
         * If you're DAZED you can't attack.
         */
        if (IS_AFFECTED(ch, AFF_DAZED))
        {

                act("$n is DAZED, unable to attack or defend themselves.", ch, NULL, NULL, TO_ROOM);
                return;
        }

        /*
         * One attack (Even if PRONE, everything else is 50% less likely.)
         */
        one_hit(ch, victim, dt, FALSE);

        /*
         * Double backstab
         */
        if (dt == gsn_backstab)
        {
                if (IS_NPC(ch))
                {
                        /* Arena bots just a little too strong */
                        if (ch->pIndexData->vnum == BOT_VNUM)
                                return;
                        else
                                chance = ch->level;
                }
                else
                        chance = ch->pcdata->learned[gsn_double_backstab];

                /* If you're PRONE, you're 1/2 as likely to succeed in anything */
                if (IS_AFFECTED(ch, AFF_PRONE))
                        chance /= 2;

                if (number_percent() < chance)
                        one_hit(ch, victim, dt, FALSE);

                return;
        }

        /*
         * Restrict some attack types
         */
        if (ch->fighting != victim || dt == gsn_circle || dt == gsn_thrust || dt == gsn_constrict || dt == gsn_suck || dt == gsn_snap_shot)
                return;

        /*
         * Multiple attacks for Monks
         */
        if (!IS_NPC(ch) && ch->sub_class == SUB_CLASS_MONK)
        {
                int attacks;

                for (attacks = 2; attacks <= ch->level / 10; attacks++)
                {
                        chance = 3 * ch->level / attacks;

                        /* If you're PRONE, you're 1/2 as likely to succeed in anything */
                        if (IS_AFFECTED(ch, AFF_PRONE))
                                chance /= 2;

                        if (number_percent() < chance)
                        {
                                one_hit(ch, victim, dt, FALSE);

                                if (ch->fighting != victim)
                                        return;
                        }
                }

                if (is_affected(ch, gsn_bonus_attack)
                &&  !IS_AFFECTED(ch, AFF_PRONE))
                        one_hit(ch, victim, dt, FALSE);

                return;
        }

        /*
         * Haste spell & haste
         */
        if ((is_affected(ch, gsn_haste)) && !IS_AFFECTED(ch, AFF_PRONE))
                one_hit(ch, victim, dt, FALSE);

        /*
         * Quicken skill
         */
        if (is_affected(ch, gsn_quicken)
        &&  !IS_AFFECTED(ch, AFF_PRONE)
        &&  ch->move >= 2)
        {
                int quicken_cost;

                quicken_cost = UMAX(2, ch->move / 10);
                ch->move -= quicken_cost;

                one_hit(ch, victim, dt, FALSE);
        }

        /*
         * Bonus attack
         */
        if ((is_affected(ch, gsn_bonus_attack)) && !IS_AFFECTED(ch, AFF_PRONE))
                one_hit(ch, victim, dt, FALSE);

        /*
         * Swiftness check & calculations
         */
        if (!IS_NPC(ch) && ch->pcdata->learned[gsn_enhanced_swiftness])
        {
                if (number_percent() < (ch->swiftness + (ch->pcdata->learned[gsn_enhanced_swiftness] / 4) + dex_app[get_curr_dex(ch)].toswift))
                {
                        one_hit(ch, victim, dt, TRUE);
                        /*   log_string("This fired for PC w/ES!");
                          bug("Swiftness: %d", ( ch->swiftness + ( ch->pcdata->learned[gsn_enhanced_swiftness] / 4 ) )  + dex_app[ get_curr_dex( ch ) ].toswift ); */
                }
        }
        else if (!IS_NPC(ch) && (number_percent() < (ch->swiftness + dex_app[get_curr_dex(ch)].toswift)))
        {
                one_hit(ch, victim, dt, TRUE);
                /* log_string("This fired for PC w/out ES!!");
                bug("Swiftness: %d", ( ch->swiftness + dex_app[ get_curr_dex( ch ) ].toswift ) ); */
        }
        else if (IS_NPC(ch) && (number_percent() < ch->swiftness))
        {
                one_hit(ch, victim, dt, TRUE);
                /* log_string("This fired for NPC!");
                bug("Swiftness: %d", ch->swiftness ); */
        }

        /* for counterbalance - adds another attack.*/

        if (!IS_NPC(ch) && get_attack_weapon(ch, WEAR_WIELD) && ch->pcdata->learned[gsn_counterbalance] > 0 && !IS_AFFECTED(ch, AFF_PRONE))
        {
                OBJ_DATA *wield;
                AFFECT_DATA *paf;
                wield = get_attack_weapon(ch, WEAR_WIELD);
                for (paf = wield->affected; paf; paf = paf->next)
                {
                        if (paf->location == APPLY_BALANCE)
                        {
                                if (number_percent() < paf->modifier)
                                        one_hit(ch, victim, gsn_counterbalance, FALSE);
                        }
                }
        }

        /*
         * Multiple attacks for shifter forms
         */
        /*
         * Multiple attacks for shifter forms.
         * Prone characters have a 50% chance to lose each form bonus attack.
         */
        if (ch->form == FORM_TIGER || ch->form == FORM_BEAR || ch->form == FORM_HYDRA || ch->form == FORM_DRAGON || ch->form == FORM_GRIFFIN)
        {
                if (!IS_AFFECTED(ch, AFF_PRONE) || number_percent() < 50)
                        one_hit(ch, victim, dt, FALSE);
        }

        if (ch->form == FORM_HYDRA || ch->form == FORM_DRAGON || ch->form == FORM_GRIFFIN)
        {
                if (!IS_AFFECTED(ch, AFF_PRONE) || number_percent() < 50)
                        one_hit(ch, victim, dt, FALSE);
        }

        /*
         * 2nd attack
         */
        chance = IS_NPC(ch) ? ((ch->level / 2) + ch->level)
                            : ((45 + ch->pcdata->learned[gsn_second_attack] / 2) * CAN_DO(ch, gsn_second_attack));

        if (IS_AFFECTED(ch, AFF_SLOW))
        {
                chance /= 2;
        }

        if (number_percent() < chance)
        {
                one_hit(ch, victim, dt, FALSE);

                if (ch->fighting != victim)
                        return;
        }
        else if (!IS_NPC(ch))
                return;

        /*
         * 3rd attack
         */
        chance = IS_NPC(ch) ? ch->level
                            : ((35 + ch->pcdata->learned[gsn_third_attack] / 2) * CAN_DO(ch, gsn_third_attack));

        if (IS_AFFECTED(ch, AFF_SLOW))
        {
                chance /= 2;
        }

        /* If you're PRONE, don't get this attack */
        if ((number_percent() < chance) && (!IS_AFFECTED(ch, AFF_PRONE)))
        {
                one_hit(ch, victim, dt, FALSE);

                if (ch->fighting != victim)
                        return;
        }
        else if (!IS_NPC(ch))
                return;

        /*
         * 4th attack
         */
        chance = IS_NPC(ch) ? ch->level
                            : ((25 + ch->pcdata->learned[gsn_fourth_attack] / 2) * CAN_DO(ch, gsn_fourth_attack));

        if (IS_AFFECTED(ch, AFF_SLOW))
        {
                chance /= 2;
        }

        /* If you're PRONE, don't get this attack */
        if ((number_percent() < chance) && (!IS_AFFECTED(ch, AFF_PRONE)))
        {
                one_hit(ch, victim, dt, FALSE);

                if (ch->fighting != victim)
                        return;
        }

        if (!IS_NPC(ch))
                return;

        /*
         * 5th attack for mobiles
         */
        if ((ch->level < 20) || (IS_AFFECTED(ch, AFF_PRONE)))
                return;

        chance = ch->level;

        if (IS_AFFECTED(ch, AFF_SLOW))
        {
                chance /= 2;
        }

        if (number_percent() < chance)
                one_hit(ch, victim, dt, FALSE);

        return;
}

/*
 * A blessed weapon gains a modest anti-undead bonus.
 *
 * Blessing is not magical status and does not add RES_HOLY.
 * A cursed object receives no holy bonus even if ITEM_BLESS is also set.
 */
static bool blessed_weapon_vs_undead(
    OBJ_DATA *weapon, CHAR_DATA *victim)
{
        return is_blessed_weapon(weapon) && victim && !victim->deleted
            && !IS_OBJ_STAT(weapon, ITEM_BODY_PART | ITEM_CURSED)
            && IS_UNDEAD(victim);
}

/*
 * Apply the weapon's anti-undead damage bonus once, before the target's
 * resistance/phase result. Saturate rather than overflowing an int.
 */
static int blessed_weapon_damage_bonus(
    int dam, OBJ_DATA *weapon, CHAR_DATA *victim)
{
        int bonus;

        if (dam <= 0 || !blessed_weapon_vs_undead(weapon, victim))
                return dam;

        bonus = UMAX(1, dam / 10);

        if (dam > INT_MAX - bonus)
                return INT_MAX;

        return dam + bonus;
}

/*
 * Material categories belonging to an explicitly selected contact object.
 */
static unsigned long int object_material_types(OBJ_DATA *source)
{
        unsigned long int types = 0;

        if (!source || source->deleted)
                return 0;

        if (source->item_type != ITEM_WEAPON
        &&  !IS_SET(source->wear_flags, ITEM_WEAR_SHIELD))
                return 0;

        if (IS_OBJ_STAT(source, ITEM_COLD_IRON))
                types |= RES_COLD_IRON;

        if (IS_OBJ_STAT(source, ITEM_SILVER))
                types |= RES_SILVER;

        return types;
}

/*
 * Return the resistance categories for an ordinary TYPE_HIT-based attack.
 *
 * Wielded weapons supply their value[3] attack type. An NPC with an empty
 * attacking weapon slot may instead supply a selected natural attack type.
 * Other generic unarmed attacks use type zero ("hit").
 *
 * The weapon's magic flag and its own applies determine its source category.
 */
static unsigned long int ordinary_attack_resistance_types(int dt,
                                                          OBJ_DATA *weapon)
{
        unsigned long int res_types;
        int attack_type;

        if (dt < TYPE_HIT)
                return 0;

        attack_type = dt - TYPE_HIT;

        switch (attack_type)
        {
        case 0:  /* hit */
        case 7:  /* pound */
        case 8:  /* crush */
        case 9:  /* grep */
        case 17: /* scoop */
        case 18: /* mash */
                res_types = RES_BLUNT;
                break;

        case 1:  /* slice */
        case 3:  /* slash */
        case 4:  /* whip */
        case 5:  /* claw */
        case 13: /* chop */
        case 14: /* rake */
        case 15: /* swipe */
        case 19: /* hack */
                res_types = RES_SLASH;
                break;

        case 2:  /* stab */
        case 10: /* bite */
        case 11: /* pierce */
        case 16: /* sting */
                res_types = RES_PIERCE;
                break;

        case 6:  /* blast */
                res_types = RES_ENERGY;
                break;

        case 12: /* suction */
                res_types = RES_DRAIN;
                break;

        default:
                /*
                 * Preserve source resistance even if an unfamiliar attack
                 * type is encountered.
                 */
                res_types = 0;
                break;
        }

        if (object_is_magical(weapon))
                res_types |= RES_MAGIC;
        else
                res_types |= RES_NONMAGIC;

        /*
         * Use only the actual weapon responsible for this strike.
         */
        if (weapon
        &&  !weapon->deleted
        &&  weapon->item_type == ITEM_WEAPON)
        {
                res_types |= object_material_types(weapon);
        }

        return res_types;
}

/* Keep weapon and skill categories separate from native unarmed damage. */
static unsigned long int one_hit_resistance_types(CHAR_DATA *ch, int dt,
                                                  OBJ_DATA *weapon)
{
        unsigned long int types = ordinary_attack_resistance_types(dt, weapon);
        unsigned long int native = !weapon && dt >= TYPE_HIT
            ? creature_natural_damage_type(ch) : 0;

        if (native)
        {
                types &= ~(RES_FIRE | RES_COLD | RES_ELECTRICITY | RES_ENERGY
                    | RES_BLUNT | RES_PIERCE | RES_SLASH | RES_ACID | RES_POISON
                    | RES_DRAIN | RES_PSYCHIC | RES_HOLY | RES_DARK | RES_SONIC
                    | RES_WATER);
                types |= native;
        }
        /* Only an opted-in NPC's ordinary unarmed contact becomes magical. */
        if (ch && IS_NPC(ch) && !weapon && dt >= TYPE_HIT
        &&  creature_trait_value(ch, CREATURE_TRAIT_MAGICAL_NATURAL_ATTACKS) > 0)
        {
                types &= ~RES_NONMAGIC;
                types |= RES_MAGIC;
        }
        return types;
}

/*
 * Resistance categories for a named attack delivered by a specific object.
 *
 * Keep the skill's explicit damage kind. If it has no damage kind, derive
 * one from the weapon, or use blunt for a shield.
 *
 * A NULL source preserves the skill's existing categories.
 */
unsigned long int object_attack_resistance_types(int dt, OBJ_DATA *source)
{
        unsigned long int types;
        unsigned long int damage_types;

        if (dt >= TYPE_HIT)
                return ordinary_attack_resistance_types(dt, source);

        types = (dt >= 0 && dt < MAX_SKILL)
              ? skill_table[dt].res_type : 0;

        if (!source || source->deleted)
                return types;

        if (source->item_type != ITEM_WEAPON
        &&  !IS_SET(source->wear_flags, ITEM_WEAR_SHIELD))
                return types;

        damage_types = RES_BLUNT | RES_PIERCE | RES_SLASH
                     | RES_ENERGY | RES_DRAIN;

        /* Keep a skill's explicit damage kind; otherwise use its source. */
        if ((types & damage_types) == 0)
        {
                if (source->item_type == ITEM_WEAPON)
                        types |= ordinary_attack_resistance_types(
                            TYPE_HIT + source->value[3], source) & damage_types;
                else
                        types |= RES_BLUNT;
        }

        /* Exactly one source category; materials come from this object. */
        types &= ~(RES_MAGIC | RES_NONMAGIC | RES_COLD_IRON | RES_SILVER);
        types |= object_is_magical(source) ? RES_MAGIC : RES_NONMAGIC;
        types |= object_material_types(source);

        return types;
}

/* The object delivering this contact decides whether the hide blocks it. */
static bool mundane_weapon_blocked(CHAR_DATA *victim, const OBJ_DATA *weapon)
{
        return victim && weapon && !weapon->deleted
            && (weapon->item_type == ITEM_WEAPON
                || IS_SET(weapon->wear_flags, ITEM_WEAR_SHIELD))
            && !IS_OBJ_STAT(weapon, ITEM_BODY_PART)
            && creature_trait_value(victim,
                CREATURE_TRAIT_MUNDANE_WEAPON_IMMUNITY) > 0
            && !is_blessed_weapon(weapon) && !object_is_magical(weapon);
}

/*
 * Check an actual object's contact before applying non-damage side effects.
 */
bool object_attack_is_immune(CHAR_DATA *ch, CHAR_DATA *victim,
                            int dt, OBJ_DATA *source)
{
        if (!ch || !victim || ch->deleted || victim->deleted
        ||  ch->position == POS_DEAD || victim->position == POS_DEAD)
                return TRUE;

        if (source && source->deleted)
                return TRUE;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_INVULNERABLE))
                return TRUE;

        if (mundane_weapon_blocked(victim, source))
                return TRUE;

        return get_object_contact_resistance_result(
            ch, victim, object_attack_resistance_types(dt, source), source)
            == RES_RESULT_IMMUNE;
}

static bool serrated_weapon_contact(const OBJ_DATA *weapon)
{
        return weapon && !weapon->deleted && weapon->item_type == ITEM_WEAPON
            && !IS_OBJ_STAT(weapon, ITEM_BODY_PART)
            && IS_SET(weapon->ego_flags, EGO_ITEM_SERRATED);
}

/*
 * Preserve the named attack and use the normal damage/death machinery.
 * Object contact is not a ghoul/ghast natural-contact attack.
 */
void damage_from_object(CHAR_DATA *ch, CHAR_DATA *victim,
                        int dam, int dt, bool poison, OBJ_DATA *source)
{
        damage_from_object_internal(ch, victim, dam, dt, poison, source, NULL, NULL);
}

static void damage_from_object_internal(CHAR_DATA *ch, CHAR_DATA *victim,
                                       int dam, int dt, bool poison,
                                       OBJ_DATA *source,
                                       const FIREBRAND_COMPONENT *firebrand, BLOOD_CONTACT *blood)
{
        int contact_damage = 0;
        if (source && !bodypart_weapon_usable(ch, source))
                return;
        if (!ch || !victim || ch->deleted || victim->deleted
        ||  !ch->in_room || ch->in_room != victim->in_room
        ||  ch->position == POS_DEAD || victim->position == POS_DEAD
        ||  (source && source->deleted))
                return;

        dam = blessed_weapon_damage_bonus(
            dam, source, victim);

        damage_internal(
            ch, victim, dam, dt, poison,
            object_attack_resistance_types(dt, source), FALSE, TRUE, FALSE,
            0, 0, 0, firebrand, &contact_damage, blood, source);
        if (contact_damage > 0)
                creature_rust_contact(ch, victim, source);
}

/*
 * Adjust one existing strict-less-than success threshold.
 *
 * Convert to winning percentile outcomes, apply one resolved response,
 * then convert back. Callers choose the relevant resistance categories.
 */
static int resistance_result_threshold(RESISTANCE_RESULT result,
                                       int threshold, int ceiling)
{
        int chance;

        chance = URANGE(0, threshold - 1, 100);

        switch (result)
        {
        case RES_RESULT_IMMUNE:
                return 0;

        case RES_RESULT_RESISTANT:
                chance /= 2;
                break;

        case RES_RESULT_VULNERABLE:
                chance += chance / 2;
                break;

        case RES_RESULT_NORMAL:
        default:
                break;
        }

        return UMIN(ceiling, chance + 1);
}

/*
 * Retain material-only chance scaling for the finishing/status callers.
 * The full contact check first rejects unreachable or immune contact.
 */
static int object_effect_threshold(CHAR_DATA *ch, CHAR_DATA *victim,
                                   int dt, OBJ_DATA *source,
                                   int threshold, int ceiling)
{
        if (object_attack_is_immune(ch, victim, dt, source))
                return 0;

        return resistance_result_threshold(
            get_resistance_result(victim, object_material_types(source)),
            threshold,
            ceiling);
}

/*
 *  Attack with primary and/or secondary weapon.
 */
bool one_hit(CHAR_DATA *ch, CHAR_DATA *victim, int dt, bool haste)
{
        return one_hit_internal(ch, victim, dt, haste, FALSE, -1, NULL);
}

/* Explicit bite callers opt in; legacy bloodsuckers keep their own effect. */
bool aggravated_bite_hit(CHAR_DATA *ch, CHAR_DATA *victim, int dt, bool haste)
{
        return one_hit_internal(ch, victim, dt, haste, TRUE, -1, NULL);
}

/* Ordinary feeds keep their old path; hot blood is settled with the hit. */
bool feeding_bite_hit(CHAR_DATA *ch, CHAR_DATA *victim, int dt, bool haste,
                      int amount, int *gained)
{
        if (gained)
                *gained = -1;
        return one_hit_internal(ch, victim, dt, haste, TRUE, amount, gained);
}

static bool one_hit_internal(CHAR_DATA *ch, CHAR_DATA *victim, int dt,
                             bool haste, bool aggravated_bite,
                             int feed_amount, int *feed_gained)
{
        OBJ_DATA *wield;
        char buf[MAX_STRING_LENGTH];
        int victim_ac;
        int thac0;
        int thac0_00;
        int thac0_47;
        int dam;
        int diceroll;
        int chance;
        int weapon_pos;
        int count;
        bool poison;
        bool hit = FALSE;
        bool melee_attack = dt != gsn_shoot && dt != gsn_snap_shot;
        int contact_damage;
        FIREBRAND_COMPONENT firebrand;
        BLOOD_CONTACT blood;

        update_creature_sunlight(ch);
        if (creature_sunlight_powerless(ch))
                return FALSE;

        if (is_noncorporeal_player(ch) || is_noncorporeal_player(victim))
                return FALSE;

        if (ordered_attack_is_safe(ch, victim))
                return FALSE;

        memset(&blood, 0, sizeof(blood));
        blood.feeding = feed_amount >= 0;
        blood.amount = feed_amount;
        blood.gained = feed_gained;
        blood.melee = dt != gsn_shoot && dt != gsn_snap_shot
            && (dt != gsn_suck || blood.feeding);

        for (weapon_pos = WEAR_WIELD, count = 0;
             count < 2;
             weapon_pos = WEAR_DUAL, count++)
        {

                if (is_noncorporeal_player(ch) || is_noncorporeal_player(victim))
                        break;

                /* For ACT_NO_FIGHT mobs -- Owl 3/2/24 */

                if (IS_NPC(ch) && (IS_SET(ch->act, ACT_NO_FIGHT)))
                {
                        break;
                }
                /*
                 * Can't beat a dead char!
                 * Guard against weird room-leavings.
                 */
                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                        break;

                if (ch->position == POS_DEAD)
                        break;

                if (haste && !ch->gag && !IS_AFFECTED(ch, AFF_ARM_TRAUMA))
                        send_to_char("<15>*SWIFT ATTACK*<0> ", ch);
                /*
                 * Check for secondary attack
                 */
                if (weapon_pos == WEAR_DUAL)
                {
                        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
                        {
                                if (!ch->gag)
                                {
                                        send_to_char("<6>Arm trauma prevents you from dual-wielding.<0>\n\r", ch);
                                }
                                break;
                        }
                        /* Not these dam types */
                        if (dt == gsn_circle || dt == gsn_second_circle || dt == gsn_suck || dt == gsn_lunge || dt == gsn_backstab || dt == gsn_thrust || dt == gsn_shoot || dt == gsn_dive || dt == gsn_joust || dt == gsn_riposte || dt == gsn_snap_shot)
                                break;

                        /* Do we get another attack? */
                        if (!get_attack_weapon(ch, WEAR_DUAL))
                        {
                                if (IS_NPC(ch))
                                        break;

                                if (!CAN_DO(ch, gsn_dual) && !CAN_DO(ch, gsn_pugalism))
                                        break;

                                if (get_eq_char(ch, WEAR_SHIELD))
                                        break;
                        }

                        /* Hack for shifters */
                        if (ch->form && ch->form != FORM_TIGER && ch->form != FORM_WOLF && ch->form != FORM_DIREWOLF)
                                break;

                        /*
                         * Dual % should matter, so should dex - Shade Oct 02
                         */

                        chance = 90;

                        if (!IS_NPC(ch))
                        {
                                if (CAN_DO(ch, gsn_dual))
                                        chance *= ch->pcdata->learned[gsn_dual];
                                else if (CAN_DO(ch, gsn_pugalism))
                                        chance *= ch->pcdata->learned[gsn_pugalism];
                                else
                                        chance *= 100; /* shifters */
                        }

                        if (!IS_NPC(ch))
                        {
                                /* NPCs don't have dex and don't have %s boosted above -- Owl 23/8/22 */
                                chance /= 100;
                                chance += (get_curr_dex(ch) - 25);
                        }

                        if (chance < number_percent())
                        {
                                break;
                        }
                }

                /*
                 * Figure out the ordinary attack type.
                 *
                 * A weapon retains its own type. With an empty attacking
                 * weapon slot, an NPC may use one eligible natural part.
                 * Explicit primary skill/attack identifiers are unchanged.
                 */
                poison = FALSE;
                wield = get_attack_weapon(ch, weapon_pos);

                if (!wield && get_eq_char(ch, weapon_pos))
                {
                        /* An injured body weapon cannot power an explicit skill. */
                        if (!IS_NPC(ch)
                        || (dt != TYPE_UNDEFINED && dt < TYPE_HIT))
                                continue;
                        /* Ordinary NPC attacks can use another natural part. */
                        dt = TYPE_UNDEFINED;
                }

                if (dt == TYPE_UNDEFINED || weapon_pos == WEAR_DUAL)
                {
                        dt = TYPE_HIT;

                        if (wield && wield->item_type == ITEM_WEAPON)
                                dt += wield->value[3];
                        else if (!wield && IS_NPC(ch))
                                dt = mob_natural_attack_type(ch);

                        if (wield && IS_SET(wield->extra_flags, ITEM_POISONED)
                        &&  can_be_poisoned(victim))
                                poison = TRUE;
                }

                /*
                 * Calculate to-hit-armor-class-0 versus armor.
                 */
                if (IS_NPC(ch))
                {
                        thac0_00 = 20;
                        thac0_47 = -10;
                }
                else
                {
                        thac0_00 = class_table[ch->class].thac0_00;
                        thac0_47 = class_table[ch->class].thac0_47;
                }

                thac0 =
                    interpolate(ch->level, thac0_00, thac0_47)
                    - GET_HITROLL(ch);

                /*
                 * Lower THAC0 is better. Blessing supplies a modest
                 * +2 effective hitroll against an undead target.
                 */
                if (blessed_weapon_vs_undead(wield, victim))
                        thac0 -= 2;

                if (melee_attack)
                        thac0 -= creature_melee_hit_bonus(ch, victim);

                thac0 -= creature_bow_hit_bonus(ch, wield, dt);

                /* Sunlight also makes ranged attacks harder to aim. */
                thac0 += creature_sunlight_hit_penalty(ch);

                victim_ac = UMAX(-15, GET_AC(victim) / 10);

                if (GET_AC(victim) < -150)
                        victim_ac += ((GET_AC(victim) + 150) / 30);

                if (!can_see(ch, victim))
                        victim_ac -= can_hear(ch) ? 4 : 5;

                /*
                 * These bonuses belong to this opponent, not to the
                 * character's general hitroll or armour.
                 */
                if (alignment_protection_applies(ch, victim))
                        thac0 -= ALIGNMENT_PROTECTION_HIT_BONUS;

                if (alignment_protection_applies(victim, ch))
                        victim_ac -= ALIGNMENT_PROTECTION_DEFENCE_BONUS;

                /*
                 * The moment of excitement!
                 */
                while ((diceroll = number_bits(5)) >= 20)
                        ;

                if (diceroll == 0 || (diceroll != 19 && diceroll < thac0 - victim_ac && victim->position > POS_SLEEPING))
                {
                        /*
                         * Preserve phase context for ordinary misses.
                         * Otherwise the old zero-damage mob disarm/trip
                         * branch could run through unreachable contact.
                         */
                        if (dt >= TYPE_HIT
                        && ((IS_NPC(ch)
                             && ch->ghost_phase != GHOST_PHASE_NONE)
                         || (IS_NPC(victim)
                             && victim->ghost_phase != GHOST_PHASE_NONE)
                         || mundane_weapon_blocked(victim, wield)))
                        {
                                damage_internal(
                                    ch, victim, 0, dt, poison,
                                    one_hit_resistance_types(ch, dt, wield),
                                    FALSE, TRUE, FALSE, 0, 0, 0, NULL, NULL, NULL, wield);
                        }
                        else
                        {
                                damage(ch, victim, 0, dt, poison);
                        }

                        tail_chain();

                        if (!IS_NPC(ch) && CAN_DO(ch, gsn_second_attack))
                        {
                                chance = 100 - ch->pcdata->learned[gsn_second_attack];
                                if ((ch->pcdata->learned[gsn_second_attack] < 99) && (number_percent() < chance) && (number_percent() < 2))
                                {
                                        ch->pcdata->learned[gsn_second_attack] += 1;
                                        send_to_char("You sense your skill in second attack increasing...\n\r", ch);
                                }
                        }
                        continue;
                }

                /*
                 * Hit.
                 * Calc damage.
                 */
                hit = TRUE;
                firebrand.bonus = 0;
                firebrand.total = 0;

                if (IS_NPC(ch))
                {
                        dam = number_range(ch->level / 2, ch->level * 3 / 2);

                        if (ch->level < 30)
                                dam += ch->level / 4;

                        else if (ch->level < 65)
                                dam += ch->level / 2;

                        else
                                dam += ch->level * 3 / 4;

                        if (wield)
                                dam += dam / 2;
                }
                else
                {
                        if (wield)
                                dam = number_range(wield->value[1], wield->value[2]);
                        else
                        {
                                dam = number_range(1, 4);

                                /* Give low level Brawlers a boost, won't make any difference at high levels */
                                if (ch->class == CLASS_BRAWLER)
                                        dam += number_range(4, 8);
                        }

                        if (wield && dam > MAX_DAMAGE)
                        {
                                sprintf(buf, "One_hit dam range > %d from %d to %d",
                                        MAX_DAMAGE,
                                        wield->value[1],
                                        wield->value[2]);
                                bug(buf, 0);
                        }
                }

                /*
                 * Bonuses.
                 */
                dam += GET_DAMROLL(ch);
                dam += creature_armed_melee_damage_bonus(ch, wield, dt);

                if (melee_attack && IS_NPC(ch))
                        dam = mob_spell_scale_physical(
                            dam, mob_spell_stat_loss(ch, APPLY_STR));

                if (wield && IS_SET(wield->extra_flags, ITEM_POISONED)
                &&  can_be_poisoned(victim)
                &&  (IS_NPC(victim)
                ||   (number_percent() > victim->pcdata->learned[gsn_resist_toxin]
                &&    !is_affected(victim, gsn_bonus_exotic))))
                {
                        dam += dam / 4;
                }

                if (wield && IS_SET(wield->ego_flags, EGO_ITEM_FIREBRAND))
                {
                        chance = 21;
                        if (chance > number_percent())
                        {
                                firebrand.bonus = UMAX(0, dam / 3);
                                dam += dam / 3;
                                firebrand.total = dam;
                        }
                }

                /* adds to the meter for smithys */
                if (!IS_NPC(ch) && wield && (IS_SET(wield->ego_flags, EGO_ITEM_EMPOWERED)) && (ch->pcdata->meter < 100))
                {
                        if ((number_percent() < ch->pcdata->learned[gsn_empower]) && (victim->level + 5 >= ch->level))
                        {
                                ch->pcdata->meter += (number_percent() / 15);
                                if (ch->pcdata->meter >= 100)
                                        send_to_char("<556><352><196>You are fully E M P O W E R E D.<0>\n\r", ch);
                        }
                }

                if (!IS_NPC(ch) && wield && (IS_SET(wield->ego_flags, EGO_ITEM_ENGRAVED)) && (ch->pcdata->dam_meter < ch->damage_enhancement) && (victim->level + 5 >= ch->level))
                {
                        ch->pcdata->dam_meter += (number_percent() / 35);
                        if (ch->pcdata->dam_meter >= ch->damage_enhancement)
                                send_to_char("<556><352><196>Your E N G R A V I N G S are maxed.<0>\n\r", ch);
                }

                if (!IS_NPC(ch) && ch->pcdata->learned[gsn_enhanced_damage] > 0 && ch->form != FORM_BEAR && ch->form != FORM_DRAGON)
                        dam += dam * ch->pcdata->learned[gsn_enhanced_damage] / 200;

                /* adds the damage_enhancement for smithys */
                if (!IS_NPC(ch) && ch->pcdata->learned[gsn_engrave] > 0)
                        dam += dam * ch->damage_enhancement / 100;

                if (!IS_NPC(ch) && ch->pcdata->learned[gsn_enhanced_hit] > 0)
                        dam += dam * ch->pcdata->learned[gsn_enhanced_hit] / 400;

                if (!IS_AWAKE(victim))
                        dam *= 2;
                else if (IS_RESTING(victim))
                        dam += dam / 4;

                if (IS_AFFECTED(victim, AFF_PRONE))
                        dam += dam / 4;

                if (IS_AFFECTED(victim, AFF_DAZED))
                        dam += dam / 2;

                if (ch->form)
                {
                        if (ch->form == FORM_DRAGON)
                                dam *= 2;

                        else if ((ch->form == FORM_WOLF || ch->form == FORM_DIREWOLF) && IS_FULL_MOON)
                                dam += dam / 4;

                        else if (ch->form == FORM_BEAR)
                                dam += dam / 2;
                }

                /*
                 * Damage bonuses for certain damage types
                 */
                if (dt != TYPE_UNDEFINED && dt < TYPE_HIT)
                {
                        if (dt == gsn_backstab)
                                dam *= 3 + (ch->level / 15);

                        else if (dt == gsn_joust || dt == gsn_dive)
                                dam *= 2 + (ch->level / 20);

                        else if (dt == gsn_lunge)
                        {
                                dam += dam / 2;

                                /*
                                 * Shade 10.5.22 - make high / low blood have an impact
                                 */

                                if (ch->rage > (ch->max_rage * 3 / 4))
                                        dam += dam / 10;
                                else if (ch->rage < ch->max_rage / 4)
                                        dam -= dam / 10;
                        }

                        else if (dt == gsn_shoot)
                        {
                                dam *= 2;
                                if (IS_NPC(ch))
                                {
                                        dam += dam * ch->level / 300;
                                }
                                else
                                {
                                        dam += dam * ch->pcdata->learned[gsn_accuracy] / 300;
                                }
                        }

                        else if (dt == gsn_circle || dt == gsn_constrict || dt == gsn_thrust)
                                dam += dam / 2;

                        else if (dt == gsn_snap_shot)
                        {
                                dam += dam / 4;
                                dam += dam * ch->pcdata->learned[gsn_accuracy] / 300;
                        }

                        else if (dt == gsn_suck)
                        {
                                dam += dam / 2;

                                /*
                                 * Shade 10.5.22 - make high / low blood have an impact
                                 */

                                if (ch->rage > (ch->max_rage * 3 / 4))
                                        dam += dam / 10;
                                else if (ch->rage < ch->max_rage / 4)
                                        dam -= dam / 10;
                        }

                        else if (dt == gsn_second_circle)
                                dam *= 2;

                        else if (dt == gsn_grapple || dt == gsn_smash)
                                dam += dam / 4;

                        else if (dt == gsn_riposte)
                                dam -= dam / 2;
                }

                if (dam <= 0)
                        dam = 1;

                /*
                 * Apply the live NPC attack adjustment once, after the
                 * existing attacker/skill calculation and before target
                 * resistance and defense handling. PCs are unchanged.
                 */
                dam = apply_mob_damage_modifier(ch, dam);

                /*
                 * Ordinary attacks retain their existing natural-contact
                 * handling. Selected named attacks carry their actual
                 * weapon or shield source into the same damage pipeline.
                 */
                if (!blood.feeding)
                        blood.processed = FALSE;
                if (dt >= TYPE_HIT)
                {
                        dam = blessed_weapon_damage_bonus(
                            dam, wield, victim);

                        damage_internal(
                            ch,
                            victim,
                            dam,
                            dt,
                            poison,
                            one_hit_resistance_types(ch, dt, wield),
                            !wield && IS_NPC(ch),
                            TRUE, FALSE, 0, 0, 0, &firebrand, &contact_damage, &blood,
                            wield);

                        if (wield && contact_damage > 0)
                                creature_rust_contact(ch, victim, wield);
                        /* Finish the original hit before its touch can cause another death. */
                        if (!wield && IS_NPC(ch))
                                lich_chill_touch_after_hit(
                                    ch, victim, dt, contact_damage);
                }
                else if (dt == gsn_smash)
                {
                        damage_from_object_internal(
                            ch, victim, dam, dt, poison,
                            get_eq_char(ch, WEAR_SHIELD), &firebrand, &blood);
                }
                else if (dt == gsn_backstab
                     ||  dt == gsn_circle
                     ||  dt == gsn_second_circle
                     ||  dt == gsn_thrust
                     ||  dt == gsn_joust
                     ||  dt == gsn_riposte
                     ||  dt == gsn_counterbalance
                     ||  dt == gsn_whirlwind)
                {
                        OBJ_DATA *source = wield;

                        /*
                         * Natural/body-part versions retain their existing
                         * skill categories, without borrowing item material.
                         */
                        if (source
                        &&  (source->deleted
                          || source->item_type != ITEM_WEAPON
                          || IS_OBJ_STAT(source, ITEM_BODY_PART)))
                                source = NULL;

                        if (dt == gsn_backstab && ch->form == FORM_SCORPION)
                                source = NULL;

                        damage_from_object_internal(
                            ch, victim, dam, dt, poison, source, &firebrand, &blood);
                }
                else if (aggravated_bite)
                {
                        damage_with_aggravated_component_internal(
                            ch, victim, dam, dt, poison, 20, 10, 0, &firebrand, &blood);
                }
                else
                {
                        damage_with_firebrand_component(
                            ch, victim, dam, dt, poison, &firebrand, &blood);
                }

                tail_chain();
        }

        return hit;
}

/*
 * 22.3.22 - Shade group support bonus
 */

void check_group_bonus(CHAR_DATA *ch, CHAR_DATA *victim)
{
        CHAR_DATA *vch;
        CHAR_DATA *vch_next;

        /* Credit hostile support only after an effect on an enemy. */
        if (!ch || !victim
        ||  ch->deleted || victim->deleted
        ||  IS_NPC(ch) || !ch->pcdata || !ch->in_room
        ||  ch == victim
        ||  ch->position == POS_DEAD || victim->position == POS_DEAD
        ||  is_noncorporeal_player(ch) || is_noncorporeal_player(victim)
        ||  is_same_group(ch, victim))
                return;

        for (vch = ch->in_room->people; vch; vch = vch_next)
        {
                vch_next = vch->next_in_room;

                if (ch == vch)
                        continue;

                if (vch->deleted || is_noncorporeal_player(vch))
                        continue;

                if (IS_NPC(vch))
                        continue;

                if (is_same_group(vch, ch) && !IS_NPC(ch))
                {
                        ch->pcdata->group_support_bonus += 1;
                        break;
                }
        }
}

/*
 * Inflict damage from a hit.
 */
/* Deliver the complete bounty before clearing its wanted entry. */
static bool pay_bounty(CHAR_DATA *ch, int bounty)
{
        if (!ch || !ch->pcdata || bounty <= 0)
                return FALSE;

        if ((int64_t)ch->pcdata->bank + bounty <= INT_MAX)
        {
                ch->pcdata->bank += bounty;
                send_to_char("The bounty is placed in your bank account.\n\r", ch);
                return TRUE;
        }

        if (!reward_coins(ch, bounty / COIN_PLAT,
                          (bounty % COIN_PLAT) / COIN_GOLD,
                          (bounty % COIN_GOLD) / COIN_SILVER,
                          bounty % COIN_SILVER))
                return FALSE;
        send_to_char("Your bank cannot hold the bounty, so you are paid in coins.\n\r", ch);
        return TRUE;
}

void death_penalty(CHAR_DATA *ch, CHAR_DATA *victim)
{
        char buf[MAX_STRING_LENGTH];
        int loss;

        if (!IS_NPC(victim))
        {
                if (victim->level < LEVEL_HERO
                &&  !IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER))
                {
                        if (!IS_NPC(ch))
                                loss = (level_table[victim->level - 1].exp_total - victim->exp) / 4;
                        else
                                loss = (level_table[victim->level - 1].exp_total - victim->exp) / 2;

                        /*
                         *  Can only the amount of exp you need to level; Gez & Shade 2000
                         */
                        if (victim->pcdata->level_xp_loss < (level_table[victim->level].exp_total - level_table[victim->level - 1].exp_total))
                        {
                                loss = UMAX(loss, victim->pcdata->level_xp_loss
                                    - (level_table[victim->level].exp_total
                                       - level_table[victim->level - 1].exp_total));
                                gain_exp(victim, loss);
                                victim->pcdata->level_xp_loss -= loss;
                        }
                }

                if (victim->pcdata->fame > 1 && !IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER))
                {
                        victim->pcdata->fame /= 2;
                        check_fame_table(victim);
                }

                /*
                 * Shade Apr 2022
                 */

                if (IS_NPC(ch) && (!IS_SET(ch->act, ACT_WIZINVIS_MOB)))
                {
                        check_infamy_table(ch);
                }

                if (ch != victim)
                {
                        if (victim->pcdata->bounty && ch->clan && victim->clan && victim->clan != ch->clan
                        &&  pay_bounty(ch, victim->pcdata->bounty))
                        {
                                sprintf(buf, "{WYou receive {C%d{W platinum coins as reward for the death of %s!{x\n\r",
                                        victim->pcdata->bounty / 1000,
                                        victim->name);
                                send_to_char(buf, ch);

                                sprintf(buf, "%s collects %d platinum coins for the murder of %s.",
                                        ch->name,
                                        victim->pcdata->bounty / 1000,
                                        victim->name);
                                do_info(ch, buf);

                                victim->pcdata->bounty = 0;

                                if (IS_SET(victim->status, PLR_HUNTED))
                                {
                                        REMOVE_BIT(victim->status, PLR_HUNTED);
                                        send_to_char("You are no longer HUNTED.\n\r", victim);
                                }

                                remove_from_wanted_table(victim->name);
                        }
                }
        }
}

static bool sacred_attacker(CHAR_DATA *ch)
{
        if (IS_NPC(ch))
        {
                int kind = creature_trait_value(ch, CREATURE_TRAIT_SACRED);
                return kind == SACRED_ALWAYS || (kind == SACRED_IF_GOOD && IS_GOOD(ch));
        }

        return ch->class == CLASS_CLERIC
            && (ch->sub_class == SUB_CLASS_NONE || ch->sub_class == SUB_CLASS_TEMPLAR);
}

static int fireshield_damage(int shield, CHAR_DATA *attacker, int dam)
{
        int base = dam / 2;
        int percent = 100;

        if (shield == gsn_seraphic_mantle)
        {
                if (IS_EVIL(attacker))
                        percent += 25;
                else if (IS_GOOD(attacker))
                        percent -= 25;

                if (IS_UNDEAD(attacker))
                        percent += 10;
        }
        else if (shield == gsn_malefic_immolation)
        {
                if (IS_GOOD(attacker))
                        percent += 25;
                else if (IS_EVIL(attacker))
                        percent -= 25;

                if (sacred_attacker(attacker))
                        percent += 10;
        }

        return (int)((int64_t)base * percent / 100);
}

static void fireshield_message(CHAR_DATA *owner, CHAR_DATA *attacker, int shield, int dam)
{
        if (dam > 0 && shield == gsn_seraphic_mantle)
        {
                act("<203>Your seraphic mantle sears your assailant with divine fire!<0>",
                    owner, NULL, attacker, TO_CHAR);
                act("<203>$c's seraphic mantle sears you with divine fire!<0>",
                    owner, NULL, attacker, TO_VICT);
                act("<203>Sacred flames leap from $n's mantle and sear $N!<0>",
                    owner, NULL, attacker, TO_NOTVICT);
        }
        else if (dam > 0 && shield == gsn_malefic_immolation)
        {
                act("<88>Your malefic flames lash out at your assailant!<0>",
                    owner, NULL, attacker, TO_CHAR);
                act("<88>$c's malefic flames leap forth and sear your flesh!<0>",
                    owner, NULL, attacker, TO_VICT);
                act("<88>$c's malefic flames lash out, engulfing $N in a brief inferno!<0>",
                    owner, NULL, attacker, TO_NOTVICT);
        }
        else
        {
                /* A shield that did no damage still uses the usual miss message. */
                dam_message(owner, attacker, dam, shield, FALSE, FALSE, RES_RESULT_NORMAL);
        }
}

void damage(CHAR_DATA *ch, CHAR_DATA *victim, int dam, int dt, bool poison)
{
        damage_with_firebrand_component(ch, victim, dam, dt, poison, NULL, NULL);
}

static void damage_with_firebrand_component(CHAR_DATA *ch, CHAR_DATA *victim,
                                          int dam, int dt, bool poison,
                                          const FIREBRAND_COMPONENT *firebrand, BLOOD_CONTACT *blood)
{
        unsigned long int res_types;

        res_types = 0;

        /*
         * Skill-indexed damage obtains its resistance categories from the
         * skill table. Ordinary weapon attacks supply their categories
         * directly from one_hit(), where the responsible weapon is known.
         */
        if (dt >= 0
        &&  dt < MAX_SKILL)
        {
                res_types = skill_table[dt].res_type;
        }

        damage_internal(ch, victim, dam, dt, poison, res_types, FALSE, FALSE,
                        FALSE, 0, 0, 0, firebrand, NULL, blood, FALSE);
}

/* Classify part of this event's defended HP loss; never subtract HP twice. */
void damage_with_aggravated_component(CHAR_DATA *ch, CHAR_DATA *victim,
                                      int dam, int dt, bool poison,
                                      int chance, int percent, int cap)
{
        damage_with_aggravated_component_internal(
            ch, victim, dam, dt, poison, chance, percent, cap, NULL, NULL);
}

static void damage_with_aggravated_component_internal(
    CHAR_DATA *ch, CHAR_DATA *victim, int dam, int dt, bool poison,
    int chance, int percent, int cap, const FIREBRAND_COMPONENT *firebrand, BLOOD_CONTACT *blood)
{
        unsigned long int res_types = 0;

        if (!ch || !victim || ch->deleted || victim->deleted
        ||  !ch->in_room || ch->in_room != victim->in_room
        ||  ch->position == POS_DEAD || victim->position == POS_DEAD)
                return;

        if (dt >= 0 && dt < MAX_SKILL)
                res_types = skill_table[dt].res_type;

        damage_internal(ch, victim, dam, dt, poison, res_types, FALSE, FALSE,
                        FALSE, chance, percent, cap, firebrand, NULL, blood, FALSE);
}

/*
 * Public damage entry point for a caller that already knows its
 * resistance categories. Return how many HP the hit actually cost.
 *
 * This is not physical weapon contact, so ghost weapon-phase rules are
 * not inferred merely from RES_MAGIC/RES_HOLY/etc.
 */
int damage_with_resistance_types(
    CHAR_DATA *ch,
    CHAR_DATA *victim,
    int dam,
    int dt,
    bool poison,
    unsigned long int res_types)
{
        int dealt;

        damage_internal(
            ch,
            victim,
            dam,
            dt,
            poison,
            res_types & RES_VALID_MASK,
            FALSE,
            FALSE,
            FALSE,
            0, 0, 0, NULL, &dealt, NULL, NULL);
        return dealt;
}

/* Runtime-only, monotonically allocated identities survive no extraction. */
static uint64_t next_fall_credit_id = 1;

void clear_fall_source(CHAR_DATA *ch)
{
        ch->fall_source_id = 0;
        ch->fall_room_vnum = 0;
}

void invalidate_fall_source(CHAR_DATA *ch)
{
        CHAR_DATA *vch;
        uint64_t id = ch->fall_credit_id;

        clear_fall_source(ch);
        ch->fall_credit_id = 0;
        if (id)
                for (vch = char_list; vch; vch = vch->next)
                        if (vch->fall_source_id == id)
                                clear_fall_source(vch);
}

void remember_fall_source(CHAR_DATA *ch, CHAR_DATA *causer)
{
        clear_fall_source(ch);
        if (!causer || causer == ch || causer->deleted || !causer->in_room
        ||  causer->position == POS_DEAD)
                return;

        if (!causer->fall_credit_id)
        {
                if (!next_fall_credit_id)
                        return;
                causer->fall_credit_id = next_fall_credit_id++;
        }
        ch->fall_source_id = causer->fall_credit_id;
        ch->fall_room_vnum = ch->in_room ? ch->in_room->vnum : 0;
}

/* Credit a live cause without turning the impact into a weapon attack. */
bool forced_fall_damage(CHAR_DATA *ch, int dam)
{
        CHAR_DATA *causer = ch;
        CHAR_DATA *vch;
        int deaths;
        uint64_t source;

        if (!ch || ch->deleted || !ch->in_room || ch->position == POS_DEAD)
                return FALSE;

        source = ch->fall_source_id;
        clear_fall_source(ch);
        /* A phased player has no physical impact, including a credited fall. */
        if (is_noncorporeal_player(ch))
                return TRUE;

        if (source)
                for (vch = char_list; vch; vch = vch->next)
                        if (vch->fall_credit_id == source && vch != ch
                        &&  !vch->deleted && vch->in_room
                        &&  vch->position != POS_DEAD
                        &&  (IS_NPC(vch) || (vch->desc
                             && vch->desc->connected == CON_PLAYING)))
                        {
                                causer = vch;
                                break;
                        }

        deaths = IS_NPC(ch) ? 0 : ch->pcdata->killed;
        damage_internal(causer, ch, UMAX(0, dam), TYPE_UNDEFINED, FALSE, 0,
                        FALSE, FALSE, TRUE, 0, 0, 0, NULL, NULL, NULL, FALSE);
        return !ch->deleted && ch->in_room && ch->position != POS_DEAD
            && (IS_NPC(ch) || ch->pcdata->killed == deaths);
}

static bool dracolich_natural_attack(CHAR_DATA *ch, int dt)
{
        unsigned long int parts;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !mob_has_special(ch, spec_lookup("spec_dracolich")))
        {
                return FALSE;
        }

        parts = mob_usable_attack_parts(ch);

        return (dt == TYPE_HIT + 5  && (parts & PART_CLAWS))
            || (dt == TYPE_HIT + 10 && (parts & PART_FANGS))
            || (dt == TYPE_HIT + 7  && (parts & PART_TAILATTACK));
}

/* Resolve ownership before a simultaneous death can sever follower links. */
static void damage_death_gain(CHAR_DATA *opponent, CHAR_DATA *fighter,
                              bool forced_fall, bool survivors_only)
{
        CHAR_DATA *master = IS_NPC(opponent) ? opponent->master : NULL;

        if (master && !master->deleted
        &&  (!forced_fall || (master->in_room == fighter->in_room
            && master->position != POS_DEAD && master->desc
            && master->desc->connected == CON_PLAYING))
        &&  (pet_owner(opponent)
            || master->sub_class == SUB_CLASS_WITCH
            || master->sub_class == SUB_CLASS_INFERNALIST
            || master->sub_class == SUB_CLASS_NECROMANCER
            || master->sub_class == SUB_CLASS_KNIGHT
            || (master->class == CLASS_SHAPE_SHIFTER && !master->sub_class)
            || master->sub_class == SUB_CLASS_WEREWOLF))
                group_gain_internal(master, fighter, opponent, FALSE, survivors_only);
        else
                group_gain_internal(opponent, fighter, NULL,
                    forced_fall && opponent->in_room != fighter->in_room,
                    survivors_only);
}

/* These older retaliation paths subtract HP without entering damage(). */
static void notify_native_hp_loss(CHAR_DATA *victim, int hit_before, int dam,
                                  unsigned long int res_types)
{
        int actual_damage;

        actual_damage = (int)UMIN((long long)UMAX(0, dam),
            UMAX(0LL, (long long)hit_before - victim->hit));
        if (actual_damage > 0)
                notify_native_regeneration_damage(
                    victim, actual_damage, res_types);
}

/* Settle the splash inline so the existing loop can handle both deaths. */
static void burning_blood_contact(CHAR_DATA *attacker, CHAR_DATA *source,
                                  int actual_damage, unsigned long int types,
                                  BLOOD_CONTACT *contact)
{
        int sides, burn, before, gain;

        if (!contact || contact->processed || !contact->melee
        || actual_damage <= 0 || !attacker || !source || attacker == source
        || attacker->deleted || source->deleted || attacker->hit <= 0
        || !attacker->in_room || attacker->in_room != source->in_room
        || !has_blood(source)
        || (IS_NPC(attacker) && IS_SET(attacker->act, ACT_INVULNERABLE)))
                return;
        sides = creature_trait_value(source, CREATURE_TRAIT_BURNING_BLOOD_SIDES);
        if (sides <= 0)
                return;
        if (!contact->feeding && !(types & (RES_SLASH | RES_PIERCE)))
                return;
        contact->processed = TRUE;
        if (contact->feeding && contact->gained)
        {
                gain = gain_feeding_blood(attacker, source, contact->amount);
                *contact->gained = gain;
                if (gain <= 0)
                        return;
        }
        if (saves_resistance_effect(source, source->level, attacker, RES_FIRE))
                return;
        burn = number_range(1, UMIN(sides, 100));
        if (has_elemental_resistance(attacker, gsn_resist_heat))
                burn = burn * 4 / 5;
        creature_elemental_reaction(attacker, burn, RES_FIRE);
        burn = apply_resistance_to_damage(attacker, burn, RES_FIRE);
        if (IS_AFFECTED(attacker, AFF_GLOBE))
        {
                if (attacker->sub_class != SUB_CLASS_INFERNALIST)
                {
                        if (MOD(source->alignment - attacker->alignment) > 750)
                                burn -= attacker->level;
                }
                else if (source->alignment - attacker->alignment > 750)
                        burn -= attacker->level + attacker->level / 4;
                else if (source->alignment - attacker->alignment < -750)
                        burn -= attacker->level - attacker->level / 4;
        }
        if (IS_AFFECTED(attacker, AFF_SANCTUARY))
                burn /= 2;
        if (!IS_NPC(attacker))
                burn = (int)((long long)burn * (100 - attacker->damage_mitigation) / 100);
        if (IS_AFFECTED(attacker, AFF_PROTECT)
        && MOD(source->alignment - attacker->alignment) > 750)
                burn -= burn / 4;
        if (IS_AFFECTED(attacker, AFF_BATTLE_AURA))
                burn -= burn / 6;
        if (!IS_NPC(attacker) && IS_AFFECTED(attacker, AFF_BONUS_RESILIENCE))
                burn -= burn / 3;
        burn = URANGE(0, burn, MAX_DAMAGE);
        if (burn <= 0)
                return;
        act("Burning blood spatters you!", source, NULL, attacker, TO_VICT);
        act("Burning blood spatters $N!", source, NULL, attacker, TO_NOTVICT);
        before = attacker->hit;
        attacker->hit -= burn;
        if ((IS_NPC(attacker) && IS_SET(attacker->act, ACT_UNKILLABLE))
        || (!IS_NPC(attacker) && attacker->level >= LEVEL_IMMORTAL))
                attacker->hit = UMAX(1, attacker->hit);
        notify_native_hp_loss(attacker, before, burn, RES_FIRE);
}

static void damage_internal(CHAR_DATA *ch,
                            CHAR_DATA *victim,
                            int dam,
                            int dt,
                            bool poison,
                            unsigned long int res_types,
                            bool natural_contact,
                            bool physical_contact,
                            bool forced_fall,
                            int aggravated_chance,
                            int aggravated_percent,
                            int aggravated_cap,
                            const FIREBRAND_COMPONENT *firebrand,
                            int *damage_dealt, BLOOD_CONTACT *blood,
                            const OBJ_DATA *contact_weapon)
{
        CHAR_DATA *fighter;
        CHAR_DATA *opponent;
        int count;
        bool simultaneous_deaths;
        int no_defense = 0;
        OBJ_DATA *reflector = NULL;
        int reflected_dam = 0;
        bool crit = FALSE;
        RESISTANCE_RESULT resistance_result;
        /* A burn is an injury. The victim's offensive bonuses don't fuel it. */
        bool holy_tick = ch == victim && dt >= 0 && dt == gsn_holy_burns;
        bool dracolich_contact = FALSE;
        bool serrated_contact = serrated_weapon_contact(contact_weapon);
        int cold_bonus;
        int hit_before;
        int actual_damage;
        int retaliation_hit_before;
        unsigned long int regeneration_types;
        int elemental_contact_damage = UMAX(0, dam);
        int fire_repair_contact = 0;
        ROOM_INDEX_DATA *elemental_contact_room = victim->in_room;
        unsigned long int elemental_reaction_types = res_types;

        resistance_result = RES_RESULT_NORMAL;
        if (damage_dealt)
                *damage_dealt = 0;

        if (!forced_fall && victim != ch
        &&  (is_noncorporeal_player(ch) || is_noncorporeal_player(victim)))
                return;

        if (!forced_fall && victim != ch && ordered_attack_is_safe(ch, victim))
                return;

        if (victim->position == POS_DEAD)
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_INVULNERABLE))
        {
                act("$C is {WINVULNERABLE{x and cannot be physically harmed.", ch, NULL, victim, TO_CHAR);
                return;
        }

        /* A fire-repaired body still takes the blade's physical damage. */
        if (!forced_fall && firebrand && firebrand->bonus > 0 && firebrand->total > 0
        && !(res_types & RES_FIRE)
        && creature_trait_value(victim, CREATURE_TRAIT_FIRE_HEALING_PERCENT) > 0)
        {
                fire_repair_contact = (int)((long long)elemental_contact_damage
                    * firebrand->bonus / firebrand->total);
                dam = UMAX(0, dam - fire_repair_contact);
        }

        /*
         * Explicit physical contacts consult phase as well as the masks.
         * Other callers retain ordinary mask-based resolution.
         *
         * Physical zero-damage attempts also preserve impossible-contact
         * results, preventing contact-based miss side effects.
         */
        if (physical_contact)
        {
                resistance_result = get_object_contact_resistance_result(
                    ch, victim, res_types, contact_weapon);
        }
        else if (dam > 0 && res_types != 0)
        {
                resistance_result = get_resistance_result(
                    victim, res_types);
        }

        if (physical_contact && mundane_weapon_blocked(victim, contact_weapon))
                resistance_result = RES_RESULT_IMMUNE;

        if (dam > 0)
        {
                dam = apply_resistance_result_to_damage(
                    dam, resistance_result);
                /* Native unarmed fire has no spell-specific ward check. */
                if (natural_contact && IS_SET(res_types, RES_FIRE)
                &&  has_elemental_resistance(victim, gsn_resist_heat))
                        dam *= 0.8;
        }

        /*
         * Add the chill after physical-contact resistance, but before
         * ordinary combat defences. A blocked hit still deals nothing.
         */
        if (natural_contact
        &&  physical_contact
        &&  dam > 0
        &&  victim != ch
        &&  !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        &&  dracolich_natural_attack(ch, dt))
        {
                dracolich_contact = TRUE;
                cold_bonus = dice(2, 8);

                cold_bonus = apply_resistance_result_to_damage(
                    cold_bonus,
                    get_resistance_result(victim, RES_COLD));

                if (has_elemental_resistance(victim, gsn_resist_cold))
                        cold_bonus /= 2;

                if (cold_bonus > INT_MAX - dam)
                        dam = INT_MAX;
                else
                        dam += cold_bonus;
        }

        /* Apply the opted-in light response once, after contact and resistance. */
        dam = creature_light_damage(victim, dam);

        if (!holy_tick && (!forced_fall || ch != victim) && !IS_NPC(ch)
        &&  !is_noncorporeal_player(ch))
                ch->pcdata->dam_per_fight += dam;

        if (!forced_fall && !holy_tick && !IS_NPC(ch)
        &&  ch->position == POS_STANDING && IS_AFFECTED(ch, AFF_BONUS_INITIATE))
        {
                dam += dam / 3;
        }

        /*
         *  Damage inflicted to other
         */
        if (!forced_fall && victim != ch)
        {
                check_killer(ch, victim);

                if (victim->position > POS_STUNNED)
                {
                        if (!victim->fighting)
                        {
                                if (victim->position < POS_FIGHTING)
                                        no_defense = 1;

                                set_fighting(victim, ch);
                        }

                        if (!ch->fighting)
                                set_fighting(ch, victim);

                        victim->position = POS_FIGHTING;

                        /*
                         * Companions stick to their target. Other mobs may
                         * turn on a charmed opponent's master.
                         */
                        if (IS_NPC(ch) && IS_NPC(victim) && IS_AFFECTED(victim, AFF_CHARM)
                        &&  victim->master && !victim->master->deleted
                        &&  !is_noncorporeal_player(victim->master)
                        &&  victim->master->in_room == ch->in_room && !ch->mount
                        &&  !pet_owner(ch) && number_bits(3) == 0)
                        {
                                change_fighting(ch, victim->master);
                                return;
                        }
                }

                /*
                if (ch == victim->master)
                        stop_follower(victim);

                if (IS_AFFECTED(ch, AFF_INVISIBLE))
                {
                        affect_strip(ch, gsn_invis);
                        affect_strip(ch, gsn_mass_invis);
                        REMOVE_BIT(ch->affected_by, AFF_INVISIBLE);
                        act ("$c fades into existence.", ch, NULL, NULL, TO_ROOM);
                }

                if (IS_AFFECTED(ch, AFF_HIDE)  && (ch->form != FORM_CHAMELEON))
                {
                        affect_strip(ch, gsn_hide);
                        REMOVE_BIT(ch->affected_by, AFF_HIDE);
                        act ("$c is revealed from a hidden location.",ch,NULL,NULL,TO_ROOM);
                }

                if (IS_AFFECTED(ch, AFF_MEDITATE))
                        REMOVE_BIT(ch->affected_by, AFF_MEDITATE);

                if (!IS_NPC(ch) && ch->pcdata->tailing)
                {
                        free_string(ch->pcdata->tailing);
                        ch->pcdata->tailing = NULL;
                }

                remove_songs(ch);

                if (IS_AFFECTED(ch, AFF_SNEAK) && ch->form != FORM_CHAMELEON)
                {
                        affect_strip(ch, gsn_sneak);
                        affect_strip(ch, gsn_shadow_form);
                        REMOVE_BIT(ch->affected_by, AFF_SNEAK);
                        act ("$c emerges from the shadows.", ch, NULL, NULL, TO_ROOM);
                }
                 */

                if ((IS_AFFECTED(victim, AFF_GLOBE)) && (victim->sub_class != SUB_CLASS_INFERNALIST))
                {
                        if (((ch->alignment - victim->alignment) > 750) || ((ch->alignment - victim->alignment) < -750))
                        {
                                dam -= victim->level;
                        }
                }

                /* Make dark globe work a little differently for Infernalists.  Basically better if
                   you're very evil fighting someone very good, and less good if you're very good fighting
                   someone very evil.  -- Owl 7/3/24 */

                if ((IS_AFFECTED(victim, AFF_GLOBE)) && (victim->sub_class == SUB_CLASS_INFERNALIST))
                {
                        if ((ch->alignment - victim->alignment) > 750)
                        {
                                dam -= (victim->level + (victim->level / 4));
                        }

                        if ((ch->alignment - victim->alignment) < -750)
                        {
                                dam -= (victim->level - (victim->level / 4));
                        }
                }

                if (IS_AFFECTED(victim, AFF_SANCTUARY))
                        dam /= 2;

                /* Figure out (painfully) critical hit stuff */
                if (!IS_NPC(ch) && ch->pcdata->learned[gsn_enhanced_critical])
                {
                        if (number_percent() < (ch->crit + (ch->pcdata->learned[gsn_enhanced_critical] / 4) + int_app[get_curr_int(ch)].tocrit))
                        {
                                dam *= 2;
                                crit = TRUE;
                                /* log_string("This fired for PC w/EC!");
                                bug("Crit: %d", ( ch->crit + ( ch->pcdata->learned[gsn_enhanced_critical] / 4 ) + int_app[ get_curr_int( ch ) ].tocrit ) ); */
                        }
                }
                else if (!IS_NPC(ch) && (number_percent() < (ch->crit + int_app[get_curr_int(ch)].tocrit)))
                {
                        dam *= 2;
                        crit = TRUE;
                        /* log_string("This fired for PC w/out EC!!");
                        bug("Crit: %d", ( ch->crit + int_app[ get_curr_int( ch ) ].tocrit ) ); */
                }
                else if (IS_NPC(ch) && (number_percent() < ch->crit))
                {
                        dam *= 2;
                        crit = TRUE;
                        /* log_string("Crit fired for NPC!");
                        bug("Crit: %d", ch->crit ); */
                }

                /* this is to support strengthen, but could be applied for other things - Brutus */
                if (!IS_NPC(victim))
                {
                        dam *= (100 - victim->damage_mitigation);
                        dam /= 100;
                }
                if (IS_AFFECTED(victim, AFF_PROTECT))
                {
                        if (MOD(ch->alignment - victim->alignment) > 750)
                                dam -= dam / 4;
                }

                if (IS_AFFECTED(victim, AFF_BATTLE_AURA))
                        dam -= dam / 6;

                if (!IS_NPC(victim) && IS_AFFECTED(victim, AFF_BONUS_RESILIENCE))
                        dam -= dam / 3;

                if (dam > MAX_DAMAGE)
                {
                        char buf[MAX_STRING_LENGTH];

                        if (IS_NPC(ch) && ch->desc)
                                sprintf(buf, "Damage: %d from %s by %s: > %d points with %d dt!",
                                        dam,
                                        ch->name,
                                        ch->desc->original->name,
                                        MAX_DAMAGE,
                                        dt);
                        else
                                sprintf(buf, "Damage: %d from %s: > %d points with %d dt!",
                                        dam,
                                        ch->name,
                                        MAX_DAMAGE,
                                        dt);

                        log_string(buf);
                        dam = MAX_DAMAGE;
                }

                if (dam < 0)
                        dam = 0;

                /* check for disarm, trip, parry, dodge and shield block et al. */
                /* Attacker prone restrictions apply to mob actions, not victim defenses. */
                if (dt >= TYPE_HIT && victim->position > POS_SLEEPING && ch->position > POS_SLEEPING && !IS_AFFECTED(victim, AFF_DAZED))
                {
                        int leveldiff = ch->level - victim->level;

                        /* mob: disarm */
                        if (IS_NPC(ch) && !IS_AFFECTED(ch, AFF_PRONE) && get_attack_weapon(ch, WEAR_WIELD) && number_percent() < (leveldiff < -5 ? ch->level / 2 : UMAX(10, leveldiff)) && dam == 0 && resistance_result != RES_RESULT_IMMUNE)
                        {
                                if (!IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
                                {
                                        disarm(ch, victim);
                                }
                        }

                        /* mob: trip  */
                        if (IS_NPC(ch) && !IS_AFFECTED(victim, AFF_FLYING) && (ch->level < 5) && !IS_AFFECTED(ch, AFF_PRONE) && !is_affected(victim, gsn_haste) && !is_affected(victim, gsn_quicken) && !is_affected(victim, gsn_bonus_attack) && !is_affected(victim, gsn_fly) && !is_affected(victim, gsn_levitation) && number_percent() < (leveldiff < -5 ? ch->level / 2 : UMAX(20, leveldiff)) && dam == 0 && resistance_result != RES_RESULT_IMMUNE)
                        {
                                trip(ch, victim);
                        }

                        /* mob: using magic item */
                        if (IS_NPC(ch) && !IS_AFFECTED(ch, AFF_PRONE) && number_percent() < 5 && !IS_NPC(victim))
                        {
                                use_magical_item(ch);

                                if (victim->in_room != ch->in_room)
                                        return;
                        }

                        if (dam && !no_defense)
                        {
                                /* Engineer's turrent deployable units come before any character defense */

                                if (check_arrestor_unit(ch, victim, dt))
                                        return;

                                if (check_shield_unit(ch, victim, dt))
                                        return;

                                if (check_shield_block(ch, victim))
                                        return;

                                if (check_parry(ch, victim))
                                {
                                        if (!IS_NPC(victim) && dt != gsn_riposte && number_percent() < victim->pcdata->learned[gsn_riposte] / 2)
                                        {
                                                if (victim->gag < 2)
                                                        act("You strike quickly while $n recovers from $s attack.",
                                                            ch, NULL, victim, TO_VICT);

                                                act("While recovering from your attack, $N makes a quick strike.",
                                                    ch, NULL, victim, TO_CHAR);

                                                one_hit(victim, ch, gsn_riposte, FALSE);
                                        }

                                        return;
                                }
                                /* cant dodge or use acrobatics while PRONE */
                                if (check_dodge(ch, victim))
                                        return;

                                if (IS_NPC(victim) && check_blink(ch, victim))
                                        return;

                                if (!IS_NPC(victim))
                                {
                                        if (victim->form == FORM_BAT && number_percent() <= UMAX(1, (victim->pcdata->learned[gsn_form_bat] - 5)))
                                        {
                                                if (!IS_NPC(ch) && !ch->gag)
                                                        act("<180>$C flits away from your attack.<0>", ch, NULL, victim, TO_CHAR);

                                                if (!IS_NPC(victim) && !victim->gag)
                                                        act("<181>You flit away from $n's attack.<0>", ch, NULL, victim, TO_VICT);
                                                return;
                                        }

                                        if (check_acrobatics(ch, victim))
                                                return;

                                        if (check_blink(ch, victim))
                                                return;

                                        if (check_aura_of_fear(ch, victim))
                                                return;

                                        if (check_driver_unit(ch, victim))
                                                return;
                                }
                        }
                }
        }

        /* Reflector Unit (Smithy) intercepts only damaging spells. */
        if (!forced_fall && dam > 0 && IS_SPELL(dt) && ch != victim
        &&  !IS_NPC(victim) && victim->in_room)
        {
                for (OBJ_DATA *obj = victim->in_room->contents; obj;
                     obj = obj->next_content)
                {
                        if (obj->deleted || obj->item_type != ITEM_REFLECTOR_UNIT)
                                continue;
                        reflector = obj;
                        reflected_dam = dam;
                        dam = 0;
                        break;
                }
        }
        /*
                if (!IS_NPC(victim))
                {
                        char       buf [ MAX_STRING_LENGTH ];
                        sprintf(buf, "damage incoming %d for %d damage", dt, dam );
                        send_to_char(buf, victim);
                }
        */
        /* Folded firebrand and dracolich chill are contacts of this same hit. */
        if (dracolich_contact)
                elemental_reaction_types |= RES_COLD;
        if (firebrand && firebrand->bonus > 0 && firebrand->total > 0
        && (long long)elemental_contact_damage * firebrand->bonus / firebrand->total > 0)
                elemental_reaction_types |= RES_FIRE;
        /* A real elemental contact can power an opted-in immune construct. */
        if (!forced_fall && !victim->deleted
        && victim->in_room == elemental_contact_room
        && (dam > 0 || resistance_result == RES_RESULT_IMMUNE)
        && (!physical_contact || !IS_NPC(ch)
            || ch->ghost_phase != GHOST_PHASE_ETHEREAL))
        {
                if (fire_repair_contact > 0)
                {
                        creature_elemental_reaction(victim, fire_repair_contact, RES_FIRE);
                        elemental_reaction_types &= ~(unsigned long int)RES_FIRE;
                }
                if (!victim->deleted && victim->in_room == elemental_contact_room)
                        creature_elemental_reaction(victim, elemental_contact_damage, elemental_reaction_types);
        }

        if (!holy_tick && dt != TYPE_UNDEFINED)
        {
                dam_message(
                    ch,
                    victim,
                    dam,
                    dt,
                    poison,
                    crit,
                    resistance_result);
        }

        /* Reflector Unit (Smithy) */
        if (reflector)
        {
                dam_message(
                    victim,
                    ch,
                    reflected_dam,
                    gsn_reflector_module,
                    FALSE,
                    FALSE,
                    RES_RESULT_NORMAL);
                retaliation_hit_before = ch->hit;
                ch->hit -= reflected_dam;

                if (IS_NPC(ch) && IS_SET(ch->act, ACT_UNKILLABLE) && ch->hit < 1)
                        ch->hit = 1;

                if (!IS_NPC(ch) && ch->level >= LEVEL_IMMORTAL && ch->hit < 1)
                        ch->hit = 1;

                notify_native_hp_loss(
                    ch, retaliation_hit_before, reflected_dam, res_types);

                act("Your $p <316><102><562>V A P O U R I S E S<563><0> from the overload.<0>", ch, reflector, victim, TO_VICT);
                extract_obj(reflector);
        }

        /* Fireshield */
        if (!forced_fall && IS_AFFECTED(victim, AFF_FLAMING) && dam > 0 && (dt >= TYPE_HIT || !IS_SPELL(dt)) && dt != gsn_shoot && dt != gsn_kiai && dt != gsn_chant_of_pain && ch != victim)
        {
                int shield = active_fireshield(victim);
                int firedam = fireshield_damage(shield, ch, dam);

                if (has_elemental_resistance(ch, gsn_resist_heat))
                        firedam *= 0.8;

                /*
                 * This retaliation bypasses damage(). Keep the existing PC
                 * handling and honour an opted-in construct reaction too.
                 */
                creature_elemental_reaction(ch, firedam, RES_FIRE);
                if (!IS_NPC(ch)
                || creature_trait_value(ch, CREATURE_TRAIT_FIRE_COLD_SLOW_TICKS) > 0
                || creature_trait_value(ch, CREATURE_TRAIT_ELECTRICITY_HEALING_PERCENT) > 0
                || creature_trait_value(ch, CREATURE_TRAIT_FIRE_HEALING_PERCENT) > 0)
                {
                        firedam = apply_resistance_to_damage(
                            ch, firedam, RES_FIRE);
                }

                fireshield_message(victim, ch, shield, firedam);
                retaliation_hit_before = ch->hit;
                ch->hit -= firedam;

                if (IS_NPC(ch) && IS_SET(ch->act, ACT_UNKILLABLE) && ch->hit < 1)
                        ch->hit = 1;

                if (!IS_NPC(ch) && ch->level >= LEVEL_IMMORTAL && ch->hit < 1)
                        ch->hit = 1;

                notify_native_hp_loss(
                    ch, retaliation_hit_before, firedam, RES_FIRE);
        }

        if (!forced_fall && !holy_tick && !IS_NPC(ch) && IS_AFFECTED(ch, AFF_BONUS_DAMAGE))
                dam += dam / 3;

        /* hurt the victim, and inform the victim of his new state */
        hit_before = victim->hit;
        victim->hit -= dam;
        if (triton_bout_over(ch, victim))
                return;

        /* immortality.  imms can be nuked by higher imms :) */
        if (!IS_NPC(victim) && victim->level >= LEVEL_IMMORTAL && victim->hit < 1)
                if (IS_NPC(ch) || (!IS_NPC(ch) && (ch->level <= victim->level)))
                        victim->hit = 1;

        actual_damage = (int)UMIN((long long)UMAX(0, dam),
            UMAX(0LL, (long long)hit_before - victim->hit));

        /* Bleeding belongs to the blade that actually landed this hit. */
        if (serrated_contact && actual_damage > 0 && !IS_NPC(ch)
        &&  ch->pcdata->learned[gsn_serrate] > 0 && dt != gsn_serrate)
        {
                AFFECT_DATA af;
                AFFECT_DATA *paf;

                af.type = gsn_serrate;
                af.duration = 2;

                /* limiting serrate to 2 rounds of damage after fight */
                for (paf = victim->affected; paf; paf = paf->next)
                {
                        if (!paf->deleted && paf->type == gsn_serrate
                        &&  paf->source_type == AFFECT_SOURCE_NONE
                        &&  paf->duration > 2)
                        {
                                af.duration = 0;
                                break;
                        }
                }

                af.location = APPLY_NONE;
                af.modifier = 15;
                af.bitvector = AFF_DOT;
                affect_join(victim, &af);
        }

        if (damage_dealt)
                *damage_dealt = actual_damage;

        if (actual_damage > 0)
        {
                regeneration_types = res_types;
                if (firebrand && firebrand->bonus > 0 && firebrand->total > 0)
                {
                        int fire_damage;

                        /*
                         * Attribute a share of this hit's actual HP loss,
                         * rounded down. Fire immunity and Resist Heat may
                         * remove that share for suppression only; the old
                         * folded physical damage remains unchanged.
                         */
                        fire_damage = (int)((long long)actual_damage
                            * firebrand->bonus / firebrand->total);
                        fire_damage = apply_resistance_to_damage(
                            victim, fire_damage, RES_FIRE);
                        if (has_elemental_resistance(victim, gsn_resist_heat))
                                fire_damage *= 0.8;
                        if (fire_damage > 0)
                                regeneration_types |= RES_FIRE;
                }
                notify_native_regeneration_damage(
                    victim, actual_damage, regeneration_types);
        }

        if (actual_damage > 0 && victim->hit > 0
        &&  aggravated_chance > 0 && aggravated_percent > 0
        &&  aggravated_cap >= 0)
        {
                int amount = (int)((long long)actual_damage
                    * UMIN(100, aggravated_percent) / 100);

                if (aggravated_cap > 0)
                        amount = UMIN(amount, aggravated_cap);
                if (amount > 0 && (aggravated_chance >= 100
                    || number_percent() <= aggravated_chance))
                        mark_aggravated_damage(victim, amount);
        }

        creature_defensive_stench_after_hit(ch, victim, actual_damage);
        burning_blood_contact(ch, victim, actual_damage, res_types, blood);

        /* this is for exp (damage bonus) */
        if ((ch != victim) && IS_NPC(victim) && (!IS_NPC(ch) && (ch->level - victim->level < 6))
        &&  !is_noncorporeal_player(ch) && !IS_SET(victim->act, ACT_UNKILLABLE))
                ch->pcdata->dam_bonus += dam;

        if (is_affected(victim, gsn_berserk) && (victim->position <= POS_STUNNED))
                affect_strip(victim, gsn_berserk);

        /*
         * This point is after defenses, damage reduction and HP loss.
         * Weaponless NPC contacts may provide creature-specific effects.
         * Each helper performs its own special/attack eligibility checks.
         */
        if (natural_contact && dam > 0)
        {
                ghoul_touch_after_hit(ch, victim, dt);
                mummy_rot_after_hit(ch, victim, actual_damage);
                strength_drain_after_hit(ch, victim, dt, actual_damage);

                if (dracolich_contact)
                        dracolich_paralysis_after_hit(ch, victim);
        }
        /*
         * Pressure-point paralysis follows an actual damaging hit.
         * Pass the response already resolved for this damage event.
         */
        if (dt == gsn_tenketsu && dam > 0)
                tenketsu_after_hit(ch, victim, resistance_result);

        /* poisoned weapons */
        if (dam > 0
        &&  dt > TYPE_HIT
        &&  poison
        &&  can_be_poisoned(victim)
        &&  !saves_resistance_effect(
                 ch,
                 ch->level,
                 victim,
                 RES_POISON))
        {
                AFFECT_DATA af, *paf;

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
                }
                else
                {
                        af.type = gsn_poison;
                        af.duration = 1;
                        af.location = APPLY_STR;
                        af.modifier = -2;
                        af.bitvector = AFF_POISON;

                        for (paf = victim->affected; paf; paf = paf->next)
                        {
                                if (!paf->deleted && paf->type == gsn_poison
                                &&  paf->source_type == AFFECT_SOURCE_NONE)
                                {
                                        if (paf->modifier <= -6)
                                                af.modifier = 0;

                                        af.duration = 0;
                                        break;
                                }
                        }
                        affect_join(victim, &af);
                }
        }

        /*
         *  Update the victim's position
         *
         *  Aiee: remember that `ch' can be dead too.  Use a loop to
         *  update both combatants properly, otherwise people killed by
         *  fireshield etc carrying on fighting until hit themselves
         *
         *  Gezhp 2000
         */

        if (!forced_fall)
                update_pos(ch);
        update_pos(victim);

        /*
         * Settle simultaneous deaths before raw_kill() can move a player or
         * extract a pet. Keep the original group totals, but pay survivors
         * only. The flag prevents a second award after either death.
         */
        simultaneous_deaths = !forced_fall && ch != victim
            && ch->position == POS_DEAD && victim->position == POS_DEAD;
        if (simultaneous_deaths)
        {
                damage_death_gain(victim, ch, FALSE, TRUE);
                damage_death_gain(ch, victim, FALSE, TRUE);

                /* These casualties must not cash in old credit later. */
                if (!IS_NPC(ch))
                {
                        ch->pcdata->dam_bonus = 0;
                        ch->pcdata->group_support_bonus = 0;
                }
                if (!IS_NPC(victim))
                {
                        victim->pcdata->dam_bonus = 0;
                        victim->pcdata->group_support_bonus = 0;
                }
        }

        /*
         * Send real-time enemy status update to web clients
         * Triggered on every damage tick for live HP tracking in UI
         */
        if (!IS_NPC(ch) && ch->desc)
                webgate_send_char_enemies_for_desc(ch->desc);
        if (!IS_NPC(victim) && victim->desc && victim != ch)
                webgate_send_char_enemies_for_desc(victim->desc);

        for (fighter = forced_fall ? victim : ch,
             opponent = forced_fall ? ch : victim, count = 0;
             (!count) || (!forced_fall && ch != victim && count == 1);
             fighter = victim, opponent = ch, count++)
        {
                if (!fighter)
                        bug("damage: `fighter' null during position check", 0);
                if (!opponent)
                        bug("damage: `opponent' null during position check", 0);
                if (!fighter || !opponent)
                        break;

                /* inform the victim */
                switch (fighter->position)
                {
                case POS_MORTAL:
                        send_to_char("You are mortally wounded, and will die soon, if not aided.\n\r",
                                     fighter);
                        act("$c is mortally wounded, and will die soon, if not aided.",
                            fighter, NULL, NULL, TO_ROOM);
                        break;

                case POS_INCAP:
                        send_to_char("You are incapacitated and will slowly die, if not aided.\n\r",
                                     fighter);
                        act("$c is incapacitated and will slowly die, if not aided.",
                            fighter, NULL, NULL, TO_ROOM);
                        break;

                case POS_STUNNED:
                        send_to_char("You are stunned, but will probably recover.\n\r", fighter);
                        act("$c is stunned, but will probably recover.", fighter, NULL, NULL, TO_ROOM);
                        break;

                case POS_DEAD:
                        send_to_char("<196>You have been KILLED!!<0>\n\r\n\r", fighter);
                        send_to_char(purgatory_message, fighter);
                        if (IS_NPC(fighter) && (IS_INORGANIC(fighter) || IS_SET(fighter->act, ACT_OBJECT)))
                        {
                                act("$c has been DESTROYED!!", fighter, NULL, NULL, TO_ROOM);
                        }
                        else
                        {
                                act("$c is DEAD!!", fighter, NULL, NULL, TO_ROOM);
                        }
                        break;

                default:
                        if (!IS_NPC(fighter) && fighter->gag > 1)
                                break;
                        if ((dam > effective_max_hit(fighter) / 4) && fighter == victim)
                                send_to_char("<15>That really did HURT!<0>\n\r", fighter);
                        if ((fighter->hit < effective_max_hit(fighter) / 4) && fighter == victim)
                                send_to_char("<15>You sure are <0><160>BLEEDING!<0>\n\r", fighter);

                } /* Close switch */

                /* sleep spells and extremely wounded folks */
                if ((is_affected(fighter, gsn_sleep) || fighter->hit < 1) && fighter->fighting)
                        stop_fighting(fighter, FALSE);

                /* payoff for killing things */
                if (fighter->position == POS_DEAD)
                {
                        if (!simultaneous_deaths)
                                damage_death_gain(opponent, fighter,
                                                  forced_fall, FALSE);

                        if (IS_NPC(fighter))
                        {
                                sprintf(log_buf, "damage: mob %d (%s) POS_DEAD",
                                        fighter->pIndexData->vnum, fighter->short_descr);
                                log_string(log_buf);
                        }

                        check_player_death(opponent, fighter);

                        /* Straight to the Reaper after Arena death; no penalties */
                        if (!IS_NPC(fighter) && IS_SET(fighter->in_room->room_flags, ROOM_PLAYER_KILLER))
                        {
                                raw_kill_internal(opponent, fighter, TRUE, TRUE);
                        }

                        /* otherwise death penalty */
                        else
                        {
                                death_penalty(opponent, fighter);
                                death_cry(fighter);
                                raw_kill(opponent, fighter, TRUE);
                                if (!forced_fall)
                                        check_autoloot(opponent, fighter);
                        }
                }
        }
        /* End fighter/opponent loop */

        /* return on a self-kill */
        if (forced_fall || victim == ch)
                return;

        /* Tournament stuff */
        if (tournament_action_illegal(victim, TOURNAMENT_OPTION_NOWIMPY))
                return;

        /* take care of link dead people */
        if (!IS_NPC(victim) && !victim->desc)
        {
                if (number_range(0, victim->wait) == 0)
                {
                        do_recall(victim, "");
                        return;
                }
        }

        /* wimp out? */

        if (has_ego_item_effect(victim, EGO_ITEM_BATTLE_TERROR) && !saves_supernatural_effect(
                NULL, victim->level, victim, 0, SUPERNATURAL_FEAR) && (victim->level > LEVEL_HERO || !victim->wait) && !number_bits(3))
        {
                act("$c's eyes fill with terror!", victim, NULL, NULL, TO_ROOM);

                if (number_bits(1))
                {
                        send_to_char("<11>You are terrified!  You must flee!<0>\n\r", victim);
                        do_flee(victim, "");
                }
                else
                {
                        send_to_char("<11>You are terrified, you cannot fight!<0>\n\r", victim);
                        WAIT_STATE(victim, PULSE_VIOLENCE);
                }

                return;
        }

        if (IS_NPC(victim) && dam > 0 && !victim->rider && victim->wait == 0 && IS_SET(victim->act, ACT_WIMPY) && number_bits(1) == 0 && (victim->hit < effective_max_hit(victim) / 2 || (IS_AFFECTED(victim, AFF_CHARM) && victim->master && victim->master->in_room != victim->in_room)))
        {
                do_flee(victim, "");
        }

        if (!IS_NPC(victim) && victim->hit > 0 && victim->hit <= victim->wimpy && victim->wait == 0)
        {
                do_flee(victim, "Wimpy");
        }

        tail_chain();
        return;
}

/* A cold touch follows a real unarmed hit, rather than a spell opportunity. */
void lich_chill_touch_after_hit(CHAR_DATA *ch, CHAR_DATA *victim,
                                int dt, int actual_damage)
{
        AFFECT_DATA af;
        int chance;
        int cold_damage;

        if (!ch || !victim || ch == victim || !IS_NPC(ch)
        ||  ch->deleted || victim->deleted || actual_damage <= 0
        ||  dt < TYPE_HIT || !ch->in_room || ch->in_room != victim->in_room
        ||  ch->hit <= 0 || victim->hit <= 0
        ||  ch->position == POS_DEAD || victim->position == POS_DEAD
        ||  !HAS_ARMS(ch) || IS_AFFECTED(ch, AFF_ARM_TRAUMA)
        ||  IS_UNDEAD(victim) || !has_organic_body(victim)
        ||  (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT)))
                return;

        chance = creature_trait_value(ch, CREATURE_TRAIT_LICH_CHILL_TOUCH);
        if (chance <= 0 || number_percent() > chance)
                return;

        damage_internal(ch, victim, number_range(1, 10), gsn_chill_touch,
            FALSE, RES_COLD, FALSE, FALSE, FALSE, 0, 0, 0, NULL, &cold_damage, NULL, FALSE);

        /* Death, escape and cold immunity all end the freezing attempt here. */
        if (cold_damage <= 0 || ch->deleted || victim->deleted
        ||  !ch->in_room || ch->in_room != victim->in_room
        ||  ch->hit <= 0 || victim->hit <= 0
        ||  ch->position == POS_DEAD || victim->position == POS_DEAD
        ||  IS_AFFECTED(victim, AFF_HOLD) || IS_AFFECTED(victim, AFF_DAZED)
        ||  is_affected(victim, gsn_paralysis))
                return;

        if (saves_resistance_effect(ch, ch->level, victim, RES_PARALYSIS))
        {
                send_to_char("You resist the freezing touch.\n\r", victim);
                return;
        }

        memset(&af, 0, sizeof(af));
        af.type = gsn_paralysis;
        af.duration = 2;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_HOLD | AFF_DAZED;
        affect_to_char(victim, &af);
        act("$N freezes beneath your chilling touch.", ch, NULL, victim, TO_CHAR);
        act("You freeze beneath $n's chilling touch!", ch, NULL, victim, TO_VICT);
        act("$N freezes beneath $n's chilling touch.", ch, NULL, victim, TO_NOTVICT);
}

/*
 *  Chat help when attacked by another player
 *  Shade & Gezhp Jan 2000
 */
void chat_killer(CHAR_DATA *ch, CHAR_DATA *victim)
{
        DESCRIPTOR_DATA *d;
        char chat_buf[MAX_STRING_LENGTH];
        char buf[sizeof(chat_buf) + sizeof(color_table_8bit[0].act_code) + sizeof("$R")];
        CHAR_DATA *och;
        CHAR_DATA *vch;
        int position;

        if (ch == victim || victim->fighting == ch)
                return;

        sprintf(buf, "PKILL: %s (level %d) has attacked %s (level %d)",
                ch->name, ch->level, victim->name, victim->level);

        if (IS_SET(ch->in_room->room_flags, ROOM_PLAYER_KILLER))
                strcat(buf, " [Arena]");
        else
                strcat(buf, " [Pkill]");

        log_string(buf);

        if (IS_SET(ch->in_room->room_flags, ROOM_PLAYER_KILLER))
                return;

        snprintf(chat_buf, sizeof(chat_buf), "%s: 'HELP!  I'm being attacked by %s!'", victim->name, ch->name);

        for (d = descriptor_list; d; d = d->next)
        {
                och = d->original ? d->original : d->character;
                vch = d->character;

                if (d->connected == CON_PLAYING && vch != victim && !IS_AFFECTED(och, AFF_NON_CORPOREAL) && !och->silent_mode)
                {
                        position = vch->position;
                        vch->position = POS_STANDING;

                        sprintf(buf, "%s%s$R",
                                color_table_8bit[get_colour_index_by_code(vch->colors[COLOR_GOSSIP])].act_code,
                                chat_buf);

                        act(buf, ch, NULL, vch, TO_VICT);
                        vch->position = position;
                }
        }

        if (ch->pcdata->deity_patron > -1 && !IS_SET(ch->in_room->room_flags, ROOM_PLAYER_KILLER))
        {
                SET_DEITY_TYPE_TIMER(ch, DEITY_TYPE_PEACEFUL, 120);
                SET_DEITY_TYPE_TIMER(ch, DEITY_TYPE_LAWFUL, 60);
                SET_DEITY_TYPE_TIMER(ch, DEITY_TYPE_WARLIKE, -10);
                SET_DEITY_TYPE_TIMER(ch, DEITY_TYPE_DEATH, -10);

                if (deity_info_table[ch->pcdata->deity_patron].type == DEITY_TYPE_CHAOTIC)
                {
                        if (victim->pcdata->deity_patron == ch->pcdata->deity_patron)
                                SET_DEITY_TYPE_TIMER(ch, DEITY_TYPE_CHAOTIC, -30);
                        else
                                SET_DEITY_TYPE_TIMER(ch, DEITY_TYPE_CHAOTIC, -15);
                }

                /* if not in own hq test to be added */
                SET_DEITY_PERSONALITY_TIMER(ch, DEITY_PERSONALITY_PROTECTIVE, 90);
        }
}

/*
 *  Check if a fight can legally start
 */
bool is_safe(CHAR_DATA *ch, CHAR_DATA *victim)
{
        return is_safe_internal(ch, victim, ATTACK_ANNOUNCE);
}

/* Shared attack paths recheck orders without repeating PvP announcements. */
static bool ordered_attack_is_safe(CHAR_DATA *ch, CHAR_DATA *victim)
{
        CHAR_DATA *player;

        return get_ordered_player(ch, &player)
            && is_safe_internal(ch, victim, ATTACK_REFUSAL);
}

static bool is_safe_internal(CHAR_DATA *ch, CHAR_DATA *victim, enum attack_notice notice)
{
        CHAR_DATA *player;
        bool ordered = get_ordered_player(ch, &player);

        /* Lost or remote authority must not fall back to NPC permissions. */
        if (ordered && (!player || !victim || victim->deleted
            || !victim->in_room || player->in_room != ch->in_room))
                return TRUE;

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                if (notice != ATTACK_SILENT)
                        send_to_char("You can't attack them in your current form.\n\r", ch);
                return TRUE;
        }

        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
        {
                if (notice != ATTACK_SILENT)
                        send_to_char("You can't attack them in their current form.\n\r", ch);
                return TRUE;
        }

        if (ordered)
                return is_safe_internal(player, victim, notice);

        if (IS_NPC(victim) && victim->rider)
        {
                if ((IS_SET(victim->in_room->room_flags, ROOM_SAFE) || IS_SET(victim->in_room->area->area_flags, AREA_FLAG_SAFE)) && (!IS_IMMORTAL(ch)))
                {
                        if (notice != ATTACK_SILENT)
                                send_to_char("Not in a place of sanctuary.\n\r", ch);
                        return TRUE;
                }

                if (!in_pkill_range(ch, victim->rider) && !IS_IMMORTAL(ch))
                {
                        if (notice != ATTACK_SILENT)
                                send_to_char("They are not in your pkilling range.\n\r", ch);
                        return TRUE;
                }
        }

        if (IS_NPC(ch) || IS_NPC(victim))
                return FALSE;

        /*
         * Fight is a pfight
         */

        if (IS_SET(victim->status, PLR_KILLER))
        {
                if (notice == ATTACK_ANNOUNCE)
                        chat_killer(ch, victim);
                return FALSE;
        }

        if (IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER))
        {
                if (notice == ATTACK_ANNOUNCE)
                        chat_killer(ch, victim);
                return FALSE;
        }

        if (victim->in_room->area->low_level == -4 && victim->in_room->area->high_level == -4 && victim->level > 50 && ch->level > 50)
        {
                if (notice == ATTACK_ANNOUNCE)
                        chat_killer(ch, victim);
                return FALSE;
        }

        if ((IS_SET(victim->in_room->room_flags, ROOM_SAFE) || IS_SET(victim->in_room->area->area_flags, AREA_FLAG_SAFE)) && (!IS_IMMORTAL(ch)))
        {
                if (notice != ATTACK_SILENT)
                        send_to_char("Not in a place of sanctuary.\n\r", ch);
                return TRUE;
        }

        if (!in_pkill_range(ch, victim) && !IS_IMMORTAL(ch))
        {
                if (notice != ATTACK_SILENT)
                        send_to_char("They are not in your pkilling range.\n\r", ch);
                return TRUE;
        }

        if (notice == ATTACK_ANNOUNCE)
                chat_killer(ch, victim);
        return FALSE;
}

/*
 *  See if an attack justifies a KILLER flag
 */
void check_killer(CHAR_DATA *ch, CHAR_DATA *victim)
{
        CHAR_DATA *player;

        if (get_ordered_player(ch, &player))
        {
                if (!player || !victim || victim->deleted || !victim->in_room
                ||  player->in_room != ch->in_room)
                        return;

                /* An existing aggressor may be resisted through a follower. */
                if (victim->fighting == ch || victim->fighting == player)
                        return;

                if (ch->rescue_retaliation == victim && ch->fighting == victim
                &&  ch->in_room == victim->in_room
                &&  ch->position != POS_DEAD && victim->position != POS_DEAD)
                        return;

                check_killer(player, victim);
                return;
        }

        /*
         * A rescue redirects this opponent involuntarily. Only that exact
         * ongoing fight permits retaliation against the voluntary rescuer.
         */
        if (!IS_NPC(ch) && !IS_NPC(victim)
        &&  !ch->deleted && !victim->deleted
        &&  ch->position != POS_DEAD && victim->position != POS_DEAD
        &&  ch->rescue_retaliation == victim
        &&  ch->fighting == victim
        &&  ch->in_room && ch->in_room == victim->in_room)
                return;

        /*
         *  KILLER flag is set if:
         *  a) player murders another player, and
         *  b) victim is not a thief or a killer, and
         *  c) murder doesn not take place in the arena, and
         *  d) murderer is not already a killer, and
         *  e) victim is not clanned nor ronin, and
         *  f) murderer is not clanned nor ronin
         */

        if (!IS_NPC(victim) && !IS_NPC(ch) && ch != victim && !IS_SET(ch->in_room->room_flags, ROOM_PLAYER_KILLER) && !IS_SET(victim->status, PLR_KILLER) && !IS_SET(victim->status, PLR_THIEF) && !IS_SET(ch->status, PLR_KILLER) && (!(ch->clan || IS_SET(ch->status, PLR_RONIN)) || !(victim->clan || IS_SET(victim->status, PLR_RONIN))))
        {
                SET_BIT(ch->status, PLR_KILLER);
                send_to_char("<88>*** <196>You are now a KILLER!!<0><88> ***<0>\n\r", ch);

                if (ch->pcdata->fame > 0)
                        ch->pcdata->fame = -ch->pcdata->fame / 2;
                else
                        ch->pcdata->fame *= 1.5;

                check_fame_table(ch);
                save_char_obj(ch);
        }
}

/*
 * Check for parry
 */
bool check_parry(CHAR_DATA *ch, CHAR_DATA *victim)
{
        int chance;
        bool primary_eligible = TRUE;

        if (IS_NPC(victim))
        {
                chance = UMIN(50, 2 * victim->level);

                if (!get_eq_char(victim, WEAR_WIELD))
                        chance = chance / 2;
        }
        else
        {
                if (victim->class == CLASS_BRAWLER)
                {
                        primary_eligible = victim->pcdata->learned[gsn_pre_empt] > 0;
                        chance = victim->pcdata->learned[gsn_pre_empt] / 2;
                }
                else
                {
                        if (!get_eq_char(victim, WEAR_WIELD))
                                return FALSE;

                        primary_eligible = victim->pcdata->learned[gsn_parry] > 0;
                        chance = victim->pcdata->learned[gsn_parry] / 2;
                }
        }

        if (primary_eligible && !IS_NPC(ch) && ch->pcdata->learned[gsn_feint] > 0 && number_percent() <= ch->pcdata->learned[gsn_feint])
                chance -= 10;

        chance += (victim->level - ch->level) * 2;

        if (chance > 66)
                chance = 66;

        if (IS_AFFECTED(victim, AFF_BLIND))
                chance /= 2;

        if (IS_AFFECTED(victim, AFF_ARM_TRAUMA))
                chance /= 2;

        if (!primary_eligible || number_percent() >= chance)
        {
                if (IS_NPC(victim) || !CAN_DO(victim, gsn_dual_parry) || !get_eq_char(victim, WEAR_DUAL))
                        return FALSE;

                chance = victim->pcdata->learned[gsn_dual_parry] / 2;

                if (!IS_NPC(ch) && ch->pcdata->learned[gsn_feint] > 0 && number_percent() <= ch->pcdata->learned[gsn_feint])
                        chance -= 10;

                chance += (victim->level - ch->level) * 2;

                if (chance > 66)
                        chance = 66;

                if (IS_AFFECTED(victim, AFF_BLIND))
                        chance /= 2;

                if (number_percent() >= chance)
                        return FALSE;
        }


        if ((!IS_NPC(ch) && !ch->gag)
        ||  (!IS_NPC(victim) && !victim->gag))
                sound_combat_parry_sfx(ch, victim);

        if (victim->class == CLASS_BRAWLER)
        {
                if (!IS_NPC(ch) && !ch->gag)
                {
                        act("<222>$C pre-empts your attack.<0>", ch, NULL, victim, TO_CHAR);
                }

                if (!IS_NPC(victim) && !victim->gag)
                {
                        act("<220>You pre-empt $n's attack.<0>", ch, NULL, victim, TO_VICT);
                }
        }
        else
        {
                if (!IS_NPC(ch) && !ch->gag)
                {
                        act("<222>$C parries your attack.<0>", ch, NULL, victim, TO_CHAR);
                }

                if (!IS_NPC(victim) && !victim->gag)
                {
                        act("<220>You parry $n's attack.<0>", ch, NULL, victim, TO_VICT);
                }
        }

        return TRUE;
}

/*
 * Check for shield block
 */
bool check_shield_block(CHAR_DATA *ch, CHAR_DATA *victim)
{
        int chance;

        if (IS_NPC(victim))
        {
                if (!get_eq_char(victim, WEAR_SHIELD))
                        return FALSE;

                chance = UMIN(60, 2 * victim->level);
        }
        else
        {
                if (!get_eq_char(victim, WEAR_SHIELD))
                        return FALSE;

                if (victim->pcdata->learned[gsn_shield_block] <= 0)
                        return FALSE;

                chance = victim->pcdata->learned[gsn_shield_block] / 2;
        }

        if (!IS_NPC(ch) && ch->pcdata->learned[gsn_feint] > 0 && number_percent() <= ch->pcdata->learned[gsn_feint])
                chance -= 10;

        chance += (victim->level - ch->level) * 2;

        if (IS_AFFECTED(victim, AFF_ARM_TRAUMA))
                chance /= 2;

        if (chance > 66)
                chance = 66;

        if (number_percent() >= chance)
                return FALSE;

        if ((!IS_NPC(ch) && !ch->gag)
        ||  (!IS_NPC(victim) && !victim->gag))
                sound_combat_shield_block_sfx(ch, victim);

        if (!IS_NPC(victim) && !victim->gag)
        {
                act("<51>You block $n's attack with your shield.<0>", ch, NULL, victim, TO_VICT);
        }

        if (!IS_NPC(ch) && !ch->gag)
        {
                act("<87>Your blow bounces off $N's shield.<0>", ch, NULL, victim, TO_CHAR);
        }

        return TRUE;
}

/*
 * Check for arrestor unit
 */
bool check_arrestor_unit(CHAR_DATA *ch, CHAR_DATA *victim, int dt)
{
        OBJ_DATA *turret_unit;

        for (turret_unit = ch->in_room->contents; turret_unit; turret_unit = turret_unit->next_content)
        {
                if (!turret_unit->deleted && turret_unit->item_type == ITEM_ARRESTOR_UNIT)
                        break;
        }

        if (!turret_unit)
                return FALSE;

        if (IS_SPELL(dt) && (!IS_NPC(victim)))
        {
                if (!IS_NPC(victim) && !victim->gag)
                        act("<51>$n's spell is grounded by your $p, which is destroyed.<0>", ch, turret_unit, victim, TO_VICT);

                if (!IS_NPC(ch) && !ch->gag)
                        act("<87>$N's spell is grounded by the $p.<0>", ch, turret_unit, victim, TO_CHAR);

                act("Your $p <316><102><562>M E L T S<563><0> from the overload.<0>", ch, turret_unit, victim, TO_VICT);
                extract_obj(turret_unit);
                return TRUE;
        }
        return FALSE;
}

bool check_driver_unit(CHAR_DATA *ch, CHAR_DATA *victim)
{
        OBJ_DATA *turret_unit;

        for (turret_unit = ch->in_room->contents; turret_unit; turret_unit = turret_unit->next_content)
        {
                if (turret_unit->item_type == ITEM_DRIVER_UNIT)
                        break;
        }

        if (!turret_unit)
                return FALSE;

        if ((!IS_NPC(victim)))
        {
                if (!IS_NPC(victim) && !victim->gag)
                        act("<51>Your $p pounds the ground, unbalancing $n.<0>", ch, turret_unit, victim, TO_VICT);

                if (!IS_NPC(ch) && !ch->gag)
                        act("<87>Your attack is unbalanced by the $p.<0>", ch, turret_unit, victim, TO_CHAR);

                if (--turret_unit->value[0] <= 0)
                {
                        act("Your $p <316><102><562>C R U M P L E S<563><0> from the impacts.<0>", ch, turret_unit, victim, TO_VICT);
                        obj_from_room(turret_unit);
                }
                return TRUE;
        }
        return FALSE;
}

bool check_shield_unit(CHAR_DATA *ch, CHAR_DATA *victim, int dt)
{
        OBJ_DATA *turret_unit;

        for (turret_unit = ch->in_room->contents; turret_unit; turret_unit = turret_unit->next_content)
        {
                if (turret_unit->item_type == ITEM_SHIELD_UNIT)
                        break;
        }

        if (!turret_unit)
                return FALSE;

        if ((number_percent() < 50) && (!IS_NPC(victim)))
        {
                if (!IS_NPC(victim) && !victim->gag)
                {
                        act("<51>$n's attack is blocked by $p.<0>", ch, turret_unit, victim, TO_VICT);
                        act("<87>Your attack is blocked by $p.<0>", ch, turret_unit, victim, TO_CHAR);
                }

                if (--turret_unit->value[0] <= 0)
                {
                        act("Your $p <316><102><562>S H A T T E R S<563><0> under the prolonged attack.<0>", ch, turret_unit, victim, TO_VICT);
                        obj_from_room(turret_unit);
                }
                return TRUE;
        }
        return FALSE;
}

/*
 * Check for JasBlink enabled
 */
bool check_blink(CHAR_DATA *ch, CHAR_DATA *victim)
{
        int chance;

        if (IS_NPC(victim))
        {
                if (!IS_SET(victim->act, ACT_BLINK))
                        return FALSE;

                chance = UMIN(30, UMAX(1, victim->level / 2));
        }
        else
        {
                if (!victim->pcdata->blink)
                        return FALSE;

                chance = victim->pcdata->learned[gsn_blink] / 2;

                if (!chance)
                        return FALSE;
        }

        chance += (victim->level - ch->level) * 2;
        chance = URANGE(1, chance, 66);

        if (number_percent() >= chance)
                return FALSE;

        if (victim->mana < 5)
                return FALSE;

        victim->mana -= 5;

        if (IS_NPC(victim))
        {
                if (!IS_NPC(ch) && !ch->gag)
                {
                        act("<81>$C shimmers and your attack passes right through $M!<0>",
                            ch, NULL, victim, TO_CHAR);
                }

                if (!victim->gag)
                {
                        act("<117>You fade away before $n's attack.<0>",
                            ch, NULL, victim, TO_VICT);
                }
        }
        else
        {
                if (!IS_NPC(ch) && !ch->gag)
                {
                        act("<81>$C shimmers and you miss your attack.<0>",
                            ch, NULL, victim, TO_CHAR);
                }

                if (!victim->gag)
                {
                        act("<117>You fade away before $n's attack.<0>",
                            ch, NULL, victim, TO_VICT);
                }
        }

        return TRUE;
}

/*
 * Check for dodge.
 */
bool check_dodge(CHAR_DATA *ch, CHAR_DATA *victim)
{
        int chance;
        bool attacker_message;
        bool victim_message;

        if (IS_AFFECTED(victim, AFF_HOLD))
                return FALSE;

        if (IS_AFFECTED(victim, AFF_PRONE))
                return FALSE;

        if (!IS_NPC(victim) && (victim->form == FORM_WOLF || victim->form == FORM_DIREWOLF))
                return FALSE;

        if (IS_NPC(victim))
                chance = UMIN(60, 2 * victim->level);
        else
        {
                if (victim->pcdata->learned[gsn_dodge] <= 0)
                        return FALSE;

                chance = victim->pcdata->learned[gsn_dodge] / 2;
        }

        if (!IS_NPC(ch) && ch->pcdata->learned[gsn_feint] > 0 && number_percent() <= ch->pcdata->learned[gsn_feint])
                chance -= 10;

        chance += (victim->level - ch->level) * 2;

        if (chance > 66)
                chance = 66;

        if (IS_AFFECTED(victim, AFF_BLIND))
                chance /= 2;

        if (!can_hear(victim) && !can_see(victim, ch))
                chance = chance * 3 / 4;

        if (IS_AFFECTED(victim, AFF_LEG_TRAUMA))
                chance /= 2;

        if (IS_NPC(victim))
                chance -= mob_spell_stat_penalty(
                    mob_spell_stat_loss(victim, APPLY_DEX));

        if (number_percent() >= chance)
                return FALSE;

        attacker_message = !IS_NPC(ch) && !ch->gag;
        victim_message = victim != ch && !IS_NPC(victim) && !victim->gag;

        if (attacker_message || victim_message)
                sound_combat_dodge_sfx(ch, victim, attacker_message, victim_message);

        if (attacker_message)
                act("<76>$C dodges your attack.<0>", ch, NULL, victim, TO_CHAR);

        if (victim_message)
                act("<113>You dodge $n's attack.<0>", ch, NULL, victim, TO_VICT);

        return TRUE;
}

/*
 * Acrobatics
 */
bool check_acrobatics(CHAR_DATA *ch, CHAR_DATA *victim)
{
        int chance;

        if (IS_AFFECTED(victim, AFF_HOLD))
                return FALSE;

        if (IS_AFFECTED(victim, AFF_PRONE))
                return FALSE;

        if (IS_AFFECTED(victim, AFF_BLIND))
                return FALSE;

        chance = victim->pcdata->learned[gsn_acrobatics] / 3;

        if (!chance)
                return FALSE;

        chance += (victim->level - ch->level) * 2;

        if (IS_AFFECTED(victim, AFF_ARM_TRAUMA))
                chance /= 2;

        if (IS_AFFECTED(victim, AFF_LEG_TRAUMA))
                chance /= 2;

        if (chance > 50)
                chance = 50;

        if (number_percent() >= chance)
                return FALSE;

        if (!IS_NPC(ch) && !ch->gag)
        {
                sound_combat_acrobatics_sfx( ch, victim );
                act("<123>$C evades your attack.<0>", ch, NULL, victim, TO_CHAR);
        }

        if (!victim->gag)
        {
                sound_combat_acrobatics_sfx( ch, victim );
                act("<14>You flip away from $n's attack!<0>", ch, NULL, victim, TO_VICT);
        }

        return TRUE;
}

/*
 * Check aura of fear
 */
bool check_aura_of_fear(CHAR_DATA *ch, CHAR_DATA *victim)
{
        int chance;

        /*
         * ch is the attacker who would be deterred by the victim's aura.
         * Keep this passive check silent to avoid per-attack message spam.
         */
        if (is_mindless(ch))
                return FALSE;

        chance = victim->pcdata->learned[gsn_aura_of_fear] / 3;

        if (!chance)
                return FALSE;

        if (IS_NPC(ch) && IS_SET(ch->act, ACT_OBJECT))
        {
                return FALSE;
        }

        chance += (victim->level - ch->level) * 3;

        if (chance > 66)
                chance = 66;

        chance = supernatural_defence_threshold(
            ch, chance, 2, SUPERNATURAL_FEAR);

        if (number_percent() >= chance)
                return FALSE;

        if (!IS_NPC(ch) && !ch->gag)
        {
                sound_combat_transfix_sfx( ch, victim );
                act("<129>You cower in fear at the sight of $C!<0>", ch, NULL, victim, TO_CHAR);
        }

        if (!victim->gag)
        {
                sound_combat_transfix_sfx( ch, victim );
                act("<93>You terrify $n, preventing $m from attacking!<0>", ch, NULL, victim, TO_VICT);
        }

        return TRUE;
}

void update_pos(CHAR_DATA *victim)
{
        if (victim->hit <= 0 || victim->position == POS_DEAD)
        {
                release_body_wraps(victim);
                release_creature_grips(victim);
        }

        /* Death ends the pair's right even if later healing revives it. */
        if (victim->position == POS_DEAD)
                clear_rescue_retaliation(victim);

        if (IS_SET(victim->act, ACT_UNKILLABLE))
        {
                return;
        }

        if (victim->hit > 0)
        {
                if (victim->position <= POS_STUNNED)
                        victim->position = POS_STANDING;
                return;
        }

        /*
         * Check if mount has died
         */
        if (victim->rider)
        {
                send_to_char("Your mount collapses, throwing you off it!\n\r",
                             victim->rider);
                act("$c collapses, throwing $N off!", victim, NULL,
                    victim->rider, TO_NOTVICT);
                victim->rider->position = POS_RESTING;
                strip_mount(victim->rider);
        }

        /*
         * Check if rider has died
         */
        if (victim->mount)
        {
                act("$c falls from $s mount.", victim, NULL, NULL, TO_ROOM);
                victim->position = POS_RESTING;
                strip_mount(victim);
        }

        if (IS_NPC(victim))
        {
                victim->position = POS_DEAD;
                clear_rescue_retaliation(victim);
                return;
        }

        if (victim->hit < -10)
                victim->position = POS_DEAD;

        else if (victim->hit <= -6)
                victim->position = POS_MORTAL;

        else if (victim->hit <= -3)
                victim->position = POS_INCAP;

        else
                victim->position = POS_STUNNED;

        if (victim->position == POS_DEAD)
                clear_rescue_retaliation(victim);

        return;
}

/*
 * Start fights.
 */
void set_fighting(CHAR_DATA *ch, CHAR_DATA *victim)
{
        char buf[MAX_STRING_LENGTH];
        bool transition;
        bool was_active;

        if (is_noncorporeal_player(ch) || is_noncorporeal_player(victim))
                return;

        if (ch->fighting)
        {
                bug("Set_fighting: already fighting", 0);
                sprintf(buf, "...%s attacking %s at %d",
                        (IS_NPC(ch) ? ch->short_descr : ch->name),
                        (IS_NPC(victim) ? victim->short_descr : victim->name),
                        victim->in_room->vnum);
                bug(buf, 0);
                return;
        }

        transition = ch->combat_stealth_transition;
        ch->combat_stealth_transition = TRUE;

        if (IS_AFFECTED(ch, AFF_SLEEP))
                affect_strip(ch, gsn_sleep);

        if (IS_AFFECTED(ch, AFF_MEDITATE))
        {
                REMOVE_BIT(ch->affected_by, AFF_MEDITATE);
                affect_strip(ch, gsn_meditate);
        }

        /*
         * The case we're trying to protect below is having your summoned/charmed mob
         * that you're grouped with attack an NPC for you, which is permitted. Possibly
         * exploitable, revert if so.  --Owl 26/7/22
         */

        if (ch == victim->master)
        {
                if ((!IS_NPC(ch) && !IS_NPC(victim)) || (!IS_NPC(ch) && IS_NPC(victim)) || (IS_NPC(ch) && !IS_NPC(victim)))
                {
                        stop_follower(victim);
                }
        }

        if (IS_AFFECTED(ch, AFF_INVISIBLE))
        {
                affect_strip(ch, gsn_invis);
                affect_strip(ch, gsn_mass_invis);
                affect_strip_raw_bit(ch, AFF_INVISIBLE);
                if (!IS_AFFECTED(ch, AFF_INVISIBLE))
                        act("$c fades into existence.", ch, NULL, NULL, TO_ROOM);
        }

        if (!IS_NPC(ch) && ch->pcdata->tailing)
        {
                free_string(ch->pcdata->tailing);
                ch->pcdata->tailing = NULL;
        }

        remove_songs(ch);

        if (ch->form != FORM_CHAMELEON)
        {
                if (IS_AFFECTED(ch, AFF_SNEAK) || is_affected(ch, gsn_sneak) || is_affected(ch, gsn_shadow_form))
                {
                        was_active = IS_AFFECTED(ch, AFF_SNEAK) != 0;
                        affect_strip(ch, gsn_sneak);
                        affect_strip(ch, gsn_shadow_form);
                        affect_strip_raw_bit(ch, AFF_SNEAK);
                        if (was_active && !IS_AFFECTED(ch, AFF_SNEAK))
                                act("$c emerges from the shadows.", ch, NULL, NULL, TO_ROOM);
                }

                if (IS_AFFECTED(ch, AFF_HIDE) || is_affected(ch, gsn_hide) || is_affected(ch, gsn_chameleon_power))
                {
                        was_active = IS_AFFECTED(ch, AFF_HIDE) != 0;
                        affect_strip(ch, gsn_hide);
                        affect_strip(ch, gsn_chameleon_power);
                        affect_strip_raw_bit(ch, AFF_HIDE);
                        if (was_active && !IS_AFFECTED(ch, AFF_HIDE))
                                act("$c is revealed from a hidden location.", ch, NULL, NULL, TO_ROOM);
                }
        }

        if (!IS_NPC(ch) && ch->sub_class == SUB_CLASS_WEREWOLF && (ch->rage > 80 || IS_FULL_MOON) && !is_affected(ch, gsn_berserk))
        {
                AFFECT_DATA af;
                send_to_char("\n\r{GYour LUST for <88>blood<0> overwhelms your senses... you go BERSERK!{x\n\r\r", ch);

                af.type = gsn_berserk;
                af.duration = -1;
                af.location = APPLY_HITROLL;
                af.modifier = (ch->level / 4);
                af.bitvector = 0;
                affect_to_char(ch, &af);

                af.location = APPLY_DAMROLL;
                affect_to_char(ch, &af);

                af.location = APPLY_AC;
                af.modifier = ch->level;
                affect_to_char(ch, &af);

                send_to_char("You have gone BERSERK!\n\r", ch);
                act("$c has gone BERSERK!", ch, NULL, NULL, TO_ROOM);
        }

        ch->rescue_retaliation = NULL;
        ch->fighting = victim;
        ch->position = POS_FIGHTING;
        ch->combat_stealth_transition = transition;
        refresh_combat_gear_stealth(ch);
        refresh_combat_gear_stealth(victim);

        /* Send enemy status update to web clients when combat starts */
        if (!IS_NPC(ch) && ch->desc)
                webgate_send_char_enemies_for_desc(ch->desc);
        if (!IS_NPC(victim) && victim->desc)
                webgate_send_char_enemies_for_desc(victim->desc);
}

/*
 * Stop fights.
 */
static void stop_fighting_internal(CHAR_DATA *ch, bool fBoth, bool preserve_unarmed)
{
        CHAR_DATA *fch;
        CHAR_DATA *old_victim = ch->fighting;

        if (!IS_NPC(ch))
        {
                ch->pcdata->rounds = 0;
                ch->pcdata->dam_per_fight = 0;
        }

        for (fch = char_list; fch; fch = fch->next)
        {
                if (fch == ch || (fBoth && fch->fighting == ch))
                {
                        release_body_wraps(fch);
                        fch->rescue_retaliation = NULL;
                        /* Stand combatants knocked down to resting, not sleepers. */
                        if (fch->position == POS_FIGHTING
                        ||  (fch->position == POS_RESTING && fch->fighting))
                                fch->position = POS_STANDING;
                        if (!IS_NPC(fch) && fch->pcdata)
                                fch->pcdata->in_bout = FALSE;
                        fch->fighting = NULL;
                        fch->fear_aura_checked = FALSE;

                        if (is_affected(fch, gsn_berserk))
                                affect_strip(fch, gsn_berserk);

                        if (is_affected(fch, gsn_coil))
                                affect_strip(fch, gsn_coil);

                        /*
                         * Shade - 15.6.22 belongs here
                         */

                        if (!preserve_unarmed && is_affected(fch, gsn_unarmed_combat))
                                affect_strip(fch, gsn_unarmed_combat);

                        update_pos(fch);
                        refresh_combat_gear_stealth(fch);

                        /* Send enemy status update (empty array) to web clients when combat ends */
                        if (!IS_NPC(fch) && fch->desc)
                                webgate_send_char_enemies_for_desc(fch->desc);
                }
        }

        /* The final incoming link may have been cleared after ch's turn. */
        refresh_combat_gear_stealth(ch);
        refresh_combat_gear_stealth(old_victim);
        return;
}

/* Public combat termination always removes combat-only unarmed bonuses. */
void stop_fighting(CHAR_DATA *ch, bool fBoth)
{
        stop_fighting_internal(ch, fBoth, FALSE);
}

/*
 * Departure and character reuse must not preserve rescue rights or leave
 * live characters holding pointers to a departed rescuer. One world-list
 * pass bounds cleanup without allocating or persisting combat state.
 */
void clear_rescue_retaliation(CHAR_DATA *ch)
{
        CHAR_DATA *fch;

        if (!ch)
                return;

        ch->rescue_retaliation = NULL;
        for (fch = char_list; fch; fch = fch->next)
        {
                if (fch->rescue_retaliation == ch)
                        fch->rescue_retaliation = NULL;
        }
}

/* Keep gear suppressed across an existing stop/start opponent change. */
void change_fighting(CHAR_DATA *ch, CHAR_DATA *victim)
{
        bool transition = ch->combat_stealth_transition;

        if (is_noncorporeal_player(ch) || is_noncorporeal_player(victim))
                return;

        ch->combat_stealth_transition = TRUE;
        /* Retargeting continues this fight; keep its unarmed bonuses. */
        stop_fighting_internal(ch, FALSE, TRUE);
        set_fighting(ch, victim);
        ch->combat_stealth_transition = transition;
        refresh_combat_gear_stealth(ch);
}

/* Reviewed body weapons and armour can detach as ordinary loot. */
static bool detach_bodypart_loot(CHAR_DATA *ch, OBJ_DATA *obj)
{
        int category;
        if (!IS_NPC(ch) || !IS_OBJ_STAT(obj, ITEM_BODY_PART)
        || !IS_SET(obj->wear_flags, ITEM_TAKE))
                return FALSE;
        if (obj->item_type == ITEM_WEAPON
        && creature_trait_value(ch, CREATURE_TRAIT_BODY_WEAPON_LOOT) > 0)
                category = 0;
        else if (obj->item_type == ITEM_ARMOR
        && creature_trait_value(ch, CREATURE_TRAIT_BODY_ARMOUR_LOOT) > 0)
                category = 1;
        else
                return FALSE;
        REMOVE_BIT(obj->extra_flags, ITEM_BODY_PART);
        obj->value[category] = 0; /* It is detached loot now, not a body region. */
        return TRUE;
}

/*
 * Make a corpse out of a character.
 */
void make_corpse(CHAR_DATA *ch)
{
        OBJ_DATA *corpse;
        OBJ_DATA *obj;
        OBJ_DATA *obj_next;
        OBJ_DATA *coins;
        ROOM_INDEX_DATA *location;
        char *name;
        char buf[MAX_STRING_LENGTH];
        bool report_eq_falling;
        bool leaves_corpse;

        leaves_corpse = MAKES_CORPSE(ch)
            && !(IS_NPC(ch)
                && creature_trait_value(ch, CREATURE_TRAIT_STONE_DEATH) > 0);

        if (IS_NPC(ch))
        {
                if (ch->pIndexData->vnum == BOT_VNUM)
                        return;

                /*
                 * This longwinded corpse creation routine comes about because
                 * we dont want anything created AFTER a corpse to be placed
                 * INSIDE a corpse.  This had caused crashes from obj_update()
                 * in extract_obj() when the updating list got shifted from
                 * object_list to obj_free.          --- Thelonius (Monk)
                 *
                 * Further altered so that mobs with the BODY_NO_CORPSE form bit set
                 * don't make corpses: all eq falls to the ground.  Gezhp 99.
                 */
                if (IS_SET(ch->act, ACT_OBJECT))
                {
                        corpse = create_object(get_obj_index(OBJ_VNUM_REMAINS), 0, "common", CREATED_NO_RANDOMISER);
                }
                else
                {
                        corpse = create_object(get_obj_index(OBJ_VNUM_CORPSE_NPC), 0, "common", CREATED_NO_RANDOMISER);
                }
                corpse->timer = number_range(10, 20);
                name = ch->short_descr;
                corpse->level = ch->level;

                if ((int64_t)ch->plat + ch->gold + ch->silver + ch->copper > 0)
                {
                        coins = create_money(ch->plat, ch->gold, ch->silver, ch->copper);

                        if (leaves_corpse)
                                obj_to_obj(coins, corpse);
                        else
                                obj_to_room(coins, ch->in_room);

                        ch->plat = ch->gold = ch->silver = ch->copper = 0;
                }
        }

        /* pc corpse */
        else
        {
                name = ch->name;
                corpse = create_object(get_obj_index(OBJ_VNUM_CORPSE_PC), 0, "common", CREATED_NO_RANDOMISER);
                corpse->timer = number_range(90, 100);

                free_string(corpse->name);
                sprintf(buf, "corpse %s", ch->name);
                corpse->name = str_dup(buf);
        }

        /* Keep effective blood and soul restrictions on the remains too. */
        set_corpse_provenance(corpse, ch);

        sprintf(buf, corpse->short_descr, name);
        free_string(corpse->short_descr);
        corpse->short_descr = str_dup(buf);

        sprintf(buf, corpse->description, name);
        free_string(corpse->description);
        corpse->description = str_dup(buf);

        report_eq_falling = FALSE;

        unequip_all_for_removal(ch);

        for (obj = ch->carrying; obj; obj = obj_next)
        {
                obj_next = obj->next_content;
                if (obj->deleted)
                        continue;
                obj_from_char(obj);

                if (IS_SET(obj->extra_flags, ITEM_INVENTORY))
                        extract_obj(obj);

                else if (IS_SET(obj->extra_flags, ITEM_BODY_PART)
                         && !detach_bodypart_loot(ch, obj))
                        extract_obj(obj);

                else if (!IS_NPC(ch) || leaves_corpse)
                        obj_to_obj(obj, corpse);

                else
                {
                        if (report_eq_falling == FALSE)
                        {
                                /* act( "$n's belongings fall to the floor.\n\r", ch, NULL, NULL,
TO_ROOM );
                                report_eq_falling = TRUE; */
                        }
                        obj_to_room(obj, ch->in_room);
                }
        }

        if (IS_NPC(ch))
        {
                if (leaves_corpse)
                        obj_to_room(corpse, ch->in_room);
                else
                        extract_obj(corpse);
        }
        else
        {
                if (ch->level > LEVEL_HERO)
                        obj_to_room(corpse, ch->in_room);

                else if (!(location = get_room_index(ROOM_VNUM_GRAVEYARD_A)))
                {
                        bug("Graveyard A does not exist!", 0);
                        obj_to_room(corpse, ch->in_room);
                }
                else
                        obj_to_room(corpse, location);
        }
}

/*
 * Physical part kinds. Quantity flags share one candidate so that, for
 * example, two-leg and four-leg flags do not create duplicate leg entries.
 * A zero food value denotes an inedible part for the generic prototype.
 */
typedef struct death_part_data
{
        unsigned long int flags;
        int vnum;
        const char *keywords;
        const char *noun;
        const char *one_of; /* We say "one of its feet", but drop a single foot. */
        bool plural;
        int food;
} DEATH_PART_DATA;

static const DEATH_PART_DATA death_parts[] =
{
        { PART_HEAD | PART_MANY_HEAD,
          OBJ_VNUM_SEVERED_HEAD, "head", "head", "heads", FALSE, 0 },
        { PART_HEART,
          OBJ_VNUM_TORN_HEART, "heart", "heart", NULL, FALSE, 0 },
        { PART_ARMS | PART_MANY_ARMS,
          OBJ_VNUM_SLICED_ARM, "arm", "arm", "arms", FALSE, 0 },
        { PART_2_LEGS | PART_3_LEGS | PART_4_LEGS | PART_MANY_LEGS,
          OBJ_VNUM_SLICED_LEG, "leg", "leg", "legs", FALSE, 0 },
        { PART_TAIL | PART_TAILATTACK,
          OBJ_VNUM_SLICED_TAIL, "tail", "tail", NULL, FALSE, 0 },

        { PART_BRAINS, OBJ_VNUM_GENERIC_BODY_PART,
          "brain brains", "brain", "brains", FALSE, 5 },
        { PART_GUTS, OBJ_VNUM_GENERIC_BODY_PART,
          "guts entrails viscera", "entrails", NULL, TRUE, 5 },
        { PART_HANDS, OBJ_VNUM_GENERIC_BODY_PART,
          "hand hands", "hand", "hands", FALSE, 5 },
        { PART_FEET, OBJ_VNUM_GENERIC_BODY_PART,
          "foot feet", "foot", "feet", FALSE, 5 },
        { PART_FINGERS, OBJ_VNUM_GENERIC_BODY_PART,
          "finger fingers", "finger", "fingers", FALSE, 1 },
        { PART_EAR, OBJ_VNUM_GENERIC_BODY_PART,
          "ear ears", "ear", "ears", FALSE, 1 },
        { PART_EYE, OBJ_VNUM_GENERIC_BODY_PART,
          "eye eyes", "eye", "eyes", FALSE, 1 },
        { PART_LONG_TONGUE, OBJ_VNUM_GENERIC_BODY_PART,
          "tongue", "long tongue", "long tongues", FALSE, 3 },
        { PART_EYESTALKS, OBJ_VNUM_GENERIC_BODY_PART,
          "eyestalk eyestalks", "eyestalk", "eyestalks", FALSE, 3 },
        { PART_TENTACLES, OBJ_VNUM_GENERIC_BODY_PART,
          "tentacle tentacles", "tentacle", "tentacles", FALSE, 5 },
        { PART_FINS, OBJ_VNUM_GENERIC_BODY_PART,
          "fin fins", "fin", "fins", FALSE, 2 },
        { PART_WINGS, OBJ_VNUM_GENERIC_BODY_PART,
          "wing wings", "wing", "wings", FALSE, 5 },
        { PART_SCALES | PART_SHARPSCALES, OBJ_VNUM_GENERIC_BODY_PART,
          "scale scales", "scales", NULL, TRUE, 0 },
        { PART_CLAWS, OBJ_VNUM_GENERIC_BODY_PART,
          "claw claws", "claw", "claws", FALSE, 0 },
        { PART_FANGS, OBJ_VNUM_GENERIC_BODY_PART,
          "fang fangs", "fang", "fangs", FALSE, 0 },
        { PART_HORNS, OBJ_VNUM_GENERIC_BODY_PART,
          "horn horns", "horn", "horns", FALSE, 0 },
        { PART_TUSKS, OBJ_VNUM_GENERIC_BODY_PART,
          "tusk tusks", "tusk", "tusks", FALSE, 0 },
        { PART_TRUNK, OBJ_VNUM_GENERIC_BODY_PART,
          "trunk", "trunk", NULL, FALSE, 5 },
        { PART_BEAK, OBJ_VNUM_GENERIC_BODY_PART,
          "beak", "beak", NULL, FALSE, 0 },
        { PART_HAUNCH, OBJ_VNUM_GENERIC_BODY_PART,
          "haunch", "haunch", "haunches", FALSE, 5 },
        { PART_HOOVES, OBJ_VNUM_GENERIC_BODY_PART,
          "hoof hooves", "hoof", "hooves", FALSE, 0 },
        { PART_PAWS, OBJ_VNUM_GENERIC_BODY_PART,
          "paw paws", "paw", "paws", FALSE, 5 },
        { PART_FORELEGS, OBJ_VNUM_GENERIC_BODY_PART,
          "foreleg forelegs", "foreleg", "forelegs", FALSE, 5 },
        { PART_FEATHERS, OBJ_VNUM_GENERIC_BODY_PART,
          "feather feathers", "feathers", NULL, TRUE, 0 },
        { PART_HUSK_SHELL, OBJ_VNUM_GENERIC_BODY_PART,
          "husk shell fragment", "shell fragment", NULL, FALSE, 0 }
};

/*
 * Most anatomy flags tell us a part exists, without saying how many.
 * These exceptions only affect the wording. A zero vnum covers the whole
 * archetype. A specific vnum covers someone like the one-handed prisoner.
 */
static bool death_part_is_one_of(const CHAR_DATA *ch, const DEATH_PART_DATA *part)
{
        static const struct
        {
                const char *archetype;
                int vnum;
                unsigned long int single_parts;
        } singles[] =
        {
                { "cyclops",                   0, PART_EYE },
                { "shelled_eye",               0, PART_EYE },
                { "unicorn",                   0, PART_HORNS },
                { "skeletal_unicorn",          0, PART_HORNS },
                { "ki_rin",                    0, PART_HORNS },
                { "babau",                     0, PART_HORNS },
                { "animated_marble_arm",       0, PART_ARMS | PART_HANDS },
                { "animated_severed_arm",      0, PART_ARMS | PART_HANDS },
                { "animated_marble_leg",       0, PART_2_LEGS | PART_FEET },
                { "animated_severed_foot",     0, PART_FEET },
                { "goblin",                  102, PART_EYE },    /* Ushog */
                { "humanoid_avatar",         914, PART_EYE },    /* Odin */
                { "rhinoceros_beetle",     13600, PART_HORNS },  /* The mud beetle has several. */
                { "human",                 17500, PART_EYE },    /* One-eye the lookout */
                { "human",                 17744, PART_HANDS },  /* Prisoner */
                { "demon",                 25444, PART_EYE | PART_HORNS }, /* One Tusk */
                { "human",                 31217, PART_EYE }     /* Old sailor */
        };
        size_t i;

        if (!part->one_of)
                return FALSE;

        if (part->flags & (PART_HEAD | PART_BRAINS | PART_LONG_TONGUE))
                return IS_SET(ch->body_form, PART_MANY_HEAD) != 0;

        if (!IS_NPC(ch) || !ch->mobspec)
                return TRUE;

        for (i = 0; i < sizeof(singles) / sizeof(singles[0]); i++)
        {
                if (!(part->flags & singles[i].single_parts))
                        continue;
                if (singles[i].vnum
                && (!ch->pIndexData || ch->pIndexData->vnum != singles[i].vnum))
                        continue;
                if (!str_cmp(ch->mobspec, singles[i].archetype))
                        return FALSE;
        }

        return TRUE;
}

/*
 * Use live, already-resolved anatomy. Natural attack parts can also name
 * physical pieces, including non-offensive feathers and shell material.
 * Keep the old default head/heart/limb rules for legacy body definitions.
 */
static unsigned long int death_part_mask(CHAR_DATA *ch)
{
        unsigned long int parts;

        if (!ch || !MAKES_CORPSE(ch)
        || (IS_NPC(ch)
            && creature_trait_value(ch, CREATURE_TRAIT_STONE_DEATH) > 0))
                return 0;

        parts = ch->body_form;

        if (IS_NPC(ch))
                parts |= ch->attack_parts & MOB_ATTACK_PARTS_VALID_MASK;

        if (HAS_HEAD(ch))
                parts |= PART_HEAD;
        if (HAS_HEART(ch))
                parts |= PART_HEART;
        if (HAS_ARMS(ch))
                parts |= PART_ARMS;
        if (HAS_LEGS(ch))
                parts |= PART_2_LEGS;
        if (HAS_TAIL(ch))
                parts |= PART_TAIL;

        return parts;
}

/* Choose one distinct eligible kind, not one roll per flag or limb. */
static const DEATH_PART_DATA *choose_death_part(CHAR_DATA *ch)
{
        unsigned long int parts;
        size_t i;
        int count;
        int choice;

        parts = death_part_mask(ch);
        count = 0;

        for (i = 0; i < sizeof(death_parts) / sizeof(death_parts[0]); i++)
        {
                if (parts & death_parts[i].flags)
                        count++;
        }

        if (count == 0)
                return NULL;

        choice = count == 1 ? 1 : number_range(1, count);

        for (i = 0; i < sizeof(death_parts) / sizeof(death_parts[0]); i++)
        {
                if ((parts & death_parts[i].flags) && --choice == 0)
                        return &death_parts[i];
        }

        return NULL;
}

void show_death_parts(CHAR_DATA *viewer, CHAR_DATA *subject)
{
        unsigned long int parts;
        size_t i;
        bool first;
        bool any;

        if (!viewer || !subject)
                return;

        parts = death_part_mask(subject);
        any = FALSE;

        for (i = 0; i < sizeof(death_parts) / sizeof(death_parts[0]); i++)
        {
                if (parts & death_parts[i].flags)
                {
                        any = TRUE;
                        break;
                }
        }

        if (!any)
                return;

        first = TRUE;
        send_to_char("Death parts:{x {G", viewer);

        for (i = 0; i < sizeof(death_parts) / sizeof(death_parts[0]); i++)
        {
                if (!(parts & death_parts[i].flags))
                        continue;

                if (!first)
                        send_to_char(" ", viewer);

                send_to_char(death_parts[i].noun, viewer);
                first = FALSE;
        }

        send_to_char("{x\n\r", viewer);
}


/* Create a detached object; death_cry() places it after the death message. */
static OBJ_DATA *create_death_part(
    CHAR_DATA *ch,
    const DEATH_PART_DATA *part)
{
        OBJ_INDEX_DATA *index;
        OBJ_DATA *obj;
        const char *name;
        char buf[MAX_STRING_LENGTH];

        if (!ch || !part || !MAKES_CORPSE(ch))
                return NULL;

        index = get_obj_index(part->vnum);

        if (!index)
        {
                bug("Create_death_part: missing object %d.", part->vnum);
                return NULL;
        }

        obj = create_object(index, 0, "common", CREATED_NO_RANDOMISER);

        if (!obj || obj->deleted)
                return NULL;

        name = IS_NPC(ch) ? ch->short_descr : ch->name;
        if (!name || !name[0])
                name = "an unknown creature";

        if (part->vnum == OBJ_VNUM_GENERIC_BODY_PART)
        {
                free_string(obj->name);
                obj->name = str_dup(part->keywords);

                snprintf(buf, sizeof(buf), "the %s of %s", part->noun, name);
                free_string(obj->short_descr);
                obj->short_descr = str_dup(buf);

                snprintf(buf, sizeof(buf),
                         "The %s of %s %s here.", part->noun, name,
                         part->plural ? "lie" : "lies");
                free_string(obj->description);
                obj->description = str_dup(buf);

                obj->item_type = part->food > 0 ? ITEM_FOOD : ITEM_TRASH;
                obj->value[0] = part->food;
                obj->value[1] = 0;
                obj->value[2] = 0;
                obj->value[3] = 0;
                obj->cost = 0;
        }
        else
        {
                /* Preserve the five existing body-part object formats. */
                snprintf(buf, sizeof(buf), obj->short_descr, name);
                free_string(obj->short_descr);
                obj->short_descr = str_dup(buf);

                snprintf(buf, sizeof(buf), obj->description, name);
                free_string(obj->description);
                obj->description = str_dup(buf);
        }

        obj->timer = number_range(4, 7);
        obj->timermax = obj->timer;
        SET_BIT(obj->extra_flags, ITEM_BODY_PART);

        if (IS_UNDEAD(ch))
                SET_BIT(obj->extra_flags, ITEM_UNDEAD);
        else
                REMOVE_BIT(obj->extra_flags, ITEM_UNDEAD);

        if (IS_INORGANIC(ch))
        {
                obj->item_type = ITEM_TRASH;
                memset(obj->value, 0, sizeof(obj->value));
        }

        return obj;
}

/* Resolve once so the death room and its neighbours hear the same cue. */
static const char *death_sound_key(CHAR_DATA *ch, const CREATURE_DEATH_MESSAGE *death)
{
        if (!IS_NPC(ch))
                return NULL;

        if (death)
        {
                char key[MAX_INPUT_LENGTH];
                const sound_event_def *event;

                snprintf(key, sizeof(key), "sfx.combat.mobdeath.%s", death->name);
                event = sound_event_lookup(key);
                if (event && event->files[0] && event->files[0][0])
                        return event->key;
        }

        return IS_INORGANIC(ch) ? "sfx.combat.mobdeath.2" : "sfx.combat.mobdeath.1";
}

/*
 * Improved Death_cry contributed by Diavolo.
 * Modified to comply with mobile body_form value.  Gezhp 99.
 * Modified to produce more parts for mob archetypes, etc.  Owl 26.
 */
void death_cry(CHAR_DATA *ch)
{
        const CREATURE_DEATH_MESSAGE *death;
        const char *sound_key;
        const DEATH_PART_DATA *part;
        OBJ_DATA *body_part = NULL;
        const char *message;
        const char *nearby;
        char msg[MAX_STRING_LENGTH];
        int door;
        bool audible_only = FALSE;

        /* The shared death hook owns stone collapse, without blood or body parts. */
        if (IS_NPC(ch)
        && creature_trait_value(ch, CREATURE_TRAIT_STONE_DEATH) > 0)
                return;

        death = creature_death_message(ch);
        sound_key = death_sound_key(ch, death);
        nearby = IS_NPC(ch) ? "You hear something's death cry."
                            : "You hear someone's death cry.";

        if (death)
        {
                message = death->room;
                nearby = death->nearby;
        }
        else if (IS_NPC(ch) && (IS_INORGANIC(ch) || IS_SET(ch->act, ACT_OBJECT)))
        {
                if (!MAKES_CORPSE(ch))
                {
                        message = "Every trace of $n vanishes.";
                        nearby = "You hear a faint sound, then silence.";
                }
                else if (IS_HUGE(ch))
                        message = "The huge structure of $n crashes down around you... SHATTERED.";
                else
                        message = "$c falls to pieces in front of you... RUINED.";
        }
        else if (!MAKES_CORPSE(ch))
                message = "$c withers and dissolves into nothing.";
        else if (IS_HUGE(ch))
                message = "The huge body of $n convulses and falls still… DEAD.";
        else
                message = "$c slumps before you... DEAD.";

        /* Keep the same chance of dropping a part, even with a custom message. */
        switch (number_bits(4))
        {
        case 0:
                if (!death && has_blood(ch) && MAKES_CORPSE(ch))
                        message = "$c collapses, blood leaking from many horrible wounds.";
                break;

        case 1:
                if (!death && CAN_SPEAK(ch))
                {
                        message = "You hear a horrible death cry from $n.";
                        audible_only = TRUE;
                }
                break;

        case 2:
                if (!death && has_blood(ch) && MAKES_CORPSE(ch))
                        message = "Hot blood from $n splatters your body.";
                break;

        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
                part = choose_death_part(ch);

                if (part)
                {
                        body_part = create_death_part(ch, part);

                        if (body_part)
                        {
                                const char *prefix = "";
                                const char *noun = part->noun;

                                if (death_part_is_one_of(ch, part))
                                {
                                        prefix = "one of ";
                                        noun = part->one_of;
                                }
                                else if (part->flags == PART_HUSK_SHELL)
                                {
                                        prefix = "a fragment of ";
                                        noun = "shell";
                                }

                                if (death)
                                        snprintf(msg, sizeof(msg),
                                            "%s  You see %s$s %s fall clear.",
                                            death->room, prefix, noun);
                                else
                                        snprintf(msg, sizeof(msg),
                                            "As $n perishes, %s$s %s %s separated from $s body.",
                                            prefix, noun, part->plural ? "are" : "is");
                                message = msg;
                        }
                }
                break;

        case 8:
                if (!death && MAKES_CORPSE(ch)
                &&  HAS_HEAD(ch)
                &&  !IS_INORGANIC(ch)
                &&  IS_SET(ch->body_form, PART_BRAINS))
                {
                        if (IS_SET(ch->body_form, PART_MANY_HEAD))
                                message = "One of $n's heads splits apart, revealing a brain.";
                        else
                                message = "The head of $n splits apart, revealing $s brain.";
                }
                break;
        }
        act(message, ch, NULL, NULL, audible_only ? TO_HEARING : TO_ROOM);
        if (sound_key)
                sound_mobdeath_room_key(ch->in_room, sound_key, 40);

        if (body_part)
                obj_to_room(body_part, ch->in_room);

        if (!IS_NPC(ch) && !CAN_SPEAK(ch))
                return;

        for (door = 0; door < 6; door++)
        {
                EXIT_DATA *passage = ch->in_room->exit[door];

                if (!passage || !passage->to_room || passage->to_room == ch->in_room)
                        continue;

                act_at_room(nearby, ch, NULL, NULL, TO_HEARING, passage->to_room);
                if (sound_key)
                        sound_mobdeath_room_key(passage->to_room, sound_key, 40);
        }
}

void raw_kill(CHAR_DATA *ch, CHAR_DATA *victim, bool corpse)
{
        raw_kill_internal(ch, victim, corpse, FALSE);
}

/* Arena deaths pass through Purgatory on the way to the graveyard. */
static void raw_kill_internal(CHAR_DATA *ch, CHAR_DATA *victim, bool corpse, bool arena)
{
        AFFECT_DATA prayers[100];
        AFFECT_DATA *paf;
        int prayer_count = 0;

        clear_drained_condition(victim);
        stop_fighting(victim, TRUE);

        /* if the victim has been swallowed and the ch makes no corpse, strip
         victim swallow effects */

        if ((IS_AFFECTED(victim, AFF_SWALLOWED)) && (!MAKES_CORPSE(ch)))
        {
                strip_swallow(victim);
        }

        if (ch != victim)
                mprog_death_trigger(victim);
        if (victim->deleted || !victim->in_room)
                return;

        /* This is a death property, independent of a mob's active specials. */
        if (IS_NPC(victim) && !victim->deleted && victim->in_room
        &&  creature_trait_value(victim, CREATURE_TRAIT_STONE_DEATH) > 0)
        {
                act("$c turns to stone, then crumbles into dust.",
                    victim, NULL, NULL, TO_ROOM);
                sound_mobdeath_room_key(victim->in_room, "sfx.combat.mobdeath.2", 40);
        }

        /* Disintegration can kill without leaving a corpse. The disc
         * still gives up its load here, before the character moves. */
        OBJ_DATA *disc = get_eq_char(victim, WEAR_FLOAT);
        if (is_floating_disc(disc))
        {
                act("$p fades away.", victim, disc, NULL, TO_ROOM);
                spill_floating_disc(disc, victim->in_room);
                extract_obj(disc);
        }

        if (corpse)
        {
                if (ch != victim)
                        warp_stone_loot(victim);
                make_corpse(victim);
        }

        /* The corpse owns any loot. Save only the fallen companion. */
        pet_died(victim);

        /*
         * Need to remember prayer effects because we want to
         * call reset_char_stats, wipe the slate clean and add them back;
         * reseting stats helps fix occasional stat weirdness (this is a
         * good thing :)
         */
        for (paf = victim->affected; paf; paf = paf->next)
        {
                if (!IS_NPC(victim) && !paf->deleted && effect_is_prayer(paf))
                {
                        prayers[prayer_count++] = *paf;
                }

                affect_remove(victim, paf);
        }

        victim->affected_by = 0;

        if (IS_NPC(victim))
        {
                if (ch->level - victim->level < 11)
                {
                        victim->pIndexData->killed++;
                        kill_table[URANGE(0, victim->level, MAX_LEVEL - 1)].killed++;
                }

                extract_char(victim, TRUE);
                return;
        }

        extract_char(victim, FALSE);
        reset_char_stats(victim);

        while (prayer_count)
                affect_to_char(victim, &prayers[--prayer_count]);

        victim->pcdata->killed += 1;
        /* Save the same final room that the player actually reaches. */
        if (arena)
        {
                if (victim->fighting)
                        stop_fighting(victim, TRUE);
                exploration_move(victim, get_room_index(ROOM_VNUM_GRAVEYARD_A), TRIP_RESPAWN, -1);
        }
        else
                exploration_arrive(victim, TRIP_RESPAWN);

        /* Save the survivor and the owner's final room together. */
        pet_retreat(victim);
        save_char_obj(victim);
}

/* A remote fall credits its live cause, never the cause's unrelated room group. */
static void group_gain_internal(CHAR_DATA *ch, CHAR_DATA *victim,
                                CHAR_DATA *follower, bool solo,
                                bool survivors_only)
{
        CHAR_DATA *gch;
        ROOM_INDEX_DATA *room;
        char buf[MAX_STRING_LENGTH];
        int members;
        int npc_members;
        bool companion_kill = pet_owner(follower) != NULL;
        bool eligible_follower = FALSE;
        int pc_members;
        int grxp;
        int xp;
        int tlevel;
        int level_dif;
        int fame;
        int total_xp;
        int total_message;

        /*
         * Monsters don't get kill xp's or alignment changes.
         * P-killing doesn't help either.
         * Dying of mortal wounds or poison doesn't give xp to anyone!
         * Summoned mobs will not reward xp either.
         */
        if (IS_NPC(ch) || !IS_NPC(victim) || IS_SET(victim->act, ACT_DIE_IF_MASTER_GONE) || IS_SET(victim->act, ACT_NO_EXPERIENCE))
        {
                return;
        }

        /* A pet's ordinary kill only rewards a master at the kill location. */
        if (follower && (!ch->in_room || ch->in_room != victim->in_room
            || is_noncorporeal_player(ch)))
        {
                return;
        }

        room = survivors_only ? victim->in_room : ch->in_room;
        if (survivors_only && (!room || ch->deleted || victim->deleted))
                return;

        tlevel = 0;
        members = 0;
        npc_members = 0;
        pc_members = 0;

        /* Phased players stay grouped without changing combat reward shares. */
        for (gch = solo ? ch : room->people; gch;
             gch = solo ? NULL : gch->next_in_room)
        {
                if (is_noncorporeal_player(gch))
                        continue;

                if (survivors_only && (gch->deleted || gch->in_room != room))
                        continue;

                /* Companions share the split even without GROUP. Count each
                 * body once, including casualties in a simultaneous kill. */
                CHAR_DATA *owner = pet_owner(gch);
                bool grouped = is_same_group(gch, ch);
                if (grouped || (owner && owner->in_room == room
                    && !is_noncorporeal_player(owner) && is_same_group(owner, ch)))
                {
                        tlevel += gch->level;
                        members++;

                        if (IS_NPC(gch))
                        {
                                npc_members++;
                                if (companion_kill ? gch == follower : grouped)
                                        eligible_follower = TRUE;
                        }
                        else
                        {
                                pc_members++;
                        }
                }
        }

        /* An automatic pet share mustn't qualify an unrelated ungrouped
         * follower for a kill. Keep the existing grouped NPC rule for them. */
        if (follower && !eligible_follower)
                return;

        if (members == 0 || tlevel <= 0)
                return;

        for (gch = solo ? ch : room->people; gch;
             gch = solo ? NULL : gch->next_in_room)
        {
                OBJ_DATA *obj;
                OBJ_DATA *obj_next;
                total_xp = 0;
                total_message = 0;

                if (is_noncorporeal_player(gch))
                        continue;

                if (survivors_only
                    && (gch->deleted || gch->position == POS_DEAD
                        || gch->in_room != room))
                        continue;

                if (!is_same_group(gch, ch))
                        continue;

                if (IS_NPC(gch))
                        continue;

                /* No fancy grouping tricks thanks! - Shade */

                level_dif = ch->level - gch->level;

                if (level_dif > 11 || level_dif < -11)
                        continue;

                level_dif = victim->level - gch->level;
                fame = 0;
                if (gch->pcdata->rounds > 1)
                        gch->pcdata->rounds = 1;

                /* print out damage per round - Brutus
                sprintf(buf, "Damage Per Round (DPR): %s", get_dpr(gch->pcdata->dam_per_fight/gch->pcdata->rounds));
                send_to_char(buf, gch);
                if (gch->level > 50)
                {
                sprintf(buf, "%d\n\r", gch->pcdata->dam_per_fight/gch->pcdata->rounds);
                send_to_char(buf, gch);
                }
                else {
                sprintf(buf, "\n\r");
                send_to_char(buf, gch);
                }
                gch->pcdata->rounds = 0;
                gch->pcdata->dam_per_fight = 0; */

                /*
                  Test below to stop people exploiting flee when fighting unkillable mobs.
                   -- Owl 1/10/23
                */

                if ((level_dif > -6 && gch->pcdata->dam_bonus) && (!IS_SET(victim->act, ACT_UNKILLABLE)))
                {
                        if (gch->level < LEVEL_HERO)
                        {
                                sprintf(buf, "The damage you caused gains you %d experience.\n\r",
                                        gch->pcdata->dam_bonus);
                                send_to_char(buf, gch);
                                gain_exp(gch, gch->pcdata->dam_bonus);
                                total_xp += gch->pcdata->dam_bonus;
                                total_message = 1;
                        }
                        gch->pcdata->dam_bonus = 0;
                }

                xp = xp_compute(gch, victim) * gch->level / tlevel;

                if (level_dif < -5)
                        xp = victim->level * 10;

                log_string(ch->name);
                log_string(gch->name);

                if (gch->level < LEVEL_HERO)
                {
                        if (IS_SET(victim->act, ACT_OBJECT))
                        {
                                sprintf(buf, "You receive %d experience points for its destruction.\n\r", xp);
                        }
                        else
                        {
                                sprintf(buf, "You receive %d experience points for the kill.\n\r", xp);
                        }
                        send_to_char(buf, gch);
                }
                gch->pcdata->kills++;
                if (gch->level < LEVEL_HERO)
                {
                        gain_exp(gch, xp);
                        total_xp += xp;
                }

                if (!IS_SET(gch->status, PLR_KILLER) && ((IS_SET(victim->act, ACT_IS_FAMOUS) && level_dif > -10) || level_dif > 5) && !IS_SET(victim->act, ACT_LOSE_FAME))
                {
                        fame = UMAX(1, victim->level / (5 * members));

                        if (get_mob_exp_modifier(victim) < 100)
                                fame /= 2;

                        if (gch->level >= LEVEL_HERO
                        ||  !(gch->exp == (level_table[gch->level].exp_total - 1) && !check_questpoints_allow_level_gain(gch, FALSE)))
                        {
                                sprintf(buf, "{YFor your heroic actions, you gain %d fame!{x\n\r", fame);
                                send_to_char(buf, gch);
                                gch->pcdata->fame += fame;
                                check_fame_table(gch);
                        }
                }

                /*
                 * Shouldn't get grouping xp bonus if the number of npcs you're grouped
                 * with are >= the number of PCs in your group.
                 */

                if (members > 1 && pc_members > npc_members)
                {
                        if (gch->level < LEVEL_HERO)
                        {
                                grxp = (xp / 4) * members;

                                if (fame)
                                        grxp *= 1.5;

                                sprintf(buf, "You get a grouping bonus of %d experience points.\n\r", grxp);
                                send_to_char(buf, gch);
                                gain_exp(gch, grxp);
                                total_xp += grxp;
                        }

                        /*
                         * Shade 22.3.22
                         *
                         * Grouping support bonus
                         *
                         * The aim is to give a little boost to casters doing defensive and otherwise useful spells but not damage which gives XP.  Help lower level
                         * casters who won't do a lot of damage relative to someone tanking for them.
                         *
                         * group_support_bonus is incremented in most defensive/support spells and some non damaging skills / spells eg Trap, Web, Faerie Fire
                         *
                         */

                        if (gch->pcdata->group_support_bonus > 0)
                        {
                                if (gch->level < LEVEL_HERO)
                                {
                                        /*
                                         * Starting point - let's try 33% xp bonus per helpful action
                                         */

                                        grxp = (xp / 3) * gch->pcdata->group_support_bonus;

                                        /*
                                         * So players will figure out how to abuse this I'm sure so let's cap it
                                         */

                                        if (grxp > (2 * xp))
                                        {
                                                sprintf(buf, "Capping max group bonus for %s", gch->name);
                                                log_string(buf);
                                                grxp = 2 * xp;
                                        }

                                        sprintf(buf, "For supporting your group, you gain %d bonus experience points.\n\r", grxp);
                                        send_to_char(buf, gch);
                                        gain_exp(gch, grxp);
                                        total_xp += grxp;
                                }

                                gch->pcdata->group_support_bonus = 0;
                        }
                }

                /*
                 * Shade 10.5.22 - add total XP
                 */

                if (total_message)
                {

                        sprintf(buf, "{WYou gained a total of %d experience points!{x\n\r", total_xp);
                        send_to_char(buf, gch);
                        total_xp = 0;
                        total_message = 0;
                }

                if (IS_SET(victim->act, ACT_LOSE_FAME))
                {
                        fame = victim->level / 2;
                        sprintf(buf, "{RFor your cowardly actions, you lose %d fame!{x\n\r", fame);
                        send_to_char(buf, gch);
                        gch->pcdata->fame -= fame;
                        check_fame_table(gch);
                }

                if (gch->sub_class == SUB_CLASS_WEREWOLF)
                {
                        int gain = number_range(2, 5);
                        gch->rage -= UMIN(gain, gch->rage);
                }

                /*
                 * Shade 15.6.22
                 *
                 * This should be in stop_fighting
                 *        affect_strip(gch, gsn_unarmed_combat);
                 * */

                if (gch->pcdata->questmob == victim->pIndexData->vnum)
                {
                        send_to_char("\n\rYou have almost completed your QUEST!\n\r"
                                     "Return to the questmaster before your time runs out!\n\r\n\r",
                                     gch);
                        gch->pcdata->questmob = -1;
                }

                if (!IS_SET(gch->in_room->room_flags, ROOM_SAFE) || IS_SET(gch->in_room->area->area_flags, AREA_FLAG_SAFE))
                {
                        if (gch->pcdata->deity_patron > -1)
                        {
                                int reward;

                                if (level_dif < -9)
                                        reward = 0;
                                else if (level_dif < -4)
                                        reward = 2;
                                else if (level_dif < 5)
                                        reward = 4;
                                else if (level_dif < 10)
                                        reward = 6;
                                else
                                        reward = 8;

                                SET_DEITY_TYPE_TIMER(gch, DEITY_TYPE_PEACEFUL, 5);
                                SET_DEITY_TYPE_TIMER(gch, DEITY_TYPE_CHAOTIC, -2);
                                SET_DEITY_TYPE_TIMER(gch, DEITY_TYPE_WARLIKE, -1 - reward);
                                SET_DEITY_PERSONALITY_TIMER(gch, DEITY_PERSONALITY_JUDGEMENTAL, 4 - reward);
                                SET_DEITY_PERSONALITY_TIMER(gch, DEITY_PERSONALITY_PROUD, 4 - reward);
                                SET_DEITY_PERSONALITY_TIMER(gch, DEITY_PERSONALITY_PROTECTIVE, 4 - reward);
                        }
                }
                else
                {
                        SET_DEITY_TYPE_TIMER(gch, DEITY_TYPE_LAWFUL, 40);
                }

                /*
                 *  Check whether incompatibly aligned or poisoned items should be dropped
                 */
                for (obj = gch->carrying; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;

                        if (obj->deleted)
                                continue;

                        if (obj->wear_loc == WEAR_NONE)
                                continue;

                        if ((IS_OBJ_STAT(obj, ITEM_ANTI_EVIL) && IS_EVIL(gch)) || (IS_OBJ_STAT(obj, ITEM_ANTI_GOOD) && IS_GOOD(gch)) || (IS_OBJ_STAT(obj, ITEM_ANTI_NEUTRAL) && IS_NEUTRAL(gch)) || (IS_SET(obj->extra_flags, ITEM_POISONED) && (!can_use_poison_weapon(gch))))
                        {
                                act("{YYou are zapped by $p and drop it.{x", gch, obj, NULL, TO_CHAR);
                                act("{Y$c is zapped by $p and drops it.{x", gch, obj, NULL, TO_ROOM);
                                obj_from_char(obj);
                                obj_to_room(obj, gch->in_room);
                                /* Unequipping can also drop the cached next weapon. */
                                obj_next = gch->carrying;
                        }
                }
        }
}

/*
 * XPC_MARK
 *
 * Compute xp for a kill.
 * Also adjust alignment of killer.
 * Edit this function to change xp computations.
 */
int xp_compute(CHAR_DATA *gch, CHAR_DATA *victim)
{
        int xp;
        int align_delta;
        int align_mod = 0;
        int extra;
        int level;
        int number;

        xp = (victim->level + 10) * (victim->level + 10);
        xp -= URANGE(-4, gch->level - victim->level, 11) * 3 * (victim->level + 10);
        /*
         * Apply the combined existing and archetype XP percentage once.
         */
        xp *= get_mob_exp_modifier(victim);
        xp /= 100;

        align_delta = gch->alignment - victim->alignment;

        if (align_delta > 500 || align_delta < -500)
        {
                if (IS_NEUTRAL(victim) || IS_NEUTRAL(gch))
                        align_mod = align_delta / 20;
                else
                        align_mod = align_delta / 10;

                if ((IS_GOOD(gch) && IS_EVIL(victim)) || (IS_EVIL(gch) && IS_GOOD(victim)) || (IS_NEUTRAL(gch) && !IS_NEUTRAL(victim)))
                {
                        xp += xp / 4;
                }
        }
        else
        {
                align_mod = -gch->alignment / 8;
        }
        gch->alignment = URANGE(-1000, gch->alignment + align_mod, 1000);

        /*
         * Adjust for popularity of target:  unless pc
         *   -1/8 for each target over  'par' (down to - 50%)
         *   +1/8 for each target under 'par' (up to + 12.5%)
         */

        if (!IS_NPC(victim))
                return xp / 2;

        level = URANGE(0, victim->level, MAX_LEVEL - 1);
        number = UMAX(1, kill_table[level].number);
        extra = victim->pIndexData->killed - kill_table[level].killed / number;

        xp -= xp * URANGE(-1, extra, 4) / 8;
        xp = number_range(xp * 0.9, xp * 1.1);
        xp = UMAX(10 * victim->level, xp);

        return xp;
}

void dam_message(CHAR_DATA *ch,
                 CHAR_DATA *victim,
                 int dam,
                 int dt,
                 bool poison,
                 bool crit,
                 RESISTANCE_RESULT resistance_result)
{
        static char *const attack_table[] =
            {
                "hit", /* 0 */
                "slice",
                "stab",
                "slash",
                "whip",
                "claw", /* 5 */
                "blast",
                "pound",
                "crush",
                "grep",
                "bite", /* 10 */
                "pierce",
                "suction",
                "chop",
                "rake",
                "swipe", /* 15 */
                "sting",
                "scoop",
                "mash",
                "hack"};

        const char *vs;
        const char *vp;
        const char *attack;
        char buf[MAX_STRING_LENGTH];
        char buf1[256];
        char buf2[256];
        char buf3[256];
        char buf4[256];
        char buf5[256];
        char buf9[256];
        char punct;

                /*
         * The attack successfully connected, but the target was immune.
         * Handle this before zero damage is translated into the normal
         * "miss" verb and miss sound.
         */
        if (resistance_result == RES_RESULT_IMMUNE)
        {
                if (dt >= 0 && dt < MAX_SKILL)
                {
                        attack = skill_table[dt].noun_damage;
                }
                else if (dt >= TYPE_HIT
                     &&  dt < TYPE_HIT
                              + sizeof(attack_table)
                                / sizeof(attack_table[0]))
                {
                        attack = attack_table[dt - TYPE_HIT];
                }
                else
                {
                        attack = "attack";
                }

                if (!attack || attack[0] == '\0')
                        attack = "attack";

                /*
                 * Use a low-tier impact sound rather than the miss sound for
                 * ordinary weapon and unarmed attacks.
                 */
                if (dt == gsn_shoot)
                {
                        sound_combat_hit_sfx(
                            ch,
                            victim,
                            1,
                            TYPE_BOW_HIT);
                }
                else if (dt >= TYPE_HIT)
                {
                        sound_combat_hit_sfx(
                            ch,
                            victim,
                            1,
                            dt);
                }

                if (victim != ch)
                {
                        if (dt == TYPE_HIT)
                        {
                                strcpy(
                                    buf1,
                                    "{WYou strike $N, but $E is immune "
                                    "to your attack.{x");

                                strcpy(
                                    buf2,
                                    "{W$c strikes you, but you are immune "
                                    "to the attack.{x");

                                strcpy(
                                    buf3,
                                    "{W$c strikes $N, but the attack has "
                                    "no effect.{x");
                        }
                        else
                        {
                                sprintf(
                                    buf1,
                                    "{WYour %s connects with $N, but $E "
                                    "is immune to your attack.{x",
                                    attack);

                                sprintf(
                                    buf2,
                                    "{W$c's %s connects with you, but you "
                                    "are immune to the attack.{x",
                                    attack);

                                sprintf(
                                    buf3,
                                    "{W$c's %s connects with $N, but has "
                                    "no effect.{x",
                                    attack);
                        }

                        act(buf1, ch, NULL, victim, TO_CHAR);
                        act(buf2, ch, NULL, victim, TO_VICT);
                        act(buf3, ch, NULL, victim, TO_NOTVICT);
                }
                else
                {
                        if (dt == TYPE_HIT)
                        {
                                strcpy(
                                    buf4,
                                    "{WYou strike yourself, but are immune "
                                    "to your own attack.{x");

                                strcpy(
                                    buf5,
                                    "{W$c strikes $mself, but is "
                                    "unharmed.{x");
                        }
                        else
                        {
                                sprintf(
                                    buf4,
                                    "{WYour %s affects you, but you are "
                                    "immune to it.{x",
                                    attack);

                                sprintf(
                                    buf5,
                                    "{W$c's %s affects $m, but has no "
                                    "effect.{x",
                                    attack);
                        }

                        act(buf4, ch, NULL, victim, TO_CHAR);
                        act(buf5, ch, NULL, victim, TO_ROOM);
                }

                return;
        }

        vs = get_damage_string(dam, TRUE);
        vp = get_damage_string(dam, FALSE);

        punct = (dam <= 24) ? '.' : '!';

        if ((crit) && (dam > 0))
                sprintf(buf9, " {W*CRITICAL HIT*{x");
        else
        {
                *buf9 = '\0';
        }

        if ( dam > 0 )
        {
                if ( dt == gsn_shoot )
                        sound_combat_hit_sfx( ch, victim, dam, TYPE_BOW_HIT );
                else if ( dt >= TYPE_HIT )
                        sound_combat_hit_sfx( ch, victim, dam, dt );
        }

        if ( dt == TYPE_HIT )
        {
                /* Combat gagging level 2 now gags 'misses' -- Owl */

                if (dam > 0 || ch->gag < 2)
                        sprintf(buf1, "You %s $N%c", vs, punct);
                else
                        *buf1 = '\0';

                strcat(buf1, buf9);

                /*
                 * Shade 10.5.2022 - make you getting hit stand out more, help when a lot of room spam
                 */

                if (dam > 0)
                        sprintf(buf2, "{W$c %s {Wyou%c{x", vp, punct);
                else
                        sprintf(buf2, "$n %s you%c", vp, punct);

                sprintf(buf3, "$n %s $N%c", vp, punct);
                sprintf(buf4, "You %s yourself%c", vs, punct);
                sprintf(buf5, "$n %s $mself%c", vp, punct);
        }
        else
        {
                if (dt >= 0 && dt < MAX_SKILL)
                        attack = skill_table[dt].noun_damage;

                else if (dt >= TYPE_HIT && dt < TYPE_HIT + sizeof(attack_table) / sizeof(attack_table[0]))
                        attack = attack_table[dt - TYPE_HIT];
                else
                {
                        sprintf(buf, "Dam_message: bad dt %d caused by %s.", dt,
                                ch->name);
                        bug(buf, 0);
                        dt = TYPE_HIT;
                        attack = attack_table[0];
                }

                /*
                 * Shade 10.5.2022 - make you getting hit stand out more, help when a lot of room spam
                 */

                if (dt > TYPE_HIT && poison)
                {
                        sprintf(buf1, "Your poisoned %s %s $N%c", attack, vp, punct);

                        if (dam > 0)
                                sprintf(buf2, "{W$c's poisoned %s %s {x{Wyou%c{x", attack, vp, punct);
                        else
                                sprintf(buf2, "$c's poisoned %s %s you%c", attack, vp, punct);

                        sprintf(buf3, "$c's poisoned %s %s $N%c", attack, vp, punct);
                        sprintf(buf4, "Your poisoned %s %s you%c", attack, vp, punct);
                        sprintf(buf5, "$c's poisoned %s %s $n%c", attack, vp, punct);
                }

                else
                {
                        sprintf(buf1, "Your %s %s $N%c", attack, vp, punct);
                        strcat(buf1, buf9);

                        if (dam > 0)
                        {
                                sprintf(buf2, "$c's %s %s you%c", attack, vp, punct);
                                strcat(buf2, buf9);
                        }
                        else
                        {
                                sprintf(buf2, "$c's %s %s you%c", attack, vp, punct);
                                strcat(buf2, buf9);
                        }
                        sprintf(buf3, "$c's %s %s $N%c", attack, vp, punct);
                        sprintf(buf4, "Your %s %s you%c", attack, vp, punct);
                        sprintf(buf5, "$c's %s %s $n%c", attack, vp, punct);
                        strcat(buf3, buf9);
                        strcat(buf4, buf9);
                        strcat(buf5, buf9);
                }
        }

        if (dam <= 0)
                sound_combat_miss_sfx(ch, victim,
                                      victim == ch ? buf4[0] != '\0' : buf1[0] != '\0');

        if (victim != ch)
        {
                act(buf1, ch, NULL, victim, TO_CHAR);
                act(buf2, ch, NULL, victim, TO_VICT);
                act(buf3, ch, NULL, victim, TO_NOTVICT);
        }
        else
        {
                act(buf4, ch, NULL, victim, TO_CHAR);
                act(buf5, ch, NULL, victim, TO_ROOM);
        }

        return;
}

/* Keep offhand-first selection and item protections on the same weapon. */
static OBJ_DATA *disarm_weapon(CHAR_DATA *victim)
{
        OBJ_DATA *obj = get_eq_char(victim, WEAR_DUAL);

        return obj ? obj : get_eq_char(victim, WEAR_WIELD);
}

/*
 * Disarm a creature.
 * Caller must check for successful attack.
 */
void disarm(CHAR_DATA *ch, CHAR_DATA *victim)
{
        OBJ_DATA *obj;
        int chance;

        if (!(obj = disarm_weapon(victim)))
                return;

        if (!check_blind(ch))
                return;

        if (IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
        {
                send_to_char("<39>A powerful enchantment prevents you from disarming anyone here.<0>\n\r", ch);
                return;
        }

        if (IS_SET(obj->extra_flags, ITEM_BODY_PART))
        {
                act("That is part of $N's body!", ch, NULL, victim, TO_CHAR);
                if (!victim->gag)
                        act("$n attempts to disarm you but your body parts decline to be removed!",
                            ch, NULL, victim, TO_VICT);
                return;
        }

        if (!get_attack_weapon(ch, WEAR_WIELD) && number_bits(1) == 0)
                return;

        if (!IS_NPC(victim) && CAN_DO(victim, gsn_grip))
        {
                chance = (IS_NPC(victim) ? victim->level : victim->pcdata->learned[gsn_grip]);

                if (number_percent() < chance)
                {
                        act("$N holds the weapon tight!", ch, NULL, victim, TO_CHAR);
                        act("$n attempts to disarm you but you grip your weapon tight!",
                            ch, NULL, victim, TO_VICT);
                        return;
                }
        }

        if (!IS_NPC(victim) && IS_SET(obj->ego_flags, EGO_ITEM_CHAINED))
        {
                chance = (IS_NPC(victim) ? victim->level : victim->pcdata->learned[gsn_weaponchain]);

                if (number_percent() < chance)
                {
                        act("$N holds the weapon tight!", ch, NULL, victim, TO_CHAR);
                        act("$n attempts to disarm you but your weaponchain snaps your weapon back to your hand!",
                            ch, NULL, victim, TO_VICT);
                        return;
                }
        }

        act("You {Gdisarm{x $N!", ch, NULL, victim, TO_CHAR);
        act("$n {GDISARMS{x you!", ch, NULL, victim, TO_VICT);
        act("$n {GDISARMS{x $N!", ch, NULL, victim, TO_NOTVICT);
        arena_commentary("$n disarms $N.", ch, victim);

        obj_from_char(obj);

        if (IS_NPC(victim))
                obj_to_char(obj, victim);
        else
                obj_to_room(obj, victim->in_room);

        /* Notify web clients of equipment update */
        if (!IS_NPC(victim) && victim->desc)
        {
                extern void webgate_send_char_equipment_for_desc(DESCRIPTOR_DATA * d);
                webgate_send_char_equipment_for_desc(victim->desc);
        }

        check_group_bonus(ch, victim);
}

/*
 * Trip a creature.
 * Caller must check for successful attack.
 */
void trip(CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (victim->wait == 0)
        {
                act("You trip $N and $E goes down!", ch, NULL, victim, TO_CHAR);
                act("$n trips you and you go down!", ch, NULL, victim, TO_VICT);
                act("$n trips $N and $E goes down!", ch, NULL, victim, TO_NOTVICT);

                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
                victim->position = POS_RESTING;
        }

        return;
}

void prone(CHAR_DATA *ch, CHAR_DATA *victim, int sn, int rounds)
{
        if (!IS_AFFECTED(victim, AFF_PRONE))
        {
                AFFECT_DATA af;

                af.type = sn;
                af.duration = rounds;
                af.location = APPLY_NONE;
                af.modifier = 0;
                af.bitvector = AFF_PRONE;
                affect_to_char(victim, &af);
        }
        return;
}

void daze(CHAR_DATA *ch, CHAR_DATA *victim, int sn, int rounds)
{
        if (!IS_AFFECTED(victim, AFF_DAZED))
        {
                AFFECT_DATA af;

                af.type = sn;
                af.duration = rounds;
                af.location = APPLY_NONE;
                af.modifier = 0;
                af.bitvector = AFF_DAZED;
                affect_to_char(victim, &af);
                ch->dazed += 1;
        }
        return;
}

void do_kill(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];

        if (IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Kill whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("Kill yourself?  Try committing SUICIDE.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
        {
                send_to_char("You can't attack them in their current form.\n\r", ch);
                return;
        }

        if (!IS_NPC(victim))
        {
                if (!IS_SET(victim->status, PLR_KILLER) && !IS_SET(victim->status, PLR_THIEF))
                {
                        send_to_char("You must MURDER a player.\n\r", ch);
                        return;
                }
        }
        else
        {
                if (IS_AFFECTED(victim, AFF_CHARM) && victim->master)
                {
                        send_to_char("You must MURDER a charmed creature.\n\r", ch);
                        return;
                }
        }

        if (is_safe(ch, victim))
                return;

        if (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
        {
                act("$N is your beloved master!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (ch->position == POS_FIGHTING)
        {
                send_to_char("You do the best you can!\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 1 * PULSE_VIOLENCE);
        check_killer(ch, victim);
        multi_hit(ch, victim, TYPE_UNDEFINED);

        return;
}

void do_murde(CHAR_DATA *ch, char *argument)
{
        send_to_char("If you want to MURDER, spell it out.\n\r", ch);
        return;
}

void do_murder(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Murder whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("Suicide is a mortal sin.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
        {
                act("$N is your beloved master!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (ch->position == POS_FIGHTING)
        {
                send_to_char("You do the best you can!\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        WAIT_STATE(ch, 1 * PULSE_VIOLENCE);
        check_killer(ch, victim);
        arena_commentary("$n has attacked $N!", ch, victim);
        multi_hit(ch, victim, TYPE_UNDEFINED);
}

void do_circle(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];

        if (IS_NPC(ch))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_circle))
        {
                send_to_char("You better leave the assassin trade to thieves.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (ch->in_room->sector_type == SECT_UNDERWATER && (ch->race != RACE_SAHUAGIN && ch->race != RACE_GRUNG))
        {
                send_to_char("You cannot circle underwater without firm ground underneath.\n\r", ch);
                return;
        }

        one_argument(argument, arg);
        victim = ch->fighting;

        if (IS_AFFECTED(ch, AFF_BLIND))
        {
                send_to_char("You can't see anything to circle!\n\r", ch);
                return;
        }

        if (arg[0] != '\0')
        {
                if (!(victim = get_char_room(ch, arg)))
                {
                        send_to_char("Circle whom?\n\r", ch);
                        return;
                }
        }

        if (victim == ch)
        {
                send_to_char("You can't circle yourself!\n\r", ch);
                return;
        }

        if (!(obj = get_attack_weapon(ch, WEAR_WIELD)) || !is_piercing_weapon(obj))
        {
                send_to_char("You need to wield a piecing weapon to successfully circle.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        WAIT_STATE(ch, PULSE_VIOLENCE);

        send_to_char("You attempt to circle around your opponent.\n\r", ch);

        if ((!IS_AWAKE(victim) || !IS_NPC(ch)) && number_percent() < ch->pcdata->learned[gsn_circle])
        {
                arena_commentary("$n circles and backstabs $N.", ch, victim);

                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
                one_hit(ch, victim, gsn_circle, FALSE);

                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                        return;

                if (number_percent() < ch->pcdata->learned[gsn_second_circle])
                        one_hit(ch, victim, gsn_second_circle, FALSE);
        }
        else
                damage(ch, victim, 0, gsn_circle, FALSE);
}

/* Absolute monster function that is poorly coded and should definitely
   be refactored, but here we are. 28/9/24 --Owl */

void do_target(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        AFFECT_DATA af;
        int vnum;
        int dot_dam;
        char msg[MAX_STRING_LENGTH];
        bool support_effect_applied = FALSE;
        bool target_hands = FALSE;

        one_argument(argument, arg);
        victim = ch->fighting;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_target))
        {
                send_to_char("You don't know how to do that.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You must be fighting to do that!\n\r", ch);
                return;
        }

        if (arg[0] == '\0')
        {
                send_to_char("Target what?\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_BLIND))
        {
                send_to_char("You need to be able to see to <10>target<0> something!\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("No targeting yourself, emo.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't <10>target<0> an object!\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && IS_INORGANIC(victim))
        {
                send_to_char("<10>target<0> is only effective against flesh-and-blood opponents.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
        {
                send_to_char("You cannot <10>target<0> the non-corporeal.\n\r", ch);
                return;
        }

        /* A mouth is not a detachable head, even on a creature without a neck. */
        if (!str_cmp(arg, "mouth") || !str_cmp(arg, "mouths"))
        {
                if (!HAS_MOUTH(victim))
                {
                        act("$N has no mouth to target.", ch, NULL, victim, TO_CHAR);
                        return;
                }
                WAIT_STATE(ch, PULSE_VIOLENCE);
                if ((!IS_NPC(ch) && number_percent() >= UMAX(5,
                    ch->pcdata->learned[gsn_target] - (victim->level - ch->level)))
                || (IS_NPC(ch) && number_percent() >= ch->level))
                {
                        damage(ch, victim, 0, gsn_target, FALSE);
                        return;
                }
                if (IS_AFFECTED(victim, AFF_HEAD_TRAUMA))
                {
                        act("$N's mouth is already badly injured.", ch, NULL, victim, TO_CHAR);
                        return;
                }
                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
                act("You strike $N's mouth!", ch, NULL, victim, TO_CHAR);
                act("$n strikes you in the mouth!", ch, NULL, victim, TO_VICT);
                damage(ch, victim, number_range(10, UMAX(10, ch->level)), gsn_head_trauma, FALSE);
                if (victim->deleted || victim->position == POS_DEAD || ch->in_room != victim->in_room)
                        return;
                memset(&af, 0, sizeof(af));
                af.type = gsn_head_trauma;
                af.duration = -1;
                af.location = APPLY_NONE;
                af.bitvector = AFF_HEAD_TRAUMA;
                affect_to_char(victim, &af);
                check_group_bonus(ch, victim);
                return;
        }

        if (!IS_NPC(victim))
        {
                /*
                    Has to function somewhat differently vs player, as players don't have
                    BODY_FORM values and can't have body parts that are "disarmed". Should
                    check player race for relevant effects instead.

                    Doing it this way, while pissing hard on DRY, makes it easy to make
                    more subtle differences between vs-PC and vs-NPC later.

                    29/9/24 --Owl
                */

                /* PLAYER VERSUS PLAYER or MOB VERSUS PLAYER STARTS HERE */

                if ((!str_cmp(arg, "eye")) || (!str_cmp(arg, "eyes")))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);

                        act("You <10>target<0> $N's <14>EYES<0> with a strike!", ch, NULL, victim, TO_CHAR);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <14>EYES<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_EYE_TRAUMA))
                                {
                                        act("You successfully attack $N's eyes, and <14>seriously damage them<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the eyes -- they are <14>grievously damaged<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the eyes!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N flush in the eyes!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_target, FALSE);

                                        af.type = gsn_eye_trauma;
                                        af.duration = -1;
                                        af.location = APPLY_HITROLL;
                                        af.modifier = -(ch->level / 8);
                                        af.bitvector = (AFF_BLIND + AFF_EYE_TRAUMA);

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted horrific eye trauma on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "eye" ITEM_BODY_PARTs ch is wearing, whether eye trauma has
                                   already been inflicted or not -- fails silently if ch has none. */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 2))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if ((!str_cmp(arg, "head")) || (!str_cmp(arg, "heads")))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <194>HEAD<0> with a strike!\n\r", ch);
                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <194>HEAD<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_HEAD_TRAUMA))
                                {
                                        act("You successfully strike $N's head, and cause <194>serious brain injury<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the head -- you take <194>critical brain damage<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the head!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N directly in the head!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_head_trauma, FALSE);
                                        daze(ch, victim, gsn_head_trauma, 3);

                                        af.type = gsn_head_trauma;
                                        af.duration = -1;
                                        af.location = APPLY_WIS;
                                        af.modifier = -(ch->level / 10);
                                        af.bitvector = AFF_HEAD_TRAUMA;
                                        affect_to_char(victim, &af);

                                        af.location = APPLY_INT;
                                        af.modifier = -(ch->level / 10);
                                        af.bitvector = AFF_HEAD_TRAUMA;
                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted major head trauma on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* Small chance of decapitation */

                                if (!(IS_NPC(victim) && IS_SET(victim->act, ACT_UNKILLABLE)) && (victim->hit <= (effective_max_hit(victim) / 5)) && ((!IS_NPC(ch) && (number_percent() < ((ch->pcdata->learned[gsn_target] / 50) + 1))) || (IS_NPC(ch) && (number_percent() < (ch->level / 50)))))
                                {
                                        act("{BYou strike $N's head perfectly and it DETACHES!!{x", ch, NULL, victim, TO_CHAR);
                                        act("{B$c's vicious head strike causes $N's head to separate from $S body and fly away!{x",
                                            ch, NULL, victim, TO_NOTVICT);
                                        act("{B$c DECAPITATES you!!{x", ch, NULL, victim, TO_VICT);

                                        if (IS_NPC(victim))
                                                sprintf(msg, "%s's severed head rolls around in front of you.",
                                                        victim->short_descr);
                                        else
                                                sprintf(msg, "%s's severed head rolls around in front of you.",
                                                        victim->name);

                                        act(msg, ch, NULL, NULL, TO_ROOM);
                                        arena_commentary("$c decapitates $N!", ch, victim);

                                        vnum = OBJ_VNUM_SEVERED_HEAD;

                                        if (vnum != 0)
                                        {
                                                OBJ_DATA *obj;
                                                char *name;
                                                char buf[MAX_STRING_LENGTH];

                                                name = IS_NPC(victim) ? victim->short_descr : victim->name;
                                                obj = create_object(get_obj_index(vnum), 0, "common", CREATED_NO_RANDOMISER);
                                                obj->timer = number_range(4, 7);
                                                obj->timermax = obj->timer;

                                                sprintf(buf, obj->short_descr, name);
                                                free_string(obj->short_descr);
                                                obj->short_descr = str_dup(buf);

                                                sprintf(buf, obj->description, name);
                                                free_string(obj->description);
                                                obj->description = str_dup(buf);

                                                obj_to_room(obj, ch->in_room);
                                        }

                                        damage(ch, victim, effective_max_hit(victim) / 2, gsn_decapitate, FALSE);
                                        return;
                                }

                                /* chance of removing any "head" ITEM_BODY_PARTs ch is wearing, whether head trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 1))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }

                else if ((!str_cmp(arg, "arm")) || (!str_cmp(arg, "arms")))
                {
                        if (((victim->class == CLASS_SHAPE_SHIFTER) && ((victim->form != FORM_NORMAL) && (victim->form != FORM_DEMON))) || ((victim->sub_class == SUB_CLASS_WEREWOLF) && ((victim->form == FORM_WOLF) || (victim->form == FORM_DIREWOLF))))
                        {
                                WAIT_STATE(ch, PULSE_VIOLENCE);
                                act("{W$C doesn't (currently!) have that body part!{x", ch, NULL, victim, TO_CHAR);
                                return;
                        }

                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <174>ARM<0> with a strike!\n\r", ch);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <174>ARM<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_ARM_TRAUMA))
                                {
                                        act("You successfully attack $N's arm, and <174>mutilate it beyond recognition<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the arm -- it is <174>mutilated beyond recognition<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the arm!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N solidly in the arm!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_target, FALSE);

                                        af.type = gsn_arm_trauma;
                                        af.duration = -1;
                                        af.location = APPLY_DEX;
                                        af.modifier = -(ch->level / 8);
                                        af.bitvector = AFF_ARM_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted critical arm damage on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 3))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if (((!str_cmp(arg, "leg")) || (!str_cmp(arg, "legs"))) && (victim->race != RACE_YUAN_TI))
                {
                        if ((victim->class == CLASS_SHAPE_SHIFTER) && (victim->form == FORM_SNAKE))
                        {
                                WAIT_STATE(ch, PULSE_VIOLENCE);
                                act("{W$C doesn't (currently!) have that body part!{x", ch, NULL, victim, TO_CHAR);
                                return;
                        }

                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <186>LEG<0> with a strike!\n\r", ch);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <186>LEG<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_LEG_TRAUMA))
                                {
                                        act("You successfully attack $N's leg, and <186>brutally cripple it<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the leg -- it is <186>maimed<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the leg!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N directly in the leg!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_target, FALSE);

                                        af.type = gsn_leg_trauma;
                                        af.duration = -1;

                                        af.location = APPLY_DEX;
                                        af.modifier = -(ch->level / 8);
                                        af.bitvector = AFF_LEG_TRAUMA;

                                        affect_to_char(victim, &af);

                                        af.location = APPLY_MOVE;
                                        af.modifier = (ch->level * -2);

                                        af.bitvector = AFF_LEG_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted severe leg damage on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "leg" ITEM_BODY_PARTs ch is wearing, whether leg trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 4))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if ((!str_cmp(arg, "heart")) || (!str_cmp(arg, "hearts")))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <9>HEART<0> with a strike!\n\r", ch);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <9>HEART<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_HEART_TRAUMA))
                                {
                                        act("You successfully attack $N's heart, and <9>wound it grievously<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the heart -- you go into <9>cardiac arrest<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N directly in the heart!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N directly in the heart!", ch, victim);

                                        damage(ch, victim, number_range(30, (ch->level * 3)), gsn_heart_trauma, FALSE);
                                        daze(ch, victim, gsn_heart_trauma, 2);

                                        dot_dam = number_range((victim->level * 5), (victim->level * 6));
                                        if (dot_dam > MAX_DAMAGE)
                                                dot_dam = MAX_DAMAGE;

                                        af.type = gsn_heart_trauma;
                                        af.duration = -1;

                                        af.location = APPLY_NONE;
                                        af.modifier = dot_dam;
                                        af.bitvector = AFF_DOT;
                                        affect_to_char(victim, &af);

                                        af.location = APPLY_CON;
                                        af.modifier = -(ch->level / 8);
                                        af.bitvector = AFF_HEART_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already damaged $N's heart grievously.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "heart" ITEM_BODY_PARTs ch is wearing, whether heart trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 5))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if (((!str_cmp(arg, "tail")) || (!str_cmp(arg, "tails"))) && ((victim->race == RACE_YUAN_TI) || (victim->race == RACE_SATYR) || (victim->race == RACE_CENTAUR) || (victim->race == RACE_SAHUAGIN) || (victim->race == RACE_TIEFLING) || (victim->race == RACE_HALF_DRAGON) || (victim->class == CLASS_SHAPE_SHIFTER) || (victim->sub_class == SUB_CLASS_WEREWOLF)))
                {
                        if ((((victim->class == CLASS_SHAPE_SHIFTER) && (victim->sub_class != SUB_CLASS_WEREWOLF) && (victim->sub_class != SUB_CLASS_VAMPIRE)) && ((victim->form != FORM_CHAMELEON) && (victim->form != FORM_CAT) && (victim->form != FORM_HAWK) && (victim->form != FORM_SNAKE) && (victim->form != FORM_SCORPION) && (victim->form != FORM_TIGER) && (victim->form != FORM_HYDRA) && (victim->form != FORM_TIGER) && (victim->form != FORM_GRIFFIN) && (victim->form != FORM_DRAGON))) || ((victim->sub_class == SUB_CLASS_WEREWOLF) && ((victim->form != FORM_WOLF) && (victim->form != FORM_DIREWOLF))))
                        {
                                WAIT_STATE(ch, PULSE_VIOLENCE);
                                act("{W$C doesn't (currently!) have that body part!{x", ch, NULL, victim, TO_CHAR);
                                return;
                        }

                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <154>TAIL<0> with a strike!\n\r", ch);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <154>TAIL<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_TAIL_TRAUMA))
                                {
                                        act("You successfully attack $N's tail, and <154>viciously maim it<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the tail -- it is <154>severely damaged<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the tail!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N directly on their tail!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_target, FALSE);

                                        af.type = gsn_tail_trauma;
                                        af.duration = -1;

                                        af.location = APPLY_DEX;
                                        af.modifier = -(ch->level / 12);
                                        af.bitvector = AFF_TAIL_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted ruinous tail damage on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* higher-than usual (big target!) chance of removing any "tail" ITEM_BODY_PARTs ch is wearing, whether tail trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level))))
                                {
                                        if (disarm_bodypart(ch, victim, 6))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if ((!str_cmp(arg, "torso")) || (!str_cmp(arg, "body")))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);

                        send_to_char("You <10>target<0> your opponent's <173>TORSO<0> with a strike!\n\r", ch);
                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <173>TORSO<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_TORSO_TRAUMA))
                                {
                                        act("You successfully attack $N's body, and inflict a <173>terrible gut wound<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the torso -- your guts start <173>leaking out<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N directly in the torso!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n hit $N straight in the gut!", ch, victim);

                                        damage(ch, victim, number_range(20, (ch->level * 2)), gsn_target, FALSE);

                                        dot_dam = number_range((victim->level), (victim->level * 2));
                                        if (dot_dam > MAX_DAMAGE)
                                                dot_dam = MAX_DAMAGE;

                                        af.type = gsn_torso_trauma;
                                        af.duration = -1;

                                        af.location = APPLY_NONE;
                                        af.modifier = dot_dam;
                                        af.bitvector = AFF_DOT;
                                        affect_to_char(victim, &af);

                                        af.location = APPLY_STR;
                                        af.modifier = -(ch->level / 15);
                                        af.bitvector = AFF_TORSO_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already grievously wounded $N's body.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "torso" ITEM_BODY_PARTs ch is wearing, whether torso trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 7))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        act("{W$C doesn't have that body part!{x", ch, NULL, victim, TO_CHAR);
                        return;
                }
        }
        else
        {

                /* PLAYER VERSUS MOB or MOB VERSUS MOB STARTS HERE */

                target_hands = !HAS_ARMS(victim)
                    && (victim->body_form & PART_HANDS)
                    && (!str_cmp(arg, "hand") || !str_cmp(arg, "hands"));

                if (((!str_cmp(arg, "eye")) || (!str_cmp(arg, "eyes"))) && HAS_EYES(victim))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);

                        act("You <10>target<0> $N's <14>EYES<0> with a strike!", ch, NULL, victim, TO_CHAR);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <14>EYES<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_EYE_TRAUMA))
                                {
                                        act("You successfully attack $N's eyes, and <14>seriously damage them<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the eyes -- they are <14>grievously damaged<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the eyes!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N flush in the eyes!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_target, FALSE);

                                        af.type = gsn_eye_trauma;
                                        af.duration = -1;
                                        af.location = APPLY_HITROLL;
                                        af.modifier = -(ch->level / 8);
                                        af.bitvector = (AFF_BLIND + AFF_EYE_TRAUMA);

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted horrific eye trauma on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "eye" ITEM_BODY_PARTs ch is wearing, whether eye trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 2))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if (((!str_cmp(arg, "head")) || (!str_cmp(arg, "heads"))) && HAS_HEAD(victim))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <194>HEAD<0> with a strike!\n\r", ch);
                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {

                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <194>HEAD<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_HEAD_TRAUMA))
                                {
                                        act("You successfully strike $N's head, and cause <194>serious brain injury<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the head -- you take <194>critical brain damage<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the head!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N directly in the head!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_head_trauma, FALSE);
                                        daze(ch, victim, gsn_head_trauma, 3);

                                        af.type = gsn_head_trauma;
                                        af.duration = -1;
                                        af.location = APPLY_WIS;
                                        af.modifier = -(ch->level / 10);
                                        af.bitvector = AFF_HEAD_TRAUMA;
                                        affect_to_char(victim, &af);

                                        af.location = APPLY_INT;
                                        af.modifier = -(ch->level / 10);
                                        af.bitvector = AFF_HEAD_TRAUMA;
                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted major head trauma on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* Small chance of decapitation */

                                if (!(IS_NPC(victim) && IS_SET(victim->act, ACT_UNKILLABLE)) && (victim->hit <= (effective_max_hit(victim) / 5)) && ((!IS_NPC(ch) && (number_percent() < ((ch->pcdata->learned[gsn_target] / 50) + 1))) || (IS_NPC(ch) && (number_percent() < (ch->level / 50)))))
                                {
                                        act("{BYou strike $N's head perfectly and it DETACHES!!{x", ch, NULL, victim, TO_CHAR);
                                        act("{B$c's vicious head strike causes $N's head to separate from $S body and fly away!{x",
                                            ch, NULL, victim, TO_NOTVICT);
                                        act("{B$c DECAPITATES you!!{x", ch, NULL, victim, TO_VICT);

                                        if (IS_NPC(victim))
                                                sprintf(msg, "%s's severed head rolls around in front of you.",
                                                        victim->short_descr);
                                        else
                                                sprintf(msg, "%s's severed head rolls around in front of you.",
                                                        victim->name);

                                        act(msg, ch, NULL, NULL, TO_ROOM);
                                        arena_commentary("$c decapitates $N!", ch, victim);

                                        vnum = OBJ_VNUM_SEVERED_HEAD;

                                        if (vnum != 0)
                                        {
                                                OBJ_DATA *obj;
                                                char *name;
                                                char buf[MAX_STRING_LENGTH];

                                                name = IS_NPC(victim) ? victim->short_descr : victim->name;
                                                obj = create_object(get_obj_index(vnum), 0, "common", CREATED_NO_RANDOMISER);
                                                obj->timer = number_range(4, 7);
                                                obj->timermax = obj->timer;

                                                sprintf(buf, obj->short_descr, name);
                                                free_string(obj->short_descr);
                                                obj->short_descr = str_dup(buf);

                                                sprintf(buf, obj->description, name);
                                                free_string(obj->description);
                                                obj->description = str_dup(buf);

                                                obj_to_room(obj, ch->in_room);
                                        }

                                        damage(ch, victim, effective_max_hit(victim) / 2, gsn_decapitate, FALSE);
                                        return;
                                }

                                /* chance of removing any "head" ITEM_BODY_PARTs ch is wearing, whether head trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 1))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if (target_hands
                    || ((!str_cmp(arg, "arm") || !str_cmp(arg, "arms")) && HAS_ARMS(victim)))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char(target_hands ? "You <10>target<0> your opponent's <174>HANDS<0> with a strike!\n\r"
                            : "You <10>target<0> your opponent's <174>ARM<0> with a strike!\n\r", ch);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary(target_hands ? "$n targets $N's <174>HANDS<0> with a strike!"
                            : "$n targets $N's <174>ARM<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_ARM_TRAUMA))
                                {
                                        act(target_hands ? "You successfully attack $N's hands, and <174>seriously damage them<0>!"
                            : "You successfully attack $N's arm, and <174>mutilate it beyond recognition<0>!", ch, NULL, victim, TO_CHAR);
                                        act(target_hands ? "$n strikes your hands -- they are <174>seriously damaged<0>!"
                            : "$n strikes you in the arm -- it is <174>mutilated beyond recognition<0>!", ch, NULL, victim, TO_VICT);
                                        act(target_hands ? "$n strikes $N's hands!"
                            : "$n strikes $N in the arm!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary(target_hands ? "$n strikes $N's hands solidly!"
                            : "$n strikes $N solidly in the arm!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_target, FALSE);
                                        if (victim->deleted || victim->position == POS_DEAD
                                        || victim->in_room != ch->in_room)
                                                return;


                                        af.type = gsn_arm_trauma;
                                        af.duration = -1;
                                        af.location = APPLY_DEX;
                                        af.modifier = -(ch->level / 8);
                                        af.bitvector = AFF_ARM_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act(target_hands ? "<6>You have already seriously damaged $N's hands.<0>"
                            : "<6>You have already inflicted critical arm damage on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "arm" ITEM_BODY_PARTs ch is wearing, whether arm trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 3))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if (((!str_cmp(arg, "leg")) || (!str_cmp(arg, "legs"))) && HAS_LEGS(victim))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <186>LEG<0> with a strike!\n\r", ch);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <186>LEG<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_LEG_TRAUMA))
                                {
                                        act("You successfully attack $N's leg, and <186>brutally cripple it<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the leg -- it is <186>maimed<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the leg!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N directly in the leg!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_target, FALSE);

                                        af.type = gsn_leg_trauma;
                                        af.duration = -1;

                                        af.location = APPLY_DEX;
                                        af.modifier = -(ch->level / 8);
                                        af.bitvector = AFF_LEG_TRAUMA;

                                        affect_to_char(victim, &af);

                                        af.location = APPLY_MOVE;
                                        af.modifier = (ch->level * -2);

                                        af.bitvector = AFF_LEG_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted severe leg damage on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "leg" ITEM_BODY_PARTs ch is wearing, whether leg trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 4))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if (((!str_cmp(arg, "heart")) || (!str_cmp(arg, "hearts"))) && HAS_HEART(victim))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <9>HEART<0> with a strike!\n\r", ch);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <9>HEART<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_HEART_TRAUMA))
                                {
                                        act("You successfully attack $N's heart, and <9>wound it grievously<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the heart -- you go into <9>cardiac arrest<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N directly in the heart!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N directly in the heart!", ch, victim);

                                        damage(ch, victim, number_range(30, (ch->level * 3)), gsn_target, FALSE);
                                        daze(ch, victim, gsn_heart_trauma, 2);

                                        dot_dam = (victim->hit / 20);
                                        if (dot_dam > MAX_DAMAGE)
                                                dot_dam = MAX_DAMAGE;

                                        af.type = gsn_heart_trauma;
                                        af.duration = -1;

                                        af.bitvector = AFF_DOT;
                                        af.location = APPLY_NONE;
                                        af.modifier = dot_dam;
                                        affect_to_char(victim, &af);

                                        af.location = APPLY_CON;
                                        af.modifier = -(ch->level / 8);
                                        af.bitvector = AFF_HEART_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already damaged $N's heart grievously.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "heart" ITEM_BODY_PARTs ch is wearing, whether heart trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 5))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if (((!str_cmp(arg, "tail")) || (!str_cmp(arg, "tails"))) && HAS_TAIL(victim))
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <154>TAIL<0> with a strike!\n\r", ch);

                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <154>TAIL<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_TAIL_TRAUMA))
                                {
                                        act("You successfully attack $N's tail, and <154>viciously maim it<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the tail -- it is <154>severely damaged<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N in the tail!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n strikes $N directly on their tail!", ch, victim);

                                        damage(ch, victim, number_range(10, ch->level), gsn_target, FALSE);

                                        af.type = gsn_tail_trauma;
                                        af.duration = -1;

                                        af.location = APPLY_DEX;
                                        af.modifier = -(ch->level / 12);
                                        af.bitvector = AFF_TAIL_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already inflicted ruinous tail damage on $N.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* higher-than usual (big target!) chance of removing any "tail" ITEM_BODY_PARTs ch is wearing, whether tail trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level))))
                                {
                                        if (disarm_bodypart(ch, victim, 6))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else if ((!str_cmp(arg, "torso") || !str_cmp(arg, "body"))
                    && creature_trait_value(victim, CREATURE_TRAIT_TORSO_ABSENT) <= 0)
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        send_to_char("You <10>target<0> your opponent's <173>TORSO<0> with a strike!\n\r", ch);
                        if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target]) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < ch->level)))
                        {
                                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

                                arena_commentary("$n targets $N's <173>TORSO<0> with a strike!", ch, victim);

                                if (!IS_AFFECTED(victim, AFF_TORSO_TRAUMA))
                                {
                                        act("You successfully attack $N's body, and inflict a <173>terrible gut wound<0>!", ch, NULL, victim, TO_CHAR);
                                        act("$n strikes you in the torso -- your guts start <173>leaking out<0>!", ch, NULL, victim, TO_VICT);
                                        act("$n strikes $N directly in the torso!", ch, NULL, victim, TO_NOTVICT);
                                        arena_commentary("$n hit $N straight in the gut!", ch, victim);

                                        damage(ch, victim, number_range(20, (ch->level * 2)), gsn_target, FALSE);

                                        dot_dam = (victim->hit / 50);
                                        if (dot_dam > MAX_DAMAGE)
                                                dot_dam = MAX_DAMAGE;

                                        af.type = gsn_torso_trauma;
                                        af.duration = -1;

                                        af.bitvector = AFF_DOT;
                                        af.location = APPLY_NONE;
                                        af.modifier = dot_dam;
                                        affect_to_char(victim, &af);

                                        af.location = APPLY_STR;
                                        af.modifier = -(ch->level / 15);
                                        af.bitvector = AFF_TORSO_TRAUMA;

                                        affect_to_char(victim, &af);
                                        support_effect_applied = TRUE;
                                }
                                else
                                {
                                        act("<6>You have already grievously wounded $N's body.<0>", ch, NULL, victim, TO_CHAR);
                                }

                                /* chance of removing any "torso" ITEM_BODY_PARTs ch is wearing, whether torso trauma has
                                   already been inflicted or not -- fails silently if ch has none  */

                                if ((!IS_NPC(ch) && (number_percent() < UMAX(5, ((ch->pcdata->learned[gsn_target] / 2) - (victim->level - ch->level))))) || (IS_NPC(ch) && (number_percent() < (ch->level / 2))))
                                {
                                        if (disarm_bodypart(ch, victim, 7))
                                                support_effect_applied = TRUE;
                                }

                                if (support_effect_applied
                                &&  !victim->deleted
                                &&  victim->position != POS_DEAD)
                                        check_group_bonus(ch, victim);

                                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                        return;
                        }
                        else
                        {
                                damage(ch, victim, 0, gsn_target, FALSE);
                        }
                        return;
                }
                else
                {
                        WAIT_STATE(ch, PULSE_VIOLENCE);
                        act("{W$C doesn't have that body part!{x", ch, NULL, victim, TO_CHAR);
                        return;
                }
        }
}

void do_destrier(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        int chance;

        if (IS_NPC(ch))
                return;

        if (!ch->mount && ch->race != RACE_CENTAUR)
        {
                send_to_char("You must have a mount to trample someone with!\n\r", ch);
                return;
        }

        if (!CAN_DO(ch, gsn_destrier))
        {
                send_to_char("You do not have the skill of a mounted Knight.\n\r", ch);
                return;
        }

        if (!(victim = ch->fighting))
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (ch->in_room->sector_type == SECT_UNDERWATER && (ch->race != RACE_SAHUAGIN && ch->race != RACE_GRUNG))
        {
                send_to_char("You can't do that underwater without firm ground beneath you.\n\r", ch);
                return;
        }

        if (ch->mount)
        {
                if (!can_see(ch->mount, victim))
                {
                        send_to_char("Your mount cannot see them!\n\r", ch);
                        return;
                }
        }
        else
        {
                if (!can_see(ch, victim))
                {
                        send_to_char("You can't see them!\n\r", ch);
                        return;
                }
        }

        if (is_safe(ch, victim))
                return;

        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

        chance = ch->pcdata->learned[gsn_destrier] + ((ch->level - victim->level) * 3);

        if (number_percent() < chance)
        {
                act("$n's mount {Gtramples{x you!", ch, NULL, victim, TO_VICT);
                act("$n's mount {Gtramples{x $N!", ch, NULL, victim, TO_NOTVICT);
                act("Your mount {Gtramples{x $N!", ch, NULL, victim, TO_CHAR);

                arena_commentary("$n's mount tramples $N to the ground.", ch, victim);

                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
                damage(ch, victim, number_range(ch->level * 2, ch->level * 4), gsn_destrier, FALSE);
        }
        else
                damage(ch, victim, 0, gsn_destrier, FALSE);
}

void do_dive(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];

        if (IS_NPC(ch))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_dive))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (ch->form != FORM_DRAGON)
        {
                send_to_char("Not in this form.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Dive upon whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("How can you do that?\n\r", ch);
                return;
        }

        if ((ch->in_room->sector_type == SECT_UNDERWATER) || (ch->in_room->sector_type == SECT_UNDERWATER_GROUND))
        {
                send_to_char("You can't dive quickly enough through the water.\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You can't dive upon a combatant.\n\r", ch);
                return;
        }

        if ((victim->hit < effective_max_hit(victim)) && IS_NPC(victim) && !IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("They seem too alert for you to successfully surprise them.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (is_affected(victim, gsn_gaias_warning))
        {
                act("You attempt to dive at $N but they deftly step aside.",
                    ch, NULL, victim, TO_CHAR);
                act("Sensing impending danger you step to one side, just as $n flashes by.",
                    ch, NULL, victim, TO_VICT);
                act("$n's attempted dive is thwarted by $N's acute senses.",
                    ch, NULL, victim, TO_NOTVICT);
                damage(ch, victim, 0, gsn_dive, FALSE);
                return;
        }

        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

        if ((!IS_AWAKE(victim) || IS_NPC(ch) || number_percent() < ch->pcdata->learned[gsn_dive]) && victim->backstab == 0)
        {
                arena_commentary("$n dives on $N.", ch, victim);
                victim->backstab = 5;
                one_hit(ch, victim, gsn_dive, FALSE);
        }
        else
                damage(ch, victim, 0, gsn_dive, FALSE);
}

void do_backstab(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        CHAR_DATA *order_player;
        char arg[MAX_INPUT_LENGTH];
        int assas_chance;
        bool player_order;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_backstab) && ch->form != FORM_SCORPION)
        {
                send_to_char("You better leave the assassin trade to thieves.\n\r", ch);
                return;
        }

        player_order = get_ordered_player(ch, &order_player);
        if (!player_order)
                WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Backstab whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (ch->mount && ch->mount == victim)
        {
                send_to_char("Not while you're riding it!\n\r", ch);
                return;
        }

        if (IS_HUGE(victim))
        {
                act("$C is too large for you to backstab!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_NPC(victim) && IS_NPC(ch) && ch->pIndexData->vnum != BOT_VNUM && victim->pIndexData->vnum != BOT_VNUM)
                return;

        if (victim == ch)
        {
                send_to_char("How can you sneak up on yourself?\n\r", ch);
                return;
        }

        if (!(obj = get_attack_weapon(ch, WEAR_WIELD)) || !is_piercing_weapon(obj))
        {
                send_to_char("You need to wield a piercing or stabbing weapon.\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You can't backstab a combatant.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (player_order)
                WAIT_STATE(ch, 2);

        if (victim->hit < effective_max_hit(victim) && IS_NPC(victim) && !IS_SET(victim->act, ACT_OBJECT) && victim->pIndexData->vnum != BOT_VNUM)
        {
                act("$C is hurt and suspicious... you can't sneak up on $m.",
                    ch, NULL, victim, TO_CHAR);
                return;
        }

        if (is_affected(victim, gsn_gaias_warning))
        {
                act("You attempt to backstab $N, but $e deftly steps aside!",
                    ch, NULL, victim, TO_CHAR);
                act("Sensing impending danger, you step to one side, just as $n's blade flashes by.",
                    ch, NULL, victim, TO_VICT);
                act("$c's attempted backstab is thwarted by $N!",
                    ch, NULL, victim, TO_NOTVICT);
                damage(ch, victim, 0, gsn_backstab, FALSE);
                return;
        }

        if (IS_AFFECTED(ch, AFF_TAIL_TRAUMA))
        {
                if (ch->form == FORM_SCORPION)
                {
                        send_to_char("Your tail is too damaged to backstab anyone with.\n\r", ch);
                        return;
                }
        }

        check_killer(ch, victim);
        WAIT_STATE(ch, PULSE_VIOLENCE);

        if (ch->level > victim->level)
                assas_chance = (((ch->level - victim->level) / 5) * 10);
        else
                assas_chance = 10;

        assas_chance = object_effect_threshold(
            ch,
            victim,
            gsn_backstab,
            (ch->form == FORM_SCORPION
                || IS_OBJ_STAT(obj, ITEM_BODY_PART)) ? NULL : obj,
            assas_chance,
            101);

        if (((!IS_NPC(ch) && number_percent() < ch->pcdata->learned[gsn_backstab]
            + (can_hear(victim) ? 0 : 5)) || !IS_AWAKE(victim) || IS_AFFECTED(victim, AFF_HOLD) || IS_NPC(ch) || ch->form == FORM_SCORPION) && victim->backstab == 0)
        {
                victim->backstab = 5;

                if (!IS_NPC(ch)
                &&  number_percent() < ch->pcdata->learned[gsn_assassinate]
                &&  number_percent() < assas_chance
                &&  HAS_HEAD(victim)
                &&  !IS_SET(victim->act, ACT_OBJECT)
                &&  !IS_INORGANIC(victim)
                &&  !(IS_NPC(victim)
                   && IS_SET(victim->act, ACT_UNKILLABLE))
                &&  !(is_entered_in_tournament(victim)
                   && is_still_alive_in_tournament(victim)
                   && tournament_status == TOURNAMENT_STATUS_RUNNING))
                {
                        arena_commentary("$n assassinates $N!", ch, victim);
                        sound_combat_assassinate_sfx( ch, victim );
                        act("You spin around $N and quickly slit $S throat!",
                            ch, NULL, victim, TO_CHAR);
                        act("$c spins around $N and quickly slits $S throat!",
                            ch, NULL, victim, TO_NOTVICT);
                        act("$c spins around you and quickly slits your throat!\n\r",
                            ch, NULL, victim, TO_VICT);
                        send_to_char(purgatory_message, victim);

                        /*
                         *  No penalties for arena death; straight to corpse
                         */
                        if (!IS_NPC(victim) && IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER))
                        {
                                raw_kill_internal(ch, victim, TRUE, TRUE);
                        }
                        else
                        {
                                damage_death_gain(ch, victim, FALSE, FALSE);

                                check_player_death(ch, victim);
                                death_penalty(ch, victim);
                                raw_kill(ch, victim, TRUE);
                                check_autoloot(ch, victim);
                        }

                        return;
                }

                arena_commentary("$n backstabs $N.", ch, victim);
                sound_combat_backstab_sfx( ch, victim );
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
                multi_hit(ch, victim, gsn_backstab);
        }
        else
                damage(ch, victim, 0, gsn_backstab, FALSE);
}

void do_lunge(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (IS_NPC(ch)
        && !mob_has_special(ch, spec_lookup("spec_mast_vampire"))
        && ch->pIndexData->vnum != BOT_VNUM)
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_lunge))
        {
                send_to_char("Thou are not a Vampire.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Lunge at whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("How can you sneak up on yourself?\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You can't lunge at a fighting person.\n\r", ch);
                return;
        }

        if ((victim->hit < effective_max_hit(victim)) && (IS_NPC(victim)))
        {
                act("$N is hurt and suspicious... you can't sneak up on $m.",
                    ch, NULL, victim, TO_CHAR);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (is_affected(victim, gsn_gaias_warning))
        {
                act("You attempt to lunge at $N but $e deftly steps aside.",
                    ch, NULL, victim, TO_CHAR);
                act("Sensing impending danger you step to one side, just as $n's fangs flash by.",
                    ch, NULL, victim, TO_VICT);
                act("$n's attempt to sink their fangs into $N is thwarted by $N's acute awareness.",
                    ch, NULL, victim, TO_NOTVICT);
                damage(ch, victim, 0, gsn_lunge, FALSE);
                return;
        }

        if (IS_AFFECTED(ch, AFF_LEG_TRAUMA))
        {
                send_to_char("Your legs are too injured to lunge effectively.\n\r", ch);
                return;
        }

        check_killer(ch, victim);
        WAIT_STATE(ch, PULSE_VIOLENCE);

        if (IS_NPC(ch))
                chance = UMIN(50 + ch->level * 2, 95);
        else
                chance = ch->pcdata->learned[gsn_lunge];

        if ((!IS_AWAKE(victim) || IS_NPC(ch) || number_percent() < chance) && victim->backstab == 0)
        {
                arena_commentary("$n lunges at $N.", ch, victim);
                victim->backstab = 5;
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
                multi_hit(ch, victim, gsn_lunge);

                if (!IS_NPC(ch) && number_percent() < ch->pcdata->learned[gsn_double_lunge])
                        multi_hit(ch, victim, gsn_lunge);
        }
        else
                damage(ch, victim, 0, gsn_lunge, FALSE);
}

void do_joust(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *wobj, *first_weapon, *second_weapon;
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int killed;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_joust))
        {
                send_to_char("You better leave that to a knight.\n\r", ch);
                return;
        }

        wobj = get_eq_char(ch, WEAR_RANGED_WEAPON);

        if (!wobj || !IS_OBJ_STAT(wobj, ITEM_LANCE))
        {
                send_to_char("You must have a lance readied to joust!\n\r", ch);
                return;
        }

        if (!ch->mount && ch->race != RACE_CENTAUR)
        {
                send_to_char("You must have a mount to charge someone on!\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Joust at whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (ch->mount && ch->mount == victim)
        {
                send_to_char("You can't charge your own mount!\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("How can you do that?\n\r", ch);
                return;
        }

        if (ch->mount && ch->mount->fighting)
        {
                send_to_char("Your mount isn't ready to joust right now!\n\r", ch);
                return;
        }

        if ((victim->hit < effective_max_hit(victim)) && IS_NPC(victim) && !IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("They won't fall for that twice!\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You can't joust at a combatant.\n\r", ch);
                return;
        }

        if (victim->position < POS_STANDING)
        {
                send_to_char("They're too low down to be jousted.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (is_affected(victim, gsn_gaias_warning))
        {
                act("You attempt to joust at $N but $e deftly moves aside.",
                    ch, NULL, victim, TO_CHAR);
                act("Sensing impending danger you move to one side, just as $n's blade flashes by.",
                    ch, NULL, victim, TO_VICT);
                act("$n's jousting is thwarted by $N's acute awareness.",
                    ch, NULL, victim, TO_NOTVICT);
                damage(ch, victim, 0, gsn_joust, FALSE);
                return;
        }

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
        {
                send_to_char("Your arm is too damaged to joust effectively.\n\r", ch);
                return;
        }

        check_killer(ch, victim);
        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

        killed = IS_NPC(ch) ? 0 : ch->pcdata->killed;

        first_weapon = get_eq_char(ch, WEAR_WIELD);
        second_weapon = get_eq_char(ch, WEAR_DUAL);

        begin_equipment_update();
        if (first_weapon)
                unequip_char(ch, first_weapon);

        if (second_weapon)
                unequip_char(ch, second_weapon);

        equip_char(ch, wobj, WEAR_WIELD);
        end_equipment_update(ch);

        if ((!IS_AWAKE(victim) || IS_NPC(ch) || number_percent() < ch->pcdata->learned[gsn_joust]) && victim->backstab == 0)
        {
                arena_commentary("$n hits $N with a joust.", ch, victim);
                victim->backstab = 5;
                one_hit(ch, victim, gsn_joust, FALSE);
        }
        else
                damage(ch, victim, 0, gsn_joust, FALSE);

        /* Death can move the jouster and put the saved equipment in a corpse. */
        if (ch->deleted || !ch->in_room || ch->position == POS_DEAD
        ||  (!IS_NPC(ch) && ch->pcdata->killed != killed))
                return;

        begin_equipment_update();

        if (!wobj->deleted && wobj->carried_by == ch
        &&  get_eq_char(ch, WEAR_WIELD) == wobj)
        {
                unequip_char(ch, wobj);
                if (!get_eq_char(ch, WEAR_RANGED_WEAPON))
                        equip_char(ch, wobj, WEAR_RANGED_WEAPON);
        }

        if (first_weapon && !first_weapon->deleted && first_weapon->carried_by == ch
        &&  first_weapon->wear_loc == WEAR_NONE && !get_eq_char(ch, WEAR_WIELD))
                equip_char(ch, first_weapon, WEAR_WIELD);

        if (second_weapon && !second_weapon->deleted && second_weapon->carried_by == ch
        &&  second_weapon->wear_loc == WEAR_NONE && !get_eq_char(ch, WEAR_DUAL))
                equip_char(ch, second_weapon, WEAR_DUAL);

        end_equipment_update(ch);
}

void do_berserk(CHAR_DATA *ch, char *argument)
{
        AFFECT_DATA af;

        if ((!IS_NPC(ch) && !CAN_DO(ch, gsn_berserk)) || ch->sub_class == SUB_CLASS_WEREWOLF)
        {
                send_to_char("You're not enough of a warrior to go berserk.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (is_affected(ch, gsn_berserk))
                return;

        send_to_char("<88>A red mist comes over your vision!<0>\n\r", ch);
        send_to_char("The thrill of combat begins to drive you crazy!\n\r", ch);

        if (IS_NPC(ch) || number_percent() < ch->pcdata->learned[gsn_berserk])
        {
                arena_commentary("$n has gone berserk.", ch, ch);
                af.type = gsn_berserk;
                af.duration = -1;
                af.location = APPLY_HITROLL;
                af.modifier = (ch->level / 4);
                af.bitvector = 0;
                affect_to_char(ch, &af);

                af.location = APPLY_DAMROLL;
                affect_to_char(ch, &af);

                af.location = APPLY_AC;
                af.modifier = ch->level;
                affect_to_char(ch, &af);

                send_to_char("You have gone {RBERSERK{x!\n\r", ch);
                act("$n has gone {RBERSERK{x!", ch, NULL, NULL, TO_ROOM);

                return;
        }

        send_to_char("You shake off the madness.\n\r", ch);
}

/*
 * Ordinary movement usually brings the mount along. A script can take over
 * that move, so check the final room before bringing anyone left behind.
 */
static void escape_rejoin_partner(CHAR_DATA *ch, ROOM_INDEX_DATA *source)
{
        CHAR_DATA *rider;
        CHAR_DATA *mount;
        CHAR_DATA *partner;
        CHAR_DATA *wch;

        if (!ch || ch->deleted || !ch->in_room || !source)
                return;

        if (ch->mount && !ch->rider)
        {
                rider = ch;
                mount = ch->mount;
                partner = mount;
        }
        else if (ch->rider && !ch->mount)
        {
                rider = ch->rider;
                mount = ch;
                partner = rider;
        }
        else
                return;

        /* Find the partner before trusting a link left across a script. */
        for (wch = char_list; wch; wch = wch->next)
        {
                if (wch == partner)
                        break;
        }

        if (!wch || wch->deleted || !wch->in_room
        ||  rider->mount != mount || mount->rider != rider
        ||  !is_affected(rider, gsn_mount))
                return;

        /* Staying together in the same room is not a new entry. */
        if (partner->in_room == ch->in_room)
                return;

        if (partner->in_room == source
        &&  !IS_SET(ch->in_room->room_flags, ROOM_NO_MOUNT)
        &&  undead_can_enter_room(partner, ch->in_room))
        {
                stop_fighting(partner, TRUE);
                GMCPSetArrival(partner->desc, source->vnum,
                               ch->in_room->vnum, -1, "forced");
                exploration_move(partner, ch->in_room, TRIP_TELEPORT, -1);
                return;
        }

        /* Leave script moves alone, and don't pull anyone into a barred room. */
        strip_mount(rider);
        send_to_char("You have been separated from your mount.\n\r", rider);
}

void do_flee(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        ROOM_INDEX_DATA *was_in;
        ROOM_INDEX_DATA *now_in;
        int attempt;
        int killed;
        bool lose_xp;

        if (ch->flee_attempt)
                return;

        if (!(victim = ch->fighting))
        {
                if (ch->position == POS_FIGHTING)
                        ch->position = POS_STANDING;

                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (tournament_action_illegal(ch, TOURNAMENT_OPTION_NOFLEE))
        {
                send_to_char("You can't flee during this tournament fight!\n\r", ch);
                return;
        }

        if (has_ego_item_effect(ch, EGO_ITEM_BLOODLUST) && !has_ego_item_effect(ch, EGO_ITEM_BATTLE_TERROR))
        {
                send_to_char("You must not flee: your enemy must die!\n\r", ch);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (IS_NPC(ch) && IS_SET(ch->act, ACT_OBJECT))
        {
                send_to_char("An object cannot be made to flee.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HOLD) && number_percent() < 80)
        {
                send_to_char("You fail to break free from your prison!\n\r", ch);
                act("$n attemps to break free from $s prison, but fails!!",
                    ch, NULL, victim, TO_ROOM);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (is_affected(ch, gsn_coil))
        {
                send_to_char("You cannot flee from the coils!\n\r", ch);
                act("$n attemps in vain to break free from $s coils!!",
                    ch, NULL, victim, TO_ROOM);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (is_affected(ch, gsn_berserk) || is_affected(ch, gsn_rage))
        {
                send_to_char("The battle madness consumes you, you cannot flee!\n\r", ch);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (is_affected(ch, gsn_frenzy))
        {
                send_to_char("The divine rage flowing through your body overrides your desire to flee...\n\r", ch);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (IS_AFFECTED(ch, AFF_LEG_TRAUMA))
        {
                send_to_char("Your legs are too damaged to have any hope of escape!\n\r", ch);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        was_in = ch->in_room;
        killed = IS_NPC(ch) ? 0 : ch->pcdata->killed;
        lose_xp = TRUE;

        if (IS_SET(was_in->room_flags, ROOM_PLAYER_KILLER))
                lose_xp = FALSE;

        for (attempt = 0; attempt < 6; attempt++)
        {
                EXIT_DATA *pexit;
                int door;

                door = number_door();

                if ((pexit = was_in->exit[door]) == 0 || !pexit->to_room || (IS_SET(pexit->exit_info, EX_CLOSED) && (IS_SET(pexit->exit_info, EX_PASSPROOF) || !IS_AFFECTED(ch, AFF_PASS_DOOR))) || (IS_NPC(ch) && (IS_SET(pexit->to_room->room_flags, ROOM_NO_MOB) || (IS_SET(ch->act, ACT_STAY_AREA) && pexit->to_room->area != ch->in_room->area))))
                {
                        continue;
                }

                /* Check both travellers before an escape attempt changes anything. */
                if (pexit->to_room != was_in
                &&  (((ch->mount || ch->rider)
                      && IS_SET(pexit->to_room->room_flags, ROOM_NO_MOUNT))
                     || !undead_can_travel_to_room(ch, pexit->to_room)))
                        continue;

                /* Make it harder for mobs to flee; Gez 2000 */
                if (IS_NPC(ch) && number_bits(1) && str_cmp("Fear", argument))
                        break;

                if (IS_AFFECTED(ch, AFF_HOLD))
                {
                        act("$n breaks free from $s prison!", ch, NULL, victim, TO_ROOM);
                        affect_strip(ch, gsn_trap);
                        REMOVE_BIT(ch->affected_by, AFF_HOLD);
                }

                move_char_flee(ch, door);
                if (ch->deleted || !ch->in_room
                ||  (!IS_NPC(ch) && ch->pcdata->killed != killed))
                        return;

                if ((now_in = ch->in_room) == was_in)
                {
                        if (!ch->fighting)
                                return;
                        continue;
                }

                escape_rejoin_partner(ch, was_in);

                ch->in_room = was_in;
                act("$n has fled!", ch, NULL, NULL, TO_ROOM);
                arena_commentary("$n has fled!", ch, ch);
                ch->in_room = now_in;
                WAIT_STATE(ch, PULSE_VIOLENCE);

                if (!IS_NPC(ch))
                {
                        char buf[MAX_INPUT_LENGTH];

                        /*  No xp or fame penalties if in the arena; Gezhp 2000  */
                        if (!lose_xp)
                        {
                                send_to_char("You flee from combat!\n\r", ch);
                                return;
                        }

                        /* if they were swallowed, some text indicating escape + stripping effects */
                        if (IS_AFFECTED(ch, AFF_SWALLOWED))
                        {
                                strip_swallow(ch);
                        }

                        if (ch->form == FORM_GRIFFIN || ch->form == FORM_BAT)
                        {
                                sprintf(buf, "You escape from your opponent without futher harm.\n\r");
                                send_to_char(buf, ch);
                        }
                        else if (ch->level >= LEVEL_HERO)
                        {
                                send_to_char("You flee from combat!\n\r", ch);
                        }
                        else
                        {
                                sprintf(buf, "You flee from combat! You lose %d exp.\n\r",
                                        level_table[ch->level].exp_level / 100);
                                send_to_char(buf, ch);
                                gain_exp(ch, -level_table[ch->level].exp_level / 100);
                        }

                        if (ch->pcdata->fame > 500 && ch->form != FORM_BAT)
                        {
                                if (str_cmp("Wimpy", argument))
                                {
                                        sprintf(buf, "Your cowardly actions cover you in shame!  You lose %d fame.\n\r", ch->pcdata->fame / 40);
                                        send_to_char(buf, ch);
                                        ch->pcdata->fame = ch->pcdata->fame - (ch->pcdata->fame / 40);
                                }
                                else
                                {
                                        sprintf(buf, "Your cowardly actions cover you in shame!  You lose %d fame.\n\r", ch->pcdata->fame / 20);
                                        send_to_char(buf, ch);
                                        ch->pcdata->fame = ch->pcdata->fame - (ch->pcdata->fame / 20);
                                }
                                check_fame_table(ch);
                        }

                        if (!is_noncorporeal_player(ch) && ch->pcdata->dam_bonus > 0)
                        {
                                if (ch->level < LEVEL_HERO)
                                {
                                        sprintf(buf, "However, you damaged your opponent sufficiently for %d experience.\n\r", ch->pcdata->dam_bonus);
                                        send_to_char(buf, ch);
                                        gain_exp(ch, ch->pcdata->dam_bonus);
                                }
                                ch->pcdata->dam_bonus = 0;
                        }
                }

                return;
        }

        send_to_char("You failed!\n\r", ch);
        WAIT_STATE(ch, PULSE_VIOLENCE);
}

void do_bomb(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        ROOM_INDEX_DATA *was_in;
        ROOM_INDEX_DATA *now_in;
        int attempt;
        int killed;
        EXIT_DATA *pexit;
        int door;
        AFFECT_DATA af;
        AFFECT_DATA *smoke;

        if (IS_NPC(ch) && !mob_has_special(ch, spec_lookup("spec_superwimpy")))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_bomb))
        {
                send_to_char("You don't know how to do that.\n\r", ch);
                return;
        }

        if (ch->flee_attempt)
                return;

        if (!(victim = ch->fighting))
        {
                if (ch->position == POS_FIGHTING)
                        ch->position = POS_STANDING;

                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HOLD) && number_percent() < 80)
        {
                send_to_char("You fail to break free from your prison!\n\r", ch);
                act("$n attemps to break free from $s prison, but fails!!",
                    ch, NULL, victim, TO_ROOM);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (is_affected(ch, gsn_coil))
        {
                send_to_char("You cannot flee from the coils!\n\r", ch);
                act("$n attemps in vain to break free from $s coils!!",
                    ch, NULL, victim, TO_ROOM);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (is_affected(ch, gsn_berserk) || is_affected(ch, gsn_rage))
        {
                send_to_char("The battle madness consumes you, you cannot flee!\n\r", ch);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (is_affected(ch, gsn_frenzy))
        {
                send_to_char("The divine rage flowing through your body overrides your desire to flee...\n\r", ch);
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        if (!IS_NPC(ch) && (number_percent() > (50 + (ch->pcdata->learned[gsn_bomb] / 2))))
        {
                act("You throw a smoke bomb but your enemies aren't confused!", ch, NULL, NULL, TO_CHAR);
                act("$n drops a smoke bomb but fails to escape!", ch, NULL, NULL, TO_ROOM);
                return;
        }

        if (IS_NPC(ch) && (number_percent() > 85))
        {
                /* Put this in here for spec_superwimpy -- Owl 22/8/22 */
                act("You throw a smoke bomb but your enemies aren't confused!", ch, NULL, NULL, TO_CHAR);
                act("$n drops a smoke bomb but fails to escape!", ch, NULL, NULL, TO_ROOM);
                return;
        }

        was_in = ch->in_room;
        killed = IS_NPC(ch) ? 0 : ch->pcdata->killed;

        /*
         * Have 30 goes at randomly finding an exit to escape too
         */

        for (attempt = 0; attempt < 30; attempt++)
        {
                /* Randomly find an exit */
                door = number_range(0, 5);

                if ((pexit = was_in->exit[door]) == 0 || !pexit->to_room || (IS_SET(pexit->exit_info, EX_CLOSED) && (IS_SET(pexit->exit_info, EX_PASSPROOF) || !IS_AFFECTED(ch, AFF_PASS_DOOR))))
                {
                        continue;
                }

                /* Check both travellers before an escape attempt changes anything. */
                if (pexit->to_room != was_in
                &&  (((ch->mount || ch->rider)
                      && IS_SET(pexit->to_room->room_flags, ROOM_NO_MOUNT))
                     || !undead_can_travel_to_room(ch, pexit->to_room)))
                        continue;

                if (IS_AFFECTED(ch, AFF_HOLD))
                {
                        act("$n breaks free from $s prison!", ch, NULL, victim, TO_ROOM);
                        affect_strip(ch, gsn_trap);
                        REMOVE_BIT(ch->affected_by, AFF_HOLD);
                }

                /*
                 * Make the character sneak so characters in the room don't see which way they go
                 */

                af.type = gsn_sneak;
                af.duration = 0;
                af.location = APPLY_NONE;
                af.modifier = 0;
                af.bitvector = AFF_SNEAK;

                smoke = NULL;
                if (!IS_AFFECTED(ch, AFF_SNEAK))
                {
                        affect_to_char(ch, &af);
                        smoke = ch->affected;
                }

                /*
                 * I think this handles random rooms looping back on itself
                 */

                move_char_flee(ch, door);
                if (ch->deleted || !ch->in_room
                ||  (!IS_NPC(ch) && ch->pcdata->killed != killed))
                        return;

                if ((now_in = ch->in_room) == was_in)
                {
                        /* Remove only this attempt's smoke, not existing sneak. */
                        if (smoke && !smoke->deleted)
                                affect_remove(ch, smoke);
                        if (!ch->fighting)
                                return;
                        continue;
                }

                /*
                 * Valid exit - we escape
                 */

                send_to_char("{WYou drop a smoke bomb and escape!{x\n\r\n\r", ch);
                ch->in_room = was_in;
                act("{W$c drops a smoke bomb and escapes!{x", ch, NULL, NULL, TO_ROOM);
                arena_commentary("$c drops a smoke bomb and escapes!", ch, ch);
                ch->in_room = now_in;

                escape_rejoin_partner(ch, was_in);

                ch->in_room = now_in;
                WAIT_STATE(ch, PULSE_VIOLENCE);
                return;
        }

        act("You throw a smoke bomb but find no way to escape!", ch, NULL, NULL, TO_CHAR);
        act("$n drops a smoke bomb but finds no way to escape!", ch, NULL, NULL, TO_ROOM);
        WAIT_STATE(ch, PULSE_VIOLENCE);
}

void do_rescue(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        CHAR_DATA *vch;
        CHAR_DATA *vch_next;

        char arg[MAX_INPUT_LENGTH];

        if (is_noncorporeal_player(ch))
        {
                send_to_char("Not in your current form.\n\r", ch);
                return;
        }

        if (IS_NPC(ch) && (ch->master))
        {
                /*
                 * Ordering an NPC you're grouped with to rescue you disconnects you and often crashes the MUD.
                 * be warned if you decide you want charmed/grouped mobs to be able to rescue players you will
                 * need to fix this issue, not just delete this check. Note the issue does not exist if the charmed
                 * NPC is not grouped with you. -- Owl 24/7/22
                 */

                return;
        }

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_rescue))
        {
                send_to_char("You'd better leave the heroic acts to warriors.\n\r", ch);
                return;
        }

        if (is_affected(ch, gsn_berserk))
        {
                send_to_char("You can't rescue anyone, you're BERSERK!\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Rescue whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("What about fleeing instead?\n\r", ch);
                return;
        }

        if (!IS_NPC(ch) && IS_NPC(victim))
        {
                send_to_char("They don't need your help!\n\r", ch);
                return;
        }

        if (ch->fighting == victim)
        {
                send_to_char("Too late.\n\r", ch);
                return;
        }

        if (is_noncorporeal_player(victim) || !(victim->fighting))
        {
                send_to_char("That person is not fighting right now.\n\r", ch);
                return;
        }

        if (!is_same_group(ch, victim))
        {
                send_to_char("Why would you want to?\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        /*
         * Shade 30.3.22
         *
         * We want to rescue only if a player is being attacked; find the first mob that is attacking
         * the victim and rescue them
         */

        for (vch = ch->in_room->people; vch; vch = vch_next)
        {
                vch_next = vch->next_in_room;

                if (ch == vch)
                        continue;

                if (vch->deleted || is_noncorporeal_player(vch))
                        continue;

                if (vch->fighting == victim)
                        break;
        }

        if (!vch)
        {
                send_to_char("No one is attacking them!\n\r", ch);
                return;
        }

        /* Choosing a player or their mount uses ordinary PvP limits. */
        if (!IS_NPC(ch) && (!IS_NPC(vch) || vch->rider)
        &&  is_safe(ch, vch))
                return;

        WAIT_STATE(ch, skill_table[gsn_rescue].beats);

        if (!IS_NPC(ch) && number_percent() > ch->pcdata->learned[gsn_rescue])
        {
                send_to_char("You fail the rescue.\n\r", ch);
                return;
        }

        if (!IS_NPC(ch) && !IS_NPC(vch))
                check_killer(ch, vch);

        act("You rescue $N!", ch, NULL, victim, TO_CHAR);
        act("$n rescues you!", ch, NULL, victim, TO_VICT);
        act("$n rescues $N!", ch, NULL, victim, TO_NOTVICT);

        change_fighting(vch, ch);

        if (!IS_NPC(ch) && !IS_NPC(vch))
                vch->rescue_retaliation = ch;

        if (!IS_NPC(ch) && !is_noncorporeal_player(ch))
                ch->pcdata->group_support_bonus += 1;
}

void do_dirt_kick(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_dirt))
        {
                send_to_char("You don't know how to do that.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        if (!ch->fighting)
        {
                send_to_char("You're not in combat.\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                victim = ch->fighting;
                if (!victim)
                {
                        send_to_char("But you aren't in combat!\n\r", ch);
                        return;
                }
        }

        else if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && !HAS_EYES(victim))
        {
                act("You can't blind $N, $E doesn't have any eyes!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_AFFECTED(victim, AFF_BLIND))
        {
                act("$E's already been blinded.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("Very funny.\n\r", ch);
                return;
        }

        if (victim->fighting && !is_same_group(ch, victim->fighting))
        {
                send_to_char("Kill stealing is not permitted.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
        {
                act("But $N is such a good friend!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (ch->in_room->sector_type == SECT_WATER_SWIM || ch->in_room->sector_type == SECT_WATER_NOSWIM || ch->in_room->sector_type == SECT_UNDERWATER || ch->in_room->sector_type == SECT_AIR)
        {
                send_to_char("There is no dirt to kick here.\n\r", ch);
                return;
        }

        if (!IS_NPC(ch))
                chance = ch->pcdata->learned[gsn_dirt];
        else
                chance = 90;

        chance += (get_curr_dex(ch) - get_curr_dex(victim)) * 2;
        chance += (ch->level - victim->level) * 2;

        switch (ch->in_room->sector_type)
        {
        case (SECT_INSIDE):
                chance -= 20;
                break;
        case (SECT_CITY):
                chance -= 10;
                break;
        case (SECT_FIELD):
                chance += 5;
                break;
        case (SECT_MOUNTAIN):
                chance -= 10;
                break;
        case (SECT_SWAMP):
                chance -= 5;
                break;
        case (SECT_UNDERWATER_GROUND):
                chance += 15;
                break;
        case (SECT_DESERT):
                chance += 10;
                break;
        }

        chance = URANGE(5, chance, 95);

        if (IS_AFFECTED(ch, AFF_LEG_TRAUMA))
                chance /= 2;

        if (is_safe(ch, victim))
                return;

        WAIT_STATE(ch, PULSE_VIOLENCE);

        if (number_percent() < chance)
        {
                AFFECT_DATA af;
                ROOM_INDEX_DATA *room = ch->in_room;
                int source_deaths = action_deaths(ch);
                int victim_deaths = action_deaths(victim);

                arena_commentary("$n blinds $N with a dirt kick.", ch, victim);
                act("$n is blinded by the dirt in $s eyes!", victim, NULL, NULL, TO_ROOM);
                damage(ch, victim, number_range(5, 10), gsn_dirt, FALSE);

                /* Do not blind or credit an action after either life ends. */
                if (!action_character_in_room(ch, room, source_deaths)
                ||  !action_character_in_room(victim, room, victim_deaths))
                        return;

                send_to_char("You can't see a thing!\n\r", victim);

                af.type = gsn_dirt;
                af.duration = 0;
                af.location = APPLY_HITROLL;
                af.modifier = -4;
                af.bitvector = AFF_BLIND;

                affect_to_char(victim, &af);

                check_group_bonus(ch, victim);
        }
        else
                damage(ch, victim, 0, gsn_dirt, FALSE);
}

void do_kick(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_kick))
        {
                send_to_char("You'd better leave the martial arts to fighters.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim != ch && is_safe(ch, victim))
                return;

        WAIT_STATE(ch, skill_table[gsn_kick].beats);

        if (IS_AFFECTED(ch, AFF_LEG_TRAUMA))
        {
                send_to_char("You try to kick, but your leg is too damaged.\n\r", ch);
                return;
        }

        if (IS_NPC(ch) || number_percent() < ch->pcdata->learned[gsn_kick])
        {
                arena_commentary("$n kicks $N.", ch, victim);

                if (!IS_NPC(ch))
                        damage(ch, victim, (ch->level / 2) + number_range(1, ch->level), gsn_kick, FALSE);
                else
                        damage(ch, victim, (ch->level) + number_range(1, ch->level), gsn_kick, FALSE);
        }
        else
                damage(ch, victim, 0, gsn_kick, FALSE);

        return;
}

void do_knife_toss(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int dam;
        int chance;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_knife_toss))
        {
                send_to_char("You'd better leave the street fighting to thieves.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim != ch && is_safe(ch, victim))
                return;

        WAIT_STATE(ch, skill_table[gsn_knife_toss].beats);

        chance = number_percent();

        if (IS_NPC(ch) || chance < ch->pcdata->learned[gsn_knife_toss])
        {
                arena_commentary("$n tosses a knife at $N.", ch, victim);

                if (!IS_NPC(ch))
                {
                        dam = (ch->level / 2) + number_range(1, ch->level);

                        if ((IS_NPC(victim) && HAS_EYES(victim)) || !IS_NPC(victim))
                        {
                                if (chance <= 10)
                                {
                                        /*sprintf( buf, "{WYour knife catches the %s right in the face!{x\n\r", victim->name );
                                        send_to_char(buf, ch); */

                                        act("{WYour knife catches $N in the face!{x", ch, NULL, victim, TO_CHAR);

                                        if (!IS_NPC(victim))
                                                act("{W$c's knife catches you right in the face!{x", ch, NULL, victim, TO_VICT);

                                        act("{W$c's knife catches $N in the face!{x", ch, NULL, victim, TO_NOTVICT);

                                        dam *= 2;
                                }
                        }

                        damage(ch, victim, dam, gsn_knife_toss, FALSE);
                }
                else
                        damage(ch, victim, (ch->level) + number_range(1, ch->level), gsn_knife_toss, FALSE);
        }
        else
                damage(ch, victim, 0, gsn_knife_toss, FALSE);

        return;
}

void do_trap(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (IS_NPC(ch)
        && !mob_has_special(ch, spec_lookup("spec_uzollru")))
        {
                if (ch->pIndexData->vnum != BOT_VNUM)
                        return;
        }
        else if (!CAN_DO(ch, gsn_trap))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Who do you want to trap?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_HOLD))
        {
                act("$N is already trapped.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You want to trap yourself?\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You cannot trap a fighting person.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        WAIT_STATE(ch, skill_table[gsn_trap].beats);

        if (IS_NPC(ch))
                chance = 40 + ch->level / 2;
        else
                chance = ch->pcdata->learned[gsn_trap];

        chance += (ch->level - victim->level) * 5;

        if (chance < 5)
                chance = 5;

        if (chance > 95)
                chance = 95;

        if (number_percent() < chance)
        {
                AFFECT_DATA af;

                arena_commentary("$n traps $N.", ch, victim);
                act("You skilfully snare $N in your trap!", ch, NULL, victim, TO_CHAR);
                act("$n skilfully snares $N in $s trap!", ch, NULL, victim, TO_ROOM);

                af.type = gsn_trap;
                af.duration = 5;
                af.location = APPLY_HITROLL;
                af.modifier = -8;
                af.bitvector = AFF_HOLD;

                affect_to_char(victim, &af);
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);

                if (!IS_NPC(ch) && ch->pcdata->tailing)
                {
                        free_string(ch->pcdata->tailing);
                        ch->pcdata->tailing = NULL;
                }

                check_group_bonus(ch, victim);
        }
        else
        {
                act("$n attempts to trap $N, but steps into $s own trap!",
                    ch, NULL, victim, TO_ROOM);
                send_to_char("You unwittingly step into your own trap!!\n\r", ch);
                damage(ch, victim, 0, gsn_trap, FALSE);
        }

        WAIT_STATE(ch, 1 * PULSE_VIOLENCE);
}

void do_snare(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (IS_NPC(ch))
        {
                if (ch->pIndexData->vnum != BOT_VNUM)
                        return;
        }
        else if (!CAN_DO(ch, gsn_snare))
        {
                send_to_char("You don't know how to do that.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Who do you want to ensnare?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_HOLD))
        {
                act("$N is already ensnared.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You want to ensnare yourself?\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You cannot ensnare a fighting person.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (IS_SET(ch->in_room->room_flags, ROOM_INDOORS) || (ch->in_room->sector_type == SECT_INSIDE))
        {
                send_to_char("You can't set a snare indoors.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, skill_table[gsn_snare].beats);

        if (IS_NPC(ch))
                chance = 40 + ch->level / 2;
        else
                chance = ch->pcdata->learned[gsn_snare];

        chance += (ch->level - victim->level) * 5;

        if (chance < 3)
                chance = 3;

        if (chance > 97)
                chance = 97;

        if (number_percent() < chance)
        {
                AFFECT_DATA af;

                arena_commentary("$n snares $N.", ch, victim);
                act("$N becomes entangled in your snare!", ch, NULL, victim, TO_CHAR);
                act("$n skilfully entangles $N in $s snare!", ch, NULL, victim, TO_ROOM);

                af.type = gsn_snare;
                af.duration = 6;
                af.location = APPLY_HITROLL;
                af.modifier = -10;
                af.bitvector = AFF_HOLD;

                affect_to_char(victim, &af);
                WAIT_STATE(victim, 3 * PULSE_VIOLENCE);

                if (!IS_NPC(ch) && ch->pcdata->tailing)
                {
                        free_string(ch->pcdata->tailing);
                        ch->pcdata->tailing = NULL;
                }

                check_group_bonus(ch, victim);
        }
        else
        {
                act("$n attempts to ensnare $N, but ensnares $mself instead!",
                    ch, NULL, victim, TO_ROOM);
                send_to_char("You unwittingly step into your own snare!!\n\r", ch);
                damage(ch, victim, 0, gsn_trap, FALSE);
        }

        WAIT_STATE(ch, 1 * PULSE_VIOLENCE);
}

void do_transfix(CHAR_DATA *ch, char *argument)
{
        AFFECT_DATA af;
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (IS_NPC(ch)
        && !mob_has_special(ch, spec_lookup("spec_laghathti")))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_transfix))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (is_affected(ch, gsn_mist_walk))
        {
                send_to_char("You cannot transfix while in mist form.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Who do you want to transfix?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't transfix an object.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_BLIND))
        {
                send_to_char("You must be able to see to transfix someone!\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_HOLD))
        {
                act("$N is already held.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You'll need a mirror to transfix yourself.\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You cannot catch their eye.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && !HAS_EYES(victim))
        {
                act("You gaze at $N, but $E doesn't have any eyes!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (reject_mindless_target(ch, victim))
                return;

        WAIT_STATE(ch, skill_table[gsn_transfix].beats);

        if (IS_NPC(ch))
        {
                chance = 100;
        }
        else
        {
                chance = ch->pcdata->learned[gsn_transfix];
        }

        chance += (ch->level - victim->level) * 2;
        chance = URANGE(5, chance, 95);

        /*
         * Resolve the existing full effect mask for either PC or NPC
         * targets, then adjust the existing success threshold once.
         */
        chance = resistance_result_threshold(
            get_resistance_result(
                victim,
                skill_table[gsn_transfix].res_type),
            chance,
            95);
        chance = supernatural_defence_threshold(
            victim, chance, 5, SUPERNATURAL_CONTROL);

        if (!creature_resists_status(victim, skill_table[gsn_transfix].res_type)
        && number_percent() < chance)
        {
                act("You {Mtransfix{x $N with the power of your gaze!",
                    ch, NULL, victim, TO_CHAR);
                act("$n {Mtransfixes{x $N with $s gaze!", ch, NULL, victim, TO_NOTVICT);
                act("$n {Mtransfixes{x you with $s gaze!", ch, NULL, victim, TO_VICT);
                arena_commentary("$n transfixes $N.", ch, victim);

                af.type = gsn_transfix;
                af.duration = 3;
                af.location = APPLY_HITROLL;
                af.modifier = -8;
                af.bitvector = AFF_HOLD;

                affect_to_char(victim, &af);
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);

                check_group_bonus(ch, victim);

                if (!IS_NPC(ch) && ch->pcdata->tailing)
                {
                        free_string(ch->pcdata->tailing);
                        ch->pcdata->tailing = NULL;
                }
        }
        else
        {
                act("$n attempts to {Mtransfix{x $N, but they resist!",
                    ch, NULL, victim, TO_ROOM);
                send_to_char("They resist the power of your gaze!\n\r", ch);
                damage(ch, victim, 0, gsn_transfix, FALSE);
        }

        WAIT_STATE(ch, 1 * PULSE_VIOLENCE);
}

void do_howl(CHAR_DATA *ch, char *argument)
{
        AFFECT_DATA af;
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (IS_NPC(ch))
                return;

        if (!CAN_DO(ch, gsn_howl))
        {
                send_to_char("Yeah. Very intimidating.\n\r", ch);
                return;
        }

        if (ch->form != FORM_WOLF && ch->form != FORM_DIREWOLF)
        {
                send_to_char("Not in this form.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("You bay at the {Wmoon{x!\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_HOLD))
        {
                act("$N is already held.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You howl scarily at yourself. Something isn't working...\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("Not while they are fighting.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Objects are not affected by your howl.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (reject_mindless_target(ch, victim))
                return;

        WAIT_STATE(ch, skill_table[gsn_howl].beats);

        if (!can_hear(victim))
        {
                act("$N can't hear your howl.", ch, NULL, victim, TO_CHAR);
                return;
        }

        chance = ch->pcdata->learned[gsn_howl];
        chance += (ch->level - victim->level) * 2;
        chance = URANGE(5, chance, 95);

        /*
         * Howl is a psychic/sonic effect, not a weapon contact.
         * Use its declared categories and one existing success roll.
         */
        chance = resistance_result_threshold(
            get_resistance_result(
                victim,
                skill_table[gsn_howl].res_type),
            chance,
            95);
        chance = supernatural_defence_threshold(
            victim, chance, 5, SUPERNATURAL_FEAR);

        act("{W::HoooOOOOOooowwwwlll::{x", ch, NULL, NULL, TO_ROOM);

        if (number_percent() < chance)
        {
                act("You freeze $N with a {Wbone-chilling{x howl!",
                    ch, NULL, victim, TO_CHAR);
                act("$n freezes $N with a {Wbone-chilling{x howl!",
                    ch, NULL, victim, TO_NOTVICT);
                act("You freeze at the sound of $n's {Wbone-chilling{x howl!",
                    ch, NULL, victim, TO_VICT);
                arena_commentary("$n's howl freezes $N.", ch, victim);

                af.type = gsn_howl;
                af.duration = 3;
                af.location = APPLY_HITROLL;
                af.modifier = -8;
                af.bitvector = AFF_HOLD;

                affect_to_char(victim, &af);
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
        }
        else
        {
                send_to_char("They do not seem to fear your howl!\n\r", ch);
                damage(ch, victim, 0, gsn_howl, FALSE);
        }

        WAIT_STATE(ch, PULSE_VIOLENCE);
}

static bool turn_undead_controller(CHAR_DATA *ch, CHAR_DATA *victim,
                                   CHAR_DATA **controller)
{
        CHAR_DATA *owner;
        int depth;

        *controller = NULL;

        /*
         * Follow the master links. Protect allied servants even when
         * the servants themselves have not joined the group.
         */
        for (owner = victim, depth = 0;
             owner && depth < 32;
             owner = owner->master, depth++)
        {
                if (owner->deleted
                ||  owner == ch
                ||  is_same_group(ch, owner))
                {
                        return FALSE;
                }

                /*
                 * Stop at the first player. A player following another
                 * player is not another layer of creature ownership.
                 */
                if (!IS_NPC(owner))
                {
                        *controller = owner;
                        return TRUE;
                }

                /* Fleeing can move mounts and riders too. */
                if (owner->rider || owner->mount)
                        return FALSE;

                /* An orphaned group link is not a safe ownership answer. */
                if (!owner->master
                &&  owner->leader
                &&  owner->leader != owner)
                {
                        return FALSE;
                }
        }

        /*
         * A broken or unusually long chain must not accidentally
         * turn a controlled creature into an ordinary wild target.
         */
        return owner == NULL;
}

static bool turn_undead_target_allowed(CHAR_DATA *ch, CHAR_DATA *victim)
{
        CHAR_DATA *controller;

        if (!ch
        ||  !victim
        ||  ch->deleted
        ||  victim->deleted
        ||  !ch->in_room
        ||  victim == ch
        ||  victim->in_room != ch->in_room
        ||  !IS_UNDEAD(victim)
        ||  creature_trait_value(victim, CREATURE_TRAIT_TURN_IMMUNITY) > 0
        ||  is_same_group(ch, victim)
        ||  (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT)))
        {
                return FALSE;
        }

        if (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
                return FALSE;

        /*
         * Player vampires are eligible only during existing combat.
         * The actual attempt checks PvP rules separately.
         */
        if (!IS_NPC(victim))
        {
                return ch->fighting == victim
                    || victim->fighting == ch;
        }

        if (!turn_undead_controller(ch, victim, &controller))
                return FALSE;

        if (controller)
        {
                /*
                 * Keep the controller here so the PvP checks describe
                 * this fight, rather than a player in another room.
                 */
                if (controller->in_room != ch->in_room)
                        return FALSE;

                /*
                 * Do not start fights with uninvolved players' servants.
                 */
                if (ch->fighting != victim
                &&  victim->fighting != ch
                &&  ch->fighting != controller
                &&  controller->fighting != ch)
                {
                        return FALSE;
                }
        }

        /*
         * Turning does not reveal hidden undead. An opponent already
         * fighting you can still be affected if it becomes invisible.
         */
        if (!can_see(ch, victim)
        &&  ch->fighting != victim
        &&  victim->fighting != ch)
        {
                return FALSE;
        }

        return TRUE;
}

static void turn_undead_chances(CHAR_DATA *ch, CHAR_DATA *victim,
                                int learned, int *turn_chance,
                                int *destroy_chance)
{
        int level_gap = ch->level - victim->level;
        int rank = IS_NPC(victim) ? rank_sn(victim) : 1;
        int rank_penalty = UMAX(0, rank - 1) * 10;
        int turn_base;
        int destroy_base;

        *turn_chance = 0;
        *destroy_chance = 0;

        if (level_gap < -10)
                return;

        /*
         * At full skill, equal-level undead have a 50% turn chance.
         * Each level of difference moves that chance by four points.
         */
        turn_base = 50 + 4 * level_gap - rank_penalty
                  + holy_focus_turn_bonus(ch);
        turn_base = URANGE(0, turn_base,
                           level_gap > 10 ? 99 : 95);
        *turn_chance = turn_base * learned / 100;

        /*
         * Player vampires can be shaken, but never destroyed.
         * Major bosses and protected mobiles keep their safeguards.
         */
        if (!IS_NPC(victim)
        ||  level_gap <= 10
        ||  rank >= 4
        ||  IS_SET(victim->act, ACT_UNKILLABLE)
        ||  IS_SET(victim->act, ACT_INVULNERABLE))
        {
                return;
        }

        /*
         * At an eleven-level advantage, 44 points of the successful
         * range are destruction. One roll decides destroy, repel or fail.
         */
        destroy_base = 44 + 4 * (level_gap - 11) - rank_penalty;
        destroy_base = URANGE(0, destroy_base, 99);

        *destroy_chance =
            UMIN(*turn_chance, destroy_base * learned / 100);
}

void turn_undead(CHAR_DATA *ch, int sn, int learned)
{
        AFFECT_DATA af;
        CHAR_DATA *victim;
        CHAR_DATA *victim_next;
        ROOM_INDEX_DATA *room;
        int turn_chance;
        int destroy_chance;
        int roll;
        int caster_deaths;
        bool found = FALSE;

        if (!ch
        ||  ch->deleted
        ||  IS_NPC(ch)
        ||  !ch->in_room
        ||  sn < 0
        ||  sn >= MAX_SKILL)
        {
                return;
        }

        room = ch->in_room;
        caster_deaths = action_deaths(ch);
        if (!action_character_in_room(ch, room, caster_deaths))
                return;

        if (IS_SET(room->room_flags, ROOM_SAFE)
        ||  IS_SET(room->area->area_flags, AREA_FLAG_SAFE))
        {
                send_to_char(
                    "This is not a place to call down that kind of force.\n\r",
                    ch);
                return;
        }

        for (victim = room->people; victim;
             victim = victim->next_in_room)
        {
                if (turn_undead_target_allowed(ch, victim)
                &&  !is_affected(victim, gsn_turn_undead))
                {
                        found = TRUE;
                        break;
                }
        }

        if (!found)
        {
                send_to_char(
                    "There are no undead here you can turn now.\n\r",
                    ch);
                return;
        }

        learned = URANGE(0, learned, 100);
        WAIT_STATE(ch, skill_table[sn].beats);

        if (sn == gsn_chant_of_turning)
        {
                send_to_char(
                    "You raise your voice in a chant to drive the undead back.\n\r",
                    ch);
                act("$n raises $s voice in a chant to drive the undead back!",
                    ch, NULL, NULL, TO_ROOM);
        }
        else
        {
                send_to_char(
                    "You call on divine power to drive the undead back.\n\r",
                    ch);
                act("$n calls on divine power to drive the undead back!",
                    ch, NULL, NULL, TO_ROOM);
        }

        for (victim = room->people; victim; victim = victim_next)
        {
                CHAR_DATA *pvp_target;
                unsigned long int old_body_form;


                victim_next = victim->next_in_room;

                /* A death program can kill us and send us back to this room. */
                if (!action_character_in_room(ch, room, caster_deaths))
                        break;

                if (!turn_undead_target_allowed(ch, victim)
                ||  is_affected(victim, gsn_turn_undead))
                {
                        continue;
                }

                /*
                 * Turning a player's servant counts as hostility toward
                 * that player. Check PvP rules only for a real attempt.
                 */
                if (!IS_NPC(victim))
                {
                        pvp_target = victim;
                }
                else if (!turn_undead_controller(ch, victim, &pvp_target))
                {
                        continue;
                }

                if (pvp_target)
                {
                        if (is_safe(ch, pvp_target))
                                continue;

                        check_killer(ch, pvp_target);
                }

                turn_undead_chances(ch, victim, learned,
                                    &turn_chance, &destroy_chance);
                roll = number_percent();

                /*
                 * TURN and the Bard chant share this recovery period.
                 * For a successfully turned player vampire, this same
                 * affect also carries the temporary hitroll penalty.
                 */
                memset(&af, 0, sizeof(af));
                af.type = gsn_turn_undead;
                af.duration = 2;
                af.location = APPLY_NONE;
                af.modifier = 0;
                af.bitvector = 0;

                if (!IS_NPC(victim) && roll <= turn_chance)
                {
                        af.location = APPLY_HITROLL;
                        af.modifier = -(4 + (16 * (URANGE(1, victim->level, 100) - 1) + 49) / 99);
                }

                affect_to_char(victim, &af);

                if (IS_NPC(victim) && roll <= destroy_chance)
                {
                        act("$N crumbles under your turning!",
                            ch, NULL, victim, TO_CHAR);
                        act("$N crumbles under $n's turning!",
                            ch, NULL, victim, TO_NOTVICT);

                        /*
                         * Keep normal kill credit and equipment handling,
                         * but leave no biological corpse.
                         */
                        old_body_form = victim->body_form;
                        SET_BIT(victim->body_form, BODY_NO_CORPSE);

                        if (!aggro_damage(ch, victim,
                                          UMAX(1, victim->hit))
                        &&  !victim->deleted)
                        {
                                victim->body_form = old_body_form;
                        }

                        continue;
                }

                if (roll <= turn_chance)
                {
                        act("$N recoils from your turning!",
                            ch, NULL, victim, TO_CHAR);
                        act("$N recoils from $n's turning!",
                            ch, NULL, victim, TO_NOTVICT);
                        act("The turning force drives you back!",
                            ch, NULL, victim, TO_VICT);

                        WAIT_STATE(victim, 2 * PULSE_VIOLENCE);

                        if (!IS_NPC(victim))
                        {
                                arena_commentary(
                                    "$n's turning makes $N recoil.",
                                    ch, victim);
                                continue;
                        }

                        /*
                         * Ordinary fighting undead may flee.
                         * Sentinels and major bosses keep their place.
                         */
                        if (!IS_SET(victim->act, ACT_SENTINEL)
                        &&  rank_sn(victim) < 4
                        &&  victim->fighting)
                        {
                                do_flee(victim, "Fear");
                        }

                        if (!victim->deleted
                        &&  victim->in_room == room)
                        {
                                stop_fighting(victim, TRUE);
                        }

                        continue;
                }

                act("$N stands firm against your call.",
                    ch, NULL, victim, TO_CHAR);

                if (IS_NPC(victim))
                        damage(ch, victim, 0, sn, FALSE);
        }
}

void do_turn(CHAR_DATA *ch, char *argument)
{
        (void)argument;

        if (IS_NPC(ch) || !CAN_DO(ch, gsn_turn_undead))
        {
                send_to_char(
                    "You have not learned how to turn the undead.\n\r",
                    ch);
                return;
        }

        turn_undead(ch, gsn_turn_undead,
                    ch->pcdata->learned[gsn_turn_undead]);
}

void do_headbutt(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;

        /* if (IS_NPC(ch)
        && !( ch->spec_fun == spec_lookup("spec_warrior")
           || ch->spec_fun == spec_lookup("spec_sahuagin_infantry")
           || ch->spec_fun == spec_lookup("spec_sahuagin_cavalry")
           || ch->spec_fun == spec_lookup("spec_grail")
           || ch->spec_fun == spec_lookup("spec_kappa")
           || ch->spec_fun == spec_lookup("spec_sahuagin_guard")
           || ch->spec_fun == spec_lookup("spec_guard") ) )
                return;
        */

        if (IS_NPC(ch) && (ch->master))
        {
                return;
        }

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_headbutt))
        {
                send_to_char("You cannot headbutt.\n\r", ch);
                return;
        }

        if (!(victim = ch->fighting))
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        if (ch->mount)
        {
                send_to_char("Not while mounted.\n\n", ch);
                return;
        }

        if (!HAS_HEAD(victim))
        {
                act("$C has no head for you to butt!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_HUGE(victim))
        {
                act("$C is too large for you to headbutt!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("Your head is far too damaged to be smashing it into things!\n\n", ch);
                return;
        }

        if (IS_NPC(ch) || number_percent() < ch->pcdata->learned[gsn_headbutt])
        {
                if (IS_NPC(victim))
                {
                        if (!IS_SET(victim->act, ACT_OBJECT))
                        {
                                act("Your {Cheadbutt{x causes $N to lose $S balance!", ch, NULL, victim, TO_CHAR);
                        }
                        else
                        {
                                act("{CYou smash your head into $N!{x", ch, NULL, victim, TO_CHAR);
                        }
                }
                else
                {
                        act("Your {Cheadbutt{x causes $N to lose $S balance!", ch, NULL, victim, TO_CHAR);
                }

                act("$n {Cheadbutts{x you - you see red!", ch, NULL, victim, TO_VICT);
                act("$n {Cheadbutts{x $N!", ch, NULL, victim, TO_NOTVICT);

                arena_commentary("$n headbutts $N to the ground.", ch, victim);

                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
                damage(ch, victim, (ch->level / 2) + number_range(1, ch->level * 3), gsn_headbutt, FALSE);

                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                        return;

                if (!IS_NPC(ch) && number_percent() < ch->pcdata->learned[gsn_second_headbutt])
                        damage(ch, victim, (ch->level / 2) + number_range(10, ch->level * 3),
                               gsn_second_headbutt, FALSE);
        }
        else
        {
                damage(ch, victim, 0, gsn_headbutt, FALSE);
                WAIT_STATE(ch, PULSE_VIOLENCE);
        }
}

void do_decapitate(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        OBJ_DATA *wobj;
        BLOOD_CONTACT blood;
        char arg[MAX_INPUT_LENGTH];
        int chance;
        char msg[MAX_STRING_LENGTH];
        int vnum;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_decapitate))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        /*
         * Prefer a valid primary vorpal; otherwise use the off-hand vorpal.
         * Keep this pointer for both the chance and damage calculations.
         */
        wobj = get_attack_weapon(ch, WEAR_WIELD);

        if (!wobj
        ||  wobj->deleted
        ||  wobj->item_type != ITEM_WEAPON
        ||  !IS_OBJ_STAT(wobj, ITEM_VORPAL))
        {
                wobj = get_attack_weapon(ch, WEAR_DUAL);
        }

        if (!wobj
        ||  wobj->deleted
        ||  wobj->item_type != ITEM_WEAPON
        ||  !IS_OBJ_STAT(wobj, ITEM_VORPAL))
        {
                send_to_char("You must wield a vorpal to decapitate!\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You must be engaged in combat.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        one_argument(argument, arg);
        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You cannot decapitate yourself.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't decapitate an object.\n\r", ch);
                return;
        }

        /*
         * Do not fabricate severed remains for an inorganic, no-corpse
         * creature. Corpse-producing inorganic targets retain their
         * existing eligibility.
         */
        if (IS_NPC(victim)
        &&  IS_INORGANIC(victim)
        &&  !MAKES_CORPSE(victim))
        {
                act("$N has no physical head that can be severed.",
                    ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_NPC(victim) && !HAS_HEAD(victim))
        {
                act("$N doesn't have a head to chop off!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_UNKILLABLE))
        {
                send_to_char("That won't work on them.\n\r", ch);
                return;
        }

        if (victim->hit > effective_max_hit(victim) / 5)
        {
                act("$N's reflexes are still too good.", ch, NULL, victim, TO_CHAR);
                return;
        }

        chance = 0;

        if (!IS_NPC(ch))
        {
                chance = ch->pcdata->learned[gsn_decapitate];
                chance += (ch->level - victim->level) * 2;
        }

        if (chance < 5)
                chance = 5;

        if (chance > 95)
                chance = 95;

        chance = object_effect_threshold(
            ch, victim, gsn_decapitate, wobj, chance, 95);

        act("{WYou swing your vorpal blade at $N...{x", ch, NULL, victim, TO_CHAR);
        WAIT_STATE(ch, skill_table[gsn_decapitate].beats);

        if (number_percent() < chance)
        {
                act("{B$C's head is detached from $S neck!!{x", ch, NULL, victim, TO_CHAR);
                act("{B$c swings $s blade at $N, causing $N's head to separate from $S body and fly away!!{x",
                    ch, NULL, victim, TO_NOTVICT);
                act("{B$c DECAPITATES you!!{x", ch, NULL, victim, TO_VICT);

                if (IS_NPC(victim))
                        sprintf(msg, "%s's severed head rolls around in front of you.",
                                victim->short_descr);
                else
                        sprintf(msg, "%s's severed head rolls around in front of you.",
                                victim->name);

                act(msg, ch, NULL, NULL, TO_ROOM);
                arena_commentary("$c decapitates $N!", ch, victim);

                vnum = OBJ_VNUM_SEVERED_HEAD;

                if (vnum != 0)
                {
                        OBJ_DATA *obj;
                        char *name;
                        char buf[MAX_STRING_LENGTH];

                        name = IS_NPC(victim) ? victim->short_descr : victim->name;
                        obj = create_object(get_obj_index(vnum), 0, "common", CREATED_NO_RANDOMISER);
                        obj->timer = number_range(4, 7);
                        obj->timermax = obj->timer;

                        sprintf(buf, obj->short_descr, name);
                        free_string(obj->short_descr);
                        obj->short_descr = str_dup(buf);

                        sprintf(buf, obj->description, name);
                        free_string(obj->description);
                        obj->description = str_dup(buf);

                        obj_to_room(obj, ch->in_room);
                }

                /* A severing blade can splash blood even on a killing hit. */
                memset(&blood, 0, sizeof(blood));
                blood.melee = TRUE;
                damage_from_object_internal(
                    ch, victim, effective_max_hit(victim) / 2,
                    gsn_decapitate, FALSE, wobj, NULL, &blood);
                return;
        }
        else
        {
                send_to_char("You failed.\n\r", ch);
                return;
        }
}

void do_snap_neck(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_snap_neck))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You must be engaged in combat.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        one_argument(argument, arg);

        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim != ch && is_safe(ch, victim))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't snap the neck of an object.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && !HAS_HEAD(victim))
        {
                act("$N has no neck for you to break!\n\r", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim->hit > effective_max_hit(victim) / 5)
        {
                act("$N's reflexes are still too good.", ch, NULL, victim, TO_CHAR);
                return;
        }

        chance = 0;

        if (!IS_NPC(ch))
        {
                chance = ch->pcdata->learned[gsn_snap_neck] / 2;
                chance += get_curr_dex(ch);
                chance += (ch->level - victim->level) * 2;
        }

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
        {
                chance = (chance / 2);
        }

        act("You attempt to snap $N's spinal column at the neck...",
            ch, NULL, victim, TO_CHAR);
        WAIT_STATE(ch, skill_table[gsn_snap_neck].beats);

        if (number_percent() < chance)
        {
                act("You grab $N's head and violently wrench it around.... *CRACK*!!",
                    ch, NULL, victim, TO_CHAR);
                act("$n grabs $N's head and twists violently... *CRACK*!!",
                    ch, NULL, victim, TO_NOTVICT);
                act("$n violently twists your head!!", ch, NULL, victim, TO_VICT);
                arena_commentary("$n snaps $N's neck.", ch, victim);

                damage(ch, victim, effective_max_hit(victim) / 2, gsn_snap_neck, FALSE);
                return;
        }
        else
        {
                send_to_char("You missed.\n\r", ch);
                act("$n attempts to break $N's neck, but fails.", ch, NULL, victim, TO_ROOM);
                return;
        }
}

void do_stun(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        OBJ_DATA *source;
        CHAR_DATA *victim;
        AFFECT_DATA af;
        char arg[MAX_INPUT_LENGTH];
        unsigned long int res_types;
        int chance = 0;

        if (IS_NPC(ch))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_stun))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (ch->fighting)
        {
                send_to_char("You can't try to stun anything while fighting!\n\r", ch);
                return;
        }

        if (is_affected(ch, gsn_mount))
        {
                send_to_char("Not while mounted.\n\r", ch);
                return;
        }

        /*
         * Prefer a qualifying primary weapon; otherwise use the off-hand.
         * Keep the actual selected object for resistance classification.
         */
        obj = get_attack_weapon(ch, WEAR_WIELD);

        if (!obj || obj->deleted || !is_blunt_weapon(obj))
                obj = get_attack_weapon(ch, WEAR_DUAL);

        if (!obj || obj->deleted || !is_blunt_weapon(obj))
        {
                send_to_char(
                    "You need a weapon that pounds, blasts or crushes "
                    "in order to stun.\n\r",
                    ch);
                return;
        }

        if (!check_blind(ch))
                return;

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Who do you want to try and knock out?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("How can you knock yourself out?\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't stun an object.\n\r", ch);
                return;
        }

        /*
         * A biological knockout requires organic NPC physiology.
         * This does not change any PC resistance or target profile.
         */
        if (IS_NPC(victim) && IS_INORGANIC(victim))
        {
                act("$N cannot be knocked unconscious by that blow.",
                    ch, NULL, victim, TO_CHAR);
                return;
        }

        if (!HAS_HEAD(victim))
        {
                act("$C has no head for you to whack!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_HUGE(victim))
        {
                act("$C is too large for you to stun!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (is_affected(victim, gsn_stun))
        {
                send_to_char("They are already stunned.\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You cannot stun a fighting person.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (is_affected(victim, gsn_gaias_warning))
        {
                act("You attempt to stun $N, but they deftly step aside.",
                    ch, NULL, victim, TO_CHAR);
                act("Sensing impending danger, you step to one side, just as $n's bludgeon flashes by.",
                    ch, NULL, victim, TO_VICT);
                act("$n's attempted stun is thwarted by $N's acute awareness.",
                    ch, NULL, victim, TO_NOTVICT);
                damage(ch, victim, 0, gsn_stun, FALSE);
                return;
        }

        WAIT_STATE(ch, skill_table[gsn_stun].beats);

        /*
         * NPC callers have already returned at the top of do_stun().
         */
        chance = ch->pcdata->learned[gsn_stun];
        chance += (ch->level - victim->level) * 5;
        chance = URANGE(5, chance, 95);

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_CLAN_GUARD))
        {
                damage(ch, victim, 0, gsn_stun, FALSE);
                return;
        }

        WAIT_STATE(ch, PULSE_VIOLENCE);

        /*
         * Body-part objects retain the skill's natural-contact defaults.
         * They must not borrow silver, cold iron or magic from equipment.
         */
        source = IS_OBJ_STAT(obj, ITEM_BODY_PART) ? NULL : obj;

        res_types = object_attack_resistance_types(gsn_stun, source);

        /*
         * Reject impossible contact before applying sleep or victim lag.
         * Retain the existing zero-damage failed-attempt path.
         */
        if (object_attack_is_immune(ch, victim, gsn_stun, source))
        {
                act("Your stunning blow cannot affect $N.",
                    ch, NULL, victim, TO_CHAR);
                damage(ch, victim, 0, gsn_stun, FALSE);
                return;
        }

        /*
         * Stun uses its complete impact/status mask, not material alone.
         * Resolve once, then adjust the existing success roll once.
         */
        chance = resistance_result_threshold(
            get_object_contact_resistance_result(ch, victim, res_types, source),
            chance,
            95);

        if (number_percent() < chance)
        {
                act("You viciously pound $N, causing $M to buckle and collapse.",
                    ch, NULL, victim, TO_CHAR);
                act("You legs buckles and you collapse, unable to arise.", ch, NULL, victim, TO_VICT);
                act("$n walks up and pounds $N on the head causing $N to collapse.",
                    ch, NULL, victim, TO_NOTVICT);
                arena_commentary("$n stuns $N.", ch, victim);

                af.type = gsn_stun;
                af.modifier = 0;
                af.location = APPLY_NONE;
                af.duration = 0;
                af.bitvector = AFF_SLEEP;
                affect_to_char(victim, &af);

                check_group_bonus(ch, victim);
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
                force_sleep(victim, ch);
        }
        else
                damage(ch, victim, 0, gsn_stun, FALSE);
}

void do_disarm(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int percent;

        if (IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
        {
                send_to_char("<39>A powerful enchantment prevents you from disarming anyone here.<0>\n\r", ch);
                return;
        }

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_disarm))
        {
                send_to_char("You don't know how to disarm opponents.\n\r", ch);
                return;
        }

        if (!get_attack_weapon(ch, WEAR_WIELD))
        {
                send_to_char("You must wield a weapon to disarm.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        one_argument(argument, arg);

        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim->fighting != ch && ch->fighting != victim)
        {
                act("$E is not fighting you!", ch, NULL, victim, TO_CHAR);
                return;
        }

        obj = disarm_weapon(victim);

        if (!obj)
        {
                send_to_char("{WYour opponent is not wielding a weapon.{x\n\r", ch);
                return;
        }

        if (IS_SET(obj->extra_flags, ITEM_BODY_PART))
        {
                send_to_char("You cannot disarm your opponent's body parts.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, PULSE_VIOLENCE);
        percent = number_percent() + victim->level - ch->level;

        if (IS_NPC(ch) || percent < ch->pcdata->learned[gsn_disarm] * 2 / 3)
                disarm(ch, victim);

        else
                send_to_char("<51>Your disarm attempt failed.<0>\n\r", ch);
        return;
}

void do_trip(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        CHAR_DATA *victim;
        int chance;

        one_argument(argument, arg);

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_trip))
        {
                send_to_char("Tripping?  You'd be better off tying their shoelaces together!\n\r", ch);
                return;
        }

        if (IS_NPC(ch) && !HAS_LEGS(ch))
                return;

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        one_argument(argument, arg);

        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("You can't trip up an OBJECT, weirdo.\n\r", ch);
                return;
        }

        if (IS_NPC(victim) && !HAS_LEGS(victim))
        {
                act("$N has no legs for you to trip up!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim->mount)
        {
                send_to_char("You can't trip a mounted player.\n\r", ch);
                return;
        }

        if (ch->mount)
        {
                send_to_char("You can't trip while mounted.\n\r", ch);
                return;
        }

        if (ch->in_room->sector_type == SECT_UNDERWATER || ch->in_room->sector_type == SECT_WATER_SWIM || ch->in_room->sector_type == SECT_WATER_NOSWIM)
        {
                send_to_char("You can't trip in water without firm ground beneath you.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_FLYING))
        {
                act("$S feet aren't on the ground.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim->position < POS_FIGHTING)
        {
                act("$N is already down.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You fall flat on your face!\n\r", ch);
                WAIT_STATE(ch, 2 * skill_table[gsn_trip].beats);
                act("$n trips over $s own feet!", ch, NULL, NULL, TO_ROOM);
                return;
        }

        if (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
        {
                act("$N is your beloved master.", ch, NULL, victim, TO_CHAR);
                return;
        }

        chance = 0;

        if (!IS_NPC(ch))
        {
                chance = ch->pcdata->learned[gsn_trip] / 2;
                chance += get_curr_dex(ch);
                chance += (ch->level - victim->level) * 2;
        }

        if (IS_AFFECTED(ch, AFF_LEG_TRAUMA))
                chance /= 2;

        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);

        if (IS_NPC(ch) || number_percent() < chance)
        {
                act("<15>You trip $N and $E goes down!<0>", ch, NULL, victim, TO_CHAR);
                act("$n trips you and you go down!", ch, NULL, victim, TO_VICT);
                act("$n trips $N and $E goes down!", ch, NULL, victim, TO_NOTVICT);
                arena_commentary("$n trips up $N.", ch, victim);
                /* trip(ch, victim); */
                prone(ch, victim, gsn_trip, 1);
        }
        else
                send_to_char("You failed.\n\r", ch);
        return;
}

void do_grapple(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        CHAR_DATA *victim;
        int chance;

        if (IS_NPC(ch)
        && !mob_has_special(ch, spec_lookup("spec_kappa"))
        && !mob_has_special(ch, spec_lookup("spec_laghathti"))
        && !mob_has_special(ch, spec_lookup("spec_green_grung"))
        && !mob_has_special(ch, spec_lookup("spec_purple_grung"))
        && !mob_has_special(ch, spec_lookup("spec_orange_grung"))
        && !mob_has_special(ch, spec_lookup("spec_gold_grung"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_lieutenant"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_infantry"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_cavalry"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_baron"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_prince")))
                return;

        one_argument(argument, arg);

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_grapple))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        one_argument(argument, arg);
        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        {
                send_to_char("Wrestling moves don't work on objects.\n\r", ch);
                return;
        }

        if (IS_HUGE(victim))
        {
                act("$C is too large to grapple!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_AFFECTED(victim, AFF_FLYING))
        {
                act("$S feet aren't on the ground.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim->position < POS_FIGHTING)
        {
                act("$N is already down.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You fall flat on your face!\n\r", ch);
                WAIT_STATE(ch, 2 * skill_table[gsn_grapple].beats);
                act("$n trips over $s own feet!", ch, NULL, NULL, TO_ROOM);
                return;
        }

        if (IS_AFFECTED(ch, AFF_CHARM) && ch->master == victim)
        {
                act("$N is your beloved master.", ch, NULL, victim, TO_CHAR);
                return;
        }

        chance = 0;

        if (!IS_NPC(ch))
        {
                chance = ch->pcdata->learned[gsn_grapple];
                chance += (ch->level - victim->level) * 2;
        }

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
        {
                chance = ((chance / 3) * 2);
        }

        if (IS_AFFECTED(ch, AFF_LEG_TRAUMA))
        {
                chance = ((chance / 3) * 2);
        }

        WAIT_STATE(ch, skill_table[gsn_grapple].beats);

        if ((IS_NPC(ch) || number_percent() < chance) && (victim->position == POS_FIGHTING) && (ch->dazed < 3))
        {
                act("You {Wgrapple{x $N down, winding $M.", ch, NULL, victim, TO_CHAR);
                act("$n {Wgrapples{x you down!", ch, NULL, victim, TO_VICT);
                act("$n {Wgrapples{x $N down!", ch, NULL, victim, TO_NOTVICT);
                arena_commentary("$n grapples $N to the ground.", ch, victim);

                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
                /*  one_hit (ch, victim, gsn_grapple); */
                daze(ch, victim, gsn_grapple, 1);
        }
        else if (ch->dazed >= 3)
                send_to_char("Your opponent has learnt to avoid your grapple.\n\r", ch);
        else
                send_to_char("Your grapple fails.\n\r", ch);
}

/*
 * Flying Headbutt.  Grapple that does damage and hits flying people.
 * Shade - April 99
 */
void do_flying_headbutt(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        CHAR_DATA *victim;
        int chance;

        if (IS_NPC(ch)
        && !mob_has_special(ch, spec_lookup("spec_kappa"))
        && !mob_has_special(ch, spec_lookup("spec_green_grung"))
        && !mob_has_special(ch, spec_lookup("spec_purple_grung"))
        && !mob_has_special(ch, spec_lookup("spec_orange_grung"))
        && !mob_has_special(ch, spec_lookup("spec_gold_grung"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_lieutenant"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_infantry"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_cavalry"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_baron"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_prince")))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_flying_headbutt))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
                return;

        one_argument(argument, arg);
        victim = ch->fighting;

        /*
         * Moved to before the head/huge checks
         */

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (victim != ch && is_safe(ch, victim))
                return;

        if (!HAS_HEAD(victim))
        {
                act("$C has no head for you to butt!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_HUGE(victim))
        {
                act("$C is too large for you to headbutt!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim->position < POS_FIGHTING)
        {
                act("$N is already down.", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You leap up and fall face-first!\n\r", ch);
                WAIT_STATE(ch, 2 * skill_table[gsn_flying_headbutt].beats);
                act("$n leaps up and crashes down in a pile!", ch, NULL, NULL, TO_ROOM);
                return;
        }

        chance = 0;

        if (!IS_NPC(ch))
                chance = ch->pcdata->learned[gsn_flying_headbutt];

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("Your head is far too damaged to be smashing it into things!\n\r", ch);
                return;
        }

        WAIT_STATE(ch, skill_table[gsn_flying_headbutt].beats);

        if ((IS_NPC(ch) || number_percent() < chance) && victim->position == POS_FIGHTING)
        {
                act("You leap upand {Cheadbutt{x $N down!",
                    ch, NULL, victim, TO_CHAR);
                act("$n leaps at you and {Cheadbutts{x you down!",
                    ch, NULL, victim, TO_VICT);
                act("$n leaps up and {Cheadbutts{x $N down!",
                    ch, NULL, victim, TO_NOTVICT);
                arena_commentary("$n's flying headbutt knocks $N to the ground.", ch, victim);

                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
                WAIT_STATE(victim, 2 * PULSE_VIOLENCE);

                damage(ch, victim, number_range(ch->level, ch->level * 2), gsn_flying_headbutt,
                       FALSE);

                if (!ch->fighting)
                        return;

                one_hit(ch, victim, gsn_grapple, FALSE); /* grapple so that msg is extra attack not flying headbutt */
        }
        else
        {
                send_to_char("Your flying headbutt misses and you crash in a heap.\n\r", ch);
                act("$n flies through the air and crashes in a heap!", ch, NULL, victim,
                    TO_NOTVICT);
        }
}

/*
 * Mobs using magical items by Spitfire from merc mailing list .
 * Modified to give every magical item an equal chance of being used plus
 * eating pills -Kahn
 *
 * Made smarter by Gezhp 2000
 */
void use_magical_item(CHAR_DATA *ch)
{
        OBJ_DATA *obj;
        OBJ_DATA *cobj = NULL;
        int number = 0;
        char buf[MAX_INPUT_LENGTH];

        const int sn_dispel_magic = skill_lookup("dispel magic");

        for (obj = ch->carrying; obj; obj = obj->next_content)
        {
                if ((obj->item_type == ITEM_SCROLL || obj->item_type == ITEM_WAND || obj->item_type == ITEM_STAFF || obj->item_type == ITEM_POTION || obj->item_type == ITEM_PAINT || obj->item_type == ITEM_PILL) && number_range(0, number) == 0)
                {
                        cobj = obj;
                        number++;
                }
        }

        if (!cobj || !ch->fighting)
                return;

        switch (cobj->item_type)
        {
        case ITEM_SCROLL:
                if (cobj->wear_loc == WEAR_HOLD)
                        do_recite(ch, "");
                return;

        case ITEM_POTION:
                sprintf(buf, "%s", cobj->name);
                do_quaff(ch, buf);
                return;

        case ITEM_PAINT:
                sprintf(buf, "%s", cobj->name);
                do_smear(ch, buf);
                return;

        case ITEM_PILL:
                sprintf(buf, "%s", cobj->name);
                do_eat(ch, buf);
                return;

        case ITEM_WAND:
                if (cobj->wear_loc == WEAR_HOLD)
                {
                        if (cobj->value[3] < 0 || cobj->value[3] >= MAX_SKILL)
                                break;

                        /* A combat wand must not heal or strengthen the opponent. */
                        if (spell_benefits_undead(cobj->value[3], ch->fighting))
                                break;

                        /*
                         * Hack: dispel_magic is not defined as an offensive spell,
                         * so mob targets itself.  We want it to target its
                         * opponent.  Gezhp
                         */
                        if (cobj->value[3] == sn_dispel_magic)
                        {
                                sprintf(buf, "%s", ch->fighting->name);
                                do_zap(ch, buf);
                                return;
                        }

                        switch (skill_table[cobj->value[3]].target)
                        {
                        case TAR_CHAR_OFFENSIVE:
                        case TAR_IGNORE:
                                sprintf(buf, "%s", ch->fighting->name);
                                do_zap(ch, buf);
                                break;

                        case TAR_CHAR_DEFENSIVE:
                        case TAR_CHAR_SELF:
                                sprintf(buf, "%s", ch->name);
                                do_zap(ch, buf);
                                break;
                        }
                }
                break;

        case ITEM_STAFF:
                if (cobj->wear_loc == WEAR_HOLD)
                {
                        if (cobj->value[3] < 0 || cobj->value[3] >= MAX_SKILL)
                                break;
                        switch (skill_table[cobj->value[3]].target)
                        {
                        case TAR_CHAR_OFFENSIVE:
                        case TAR_IGNORE:
                                do_brandish(ch, "");
                                break;
                        }
                }
                break;
        }
}

void do_sla(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *rch;

        rch = get_char(ch);

        if (!authorized(rch, gsn_slay))
                return;

        send_to_char("If you want to SLAY, spell it out.\n\r", ch);
        return;
}

void do_slay(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        CHAR_DATA *rch;
        char arg[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];

        rch = get_char(ch);

        if (!authorized(rch, gsn_slay))
                return;

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Slay whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (ch == victim)
        {
                send_to_char("Suicide is a mortal sin.\n\r", ch);
                return;
        }

        if (!IS_NPC(victim) && victim->level >= ch->level)
        {
                send_to_char("You failed.\n\r", ch);
                return;
        }

        act("You slay $M in cold blood!", ch, NULL, victim, TO_CHAR);
        act("$n slays you in cold blood!", ch, NULL, victim, TO_VICT);
        act("$n slays $N in cold blood!", ch, NULL, victim, TO_NOTVICT);

        if (victim->rider)
        {
                send_to_char("Your mount collapses, throwing you off it!\n\r",
                             victim->rider);
                act("$c collapses, throwing $N off!", victim, NULL,
                    victim->rider, TO_NOTVICT);
                victim->rider->position = POS_RESTING;
                strip_mount(victim->rider);
        }

        if (victim->mount)
        {
                act("$c falls from $s mount.", victim, NULL, NULL, TO_ROOM);
                victim->position = POS_RESTING;
                strip_mount(victim);
        }

        raw_kill(ch, victim, TRUE);

        if (!IS_NPC(victim))
        {
                sprintf(buf, "OH NO!!  %s has been SLAIN by %s!\n\r",
                        victim->name, ch->name);
                do_info(victim, buf);
        }

        return;
}

void do_swoop(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];

        if (IS_NPC(ch))
                return;

        if (ch->form != FORM_PHOENIX)
        {
                send_to_char("You need to be in phoenix form to swoop.\n\r", ch);
                return;
        }

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_swoop))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't in combat with anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg);
        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("Swoop whom?\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You can't swoop yourself!\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        WAIT_STATE(ch, PULSE_VIOLENCE);

        send_to_char("{RYou spread your flaming wings and swoop at your opponent!{x\n\r", ch);
        act("$c swoops towards $N with $s flaming wings!", ch, NULL, victim, TO_ROOM);

        if (number_percent() < ch->pcdata->learned[gsn_swoop])
        {
                arena_commentary("$n swoops at $N in their phoenix form!", ch, victim);

                WAIT_STATE(ch, 1.5 * PULSE_VIOLENCE);
                one_hit(ch, victim, gsn_swoop, FALSE);

                if (number_percent() < (ch->pcdata->learned[gsn_swoop] / 3))
                {
                        send_to_char("{WYou circle back to swoop your opponent a second time!{x\n\r", ch);
                        act("$c attacks $N a second time with $s flaming wings!", ch, NULL, victim, TO_ROOM);
                        one_hit(ch, victim, gsn_swoop, FALSE);
                }

                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                        return;
        }
        else
                damage(ch, victim, 0, gsn_swoop, FALSE);
}

void do_whirlwind(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *vch;
        CHAR_DATA *vch_next;
        int count = 0;

        if (IS_NPC(ch)
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_lieutenant"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_baron"))
        && !mob_has_special(ch, spec_lookup("spec_orange_grung"))
        && !mob_has_special(ch, spec_lookup("spec_sahuagin_prince")))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_whirlwind) && ch->form != FORM_HYDRA)
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (is_affected(ch, gsn_mount))
        {
                send_to_char("You cannot do that while mounted.\n\r", ch);
                return;
        }

        if (!check_blind(ch))
        {
                send_to_char("You cannot see!\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        for (vch = ch->in_room->people; vch; vch = vch_next)
        {
                vch_next = vch->next_in_room;

                if (ch == vch)
                        continue;

                if (vch->deleted)
                        continue;

                if (!IS_NPC(vch) && ch->fighting != vch)
                        continue;

                if (is_same_group(vch, ch))
                        continue;

                if (is_group_members_mount(vch, ch))
                        continue;

                if (!can_see(ch, vch))
                        continue;

                if (!mob_interacts_players(vch))
                        continue;

                if (count == 0)
                {
                        act("$n flails around in a fury!", ch, NULL, NULL, TO_ROOM);
                        arena_commentary("$n whirlwinds.", ch, ch);
                        count = 1;
                }

                act("You attack $N in a frenzy of bloodlust!", ch, NULL, vch, TO_CHAR);
                WAIT_STATE(ch, skill_table[gsn_whirlwind].beats);
                one_hit(ch, vch, gsn_whirlwind, FALSE);
        }
}

void do_hurl(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg1[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];
        char buf2[MAX_STRING_LENGTH];

        if (IS_NPC(ch))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_hurl))
        {
                send_to_char("You better leave that to a smithy.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg1);
        victim = ch->fighting;

        if (IS_AFFECTED(ch, AFF_BLIND))
        {
                send_to_char("You can't see anything!\n\r", ch);
                return;
        }

        if (arg1[0] == '\0')
        {
                send_to_char("Hurl what?\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You can't hurl anything at yourself!\n\r", ch);
                return;
        }

        if (!(obj = get_obj_wear(ch, arg1)))
        {
                send_to_char("You do not have that item.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (!IS_SET(obj->ego_flags, EGO_ITEM_CHAINED))
        {
                send_to_char("You're not going to throw away something thats not chained.\n\r", ch);
                return;
        }

        if (obj->item_type != ITEM_WEAPON
        &&  obj->wear_loc != WEAR_SHIELD)
        {
                send_to_char(
                    "You can only hurl a weapon or an equipped shield.\n\r",
                    ch);
                return;
        }

        if (obj->item_type != ITEM_WEAPON) /*do this if hurling a shield */
        {
                int chance;
                if (is_affected(victim, gsn_stun))
                {
                        sprintf(buf2, "It looks like %s is already stunned.\n\r",
                                (IS_NPC(victim)) ? victim->short_descr : victim->name);
                        send_to_char(buf2, ch);
                        return;
                }

                if (is_safe(ch, victim))
                        return;

                WAIT_STATE(ch, skill_table[gsn_hurl].beats);

                chance = ch->pcdata->learned[gsn_hurl];
                chance += (ch->level - victim->level) * 5;
                chance = URANGE(5, chance, 95);

                WAIT_STATE(ch, PULSE_VIOLENCE);

                chance = object_effect_threshold(
                    ch, victim, gsn_hurl, obj, chance, 95);

                if (number_percent() < chance)
                {
                        act("You hurl your shield. It slams into the side of $S head.. THUNK!!",
                            ch, NULL, victim, TO_CHAR);
                        act("You're knocked out cold by a shield to the head.", ch, NULL, victim, TO_VICT);
                        act("$n hurls their shield at $N. It slams into the side of $S head... THUNK!",
                            ch, NULL, victim, TO_NOTVICT);
                        arena_commentary("$n knocks $N out cold.", ch, victim);
                        daze(ch, victim, gsn_hurl, 1);
                }
                else
                {
                        damage(ch, victim, 0, gsn_stun, FALSE);
                }
        }
        else if (obj->item_type == ITEM_WEAPON) /* do this if hurling a weapon */
        {

                WAIT_STATE(ch, PULSE_VIOLENCE);
                sprintf(buf, "You hurl {W%s{x at %s.\n\r", obj->short_descr, victim->short_descr);
                send_to_char(buf, ch);

                if ((!IS_AWAKE(victim) || !IS_NPC(ch)) && number_percent() < ch->pcdata->learned[gsn_hurl])
                {
                        arena_commentary("$n hurls their equipment at $N.", ch, victim);

                        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
                        damage_from_object(
                            ch,
                            victim,
                            (ch->level / 2)
                                + number_range(ch->level, ch->level * 2),
                            gsn_hurl,
                            FALSE,
                            obj);

                        if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                                return;
                }
                else
                {
                        damage(ch, victim, 0, gsn_hurl, FALSE);
                }
        }
}

static bool ranged_attacker_alive(CHAR_DATA *ch, int killed)
{
        return !ch->deleted && ch->in_room && ch->position != POS_DEAD
            && (IS_NPC(ch) || ch->pcdata->killed == killed);
}

static void restore_shoot_equipment(CHAR_DATA *ch, OBJ_DATA *obj,
                                    OBJ_DATA *objWield, OBJ_DATA *objShield,
                                    OBJ_DATA *objDual, int killed)
{
        /* Death can move the shooter and put the saved equipment in a corpse. */
        if (!ranged_attacker_alive(ch, killed))
                return;

        /* Restored slots may supply strength needed by each other. */
        begin_equipment_update();

        if (!obj->deleted && obj->carried_by == ch
        &&  get_eq_char(ch, WEAR_WIELD) == obj)
        {
                unequip_char(ch, obj);
                if (!get_eq_char(ch, WEAR_RANGED_WEAPON))
                        equip_char(ch, obj, WEAR_RANGED_WEAPON);
        }

        if (objWield && !objWield->deleted && objWield->carried_by == ch
        &&  objWield->wear_loc == WEAR_NONE && !get_eq_char(ch, WEAR_WIELD))
                equip_char(ch, objWield, WEAR_WIELD);

        if (objShield && !objShield->deleted && objShield->carried_by == ch
        &&  objShield->wear_loc == WEAR_NONE && !get_eq_char(ch, WEAR_SHIELD))
                equip_char(ch, objShield, WEAR_SHIELD);

        if (objDual && !objDual->deleted && objDual->carried_by == ch
        &&  objDual->wear_loc == WEAR_NONE && !get_eq_char(ch, WEAR_DUAL))
                equip_char(ch, objDual, WEAR_DUAL);

        end_equipment_update(ch);
}

static bool ready_shoot_weapon(CHAR_DATA *ch, OBJ_DATA *bow,
                               OBJ_DATA *wield, OBJ_DATA *shield,
                               OBJ_DATA *dual, int killed)
{
        OBJ_DATA *removed[3];
        int count = 0;

        if (wield)
                removed[count++] = wield;
        if (shield)
                removed[count++] = shield;
        if (dual)
                removed[count++] = dual;

        if (!can_hold_readied_bow(ch, bow, removed, count))
        {
                send_to_char("Your bow is too heavy to draw.\n\r", ch);
                return FALSE;
        }

        begin_equipment_update();
        for (int i = 0; i < count; i++)
                unequip_char(ch, removed[i]);
        equip_char(ch, bow, WEAR_WIELD);

        /* Roll back a failed swap while automatic drops are still deferred. */
        if (get_attack_weapon(ch, WEAR_WIELD) != bow
        ||  (!IS_NPC(ch) && get_obj_weight(bow) > str_app[get_curr_str(ch)].wield))
        {
                restore_shoot_equipment(ch, bow, wield, shield, dual, killed);
                end_equipment_update(ch);
                send_to_char("You cannot ready your bow to shoot.\n\r", ch);
                return FALSE;
        }

        /* Combat callbacks must see normal weight enforcement. */
        end_equipment_update(ch);
        return get_attack_weapon(ch, WEAR_WIELD) == bow;
}

void do_shoot(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj, *objWield, *objShield, *objDual;
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int num, i, killed;

        /* Made this available to NPCs --Owl 29/3/24 */

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_shoot))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (ch->fighting)
        {
                send_to_char("You're too close to shoot at anyone!\n\r", ch);
                return;
        }

        WAIT_STATE(ch, 2); /* Not too much spam thanks */

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                send_to_char("Shoot whom?\n\r", ch);
                return;
        }

        if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("Shoot whom?\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You can't shoot at yourself!\n\r", ch);
                return;
        }

        if (victim->fighting)
        {
                send_to_char("You can't shoot a fighting person.\n\r", ch);
                return;
        }

        obj = get_eq_char(ch, WEAR_RANGED_WEAPON);

        if (!obj || !IS_OBJ_STAT(obj, ITEM_BOW))
        {
                send_to_char("You must have a bow equipped to shoot.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
        {
                send_to_char("Your arm is too damaged to operate a weapon like that.\n\r", ch);
                return;
        }

        killed = IS_NPC(ch) ? 0 : ch->pcdata->killed;

        /* Preserve every slot before transient strength changes can drop gear. */
        objWield = get_eq_char(ch, WEAR_WIELD);
        objShield = get_eq_char(ch, WEAR_SHIELD);
        objDual = get_eq_char(ch, WEAR_DUAL);

        if (!ready_shoot_weapon(ch, obj, objWield, objShield, objDual, killed))
                return;
        WAIT_STATE(ch, PULSE_VIOLENCE);
        send_to_char("{WYou take aim and let loose!{x\n\r", ch);

        if (IS_NPC(ch))
        {
                /* A low-level NPC still fires one ordinary shot. */
                for (i = 0; i < UMAX(1, ch->level / 30); i++)
                {
                        one_hit(ch, victim, gsn_shoot, FALSE);

                        if (!ranged_attacker_alive(ch, killed) || victim->deleted
                        ||  victim->position == POS_DEAD || ch->in_room != victim->in_room
                        ||  get_attack_weapon(ch, WEAR_WIELD) != obj)
                                break;
                }
        }
        else if ((number_percent() < ch->pcdata->learned[gsn_shoot]) || (IS_AFFECTED(victim, AFF_HOLD)))
        {
                /* Shot check won't fail if victim is trapped/snared - Owl 11/6/22 */

                arena_commentary("$n shoots a volley of missiles at $N.", ch, victim);

                num = 1;

                if ((number_percent() < ch->pcdata->learned[gsn_second_shot]) || ((IS_AFFECTED(victim, AFF_HOLD)) && (ch->pcdata->learned[gsn_second_shot])))
                {
                        num++;
                }

                if ((number_percent() < ch->pcdata->learned[gsn_third_shot]) || ((IS_AFFECTED(victim, AFF_HOLD)) && (ch->pcdata->learned[gsn_third_shot])))
                {
                        num++;
                }

                for (i = 0; i < num; i++)
                {
                        one_hit(ch, victim, gsn_shoot, FALSE);

                        if (!ranged_attacker_alive(ch, killed) || victim->deleted
                        ||  victim->position == POS_DEAD || ch->in_room != victim->in_room
                        ||  get_attack_weapon(ch, WEAR_WIELD) != obj)
                                break;
                }
        }
        else
        {
                damage(ch, victim, 0, gsn_shoot, FALSE);
        }

        restore_shoot_equipment(ch, obj, objWield, objShield, objDual, killed);
}

void do_snap_shot(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj, *objWield, *objShield, *objDual;
        CHAR_DATA *victim;
        int killed;

        if (IS_NPC(ch))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_snap_shot))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You're not fighting anyone!\n\r", ch);
                return;
        }

        if (IS_AFFECTED(ch, AFF_ARM_TRAUMA))
        {
                send_to_char("Your arm is too damaged to operate that weapon.\n\r", ch);
                return;
        }

        victim = ch->fighting;
        killed = ch->pcdata->killed;

        obj = get_eq_char(ch, WEAR_RANGED_WEAPON);

        if (!obj || !IS_OBJ_STAT(obj, ITEM_BOW))
        {
                send_to_char("With what?\n\r", ch);
                return;
        }

        /* Preserve every slot before transient strength changes can drop gear. */
        objWield = get_eq_char(ch, WEAR_WIELD);
        objShield = get_eq_char(ch, WEAR_SHIELD);
        objDual = get_eq_char(ch, WEAR_DUAL);

        if (!ready_shoot_weapon(ch, obj, objWield, objShield, objDual, killed))
                return;
        WAIT_STATE(ch, 2 * PULSE_VIOLENCE); /* change of equipment, we'll make the wait state count regardless of hit */

        send_to_char("{WYou quickly grab your bow and fire off a shot!{x\n\r", ch);

        if (number_percent() < 50 + (ch->pcdata->learned[gsn_snap_shot] / 2))
        {
                arena_commentary("$n shoots a quick snap shot at $N.", ch, victim);
                one_hit(ch, victim, gsn_snap_shot, FALSE);
        }
        else
        {
                damage(ch, victim, 0, gsn_snap_shot, FALSE);
        }

        restore_shoot_equipment(ch, obj, objWield, objShield, objDual, killed);
}

void do_thrust(CHAR_DATA *ch, char *argument)
{
        OBJ_DATA *obj;
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];

        if (IS_NPC(ch))
                return;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_thrust))
        {
                send_to_char("Huh?\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg);
        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("Thrust whom?\n\r", ch);
                return;
        }

        if (victim == ch)
        {
                send_to_char("You cant thrust at yourself!\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (!(obj = get_attack_weapon(ch, WEAR_WIELD)) || !is_piercing_weapon(obj))
        {
                send_to_char("You can't use that weapon to thrust.\n\r", ch);
                return;
        }

        WAIT_STATE(ch, PULSE_VIOLENCE);

        send_to_char("You lunge forward at your opponent.\n\r", ch);

        if (number_percent() < ch->pcdata->learned[gsn_thrust])
        {
                arena_commentary("$n thrusts a blade into $N.", ch, victim);

                WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
                one_hit(ch, victim, gsn_thrust, FALSE);

                if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                        return;
        }
        else
                damage(ch, victim, 0, gsn_thrust, FALSE);
}

void do_tailwhip(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_tailwhip))
        {
                send_to_char("You cannot tailwhip.\n\r", ch);
                return;
        }

        if (ch->form != FORM_DRAGON)
        {
                send_to_char("You aren't in the correct form.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg);
        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (IS_AFFECTED(ch, AFF_TAIL_TRAUMA))
        {
                send_to_char("Your tail is too damaged to whip.\n\r", ch);
                return;
        }

        chance = ch->pcdata->learned[gsn_tailwhip];
        chance = UMIN(chance, 95);

        WAIT_STATE(ch, PULSE_VIOLENCE);

        if (number_percent() > chance)
        {
                act("You whip your tail at $N but miss $M.", ch, NULL, victim, TO_CHAR);
                act("$c whips $s tail at you but misses!", ch, NULL, victim, TO_VICT);
                act("$c whips $s tail at $N but misses $M.", ch, NULL, victim, TO_NOTVICT);
                return;
        }

        act("You whip your tail at $N and smash $M down!", ch, NULL, victim, TO_CHAR);
        act("$c whips $s tail at you and smashes you down!", ch, NULL, victim, TO_VICT);
        act("$c whips $s tail at $N and smashes $M down!", ch, NULL, victim, TO_NOTVICT);
        arena_commentary("$n tailwhips $N down.", ch, victim);

        WAIT_STATE(victim, 2 * PULSE_VIOLENCE);
        WAIT_STATE(ch, 2 * PULSE_VIOLENCE);
        damage(ch, victim, number_range(20, ch->level * 2), gsn_tailwhip, FALSE);

        if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                return;

        victim->position = POS_RESTING;
}

void do_flukeslap(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (!IS_NPC(ch))
        {
                send_to_char("Are you a whale? No. So, no.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg);
        victim = ch->fighting;

        if (IS_AFFECTED(victim, AFF_SWALLOWED))
        {
                send_to_char("You can't use your flukes to slap someone inside your body!\n\r", ch);
                return;
        }

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        if (IS_AFFECTED(ch, AFF_TAIL_TRAUMA))
        {
                send_to_char("Your flukes are too damaged to do that.\n\r", ch);
                return;
        }

        chance = 95;

        WAIT_STATE(ch, PULSE_VIOLENCE);

        if (number_percent() > chance)
        {
                act("You slap your flukes at $N but miss $M.", ch, NULL, victim, TO_CHAR);
                act("$c slaps $s flukes at you but misses!", ch, NULL, victim, TO_VICT);
                act("$c slaps $s flukes at $N but misses $M.", ch, NULL, victim, TO_NOTVICT);
                return;
        }

        act("You slap your flukes at $N and send $M reeling!", ch, NULL, victim, TO_CHAR);
        act("$c slaps $s flukes at you and sends you reeling!", ch, NULL, victim, TO_VICT);
        act("$c slaps $s flukes at $N and sends $M reeling!", ch, NULL, victim, TO_NOTVICT);
        arena_commentary("$c flukeslaps $N and sends $M reeling.", ch, victim);

        WAIT_STATE(victim, 3 * PULSE_VIOLENCE);
        WAIT_STATE(ch, 3 * PULSE_VIOLENCE);
        damage(ch, victim, number_range(30, ch->level * 2), gsn_flukeslap, FALSE);

        if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                return;

        victim->position = POS_RESTING;
}

void do_bubble_jet(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA   *victim;
        AFFECT_DATA  af;
        char         arg[MAX_INPUT_LENGTH];
        int          chance;
        int          dam;
        int          duration;
        bool         immune;
        ROOM_INDEX_DATA *room;
        int deaths = action_deaths(ch);
        int victim_deaths;

        if (!action_character_alive(ch, deaths))
                return;
        room = ch->in_room;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_bubble_jet))
        {
                send_to_char("You don't know how to do that.\n\r", ch);
                return;
        }

        if (!ch->in_room
        ||  (ch->in_room->sector_type != SECT_WATER_SWIM
        &&   ch->in_room->sector_type != SECT_WATER_NOSWIM
        &&   ch->in_room->sector_type != SECT_UNDERWATER
        &&   ch->in_room->sector_type != SECT_UNDERWATER_GROUND))
        {
                send_to_char("You need to be in water to use bubble jet.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg);
        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("Bubble jet whom?\n\r", ch);
                return;
        }

        victim_deaths = action_deaths(victim);
        if (!action_character_in_room(victim, room, victim_deaths))
                return;
        if (victim == ch || is_safe(ch, victim))
                return;

        chance = IS_NPC(ch) ? 90 : ch->pcdata->learned[gsn_bubble_jet];

        WAIT_STATE(ch, PULSE_VIOLENCE);

        if (number_percent() > chance)
        {
                act("You blast a stream of bubbles at $N, but miss $M.", ch, NULL, victim, TO_CHAR);
                act("$c blasts a stream of bubbles at you, but misses!", ch, NULL, victim, TO_VICT);
                act("$c blasts a stream of bubbles at $N, but misses $M.", ch, NULL, victim, TO_NOTVICT);
                sound_emit_room(ch->in_room, "sfx.skill.bubble_jet", -1, NULL);
                damage(ch, victim, 0, gsn_bubble_jet, FALSE);
                return;
        }

        act("<45>You blast $N with a buffeting jet of bubbles!<0>", ch, NULL, victim, TO_CHAR);
        act("<45>$c blasts you with a buffeting jet of bubbles!<0>", ch, NULL, victim, TO_VICT);
        act("<45>$c blasts $N with a buffeting jet of bubbles!<0>", ch, NULL, victim, TO_NOTVICT);
        sound_emit_room(ch->in_room, "sfx.skill.bubble_jet", -1, NULL);

        dam = number_range(1, UMAX(2, ch->level / 8));

        immune =
            get_resistance_result(
                victim,
                skill_table[gsn_bubble_jet].res_type)
            == RES_RESULT_IMMUNE;

        damage(ch, victim, dam, gsn_bubble_jet, FALSE);

        /*
         * A resisted damage event still reaches the normal combat pipeline.
         * Immunity additionally prevents the secondary disorientation.
         */
        if (immune
        ||  !action_character_in_room(ch, room, deaths)
        ||  !action_character_in_room(victim, room, victim_deaths))
        {
                return;
        }

        duration = number_range(1, 3);

        if (can_be_poisoned(victim) && !is_affected(victim, gsn_nausea))
        {
                af.type      = gsn_nausea;
                af.duration  = duration;
                af.location  = APPLY_CON;
                af.modifier  = -1;
                af.bitvector = AFF_POISON;
                affect_to_char(victim, &af);

                send_to_char("<154>Your stomach churns as the bubble jet batters you through the water.<0>\n\r", victim);
        }

        if (!is_affected(victim, gsn_confusion)
        &&  !IS_AFFECTED(victim, AFF_CONFUSION))
        {
                af.type      = gsn_confusion;
                af.duration  = duration;
                af.location  = APPLY_HITROLL;
                af.modifier  = -UMAX(1, ch->level / 10);
                af.bitvector = AFF_CONFUSION;
                affect_to_char(victim, &af);

                send_to_char("<45>The churning bubbles leave you dizzy and disorientated.<0>\n\r", victim);
        }

        return;
}

void do_spit_mucus(CHAR_DATA *ch, char *argument)
{
        /* For Aboleth or similar creatures.  Basically a heavy 'stun' (waitstate) attack.  Does
        very little physical damage. */

        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        int chance;

        if (!IS_NPC(ch))
        {
                send_to_char("You're the wrong kind of creature to be trying that.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You aren't fighting anyone.\n\r", ch);
                return;
        }

        one_argument(argument, arg);
        victim = ch->fighting;

        if (arg[0] != '\0' && !(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        if (is_safe(ch, victim))
                return;

        chance = 95;

        WAIT_STATE(ch, PULSE_VIOLENCE);

        if (number_percent() > chance)
        {
                act("You spit grey mucus at $N but miss $M.", ch, NULL, victim, TO_CHAR);
                act("$c spits grey mucus at you but misses!", ch, NULL, victim, TO_VICT);
                act("$c spits grey mucus at $N but misses $M.", ch, NULL, victim, TO_NOTVICT);
                return;
        }

        act("You spit grey mucus at $N and $E is stunned!", ch, NULL, victim, TO_CHAR);
        act("$c spits grey mucus at you and your mind FREEZES UP!", ch, NULL, victim, TO_VICT);
        act("$c spits grey mucus at $N and $E is stunned!", ch, NULL, victim, TO_NOTVICT);
        arena_commentary("$c spits grey mucus at $N and $E is STUNNED!", ch, victim);

        WAIT_STATE(victim, ((ch->level > 50) ? 50 : ch->level));
        WAIT_STATE(ch, (ch->level / 2));
        damage(ch, victim, number_range(0, (ch->level / 2)), gsn_spit_mucus, FALSE);

        if (victim->position == POS_DEAD || ch->in_room != victim->in_room)
                return;

        victim->position = POS_RESTING;
}

void do_swallow(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *victim;
        char arg[MAX_INPUT_LENGTH];
        char buf[MAX_INPUT_LENGTH];
        int chance;

        if (!IS_NPC(ch) && !CAN_DO(ch, gsn_swallow))
        {
                send_to_char("You don't know how to do that.\n\r", ch);
                return;
        }

        if (!ch->fighting)
        {
                send_to_char("You're not in combat.\n\r", ch);
                return;
        }

        one_argument(argument, arg);

        if (arg[0] == '\0')
        {
                victim = ch->fighting;
                if (!victim)
                {
                        send_to_char("But you aren't in combat!\n\r", ch);
                        return;
                }
        }

        else if (!(victim = get_char_room(ch, arg)))
        {
                send_to_char("They aren't here.\n\r", ch);
                return;
        }

        /* Large targets fit; HUGE targets do not, whether players or mobs. */
        if (IS_HUGE(victim))
        {
                act("You can't swallow $N, $E is much too large!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (IS_AFFECTED(victim, AFF_SWALLOWED))
        {
                act("$E has already been swallowed!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (victim == ch)
        {
                send_to_char("This universe does have SOME physical limitations.\n\r", ch);
                return;
        }

        if (victim->fighting && !is_same_group(ch, victim->fighting))
        {
                send_to_char("Kill stealing is not permitted.\n\r", ch);
                return;
        }

        if (IS_AFFECTED(victim, AFF_CHARM) && victim->master == ch)
        {
                act("But $N is such a good friend!", ch, NULL, victim, TO_CHAR);
                return;
        }

        if (!IS_NPC(ch))
                chance = ch->pcdata->learned[gsn_swallow];
        else
                chance = 90;

        chance += (ch->level - victim->level) * 2;

        chance = URANGE(5, chance, 95);

        if (is_safe(ch, victim))
                return;

        if (IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
        {
                send_to_char("Your mouth is too damaged to swallow.\n\r", ch);
                return;
        }

        if (number_percent() < chance)
        {
                AFFECT_DATA af;

                arena_commentary("$n swallows $N whole!", ch, victim);
                sprintf(buf, "<15>You swallow %s whole!<0>\n\r",
                        IS_NPC(victim) ? victim->short_descr : victim->name);
                send_to_char(buf, ch);
                act("<15>$c swallows $N whole!<0>", ch, NULL, victim, TO_NOTVICT);
                send_to_char("You have been <132>SWALLOWED<0> and can't see a thing!\n\r", victim);

                if (victim->mount)
                {
                        send_to_char("You are pulled from your mount!\n\r", victim);
                        strip_mount(victim);
                }

                victim->inside = ch;

                af.type = gsn_swallow;
                af.duration = (ch->level / 75); /* 0 until lvl 75, 1 thereafter */

                af.location = APPLY_HITROLL;
                af.modifier = (ch->level / -5);
                af.bitvector = AFF_BLIND;
                affect_to_char(victim, &af);

                af.location = APPLY_DAMROLL;
                af.modifier = (ch->level / -5);
                af.bitvector = AFF_HOLD;
                affect_to_char(victim, &af);

                af.location = APPLY_DEX;
                af.modifier = (ch->level / -10);
                af.bitvector = AFF_SWALLOWED;
                affect_to_char(victim, &af);

                af.location = APPLY_MOVE;
                af.modifier = ((ch->level * -10) + (ch->level * 2));
                af.bitvector = AFF_NO_RECALL;

                affect_to_char(victim, &af);

                check_group_bonus(ch, victim);
        }
        else
        {
                damage(ch, victim, 0, gsn_swallow, FALSE);
                return;
        }
        WAIT_STATE(ch, (PULSE_VIOLENCE * 2));
}

/*
 *  This code moved from damage() so that it can be reused by
 *  assassinate and disintegrate.  Gezhp 2000.
 *
 *  This function called when `opponent' kills `victim'.
 */
void check_player_death(CHAR_DATA *opponent, CHAR_DATA *victim)
{
        char buf[MAX_STRING_LENGTH];
        int i;

        if (IS_NPC(victim))
        {
                /*
                 * Check for bot deaths
                 */
                if (victim->pIndexData->vnum == BOT_VNUM && IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER))
                {
                        if (opponent != victim)
                        {
                                sprintf(buf, "%s has been MURDERED by %s at %s!",
                                        victim->name,
                                        IS_NPC(opponent) ? opponent->short_descr : opponent->name,
                                        victim->in_room->name);
                        }
                        else
                        {
                                sprintf(buf, "%s has died at %s!",
                                        victim->name,
                                        victim->in_room->name);
                        }

                        for (i = 0; i < bot_entry_count; i++)
                        {
                                if (bot_status_table[i].ch == victim)
                                {
                                        log_bot(i, "killed");
                                        bot_status_table[i].status = BOT_STATUS_DEAD;
                                        break;
                                }
                        }

                        tournament_message(buf, victim);

                        if (is_tournament_death(victim, opponent) && is_still_alive_in_tournament(victim))
                        {
                                tournament_death(victim, opponent);
                        }
                }

                return;
        }

        stop_fighting(victim, FALSE);

        sprintf(log_buf, "%s (level %d) killed by %s (level %d) at %d%s",
                victim->name,
                victim->level,
                IS_NPC(opponent) ? opponent->short_descr : opponent->name,
                opponent->level,
                victim->in_room->vnum,
                IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER)
                    ? " [Arena]"
                : (!IS_NPC(victim) && !IS_NPC(opponent))
                    ? " [Pkill]"
                    : "");
        log_string(log_buf);

        if (IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER))
        {
                if (opponent != victim)
                {
                        sprintf(buf, "%s has been MURDERED by %s at %s!",
                                victim->name,
                                IS_NPC(opponent) ? opponent->short_descr : opponent->name,
                                victim->in_room->name);
                }
                else
                {
                        sprintf(buf, "%s has died at %s!",
                                victim->name,
                                victim->in_room->name);
                }
                tournament_message(buf, victim);

                if (is_tournament_death(victim, opponent) && is_still_alive_in_tournament(victim))
                {
                        tournament_death(victim, opponent);
                        return;
                }
        }
        else
        {
                if (opponent != victim)
                {
                        sprintf(buf, "ACK! %s has been killed by %s at %s!",
                                victim->name,
                                IS_NPC(opponent) ? opponent->short_descr : opponent->name,
                                victim->in_room->name);
                }
                else
                {
                        sprintf(buf, "ACK! %s has died at %s!",
                                victim->name,
                                victim->in_room->name);
                }
                do_info(victim, buf);
        }

        if (!IS_NPC(opponent) && !IS_NPC(victim) && opponent != victim)
        {
                if (!IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER))
                {
                        sprintf(buf, "OH NO!!  %s has been MURDERED by %s!!\n\r",
                                victim->name,
                                opponent->name);
                        do_info(victim, buf);
                        sprintf(buf, "You have just MURDERED %s!\n\r", opponent->name);
                }

                /*
                 *  Pkill points awarded if:
                 *  a) kill made outside arena, and
                 *  b) killer is in a clan or is ronin, and
                 *  c) victim is in a clan or is ronin, and
                 *  d) killer and victim are not in the same clan.
                 */
                if (!IS_SET(victim->in_room->room_flags, ROOM_PLAYER_KILLER) && (opponent->clan || IS_SET(opponent->status, PLR_RONIN)) && (victim->clan || IS_SET(victim->status, PLR_RONIN)))
                {
                        if (victim->clan && victim->clan == opponent->clan)
                                log_string("Clanmate has been murdered; no points awarded");
                        else
                        {
                                sprintf(log_buf, "Incrementing pkills...");
                                log_string(log_buf);
                                opponent->pcdata->pkills += 1;
                                victim->pcdata->pdeaths += 1;

                                /*  Calculate pkscore value for killer and update pkscore_table  */

                                if (opponent->level > victim->level)
                                {
                                        if (opponent->level - victim->level < 3)
                                                opponent->pcdata->pkscore += 3;
                                        else if (opponent->level - victim->level < 6)
                                                opponent->pcdata->pkscore += 2;
                                        else
                                                opponent->pcdata->pkscore += 1;
                                }
                                else
                                        opponent->pcdata->pkscore += ((((victim->level - opponent->level) / 5) + 1) * 2 + 1);

                                update_pkscore_table(opponent);
                                update_pkscore_table(victim);
                                check_clan_pkill_table(opponent);
                                check_clan_vanq_table(opponent, victim);
                        }
                }
        }
}

/*
 *  Check whether a character is within range for a pkill.
 *  Pkill ranges are:
 *  < 31 :  5 levels
 *  < 51 : 10 levels
 *  < 99 : 25 levels
 *   100 :  5 levels
 *
 *  Shade and Gezhp Nov 2000
 */

bool in_pkill_range(CHAR_DATA *ch, CHAR_DATA *victim)
{
        int range;

        if (IS_NPC(ch) || IS_NPC(victim) || ch->level < 20 || victim->level < 20)
                return FALSE;

        range = ch->level - victim->level;

        if (ch->in_room->area->low_level == -4 && ch->in_room->area->high_level == -4 && ch->level > 50 && victim->level > 50)
        {
                return TRUE;
        }

        if (victim->level < 31 || ch->level < 31)
        {
                if (range >= -5 && range <= 5)
                        return TRUE;

                return FALSE;
        }

        if (victim->level < 51 || ch->level < 51)
        {
                if (range >= -10 && range <= 10)
                        return TRUE;

                return FALSE;
        }

        if (victim->level == LEVEL_HERO || ch->level == LEVEL_HERO)
        {
                if (range >= -5 && range <= 5)
                        return TRUE;

                return FALSE;
        }

        if (range >= -25 && range <= 25)
                return TRUE;

        return FALSE;
}

void reset_char_stats(CHAR_DATA *ch)
{
        if (IS_NPC(ch))
                return;

        ch->armor = 100;
        ch->position = POS_STANDING; /* Changed from POS_RESTING 7/4/22 -- Owl 7/4/22 */
        ch->hit = 1;
        ch->mana = 1;
        ch->move = UMAX(1, ch->move);
        ch->aggro_dam = 0;
        ch->hitroll = 0;
        ch->damroll = 0;
        ch->form = 0;
        ch->saving_throw = 0;
        ch->carry_weight = 0;
        ch->carry_number = 0;
        ch->crit = 5;
        ch->swiftness = 5;
        ch->pcdata->mod_str = 0;
        ch->pcdata->mod_int = 0;
        ch->pcdata->mod_wis = 0;
        ch->pcdata->mod_dex = 0;
        ch->pcdata->mod_con = 0;

        if (ch->sub_class == SUB_CLASS_WEREWOLF)
                ch->rage = 0;

        if (ch->sub_class == SUB_CLASS_VAMPIRE)
                ch->rage = ch->max_rage;
}

/* The healing ceiling retains at least one HP, even for legacy scar totals. */
int aggravated_healing_limit(const CHAR_DATA *ch)
{
        if (!ch)
                return 0;
        return (int)UMAX(1LL,
            (long long)effective_max_hit(ch) - UMAX(0, ch->aggro_dam));
}

static bool can_restore_hit_points(CHAR_DATA *ch)
{
        return ch && !ch->deleted && ch->in_room
            && ch->position != POS_DEAD && !has_holy_burns(ch)
            && !(IS_NPC(ch) && IS_SET(ch->act, ACT_NO_HEAL));
}

/* Positive healing never lowers HP that is already above the ceiling. */
int heal_hit_points(CHAR_DATA *ch, int amount)
{
        int healed;
        long long room;

        if (amount <= 0 || !can_restore_hit_points(ch))
                return 0;
        room = (long long)aggravated_healing_limit(ch) - ch->hit;
        healed = (int)UMIN((long long)amount, UMAX(0LL, room));
        ch->hit += healed;
        return healed;
}

/* Repair raises the healing ceiling, without granting extra current HP. */
int repair_aggravated_damage(CHAR_DATA *ch, int amount)
{
        int repaired;

        if (amount <= 0 || !can_restore_hit_points(ch))
                return 0;
        repaired = UMIN(amount, UMAX(0, ch->aggro_dam));
        ch->aggro_dam -= repaired;
        return repaired;
}

/* New components classify existing damage and retain at least one healable HP. */
int mark_aggravated_damage(CHAR_DATA *victim, int amount)
{
        long long current;
        long long limit;
        int marked;

        if (!victim || victim->deleted || !victim->in_room
        ||  victim->position == POS_DEAD || victim->hit <= 0 || amount <= 0)
                return 0;
        current = UMAX(0, victim->aggro_dam);
        limit = UMAX(0LL, (long long)victim->max_hit - 1);
        marked = (int)UMIN((long long)amount, UMAX(0LL, limit - current));
        if (marked > 0)
                victim->aggro_dam = (int)(current + marked);
        return marked;
}

/*
 *  Inflict identical amounts of regular and aggravated damage on ch;
 *  update position and check for death.  Return TRUE on death.
 *  Gezhp 2000
 */
bool aggro_damage(CHAR_DATA *ch, CHAR_DATA *victim, int damage)
{
        int hit_before;

        if (damage < 1)
                return FALSE;

        hit_before = victim->hit;
        victim->hit -= damage;
        victim->aggro_dam += damage;

        if (!IS_NPC(victim) && victim->level > LEVEL_HERO)
        {
                if (victim->hit < 1)
                        victim->hit = 1;

                if (victim->max_hit - victim->aggro_dam < 1)
                        victim->aggro_dam = victim->max_hit - 1;
        }

        if (victim->hit < 1
        &&  IS_NPC(victim) && IS_SET(victim->act, ACT_UNKILLABLE))
        {
                victim->hit = 1;
                notify_native_hp_loss(victim, hit_before, damage, 0);
                return FALSE;
        }

        notify_native_hp_loss(victim, hit_before, damage, 0);
        if (victim->hit < 1)
        {
                damage_death_gain(ch, victim, FALSE, FALSE);

                check_player_death(ch, victim);
                death_penalty(ch, victim);
                raw_kill(ch, victim, TRUE);
                send_to_char("{RYou have been KILLED!!{x\n\r\n\r", victim);
                send_to_char(purgatory_message, victim);
                if (IS_NPC(victim) && (IS_INORGANIC(victim) || IS_SET(victim->act, ACT_OBJECT)))
                {
                        act("$c has been DESTROYED!!", victim, NULL, NULL, TO_ROOM);
                }
                else
                {
                        act("$c is DEAD!!", victim, NULL, NULL, TO_ROOM);
                }
                check_autoloot(ch, victim);

                return TRUE;
        }

        return FALSE;
}

void check_autoloot(CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!IS_NPC(ch) && IS_NPC(victim) && MAKES_CORPSE(victim))
        {
                if (IS_SET(ch->act, PLR_AUTOLOOT))
                {
                        if (IS_SET(victim->act, ACT_OBJECT))
                        {
                                do_get(ch, "all remains");
                        }
                        else
                        {
                                do_get(ch, "all corpse");
                        }
                }
                else
                {
                        if (IS_SET(ch->act, PLR_AUTOCOIN))
                        {
                                if (IS_SET(victim->act, ACT_OBJECT))
                                {
                                        do_get_coins(ch, "remains");
                                }
                                else
                                {
                                        do_get_coins(ch, "corpse");
                                }
                                if (IS_SET(victim->act, ACT_OBJECT))
                                {
                                        do_look(ch, "in remains");
                                }
                                else
                                {
                                        do_look(ch, "in corpse");
                                }
                        }
                }

                if (IS_SET(ch->act, PLR_AUTOSAC))
                {
                        if (IS_SET(victim->act, ACT_OBJECT))
                        {
                                do_sacrifice(ch, "remains");
                        }
                        else
                        {
                                do_sacrifice(ch, "corpse");
                        }
                }
        }
}

char *get_damage_string(int damage_value, bool is_singular)
{
        /*
         * Get the damage string for the amount of damage you're doing.
         * takes damage amount and TRUE/FALSE depending on if you want
         * a singular or plural string returned.
         * --Owl 12/7/22
         */

        char *vs;
        char *vp;

        if (damage_value == 0)

        {
                vs = "<0><240>miss<0>";
                vp = "<0><240>misses<0>";
        }
        else if (damage_value <= 8)
        {
                vs = "<0><241>scratch<0>";
                vp = "<0><241>scratches<0>";
        }
        else if (damage_value <= 16)
        {
                vs = "<0><242>graze<0>";
                vp = "<0><242>grazes<0>";
        }
        else if (damage_value <= 24)
        {
                vs = "<0><243>hit<0>";
                vp = "<0><243>hits<0>";
        }
        else if (damage_value <= 32)
        {
                vs = "<0><244>injure<0>";
                vp = "<0><244>injures<0>";
        }
        else if (damage_value <= 40)
        {
                vs = "<0><245>wound<0>";
                vp = "<0><245>wounds<0>";
        }
        else if (damage_value <= 48)
        {
                vs = "<0><246>maul<0>";
                vp = "<0><246>mauls<0>";
        }
        else if (damage_value <= 56)
        {
                vs = "<0><247>decimate<0>";
                vp = "<0><247>decimates<0>";
        }
        else if (damage_value <= 64)
        {
                vs = "<0><248>mangle<0>";
                vp = "<0><248>mangles<0>";
        }
        else if (damage_value <= 72)
        {
                vs = "<0><249>maim<0>";
                vp = "<0><249>maims<0>";
        }
        else if (damage_value <= 80)
        {
                vs = "<0><250>MUTILATE<0>";
                vp = "<0><250>MUTILATES<0>";
        }
        else if (damage_value <= 88)
        {
                vs = "<0><251>DISEMBOWEL<0>";
                vp = "<0><251>DISEMBOWELS<0>";
        }
        else if (damage_value <= 96)
        {
                vs = "<0><253>EVISCERATE<0>";
                vp = "<0><253>EVISCERATES<0>";
        }
        else if (damage_value <= 104)
        {
                vs = "<0><255>MASSACRE<0>";
                vp = "<0><255>MASSACRES<0>";
        }
        else if (damage_value <= 120)
        {
                vs = "<0><196>*** DEMOLISH ***<0>";
                vp = "<0><196>*** DEMOLISHES ***<0>";
        }
        else if (damage_value <= 140)
        {
                vs = "<0><160>***<0> <196>DEVASTATE<0> <160>***<0>";
                vp = "<0><160>***<0> <196>DEVASTATES<0> <160>***<0>";
        }
        else if (damage_value <= 180)
        {
                vs = "<0><124>***<0> <196>ANNIHILATE<0> <124>***<0>";
                vp = "<0><124>***<0> <196>ANNIHILATES<0> <124>***<0>";
        }
        else if (damage_value <= 250)
        {
                vs = "<0><124>-=<<**<160><558>OBLITERATE<0><124>**>=-<0>";
                vp = "<0><124>-=<<**<160><558>OBLITERATES<0><124>**>=-<0>";
        }
        else if (damage_value <= 400)
        {
                vs = "<0><88>-=<<||<160><558>RAVAGE<0><88>||>=-<0>";
                vp = "<0><88>-=<<||<160><558>RAVAGES<0><88>||>=-<0>";
        }
        else if (damage_value <= 600)
        {
                vs = "<0><52>-=*>|<160><558>CRIPPLE<559><0><52>|<<*=-<0>";
                vp = "<0><52>-=*>|<160><558>CRIPPLES<559><0><52>|<<*=-<0>";
        }
        else if (damage_value <= 900)
        {
                vs = "<0><124>-=**>><124><558>BRUTALISE<559><0><124><<<<**=-<0>";
                vp = "<0><124>-=**>><124><558>BRUTALISES<559><0><124><<<<**=-<0>";
        }
        else if (damage_value <= 1200)
        {
                vs = "<0><88>-=**>><124><558>VAPOURISE<559><0><88><<<<**=-<0>";
                vp = "<0><88>-=**>><124><558>VAPOURISES<559><0><88><<<<**=-<0>";
        }
        else if (damage_value <= 1500)
        {
                vs = "<0><52>-+*>>><124><558>ATOMIZE<559><0><52><<<<<<*+-<0>";
                vp = "<0><52>-+*>>><124><558>ATOMIZES<559><0><52><<<<<<*+-<0>";
        }
        else if (damage_value <= 2000)
        {
                vs = "<0><88>-+*>>##<558>ELIMINATE<559><0><88>##<<<<*+-<0>";
                vp = "<0><88>-+*>>##<558>ELIMINATES<559><0><88>##<<<<*+-<0>";
        }
        else if (damage_value <= 2500)
        {
                vs = "<0><52>-+*###<88><558>EXTERMINATE<559><0><52>###*+-<0>";
                vp = "<0><52>-+*###<88><558>EXTERMINATES<559><0><52>###*+-<0>";
        }
        else if (damage_value <= 3000)
        {
                vs = "<0><52>--=##>><558>UTTERLY DESTROY<559><52><<<<##=--<0>";
                vp = "<0><52>--=##>><558>UTTERLY DESTROYS<559><52><<<<##=--<0>";
        }
        else if (damage_value <= 3500)
        {
                vs = "<0><52>-=*<<|<556>[NULLIFY<52>]<557>|>*=-<0>";
                vp = "<0><52>-=*<<|<556>[NULLIFIES<52>]<557>|>*=-<0>";
        }
        else if (damage_value <= 4000)
        {
                vs = "<0><52>-=**[|<<<<<556>B U T C H E R<0><52>>>|]**=-<0>";
                vp = "<0><52>-=**[|<<<<<556>B U T C H E R S<0><52>>>|]**=-<0>";
        }
        else if (damage_value <= 4500)
        {
                vs = "<0><52>--=<<#[|<556><460><52>L I Q U I D A T E<0><52>|]#>=--<0>";
                vp = "<0><52>--=<<#[|<556><460><52>L I Q U I D A T E S<0><52>|]#>=--<0>";
        }
        else if (damage_value <= 5000)
        {
                vs = "<0><52>-=+<<##<556><424><52>S L A U G H T E R<0><52>##>+=-<0>";
                vp = "<0><52>-=+<<##<556><424><52>S L A U G H T E R S<0><52>##>+=-<0>";
        }
        else if (damage_value <= 5500)
        {
                vs = "<0><52>-=+*<<(|[ <556><388><196>E X T I R P A T E<0><52> ]|)>*+=-<0>";
                vp = "<0><52>-=+*<<(|[ <556><388><196>E X T I R P A T E S<0><52> ]|)>*+=-<0>";
        }
        else
        {
                vs = "<0><52>-+<<<<[[ <556><352><196>P A R T I C L I Z E<0><52> ]]>>+-<0>";
                vp = "<0><52>-+<<<<[[ <556><352><196>P A R T I C L I Z E S<0><52> ]]>>+-<0>";
        }

        if (is_singular == TRUE)
        {
                return vs;
        }
        else
        {
                return vp;
        }
}

char *get_dpr(int dam)
{
        int i;
        for (i = 0; i < MAX_DPR; i++)
        {
                if (dam < dprs[i].dam)
                {
                        return dprs[i].dpr_verb;
                }
        }
        return "nothing";
}

/* Helper function for do_target.  Given a ch pointer , an int representing the
   kind of body part to look for, and a percentage value, it will remove the
   first body part of bp_kind that CHAR is wearing with percent probability
   --Owl 25/9/24 */

bool disarm_bodypart(CHAR_DATA *ch, CHAR_DATA *victim, int bp_kind)
{
        OBJ_DATA *obj;
        OBJ_DATA *obj_next;
        bool removed = FALSE;

        for (obj = victim->carrying; obj; obj = obj_next)
        {
                obj_next = obj->next_content;

                if ((obj->wear_loc != WEAR_NONE) && (IS_SET(obj->extra_flags, ITEM_BODY_PART)) && ((obj->item_type == ITEM_LIGHT) || (obj->item_type == ITEM_WEAPON)) && (obj->value[0] == bp_kind))
                {
                        if (remove_bodypart(victim, obj->wear_loc, TRUE)
                        &&  obj->wear_loc == WEAR_NONE)
                                removed = TRUE;
                }

                if ((obj->wear_loc != WEAR_NONE) && (IS_SET(obj->extra_flags, ITEM_BODY_PART)) && (obj->item_type == ITEM_ARMOR) && (obj->value[1] == bp_kind))
                {
                        if (remove_bodypart(victim, obj->wear_loc, TRUE)
                        &&  obj->wear_loc == WEAR_NONE)
                                removed = TRUE;
                }
        }

        return removed;
}

bool remove_bodypart(CHAR_DATA *ch, int iWear, bool fReplace)
{
        OBJ_DATA *obj;
        int plural = 0;

        if (!(obj = get_eq_char(ch, iWear)))
                return TRUE;

        if (!fReplace)
                return FALSE;

        if (obj->item_type == ITEM_INSTRUMENT && obj->wear_loc == WEAR_HOLD)
                remove_songs(ch);

        size_t len = strlen(obj->name);

        if (len > 0 && (obj->name[len - 1] == 's' || obj->name[len - 1] == 'S'))
        {
                plural = 1;
        }

        if (!IS_SET(ch->in_room->room_flags, ROOM_NO_DROP))
        {
                obj_from_char(obj);
                detach_bodypart_loot(ch, obj);
                obj_to_room(obj, ch->in_room);

                if (plural)
                {
                        act("$p are torn from $n's body!", ch, obj, NULL, TO_ROOM);
                        act("$p are torn from your body!", ch, obj, NULL, TO_CHAR);
                }
                else
                {
                        act("$p is torn from $n's body!", ch, obj, NULL, TO_ROOM);
                        act("$p is torn from your body!", ch, obj, NULL, TO_CHAR);
                }
                return TRUE;
        }
        else
        {
                if (plural)
                {
                        act("$p refuse to separate from $n's body!", ch, obj, NULL, TO_ROOM);
                        act("$p refuse to separate from your body!", ch, obj, NULL, TO_CHAR);
                }
                else
                {
                        act("$p refuses to separate from $n's body!", ch, obj, NULL, TO_ROOM);
                        act("$p refuses to separate from your body!", ch, obj, NULL, TO_CHAR);
                }
                return FALSE;
        }
}

/* EOF fight.c */
