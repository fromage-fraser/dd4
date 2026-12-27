/* Run via mob_stat_debuffs.py in a disposable world. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "merc.h"

extern int hit_gain(CHAR_DATA *ch);
extern bool check_dodge(CHAR_DATA *ch, CHAR_DATA *victim);
extern int __real_number_percent(void);
extern int __real_number_range(int from, int to);
extern int __real_number_bits(int width);

static int roll;
static int nausea_stat;

int __wrap_number_percent(void)
{
        return roll ? roll : __real_number_percent();
}

int __wrap_number_range(int from, int to)
{
        if (!roll)
                return __real_number_range(from, to);
        if (from == 1 && to == 5 && nausea_stat)
                return nausea_stat;
        return UMIN(from, to);
}

int __wrap_number_bits(int width)
{
        if (!roll)
                return __real_number_bits(width);
        return width == 5 ? 19 : 1;
}

static CHAR_DATA *mob(void)
{
        CHAR_DATA *ch = create_mobile(get_mob_index(10255));
        ch->act = ACT_IS_NPC;
        ch->affected_by = 0;
        ch->level = 50;
        ch->hit = 600;
        ch->max_hit = 1000;
        char_to_room(ch, get_room_index(3700));
        return ch;
}

static CHAR_DATA *player(void)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->outsize = 2000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->connected = CON_PLAYING;
        assert(!load_char_obj(d, "Talora"));
        CHAR_DATA *ch = d->character;
        ch->next = char_list;
        char_list = ch;
        ch->level = 50;
        ch->hit = 600;
        ch->max_hit = 1000;
        ch->position = POS_STANDING;
        char_to_room(ch, get_room_index(3700));
        return ch;
}

static void cast(CHAR_DATA *source, CHAR_DATA *target, const char *name,
                 int level)
{
        int sn = skill_lookup(name);
        assert(sn >= 0);
        (*skill_table[sn].spell_fun)(sn, level, source, target);
}

static void annotate(CHAR_DATA *ch, int sn, int location, int mod,
                     int source)
{
        AFFECT_DATA af = { .type = sn, .duration = 4, .location = location,
                           .modifier = mod };
        affect_to_char_source(ch, &af, source, 1);
}

int main(void)
{
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        CHAR_DATA *caster = player();
        CHAR_DATA *target = mob();

        roll = 100;
        cast(caster, target, "weaken", 50);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 4);
        cast(caster, target, "psychic drain", 10);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 4);
        affect_strip(target, gsn_weaken);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 2);
        affect_strip(target, gsn_psychic_drain);
        cast(caster, target, "psychic drain", 30);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 4);
        cast(caster, target, "steal strength", 50);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 5);
        assert(caster->pcdata->mod_str == 5);
        affect_strip(target, gsn_steal_strength);
        affect_strip(target, gsn_psychic_drain);
        cast(caster, target, "chill touch", 50);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 2);
        affect_strip(target, gsn_chill_touch);
        cast(caster, target, "poison", 50);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 2);
        assert(IS_AFFECTED(target, AFF_POISON));
        affect_strip(target, gsn_poison);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 0);
        assert(mob_spell_scale_physical(100, 4) == 92);
        assert(mob_spell_scale_physical(1000, 22)
             < mob_spell_scale_physical(1000, 14));
        assert(mob_spell_scale_physical(1, 30) == 1);
        puts("PASS strength spells, level scaling, strongest wins and removal");

        annotate(target, gsn_weaken, APPLY_STR, -20, AFFECT_SOURCE_OBJECT);
        annotate(target, gsn_lamia_touch, APPLY_STR, -20, AFFECT_SOURCE_NONE);
        assert(mob_spell_stat_loss(target, APPLY_STR) == 0);
        cast(target, caster, "weaken", 50);
        assert(caster->pcdata->mod_str == 1);
        assert(mob_spell_stat_loss(caster, APPLY_STR) == 0);
        puts("PASS player stats stay on old path; item and unrelated affects ignored");

        cast(caster, target, "feeblemind", 50);
        assert(mob_spell_stat_loss(target, APPLY_INT) == 4);
        assert(mob_spell_stat_loss(target, APPLY_WIS) == 4);
        roll = 48;
        assert(!saves_spell(caster, 50, target));
        roll = 47;
        assert(saves_spell(caster, 50, target));
        annotate(target, gsn_lamia_touch, APPLY_WIS, -3, AFFECT_SOURCE_NONE);
        roll = 45;
        assert(saves_spell(caster, 50, target));
        roll = 46;
        assert(!saves_spell(caster, 50, target));
        affect_strip(target, gsn_feeblemind);
        assert(!saves_spell(caster, 50, target));
        affect_strip(target, gsn_lamia_touch);
        assert(saves_spell(caster, 50, target));
        roll = 100;
        cast(caster, target, "confusion", 75);
        assert(mob_spell_stat_loss(target, APPLY_INT) == 6);
        assert(mob_spell_stat_loss(target, APPLY_WIS) == 6);
        affect_strip(target, gsn_confusion);
        puts("PASS mental saves scale and do not double count Lamia Touch");

        roll = 59;
        assert(check_dodge(caster, target));
        roll = 100;
        cast(caster, target, "paralysis", 50);
        assert(mob_spell_stat_loss(target, APPLY_DEX) == 5);
        assert(IS_AFFECTED(target, AFF_HOLD));
        affect_strip(target, gsn_paralysis);
        cast(caster, target, "hex", 80);
        for (int stat = APPLY_STR; stat <= APPLY_CON; ++stat)
                assert(mob_spell_stat_loss(target, stat) == 20);
        roll = 59;
        assert(!check_dodge(caster, target));
        roll = 40;
        assert(check_dodge(caster, target));
        assert(hit_gain(target) < 75 && target->max_hit == 1000);
        affect_strip(target, gsn_hex);
        assert(hit_gain(target) == 75);
        puts("PASS paralysis keeps its hold; Hex affects all five stats");

        roll = 100;
        for (int stat = APPLY_STR; stat <= APPLY_CON; ++stat)
        {
                nausea_stat = stat;
                cast(caster, target, "nausea", 50);
                assert(mob_spell_stat_loss(target, stat) == 1);
                affect_strip(target, gsn_nausea);
        }
        cast(caster, target, "gas breath", 50);
        assert(mob_spell_stat_loss(target, APPLY_CON) == 1);
        affect_strip(target, gsn_nausea);
        cast(caster, target, "sonic blast", 50);
        assert(mob_spell_stat_loss(target, APPLY_CON) == 1);
        assert(mob_spell_stat_loss(target, APPLY_WIS) == 1);
        assert(mob_spell_stat_loss(target, APPLY_INT) == 1);
        puts("PASS Nausea can hit any stat; Gas Breath and Sonic Blast carry their debuffs");

        CHAR_DATA *striker = mob();
        CHAR_DATA *defender = mob();
        int before = defender->hit;
        assert(one_hit(striker, defender, TYPE_UNDEFINED, FALSE));
        int normal_hit = before - defender->hit;
        assert(normal_hit > 0);
        defender->hit = before;
        cast(caster, striker, "weaken", 50);
        assert(one_hit(striker, defender, TYPE_UNDEFINED, FALSE));
        int weakened_hit = before - defender->hit;
        assert(weakened_hit > 0 && weakened_hit < normal_hit);
        defender->hit = before;
        affect_strip(striker, gsn_weaken);
        assert(one_hit(striker, defender, TYPE_UNDEFINED, FALSE));
        assert(before - defender->hit == normal_hit);
        puts("PASS Weaken reduces a real mob melee hit and removal restores it");
        return 0;
}
