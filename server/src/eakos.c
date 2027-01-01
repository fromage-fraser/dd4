/* The gate orders admit one traveller at a time. Fees, keys and the
 * champion's mark are collected only after the usual portal checks. */
#include <stdio.h>
#include <time.h>
#include <string.h>
#include "merc.h"

typedef struct
{
        int portal, room, keeper, gold, key, reusable;
        bool trial;
} CROSSING;

static const CROSSING crossings[] =
{
        {29400, 29406, 29400,  25,     0,     0, FALSE},
        {29401, 29508, 29401,  50,     0,     0, FALSE},
        {29402, 29502, 29402,   0, 29405, 29406, FALSE},
        {29403, 29509, 29403,   0,     0,     0, TRUE },
        {29404, 29419, 29404, 100,     0,     0, FALSE},
        {0}
};

static CHAR_DATA *on_duty(CHAR_DATA *ch, int vnum, SPEC_FUN *fun)
{
        for (CHAR_DATA *m = ch->in_room->people; m; m = m->next_in_room)
                if (!m->deleted && IS_NPC(m) && m->pIndexData->vnum == vnum
                && IS_AWAKE(m) && !m->fighting && !IS_AFFECTED(m, AFF_CHARM)
                && mob_has_special(m, fun))
                        return m;
        return NULL;
}

static OBJ_DATA *crystal(CHAR_DATA *ch, int vnum)
{
        for (OBJ_DATA *o = ch->carrying; o; o = o->next_content)
                if (!o->deleted && o->pIndexData->vnum == vnum
                && o->wear_loc == WEAR_NONE && is_obj_owner(o, ch))
                        return o;
        return NULL;
}

bool guarded_crossing(CHAR_DATA *ch, OBJ_DATA *obj)
{
        const CROSSING *c = crossings;
        while (c->portal && c->portal != obj->pIndexData->vnum)
                c++;
        if (!c->portal)
                return TRUE;

        if (IS_NPC(ch) || ch->fighting || ch->position != POS_STANDING
        || ch->in_room->vnum != c->room || obj->in_room != ch->in_room
        || !on_duty(ch, c->keeper, spec_triton_gatewarden))
        {
                send_to_char("The gate is closed. You and the warden must both be ready.\n\r", ch);
                return FALSE;
        }
        if (c->trial)
        {
                if (ch->pcdata->monolith_pass <= current_time)
                {
                        send_to_char("Win the bout below first. Say CHALLENGE to the champion.\n\r", ch);
                        return FALSE;
                }
                ch->pcdata->monolith_pass = 0;
                send_to_char("The warden touches your mark. It fades away.\n\r", ch);
        }
        if (c->key && !(c->reusable && crystal(ch, c->reusable)))
        {
                OBJ_DATA *key = crystal(ch, c->key);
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

/* The proof is personal, lasts ten minutes and disappears on logout. */
static void end_bout(CHAR_DATA *player, CHAR_DATA *champion, bool won)
{
        player->pcdata->in_bout = FALSE;
        stop_fighting(champion, TRUE);
        champion->hit = champion->max_hit;
        if (won)
        {
                player->pcdata->monolith_pass = current_time + 600;
                act("$n lowers $s spear and marks $N's wrist with white coral.",
                    champion, NULL, player, TO_NOTVICT);
                send_to_char("Orsan yields and marks your wrist. Go UP and ENTER MONOLITHS within ten minutes.\n\r", player);
        }
        else
                send_to_char("Orsan catches your weapon on his shaft and ends the bout.\n\r", player);
}

void triton_challenge(CHAR_DATA *ch, const char *words)
{
        if (IS_NPC(ch) || !ch->in_room || ch->in_room->vnum != 29409)
                return;
        if (!str_cmp(words, "yield") && ch->pcdata->in_bout && ch->fighting
        && mob_has_special(ch->fighting, spec_triton_champion))
        {
                end_bout(ch, ch->fighting, FALSE);
                return;
        }
        if (str_cmp(words, "challenge"))
                return;
        CHAR_DATA *m = on_duty(ch, 29405, spec_triton_champion);
        if (!m || ch->level < 80 || ch->position != POS_STANDING || ch->fighting
        || is_noncorporeal_player(ch) || ch->hit <= ch->max_hit / 2 || IS_AFFECTED(ch, AFF_CHARM)
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE) || !can_see(m, ch))
        {
                send_to_char("A bout needs a free champion and a visible, standing challenger of level 80 or more, above half health.\n\r", ch);
                return;
        }
        m->hit = m->max_hit;
        send_to_char("Orsan salutes you. Say YIELD to concede.\n\r", ch);
        set_fighting(m, ch);
        set_fighting(ch, m);
        if (m->fighting != ch || ch->fighting != m)
        {
                stop_fighting(m, TRUE);
                return;
        }
        ch->pcdata->in_bout = TRUE;
}

/* Check the blow and any reflected fire together, before either can kill.
 * An extra attacker never wins passage for someone else. */
bool triton_bout_over(CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!ch || !victim)
                return FALSE;
        CHAR_DATA *m = IS_NPC(ch) ? ch : victim;
        CHAR_DATA *p = m == ch ? victim : ch;
        if (!IS_NPC(m) || IS_NPC(p) || !p->pcdata || !p->pcdata->in_bout
        || p->fighting != m || m->fighting != p || !mob_has_special(m, spec_triton_champion))
                return FALSE;
        if (p->hit > p->max_hit * 15 / 100 && m->hit > m->max_hit * 15 / 100)
                return FALSE;
        bool won = p->hit > p->max_hit * 15 / 100;
        p->hit = UMAX(p->hit, UMAX(1, p->max_hit * 15 / 100));
        for (CHAR_DATA *other = m->in_room->people; other; other = other->next_in_room)
                if (!other->deleted && other != p && other->fighting == m)
                        won = FALSE;
        end_bout(p, m, won);
        return TRUE;
}

bool spec_triton_champion(CHAR_DATA *ch)
{
        if (!IS_AWAKE(ch) || ch->fighting || ch->hit >= ch->max_hit)
                return FALSE;
        ch->hit = ch->max_hit;
        return TRUE;
}

bool spec_triton_gatewarden(CHAR_DATA *ch)
{
        if (!IS_AWAKE(ch) || !ch->fighting)
                return FALSE;
        do_kick(ch, "");
        return TRUE;
}

bool spec_triton_architect(CHAR_DATA *ch)
{
        if (!IS_AWAKE(ch) || ch->fighting || number_bits(5))
                return FALSE;
        act("$n checks a plumb line against the nearest arch.", ch, NULL, NULL, TO_ROOM);
        return TRUE;
}

/* A hand-in is identified by its prototype, never by a player-supplied name.
 * A mistaken gift goes straight back, even if another player just finished. */
bool triton_commission(CHAR_DATA *ch, CHAR_DATA *mob, OBJ_DATA *gift)
{
        static const struct { int keeper, item, prize; const char *thanks; } orders[] =
        {
                {29406, 27402, 29405, "The pearls fit! Here is the crystal I promised."},
                {29407, 28712, 29435, "His seal. So our envoy reached Omu after all. Wear this for him."},
                {29422, 29408, 29436, "The missing plans! You have earned the badge of the College."},
                {29423, 17024, 29409, "See how the eye holds the light? This lens is yours."},
                {0}
        };
        if (!IS_NPC(mob) || IS_NPC(ch) || gift->deleted || gift->carried_by != mob)
                return FALSE;
        for (int i = 0; orders[i].keeper; i++)
        {
                if (orders[i].keeper != mob->pIndexData->vnum)
                        continue;
                OBJ_INDEX_DATA *index = get_obj_index(orders[i].prize);
                if (IS_AWAKE(mob) && !mob->fighting && !IS_AFFECTED(mob, AFF_CHARM)
                && index && gift->pIndexData->vnum == orders[i].item && !gift->contains)
                {
                        OBJ_DATA *reward = create_object(index, 70, "common", CREATED_NO_RANDOMISER);
                        if (reward)
                        {
                                extract_obj(gift);
                                obj_to_char(reward, ch);
                                act("$n hands you $p.", mob, reward, ch, TO_VICT);
                                do_say(mob, (char *)orders[i].thanks);
                                return TRUE;
                        }
                }
                obj_from_char(gift);
                obj_to_char(gift, ch);
                act("$n returns $p to you.", mob, gift, ch, TO_VICT);
                return TRUE;
        }
        return FALSE;
}

bool spec_triton_guard(CHAR_DATA *ch)
{
        if (!IS_AWAKE(ch) || ch->fighting || IS_SET(ch->in_room->room_flags, ROOM_SAFE))
                return FALSE;
        for (CHAR_DATA *v = ch->in_room->people; v; v = v->next_in_room)
        {
                if (v->deleted || v == ch || IS_NPC(v) || !can_see(ch, v))
                        continue;
                CHAR_DATA *target = v->fighting;
                if (!IS_SET(v->status, PLR_THIEF | PLR_KILLER)
                && !(target && IS_NPC(target) && target->mobspec
                     && !str_cmp(target->mobspec, "triton")
                     && !mob_has_special(target, spec_triton_champion)))
                        continue;
                act("$n levels a trident at $N. 'Stand down in the name of Eakos!'",
                    ch, NULL, v, TO_ROOM);
                multi_hit(ch, v, TYPE_UNDEFINED);
                return TRUE;
        }
        return FALSE;
}

bool spec_triton_conch(CHAR_DATA *ch)
{
        CHAR_DATA *opponent = ch->fighting;
        if (!IS_AWAKE(ch) || !opponent)
                return spec_triton_guard(ch);
        if (opponent->deleted || opponent->in_room != ch->in_room
        || !get_eq_char(ch, WEAR_HOLD) || get_eq_char(ch, WEAR_HOLD)->pIndexData->vnum != 29407
        || number_percent() > 20)
                return FALSE;

        int type = IS_NPC(opponent) ? mob_type_sn(opponent) : -1;
        if (type >= 0 && type < MAX_MOB && IS_AFFECTED(opponent, AFF_SWIM)
        && opponent->mobspec && str_cmp(opponent->mobspec, "giant_squid")
        && !str_cmp(mob_table[type].species, "fish") && number_bits(1))
        {
                act("$n sounds a piercing alarm on a banded conch!", ch, NULL, NULL, TO_ROOM);
                do_flee(opponent, "");
                return TRUE;
        }
        for (CHAR_DATA *m = ch->in_room->people; m; m = m->next_in_room)
                if (!m->deleted && IS_NPC(m) && m->pIndexData->vnum >= 29445
                && m->pIndexData->vnum <= 29447)
                        return FALSE;
        MOB_INDEX_DATA *index = get_mob_index(number_range(29445, 29447));
        if (!index || index->count >= 2 || !undead_can_spawn_in_room(index, ch->in_room))
                return FALSE;
        CHAR_DATA *reserve = create_mobile(index);
        char_to_room(reserve, ch->in_room);
        act("$n sounds the muster. $N surges out of the current!", ch, NULL, reserve, TO_ROOM);
        multi_hit(reserve, opponent, TYPE_UNDEFINED);
        return TRUE;
}
