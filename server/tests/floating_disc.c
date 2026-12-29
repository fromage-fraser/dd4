/* Run via floating_disc.py in a disposable copy of the world. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "exploration.h"

extern void obj_update(void);

static CHAR_DATA *warlock(bool saved)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->outsize = 4000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->connected = CON_PLAYING;
        d->host = str_dup("localhost");
        assert(load_char_obj(d, "Fenris") == saved);
        CHAR_DATA *ch = d->character;
        if (!saved)
        {
                ch->class = CLASS_MAGE;
                ch->sub_class = SUB_CLASS_WARLOCK;
                ch->level = 50;
                ch->position = POS_STANDING;
                ch->mana = ch->max_mana = 1000;
                ch->hit = ch->max_hit = 500;
                ch->pcdata->perm_str = 15;
                ch->pcdata->perm_int = 20;
                ch->pcdata->int_prac = 10;
        }
        ch->next = char_list;
        char_list = ch;
        exploration_start(ch);
        char_to_room(ch, get_room_index(3725));
        ch->in_room->light = 1;
        exploration_arrive(ch, TRIP_LOGIN);
        return ch;
}

static void command(CHAR_DATA *ch, const char *input)
{
        char argument[MAX_INPUT_LENGTH];
        ch->desc->outtop = 0;
        ch->desc->outbuf[0] = '\0';
        snprintf(argument, sizeof argument, "%s", input);
        interpret(ch, argument);
}

static void expect_output(CHAR_DATA *ch, const char *text)
{
        if (!strstr(ch->desc->outbuf, text))
                fprintf(stderr, "Expected '%s'; got '%s'\n", text, ch->desc->outbuf);
        assert(strstr(ch->desc->outbuf, text));
}

static OBJ_DATA *item(CHAR_DATA *ch, char *name, int weight)
{
        OBJ_DATA *obj = create_object(get_obj_index(3373), 1, "common",
                                      CREATED_NO_RANDOMISER);
        free_string(obj->name);
        obj->name = str_dup(name);
        obj->item_type = ITEM_TREASURE;
        obj->extra_flags = 0;
        obj->wear_flags = ITEM_TAKE;
        obj->weight = weight;
        obj_to_char(obj, ch);
        return obj;
}

static void learn(CHAR_DATA *ch)
{
        int sn = skill_lookup("floating disc");
        assert(sn > 0 && sn == gsn_floating_disc);
        assert(skill_table[sn].spell_fun == spell_floating_disc);
        CHAR_DATA *teacher = create_mobile(get_mob_index(31009));
        char_to_room(teacher, ch->in_room);
        ch->pcdata->learned[gsn_warlock_base] = 30;
        ch->pcdata->learned[gsn_group_craft] = 79;
        command(ch, "practice floating disc");
        assert(!has_pre_req(ch, sn) && !ch->pcdata->learned[sn]);
        ch->pcdata->learned[gsn_group_craft] = 80;
        ch->pcdata->learned[gsn_warlock_base] = 29;
        command(ch, "practice floating disc");
        assert(!has_pre_req(ch, sn) && !ch->pcdata->learned[sn]);
        ch->pcdata->learned[gsn_warlock_base] = 30;
        command(ch, "practice floating disc");
        assert(has_pre_req(ch, sn) && ch->pcdata->learned[sn] > 0);
        assert(ch->pcdata->int_prac == 9);
        assert(!has_pre_req(ch, gsn_transport));
        assert(has_pre_req(ch, gsn_recharge_item));
        puts("PASS Anon's Mage Guildmaster teaches at 80/30, refuses 79/30 and 80/29");

        ch->pcdata->learned[sn] = 100;
        ch->pcdata->learned[gsn_group_craft] = 100;
        ch->pcdata->learned[gsn_warlock_base] = 0;
        for (int sub = 0; sub < MAX_SUB_CLASS; sub++)
        {
                if (sub == SUB_CLASS_WARLOCK)
                        continue;
                ch->sub_class = sub;
                assert(!has_pre_req(ch, sn));
                obj_cast_spell(sn, 100, ch, ch, NULL);
                assert(!get_eq_char(ch, WEAR_FLOAT));
        }
        ch->sub_class = SUB_CLASS_WARLOCK;
        ch->pcdata->learned[gsn_group_craft] = 80;
        ch->pcdata->learned[gsn_warlock_base] = 30;
        obj_cast_spell(sn, 100, teacher, teacher, NULL);
        assert(!get_eq_char(teacher, WEAR_FLOAT));
        command(ch, "help floating disc");
        expect_output(ch, "requires a free \"floating\" slot");
        puts("PASS non-Warlocks and NPCs cannot bypass the restriction with an item");

        for (int level = 1; level <= LEVEL_HERO; level++)
        {
                ch->level = level;
                spell_floating_disc(sn, 100, ch, NULL);
                OBJ_DATA *disc = get_eq_char(ch, WEAR_FLOAT);
                assert(is_floating_disc(disc));
                assert(disc->value[0] == 10 * level && disc->value[3] == 5 * level);
                assert(disc->timer == 2 * level && !disc->weight);
                assert(!ch->carry_number && !ch->carry_weight && !obj_is_cursed(disc));
                extract_obj(disc);
        }
        ch->level = 50;
        puts("PASS capacity, item limit and duration scale with caster levels 1 to 100");
}

static OBJ_DATA *cast(CHAR_DATA *ch)
{
        int mana = ch->mana;
        OBJ_DATA *orb = item(ch, "orb", 1);
        orb->wear_flags |= ITEM_FLOAT;
        equip_char(ch, orb, WEAR_FLOAT);
        command(ch, "cast 'floating disc'");
        assert(get_eq_char(ch, WEAR_FLOAT) == orb && ch->mana == mana);
        extract_obj(orb);
        for (int i = 0; i < 10 && !get_eq_char(ch, WEAR_FLOAT); i++)
        {
                ch->wait = 0;
                mana = ch->mana;
                command(ch, "cast 'floating disc'");
        }
        OBJ_DATA *disc = get_eq_char(ch, WEAR_FLOAT);
        assert(is_floating_disc(disc) && mana - ch->mana == 40);
        ch->wait = 0;
        mana = ch->mana;
        command(ch, "cast 'floating disc'");
        assert(get_eq_char(ch, WEAR_FLOAT) == disc && ch->mana == mana);
        command(ch, "remove disc");
        assert(get_eq_char(ch, WEAR_FLOAT) == disc && !can_drop_obj(ch, disc));
        puts("PASS direct cast, 40 mana, occupied slot, no duplicates or removal");
        return disc;
}

static void pack(CHAR_DATA *ch, OBJ_DATA *disc)
{
        OBJ_DATA *heavy = item(ch, "heavy", 251);
        command(ch, "put heavy disc");
        assert(heavy->carried_by == ch);
        command(ch, "put all disc");
        assert(heavy->carried_by == ch && !disc->contains);
        extract_obj(heavy);
        OBJ_DATA *bag = item(ch, "satchel", 10);
        bag->item_type = ITEM_CONTAINER;
        bag->value[0] = 400;
        OBJ_DATA *ore = item(ch, "ore", 240);
        command(ch, "put ore satchel");
        assert(ore->in_obj == bag && ch->carry_weight == 250);
        OBJ_DATA *pin = item(ch, "pin", 1);
        command(ch, "put pin satchel");
        command(ch, "put satchel disc");
        assert(bag->carried_by == ch && !disc->contains);
        command(ch, "get pin satchel");
        assert(pin->carried_by == ch);
        extract_obj(pin);
        puts("PASS both PUT paths enforce the single-item limit even with an empty disc");
        command(ch, "put satchel disc");
        assert(bag->in_obj == disc && get_obj_weight(disc) == 250);
        assert(!ch->carry_weight && !ch->carry_number);
        OBJ_DATA *rock = item(ch, "granite", 251);
        command(ch, "put granite disc");
        assert(rock->carried_by == ch);
        OBJ_DATA *gem = item(ch, "ruby", 250);
        command(ch, "put all disc");
        assert(gem->in_obj == disc && rock->carried_by == ch);
        assert(ch->carry_weight == 251 && get_obj_weight(disc) == 500);
        extract_obj(rock);
        OBJ_DATA *ring = item(ch, "ring", 1);
        command(ch, "put ring disc");
        assert(ring->carried_by == ch);
        extract_obj(ring);
        command(ch, "look in disc");
        expect_output(ch, "500/500");
        expect_output(ch, "250 lbs");
        assert(ch->carry_weight == 0 && can_carry_w(ch) < 250);
        command(ch, "get all disc");
        assert(disc->contains && gem->in_obj == disc && bag->in_obj == disc);
        ch->pcdata->perm_str = 20;
        command(ch, "get ruby disc");
        assert(ch->carry_weight == 250 && gem->carried_by == ch);
        command(ch, "put ruby disc");
        assert(!ch->carry_weight);
        puts("PASS individual and bulk PUT/GET, packed bags, personal weight and LOOK IN");
        disc->timer = 42;
        ch->desc->character = NULL;
        ch->desc = NULL;
        do_quit(ch, "");
        assert(ch->deleted);
}

static void reload_disc(CHAR_DATA *ch)
{
        OBJ_DATA *disc = get_eq_char(ch, WEAR_FLOAT);
        assert(is_floating_disc(disc) && disc->timer == 42);
        assert(ch->carry_weight == 0 && ch->carry_number == 0);
        assert(get_obj_weight(disc) == 500 && disc->value[0] == 500 && disc->value[3] == 250);
        assert(ch->pcdata->learned[gsn_floating_disc] == 100);
        OBJ_DATA *bag = get_obj_list(ch, "satchel", disc->contains);
        assert(bag && bag->contains && bag->contains->weight == 240);
        puts("PASS fresh process restores the equipped disc, timer, cargo, weight and learned spell");

        disc->timer = 6;
        obj_update();
        expect_output(ch, "five ticks");
        disc->timer = 2;
        obj_update();
        expect_output(ch, "about to vanish");
        obj_update();
        assert(!get_eq_char(ch, WEAR_FLOAT) && !ch->carry_weight && !ch->carry_number);
        assert(bag->in_room == ch->in_room && bag->contains && !bag->contains->deleted);
        assert(get_obj_list(ch, "ruby", ch->in_room->contents));
        puts("PASS expiry warnings and intact cargo on the ground");

        ROOM_INDEX_DATA *room = ch->in_room;
        obj_cast_spell(gsn_floating_disc, 1, ch, ch, NULL);
        disc = get_eq_char(ch, WEAR_FLOAT);
        assert(is_floating_disc(disc) && disc->value[0] == 500);
        OBJ_DATA *sword = item(ch, "rapier", 5);
        command(ch, "put rapier disc");
        assert(sword->in_obj == disc);
        CHAR_DATA *foe = create_mobile(get_mob_index(3091));
        char_to_room(foe, room);
        ch->position = POS_DEAD;
        ch->hit = -50;
        raw_kill(foe, ch, TRUE);
        assert(sword->in_room == room && !sword->deleted && disc->deleted);
        assert(!get_eq_char(ch, WEAR_FLOAT));
        puts("PASS death dissolves the disc and leaves the load at the death site");

        ch->position = POS_STANDING;
        ch->in_room->light = 1;
        room = ch->in_room;
        spell_floating_disc(gsn_floating_disc, ch->level, ch, NULL);
        disc = get_eq_char(ch, WEAR_FLOAT);
        assert(is_floating_disc(disc));
        OBJ_DATA *flask = item(ch, "flask", 5);
        command(ch, "put flask disc");
        assert(flask->in_obj == disc);
        raw_kill(ch, ch, FALSE);
        assert(flask->in_room == room && !flask->deleted && disc->deleted);
        puts("PASS even a death without a corpse leaves the load intact");
}

int main(int argc, char **argv)
{
        setbuf(stdout, NULL);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        bool saved = argc == 2 && !strcmp(argv[1], "restart");
        CHAR_DATA *ch = warlock(saved);
        if (saved)
                reload_disc(ch);
        else
        {
                learn(ch);
                pack(ch, cast(ch));
        }
        return 0;
}
