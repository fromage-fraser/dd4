/* Run through holy_burns.py in a disposable copy of the world. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "merc.h"

extern void char_update(void);
extern int hit_gain(CHAR_DATA *ch);

static CHAR_DATA *mobile(int vnum, const char *name)
{
        CHAR_DATA *ch = create_mobile(get_mob_index(vnum));
        free_string(ch->name);
        ch->name = str_dup(name);
        ch->act = ACT_IS_NPC;
        ch->crit = 0;
        ch->affected_by = 0;
        ch->immunes = ch->resists = ch->vulnerabilities = 0;
        ch->level = 50;
        ch->hit = ch->max_hit = 8000;
        ch->position = POS_STANDING;
        char_to_room(ch, get_room_index(3700));
        return ch;
}

static CHAR_DATA *player(bool saved)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->outsize = 2000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->connected = CON_PLAYING;
        assert(load_char_obj(d, "Talora") == saved);
        CHAR_DATA *ch = d->character;
        if (!saved)
        {
                ch->next = char_list;
                char_list = ch;
                ch->level = 50;
                ch->pcdata->entered_world = TRUE;
                ch->sub_class = SUB_CLASS_VAMPIRE;
                ch->hit = 400;
                ch->max_hit = 1000;
                ch->position = POS_STANDING;
                char_to_room(ch, get_room_index(3700));
        }
        return ch;
}

static int burns(CHAR_DATA *ch, int ticks)
{
        int count = 0;
        for (AFFECT_DATA *af = ch->affected; af; af = af->next)
                if (!af->deleted && af->type == gsn_holy_burns
                    && (!ticks || af->duration == ticks))
                        count++;
        return count;
}

static void cast(CHAR_DATA *ch, const char *name)
{
        int sn = skill_lookup(name);
        assert(sn >= 0);
        (*skill_table[sn].spell_fun)(sn, 50, ch, ch);
}

static void tick(CHAR_DATA *victim, int loss)
{
        int before = victim->hit;
        char_update();
        if (before - victim->hit != loss)
                fprintf(stderr, "Tick expected %d damage, got %d\n", loss, before - victim->hit);
        assert(before - victim->hit == loss);
}

int main(void)
{
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        weather_info.sunlight = SUN_DARK;
        assert(gsn_holy_burns > 0 && gsn_holy_burns == skill_lookup("holy burns"));
        CHAR_DATA *thrower = mobile(10255, "thrower");
        CHAR_DATA *target = mobile(10255, "burntest");
        OBJ_DATA *vial = create_object(get_obj_index(3396), 1, "common", CREATED_NO_RANDOMISER);
        obj_to_char(vial, thrower);
        assert(vial->value[2] == LIQ_HOLY_WATER && vial->value[1] == 15);
        do_splash(thrower, "vial burntest");
        assert(vial->value[1] == 10 && target->hit == 8000 && !burns(target, 0));
        CHAR_DATA *alhoon = mobile(480, "immunealhoon");
        SET_BIT(alhoon->act, ACT_UNDEAD);
        do_splash(thrower, "vial immunealhoon");
        assert(vial->value[1] == 5 && alhoon->hit == 8000 && !burns(alhoon, 0));
        SET_BIT(target->act, ACT_UNDEAD | ACT_REGENERATOR);
        target->immunes = RES_HOLY;
        do_splash(thrower, "vial burntest");
        assert(vial->value[1] == 0 && target->hit == 8000 && !burns(target, 0));
        target->immunes = 0;
        puts("PASS living targets, innate holy water immunity and zero damage leave no burns");

        vial->value[1] = 15;
        do_splash(thrower, "vial burntest");
        assert(target->hit == 7800 && burns(target, 3) == 1 && target->fighting);
        assert(!IS_AFFECTED(target, AFF_DOT));
        /* Daze stops the ordinary swing after multi_hit checks for DOTs. */
        SET_BIT(thrower->affected_by, AFF_DAZED);
        for (int round = 0; round < 30; round++)
                multi_hit(thrower, target, TYPE_UNDEFINED);
        REMOVE_BIT(thrower->affected_by, AFF_DAZED);
        assert(target->hit == 7800 && burns(target, 3) == 1);
        target->aggro_dam = 20;
        assert(!hit_gain(target) && !heal_hit_points(target, 30));
        assert(!repair_aggravated_damage(target, 20));
        assert(!restore_undead_energy(target, target, 100, FALSE));
        assert(target->hit == 7800);
        tick(target, 20);
        assert(target->aggro_dam == 20 && burns(target, 2) == 1);
        do_splash(thrower, "vial burntest");
        do_splash(thrower, "vial burntest");
        assert(target->hit == 7380 && vial->value[1] == 0);
        vial->value[1] = 5;
        do_splash(thrower, "vial burntest");
        assert(target->hit == 7180 && burns(target, 0) == 3);
        assert(burns(target, 3) == 2 && burns(target, 2) == 1);
        stop_fighting(thrower, TRUE);
        tick(target, 60);
        tick(target, 60);
        assert(burns(target, 1) == 2);
        tick(target, 40);
        assert(!has_holy_burns(target) && hit_gain(target) > 0);
        assert(heal_hit_points(target, 100) == 100);
        puts("PASS combat and post-combat ticks, independent expiry, no refresh at cap, recovery");

        target->resists = RES_HOLY;
        vial->value[1] = 15;
        int before = target->hit;
        do_splash(thrower, "vial burntest");
        assert(before - target->hit == 100);
        tick(target, 10);
        affect_strip(target, gsn_holy_burns);
        target->resists = 0;
        target->vulnerabilities = RES_HOLY;
        before = target->hit;
        do_splash(thrower, "vial burntest");
        assert(before - target->hit == 300);
        tick(target, 30);
        target->hit = 5;
        char_update();
        assert(target->deleted);
        puts("PASS holy resistance and vulnerability apply once per hit and tick, lethal tick");

        /* Exercise the separate native regeneration timer on an undead troll. */
        CHAR_DATA *troll = mobile(1507, "burntroll");
        SET_BIT(troll->act, ACT_UNDEAD);
        vial->value[1] = 5;
        do_splash(thrower, "vial burntroll");
        assert(troll->hit == 7800 && burns(troll, 3) == 1);
        stop_fighting(thrower, TRUE);
        current_time += 60;
        update_native_regeneration();
        assert(troll->hit == 7800);
        affect_strip(troll, gsn_holy_burns);
        current_time += 60;
        update_native_regeneration();
        assert(troll->hit > 7800);
        puts("PASS native regeneration pauses while burned and resumes afterwards");

        CHAR_DATA *ch = player(FALSE);
        CHAR_DATA *healer = mobile(10255, "darkhealer");
        SET_BIT(healer->act, ACT_IS_HEALER | ACT_UNDEAD_HEALER);
        AFFECT_DATA burn = { .type = gsn_holy_burns, .duration = 2,
                             .location = APPLY_NONE, .modifier = 10 };
        affect_to_char(ch, &burn);
        burn.duration = 3;
        affect_to_char(ch, &burn);
        assert(burns(ch, 0) == 2);
        assert(save_char_obj(ch));
        CHAR_DATA *copy = player(TRUE);
        assert(has_holy_burns(copy) && burns(copy, 2) == 1 && burns(copy, 3) == 1);
        puts("PASS vampire save and reload preserve both remaining durations");
        cast(ch, "heal");
        cast(ch, "psychic healing");
        cast(ch, "mending rune");
        cast(ch, "complete healing");
        cast(ch, "mass heal");
        ch->mana = 0;
        ch->max_mana = 200;
        spell_vitalize(gsn_vitalize, 50, healer, ch);
        assert(ch->mana == 200);
        spell_lend_health(gsn_lend_health, 50, healer, ch);
        assert(healer->hit == 8000);
        assert(ch->hit == 400 && burns(ch, 0) == 2);
        ch->gold = 0;
        do_heal(ch, "mend");
        assert(ch->hit == 400 && burns(ch, 0) == 2);
        ch->gold = 100;
        int64_t money = total_coins_char(ch);
        do_heal(ch, "heal");
        assert(ch->hit == 400 && money == total_coins_char(ch));
        do_heal(ch, "mend");
        assert(!has_holy_burns(ch) && ch->hit == 500);
        assert(total_coins_char(ch) == money - 15 * COIN_GOLD);
        affect_to_char(ch, &burn);
        do_heal(ch, "greatermend");
        assert(!has_holy_burns(ch) && ch->hit == 800);
        assert(total_coins_char(ch) == money - 50 * COIN_GOLD);
        ch->aggro_dam = 200;
        affect_to_char(ch, &burn);
        do_heal(ch, "mend");
        assert(!has_holy_burns(ch) && ch->hit == 800);
        assert(total_coins_char(ch) == money - 65 * COIN_GOLD);
        puts("PASS spells blocked, prices, failed payments, both cures and mending at the HP ceiling");
        ch->aggro_dam = 0;
        ch->resists = ch->vulnerabilities = ch->immunes = 0;
        ch->hit = 1000;
        vial->value[1] = 5;
        thrower->crit = 101;
        do_splash(thrower, "vial talora");
        assert(ch->hit == 750 && burns(ch, 3) == 1);
        stop_fighting(thrower, TRUE);
        SET_BIT(ch->affected_by, AFF_BONUS_DAMAGE | AFF_BONUS_INITIATE);
        int damage = ch->pcdata->dam_per_fight;
        tick(ch, 12);
        assert(damage == ch->pcdata->dam_per_fight);
        assert(burns(ch, 2) == 1);
        puts("PASS real vampire splash, HP cap, critical hit and victim bonuses excluded from ticks");

        /* A fatal splash cannot leave an affect on a dead target. */
        CHAR_DATA *weak = mobile(10255, "weakundead");
        SET_BIT(weak->act, ACT_UNDEAD);
        weak->max_hit = 40;
        weak->hit = 8;
        thrower->crit = 0;
        vial->value[1] = 1;
        do_splash(thrower, "vial weakundead");
        assert(weak->deleted && !burns(weak, 0) && !vial->value[1]);
        puts("PASS lethal splash at the damage floor leaves no burn");
        return 0;
}
