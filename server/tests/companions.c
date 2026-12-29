/* Run via companions.py in a disposable world. */
#include <sys/stat.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "exploration.h"

#define room(v) get_room_index(v)

static CHAR_DATA *player(char *name, int level, int vnum)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->outsize = 2000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->connected = CON_PLAYING;
        assert(!load_char_obj(d, name));
        CHAR_DATA *ch = d->character;
        assert(ch && ch->desc == d);
        ch->level = level;
        ch->position = POS_STANDING;
        ch->class = CLASS_THIEF;
        ch->hit = ch->max_hit = 200;
        ch->move = ch->max_move = 500;
        PC_DATA *pc = ch->pcdata;
        pc->perm_str = pc->perm_int = pc->perm_wis = pc->perm_dex = pc->perm_con = 15;
        ch->next = char_list;
        char_list = ch;
        exploration_start(ch);
        char_to_room(ch, room(vnum));
        exploration_arrive(ch, TRIP_LOGIN);
        return ch;
}

static void purse(CHAR_DATA *ch, int plat, int gold, int silver, int copper)
{
        ch->plat = plat;
        ch->gold = gold;
        ch->silver = silver;
        ch->copper = copper;
        calc_coin_weight(ch);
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

static OBJ_DATA *stock(CHAR_DATA *holder, const char *name, int vnum, int cost)
{
        OBJ_DATA *obj = create_object(get_obj_index(vnum), 1, "common",
                                      CREATED_NO_RANDOMISER);
        free_string(obj->name);
        obj->name = str_dup(name);
        obj->cost = cost;
        obj_to_char(obj, holder);
        return obj;
}

extern bool check_reconnect(DESCRIPTOR_DATA *, char *, bool);

static DESCRIPTOR_DATA *login(char *name)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->outsize = 4000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->connected = CON_PLAYING;
        d->host = str_dup("localhost");
        assert(load_char_obj(d, name));
        return d;
}

static CHAR_DATA *relog(CHAR_DATA *ch)
{
        char name[MAX_INPUT_LENGTH];
        strcpy(name, ch->name);
        ch->desc->character = NULL;
        ch->desc = NULL;
        ch->wait = 0;
        do_quit(ch, "");
        assert(ch->deleted);
        DESCRIPTOR_DATA *d = login(name);
        ch = d->character;
        ch->next = char_list;
        char_list = ch;
        exploration_start(ch);
        char_to_room(ch, ch->in_room);
        exploration_arrive(ch, TRIP_LOGIN);
        pet_login(ch);
        pet_login(ch);
        return ch;
}

static void travel(CHAR_DATA *ch, int vnum)
{
        char_from_room(ch);
        char_to_room(ch, room(vnum));
        ch->in_room->light = 1;
}

static void advance(CHAR_DATA *ch)
{
        int level = ch->level;
        SET_BIT(ch->act, PLR_AUTOLEVEL);
        ch->pcdata->questpoints = 1000;
        ch->exp = level_table[level].exp_total - 1;
        gain_exp(ch, 1);
        assert(ch->level == level + 1);
}

static void sleep_after_login(void)
{
        CHAR_DATA *ch = player("Mireva", 11, 3031);
        room(3031)->light = 1;
        purse(ch, 50, 0, 0, 0);
        command(ch, "buy beagle Hazel");
        CHAR_DATA *pet = get_char_room(ch, "Hazel");
        assert(pet && pet->position == POS_STANDING);

        ch = relog(ch);
        pet = get_char_room(ch, "Hazel");
        assert(pet && pet->position == POS_STANDING);
        assert(!IS_AFFECTED(pet, AFF_SLEEP));

        OBJ_DATA *collar = stock(pet, "collar", 3373, 5);
        collar->item_type = ITEM_ARMOR;
        collar->wear_flags = ITEM_TAKE | ITEM_WEAR_NECK;
        AFFECT_DATA af = { .type = gsn_sleep, .duration = 4, .bitvector = AFF_SLEEP };
        affect_to_char(pet, &af);
        force_sleep(pet, NULL);
        assert(pet->position == POS_SLEEPING);

        ch = relog(ch);
        pet = get_char_room(ch, "Hazel");
        assert(pet && IS_AFFECTED(pet, AFF_SLEEP));
        command(ch, "order Hazel wear collar");
        assert(!get_eq_char(pet, WEAR_NECK_1));
        assert(pet->position == POS_SLEEPING);
        affect_strip(pet, gsn_sleep);
        command(ch, "wake Hazel");
        command(ch, "order Hazel wear collar");
        assert(pet->position == POS_STANDING && get_eq_char(pet, WEAR_NECK_1));
        command(ch, "quit");
        puts("PASS magically sleeping companions remain asleep after login and cannot wear gear until awake");
}

static void lifecycle(void)
{
        CHAR_DATA *ch = player("Talora", 11, 3031);
        room(3031)->light = room(3032)->light = 1;
        purse(ch, 50, 0, 0, 0);
        command(ch, "buy beagle Bad1");
        assert(!ch->pcdata->companion && total_coins_char(ch) == 50000);
        command(ch, "buy beagle Bramble");
        CHAR_DATA *pet = get_char_room(ch, "Bramble");
        assert(pet && pet->master == ch && ch->pcdata->companion);
        assert(!strcmp(pet->short_descr, "Bramble"));
        MOB_INDEX_DATA *index = pet->pIndexData;
        int level = pet->level, roll = pet->hp_roll, span = pet->hp_span;
        int old_hp = pet->max_hit;
        assert(index->purchased_count == 1);
        command(ch, "buy kitten Pippin");
        assert(!get_char_room(ch, "Pippin"));
        pet->hit = old_hp / 2;
        assert(save_char_obj(ch));
        ch->desc->character = NULL;
        ch->desc = NULL;
        DESCRIPTOR_DATA *d = login("Talora");
        assert(index->purchased_count == 1 && check_reconnect(d, "Talora", TRUE));
        assert(d->character == ch && pet->master == ch && pet->hit == old_hp / 2);
        puts("PASS purchase allowance, name validation, reconnect preserves the same injured animal");

        advance(ch);
        level++;
        assert(pet->level == level && pet->hp_roll == roll && pet->hp_span == span);
        int low = level * level / 4;
        int base = level * 8 + low + (roll * (level * level - low) + span / 2) / span;
        assert(pet->spawn_base_hit == base);
        assert(pet->hit == ((old_hp / 2) * pet->max_hit + old_hp / 2) / old_hp);
        int hurt = pet->hit;
        command(ch, "buy kitten Pippin");
        CHAR_DATA *other = get_char_room(ch, "Pippin");
        assert(other && other->master == ch);
        command(ch, "pet keep Pippin");
        expect_output(ch, "CONFIRM");
        command(ch, "pet rename Clover");
        assert(get_char_room(ch, "Clover") == pet && !get_char_room(ch, "Bramble"));
        assert(!pet_can_wear(pet, BIT_WIELD) && pet_can_wear(pet, BIT_WEAR_NECK));
        OBJ_DATA *gift = stock(ch, "collar", 3373, 5);
        gift->item_type = ITEM_ARMOR;
        gift->wear_flags = ITEM_TAKE | ITEM_WEAR_NECK;
        gift->value[0] = 3;
        command(ch, "give collar Clover");
        assert(gift->carried_by == pet);
        command(ch, "order Clover wear collar");
        assert(get_eq_char(pet, WEAR_NECK_1) == gift);
        int armour = pet->armor;
        OBJ_DATA *bag = stock(pet, "pack", 3373, 1);
        bag->item_type = ITEM_CONTAINER;
        OBJ_DATA *trinket = create_object(get_obj_index(3373), 1, "common", CREATED_NO_RANDOMISER);
        obj_to_obj(trinket, bag);
        stock(pet, "key", 3373, 1)->item_type = ITEM_KEY;
        stock(pet, "clan", 3373, 1)->item_type = ITEM_CLAN_OBJECT;
        OBJ_DATA *heavy = stock(pet, "heavy", 3373, 1);
        heavy->level = level + 2;
        command(ch, "pet stable");
        expect_output(ch, "Take back");
        assert(!pet->deleted && heavy->carried_by == pet);
        purse(pet, 1, 2, 3, 4);
        AFFECT_DATA af = { .type = gsn_blindness, .duration = 4, .bitvector = AFF_BLIND };
        affect_to_char(pet, &af);
        ch = relog(ch);
        assert(pet->deleted && gift->deleted && index->purchased_count == 1);
        assert(heavy->in_room == room(ROOM_VNUM_DONATION_4));
        pet = get_char_room(ch, "Clover");
        assert(pet && pet->master == ch && pet->hit == hurt && pet->level == level);
        assert(pet->hp_roll == roll && pet->hp_span == span && IS_AFFECTED(pet, AFF_BLIND));
        assert(get_eq_char(pet, WEAR_NECK_1) && pet->armor == armour);
        assert(total_coins_char(pet) == 1234);
        affect_strip(pet, gsn_blindness);
        OBJ_DATA *loaded = get_obj_carry(pet, "pack");
        assert(loaded && loaded->contains);
        assert(!get_obj_carry(pet, "key") && !get_obj_carry(pet, "clan") && !get_obj_carry(pet, "heavy"));
        puts("PASS proportional growth, worn and nested gear, exclusions, coins, effects and rename after login");

        pet->fighting = other;
        assert(!pet_can_quit(ch));
        command(ch, "pet stable");
        assert(!pet->deleted);
        pet->fighting = NULL;
        command(ch, "pet stable");
        assert(pet->deleted && !index->purchased_count);
        advance(ch);
        level++;
        ch = relog(ch);
        assert(!index->purchased_count);
        command(ch, "pet collect");
        pet = get_char_room(ch, "Clover");
        assert(pet && pet->level == level && pet->hp_roll == roll && pet->hp_span == span);
        assert(get_eq_char(pet, WEAR_NECK_1) && pet->hit < pet->max_hit);
        command(ch, "pet collect");
        assert(index->purchased_count == 1);
        travel(ch, 3054);
        ch = relog(ch);
        assert(!index->purchased_count);
        command(ch, "pet collect");
        assert(!index->purchased_count);
        travel(ch, 3031);
        command(ch, "pet collect");
        pet = get_char_room(ch, "Clover");
        assert(pet && pet->master == ch && !pet_price(ch));
        puts("PASS combat guard, stable level gain, separation and collection without duplication");

        OBJ_DATA *collar = get_eq_char(pet, WEAR_NECK_1);
        assert(collar);
        int full = pet->max_hit;
        CHAR_DATA *foe = create_mobile_at_level(get_mob_index(3091), 1);
        char_to_room(foe, ch->in_room);
        raw_kill(foe, pet, TRUE);
        int price = level + level * level / 20;
        assert(pet->deleted && pet_price(ch) == price && !index->purchased_count);
        assert(collar->in_obj && collar->in_obj->item_type == ITEM_CORPSE_NPC);
        command(ch, "buy kitten Daisy");
        command(ch, "pet keep Daisy");
        expect_output(ch, "lose the chance");
        assert(pet_price(ch) == price);
        travel(ch, 3054);
        ch = relog(ch);
        assert(pet_price(ch) == price && !index->purchased_count);
        command(ch, "heal");
        expect_output(ch, "resurrect");
        purse(ch, 0, 0, 0, 1);
        command(ch, "heal resurrect");
        expect_output(ch, "enough money");
        assert(total_coins_char(ch) == 1 && pet_price(ch) == price);
        purse(ch, 100, 0, 0, 0);
        ch->pcdata->fame = -1;
        command(ch, "heal resurrect");
        assert(total_coins_char(ch) == 100000 && pet_price(ch) == price);
        ch->pcdata->fame = 0;
        assert(!mkdir("../player/t/Talora.next", 0700));
        command(ch, "heal resurrect");
        assert(total_coins_char(ch) == 100000 && pet_price(ch) == price && !index->purchased_count);
        assert(!rmdir("../player/t/Talora.next"));
        ch = relog(ch);
        assert(pet_price(ch) == price);
        command(ch, "heal resurrect");
        expect_output(ch, "You pay");
        long balance = 100000 - price * COIN_GOLD;
        assert(total_coins_char(ch) == balance && !pet_price(ch));
        command(ch, "heal resurrect");
        assert(total_coins_char(ch) == balance && index->purchased_count == 1);
        ch = relog(ch);
        pet = get_char_room(ch, "Clover");
        assert(pet && pet->master == ch && pet->level == level);
        assert(pet->hp_roll == roll && pet->hp_span == span && pet->hit == full);
        assert(!pet->carrying && !total_coins_char(pet) && collar->in_obj);
        assert(total_coins_char(ch) == balance);
        puts("PASS death, corpse, fallen save, fame, too little gold, failed save, resurrection and repeat payment");
        command(ch, "pet release");
        assert(ch->pcdata->companion);
        command(ch, "pet release confirm");
        assert(!ch->pcdata->companion && !pet->master);
        extract_char(pet, TRUE);
        ch = relog(ch);
        assert(!ch->pcdata->companion && !index->purchased_count);
        puts("PASS explicit release and ordinary player save without a pet");
}

extern ROOM_INDEX_DATA *room_index_hash[MAX_KEY_HASH];

static void shops(void)
{
        CHAR_DATA *ch = player("Beryl", 100, 3031);
        int total = 0, eligible = 0;
        SET_BIT(ch->act, PLR_TARGETMODE);
        SET_BIT(ch->affected_by, AFF_DETECT_INVIS | AFF_DETECT_HIDDEN | AFF_INFRARED);
        for (int i = 0; i < MAX_KEY_HASH; i++)
        for (ROOM_INDEX_DATA *loc = room_index_hash[i]; loc; loc = loc->next)
        {
                if (!IS_SET(loc->room_flags, ROOM_PET_SHOP)) continue;
                ROOM_INDEX_DATA *next = room(loc->vnum + 1);
                travel(ch, loc->vnum);
                next->light = 1;
                for (CHAR_DATA *m = next->people; m; m = m->next_in_room)
                {
                        if (m->deleted || !IS_NPC(m) || !IS_SET(m->act, ACT_PET)) continue;
                        char input[120];
                        int before = m->pIndexData->purchased_count;
                        total++;
                        REMOVE_BIT(ch->act, PLR_BOUGHT_PET);
                        purse(ch, 200, 0, 0, 0);
                        ch->level = UMAX(100, m->level);
                        snprintf(input, sizeof input, "buy #%llu Fleck", (unsigned long long)m->target_id);
                        command(ch, input);
                        CHAR_DATA *pet = get_char_room(ch, "Fleck");
                        assert(pet && pet->master == ch && pet->pIndexData == m->pIndexData);
                        assert(total_coins_char(ch) == 200000 - 10 * m->level * m->level);
                        bool animal = loc->vnum == 3031 || loc->vnum == 10252
                                   || loc->vnum == 31055 || loc->vnum == 30111;
                        assert(!!ch->pcdata->companion == animal);
                        if (animal)
                        {
                                eligible++;
                                command(ch, "pet stable");
                                assert(pet->deleted);
                                command(ch, "pet collect");
                                pet = get_char_room(ch, "Fleck");
                                assert(pet && pet->master == ch);
                        }
                        extract_char(pet, TRUE);
                        assert(!ch->pcdata->companion && m->pIndexData->purchased_count == before);
                }
        }
        assert(total == 36 && eligible == 18);
        puts("PASS all 36 shop purchases, 18 eligible animals, temporary followers and shop counts");
}


static void growth(void)
{
        CHAR_DATA *ch = player("Carmen", 10, 3031);
        command(ch, "help pet");
        expect_output(ch, "even without GROUP");
        expect_output(ch, "HEAL RESURRECT");
        command(ch, "help healer");
        expect_output(ch, "175 gold");
        MOB_INDEX_DATA *index = get_mob_index(3092);
        CHAR_DATA *pet = restore_pet_mobile(index, 10, 23, 75);
        SET_BIT(pet->act, ACT_PET);
        SET_BIT(pet->affected_by, AFF_CHARM);
        char_to_room(pet, ch->in_room);
        add_follower(pet, ch);
        pet_bought(ch, pet, "Hazel");
        CHAR_DATA *foe = create_mobile_at_level(get_mob_index(3091), 1);
        char_to_room(foe, ch->in_room);
        raw_kill(foe, pet, TRUE);
        int last = 0;
        for (int level = 10; level <= LEVEL_HERO; level++)
        {
                if (level > 10)
                {
                        ch->level++;
                        pet_advance(ch);
                }
                int price = pet_price(ch);
                assert(price > last && price == level + level * level / 20);
                last = price;
        }
        pet_advance(ch);
        assert(pet_price(ch) == 600);
        ch = relog(ch);
        travel(ch, 3054);
        purse(ch, 60, 0, 0, 0);
        command(ch, "heal resurrect");
        assert(total_coins_char(ch) == 0);
        pet = get_char_room(ch, "Hazel");
        assert(pet && pet->level == 100 && pet->hp_roll == 23 && pet->hp_span == 75);
        assert(pet->spawn_base_hit == 5600);
        for (int i = 0; i < 3; ++i)
        {
                int roll = i == 0 ? 0 : i == 1 ? 23 : 75;
                CHAR_DATA *animal = restore_pet_mobile(index, 10, roll, 75);
                for (int level = 10; level <= 100; ++level)
                {
                        mobile_level_stats(animal, index, level);
                        int low = level * level / 4;
                        int high = level * level;
                        int hp = level * 8 + low + (roll * (high - low) + 37) / 75;
                        assert(animal->spawn_base_hit == hp && animal->hp_roll == roll);
                        assert(animal->hp_span == 75 && animal->max_hit == animal->spawn_max_hit);
                        assert(animal->armor == interpolate(level, 100, -100));
                        assert(animal->crit == animal->spawn_crit && animal->swiftness == animal->spawn_swiftness);
                }
                extract_char(animal, TRUE);
        }
        stock(pet, "keepsake", 3373, 5);
        pet->hit = 219;
        assert(save_char_obj(ch));
        puts("PASS help, rising healer prices, exact payment, levels 10-100 and low, middle and top HP rolls");
}

static void after_restart(void)
{
        DESCRIPTOR_DATA *d = login("Carmen");
        CHAR_DATA *ch = d->character;
        MOB_INDEX_DATA *index = get_mob_index(3092);
        assert(ch->pcdata->companion && !index->purchased_count);
        ch->next = char_list;
        char_list = ch;
        exploration_start(ch);
        char_to_room(ch, ch->in_room);
        exploration_arrive(ch, TRIP_LOGIN);
        pet_login(ch);
        CHAR_DATA *pet = get_char_room(ch, "Hazel");
        assert(pet && pet->master == ch && pet->level == 100);
        assert(index->purchased_count == 1 && pet->hit == 219);
        assert(pet->hp_roll == 23 && pet->hp_span == 75 && pet->spawn_base_hit == 5600);
        assert(get_obj_carry(pet, "keepsake"));
        travel(ch, 3031);
        travel(pet, 3031);
        room(3032)->light = 1;
        purse(ch, 50, 0, 0, 0);
        command(ch, "buy kitten Ivy");
        CHAR_DATA *next = get_char_room(ch, "Ivy");
        assert(next && next->master == ch);
        command(ch, "pet keep Ivy confirm");
        command(ch, "pet");
        expect_output(ch, "Ivy");
        ch = relog(ch);
        assert(get_char_room(ch, "Ivy") && !pet->master);
        assert(get_obj_carry(pet, "keepsake"));
        puts("PASS fresh process restores the injured pet and its gear, confirmed replacement persists");
}

/* No logout between death and collection. The owner should be able to
 * collect a survivor even when it was still trading blows at death. */
static void owner_death(void)
{
        CHAR_DATA *ch = player("Della", 11, 3031);
        room(3031)->light = room(3032)->light = 1;
        purse(ch, 50, 0, 0, 0);
        command(ch, "buy beagle Bramble");
        CHAR_DATA *pet = get_char_room(ch, "Bramble");
        assert(pet && pet->master == ch);
        MOB_INDEX_DATA *index = pet->pIndexData;
        int count = index->purchased_count;
        int roll = pet->hp_roll, span = pet->hp_span;
        int level = pet->level;

        OBJ_DATA *collar = stock(pet, "collar", 3373, 5);
        collar->item_type = ITEM_ARMOR;
        collar->wear_flags = ITEM_TAKE | ITEM_WEAR_NECK;
        command(ch, "order Bramble wear collar");
        assert(get_eq_char(pet, WEAR_NECK_1) == collar);
        OBJ_DATA *bag = stock(pet, "pouch", 3373, 1);
        bag->item_type = ITEM_CONTAINER;
        OBJ_DATA *note = create_object(get_obj_index(3373), 1, "common", CREATED_NO_RANDOMISER);
        obj_to_obj(note, bag);
        OBJ_DATA *key = create_object(get_obj_index(3373), 1, "common", CREATED_NO_RANDOMISER);
        key->item_type = ITEM_KEY;
        obj_to_obj(key, bag);
        OBJ_DATA *clan = stock(pet, "clan", 3373, 1);
        clan->item_type = ITEM_CLAN_OBJECT;
        OBJ_DATA *heavy = stock(pet, "heavy", 3373, 1);
        heavy->level = level + 1;
        purse(pet, 1, 2, 3, 4);
        int hurt = pet->hit = pet->max_hit / 2;

        travel(ch, 3725);
        travel(pet, 3725);
        REMOVE_BIT(room(3725)->room_flags, ROOM_SAFE);
        CHAR_DATA *foe = create_mobile_at_level(get_mob_index(3091), 1);
        char_to_room(foe, ch->in_room);
        set_fighting(ch, foe);
        set_fighting(foe, pet);
        set_fighting(pet, foe);
        assert(pet->fighting == foe && foe->fighting == pet && !pet_can_quit(ch));
        ch->position = POS_DEAD;
        ch->hit = -50;
        raw_kill(foe, ch, TRUE);
        assert(ch->in_room == room(ROOM_VNUM_PURGATORY_A));
        assert(pet->deleted && !foe->fighting && !pet->fighting && pet_can_quit(ch));
        assert(!pet_price(ch) && index->purchased_count == count - 1);
        assert(collar->deleted && bag->deleted && note->deleted);
        assert(key->in_room == room(3725) && clan->in_room == room(3725)
               && heavy->in_room == room(3725));
        expect_output(ch, "retreated to the stables");
        command(ch, "pet");
        expect_output(ch, "Stabled");
        travel(ch, 3054);
        command(ch, "heal");
        assert(!strstr(ch->desc->outbuf, "resurrect"));
        travel(ch, 3031);
        int64_t balance = total_coins_char(ch);
        command(ch, "pet collect");
        pet = get_char_room(ch, "Bramble");
        assert(pet && pet->master == ch && pet->level == level && pet->hit == hurt);
        assert(pet->hp_roll == roll && pet->hp_span == span && total_coins_char(pet) == 1234);
        assert(get_eq_char(pet, WEAR_NECK_1) && total_coins_char(ch) == balance);
        bag = get_obj_carry(pet, "pouch");
        assert(bag && bag->contains && !bag->contains->next_content);
        command(ch, "pet collect");
        assert(index->purchased_count == count);
        puts("PASS owner death ends combat, preserves wounds and gear and allows immediate free collection");

        /* A separated pet retreats too. Leave this save for the second
         * process so it reads the death save without a subsequent QUIT. */
        travel(ch, 3725);
        raw_kill(foe, ch, TRUE);
        assert(pet->deleted && !pet_price(ch));
        command(ch, "pet");
        expect_output(ch, "Stabled");
}

static void retreat_after_restart(void)
{
        CHAR_DATA *ch = login("Della")->character;
        ch->next = char_list;
        char_list = ch;
        exploration_start(ch);
        char_to_room(ch, ch->in_room);
        exploration_arrive(ch, TRIP_LOGIN);
        pet_login(ch);
        command(ch, "pet");
        expect_output(ch, "Stabled");
        travel(ch, 3031);
        command(ch, "pet collect");
        CHAR_DATA *pet = get_char_room(ch, "Bramble");
        assert(pet && pet->master == ch && get_eq_char(pet, WEAR_NECK_1));
        assert(pet->hit == pet->max_hit / 2 && total_coins_char(pet) == 1234);
        command(ch, "pet stable");
        assert(pet->deleted);
        CHAR_DATA *foe = create_mobile_at_level(get_mob_index(3091), 1);
        char_to_room(foe, ch->in_room);
        raw_kill(foe, ch, TRUE);
        travel(ch, 3031);
        command(ch, "pet collect");
        pet = get_char_room(ch, "Bramble");
        assert(pet && pet->master == ch);
        travel(foe, 3031);
        pet->hit = 0;
        pet->position = POS_DEAD;
        raw_kill(foe, ch, TRUE);
        assert(!pet->deleted && pet->master == ch);
        raw_kill(foe, pet, TRUE);
        int price = pet_price(ch);
        assert(price > 0);
        raw_kill(ch, ch, TRUE);
        assert(pet_price(ch) == price);
        command(ch, "pet");
        expect_output(ch, "Fallen");
        puts("PASS separated retreat survives restart, stabled and fallen pets stay put and death still costs gold");
}

static CHAR_DATA *opponent(CHAR_DATA *ch)
{
        CHAR_DATA *foe = create_mobile_at_level(get_mob_index(3091), 11);
        char_to_room(foe, ch->in_room);
        REMOVE_BIT(foe->act, ACT_PET | ACT_NO_EXPERIENCE | ACT_DIE_IF_MASTER_GONE);
        foe->hit = foe->max_hit = 5000;
        /* Use the ordinary 10 XP per level floor to remove the random roll. */
        foe->exp_modifier = -1000;
        assert(foe->level == 11 && get_mob_exp_modifier(foe) == 0);
        return foe;
}

static void expect_share(CHAR_DATA *ch, int levels)
{
        char line[100];
        snprintf(line, sizeof line, "You receive %d experience points for the kill.",
                 110 * ch->level / levels);
        expect_output(ch, line);
}

static void finish(CHAR_DATA *killer, CHAR_DATA *foe)
{
        foe->hit = 1;
        damage(killer, foe, 50, TYPE_UNDEFINED, FALSE);
        assert(foe->deleted);
}

static void combat(void)
{
        CHAR_DATA *ch = player("Neris", 11, 3031);
        room(3031)->light = room(3032)->light = 1;
        purse(ch, 50, 0, 0, 0);
        command(ch, "buy beagle Jasper");
        CHAR_DATA *pet = get_char_room(ch, "Jasper");
        assert(pet && pet_owner(pet) == ch && !is_same_group(pet, ch));
        int level = pet->level;
        int pet_exp = pet->exp;
        travel(ch, 3725);
        travel(pet, 3725);
        REMOVE_BIT(ch->in_room->room_flags, ROOM_SAFE | ROOM_PLAYER_KILLER);
        ch->exp = level_table[ch->level - 1].exp_total;
        ch->max_hit = ch->hit = 5000;
        CHAR_DATA *foe = opponent(ch);
        set_fighting(ch, foe);
        set_fighting(foe, ch);
        violence_update();
        assert(pet->fighting == foe && foe->fighting == ch);
        expect_output(ch, "comes to your aid!");
        assert(!is_same_group(ch, pet));
        CHAR_DATA *other = opponent(ch);
        change_fighting(ch, other);
        violence_update();
        assert(pet->fighting == foe);
        stop_fighting(other, TRUE);
        stop_fighting(foe, TRUE);
        extract_char(other, TRUE);
        puts("PASS a bought companion joins its owner's fight and keeps its existing opponent");

        /* A defensive fight should work too. Let the attacker open combat. */
        command(ch, "order Jasper rest");
        assert(pet->position == POS_RESTING);
        damage(foe, ch, 1, TYPE_UNDEFINED, FALSE);
        assert(ch->fighting == foe);
        violence_update();
        assert(!pet->fighting);
        command(ch, "order Jasper stand");
        assert(pet->position == POS_STANDING);
        SET_BIT(pet->affected_by, AFF_BLIND);
        violence_update();
        assert(!pet->fighting);
        REMOVE_BIT(pet->affected_by, AFF_BLIND);
        pet->wait = 1;
        violence_update();
        assert(!pet->fighting);
        pet->wait = 0;
        SET_BIT(pet->affected_by, AFF_HOLD);
        violence_update();
        assert(!pet->fighting);
        REMOVE_BIT(pet->affected_by, AFF_HOLD);
        travel(pet, 3031);
        violence_update();
        assert(!pet->fighting);
        travel(pet, 3725);
        violence_update();
        assert(pet->fighting == foe);
        stop_fighting(foe, TRUE);
        puts("PASS defence, rest, blindness, recovery and separation");

        CHAR_DATA *ally = player("Norin", 11, 3725);
        ally->exp = ch->exp;
        ally->max_hit = ally->hit = 5000;
        SET_BIT(ch->in_room->room_flags, ROOM_SAFE);
        set_fighting(ch, ally);
        violence_update();
        assert(!pet->fighting);
        assert(!strstr(ch->desc->outbuf, "Not in a place of sanctuary"));
        SET_BIT(ch->in_room->room_flags, ROOM_PLAYER_KILLER);
        ally->leader = ch;
        violence_update();
        assert(!pet->fighting);
        ally->leader = NULL;
        violence_update();
        assert(pet->fighting == ally);
        stop_fighting(ally, TRUE);
        REMOVE_BIT(ch->in_room->room_flags, ROOM_SAFE | ROOM_PLAYER_KILLER);
        travel(ally, 3031);
        puts("PASS safe players and group members are protected, legal PvP still works");

        ch->pcdata->dam_bonus = 0;
        int before = ch->exp, kills = ch->pcdata->kills;
        int split = 110 * ch->level / (ch->level + level);
        command(ch, "look");
        finish(pet, foe);
        expect_share(ch, ch->level + level);
        assert(ch->pcdata->kills == kills + 1 && ch->exp == before + split);
        assert(pet->exp == pet_exp && pet->level == level);
        command(ch, "group Jasper");
        assert(is_same_group(ch, pet));
        finish(ch, opponent(ch));
        expect_share(ch, ch->level + level);
        assert(ch->pcdata->kills == kills + 2);
        command(ch, "group Jasper");
        assert(!is_same_group(ch, pet));
        finish(ch, opponent(ch));
        expect_share(ch, ch->level + level);
        puts("PASS player or pet last hit, no double charge for GROUP and no pet XP");

        travel(ally, 3725);
        ch->leader = ally;
        command(ch, "look");
        command(ally, "look");
        finish(pet, opponent(ch));
        expect_share(ch, 22 + level);
        expect_share(ally, 22 + level);
        ch->leader = NULL;
        travel(ally, 3031);

        kills = ch->pcdata->kills;
        foe = opponent(pet);
        travel(ch, 3031);
        finish(pet, foe);
        assert(ch->pcdata->kills == kills);
        travel(ch, 3725);
        foe = opponent(ch);
        SET_BIT(foe->act, ACT_NO_EXPERIENCE);
        finish(pet, foe);
        assert(ch->pcdata->kills == kills);
        puts("PASS both group members share, no remote or excluded kill rewards");

        ch->sub_class = SUB_CLASS_INFERNALIST;
        CHAR_DATA *demon = create_mobile_at_level(get_mob_index(MOB_VNUM_DEMON), level);
        char_to_room(demon, ch->in_room);
        add_follower(demon, ch);
        assert(!pet_owner(demon) && demon->level == level);
        finish(demon, opponent(ch));
        assert(ch->pcdata->kills == kills);
        travel(pet, 3031);
        command(ch, "look");
        finish(ch, opponent(ch));
        expect_share(ch, ch->level);
        command(ch, "group demon");
        assert(is_same_group(ch, demon));
        before = ch->exp;
        finish(demon, opponent(ch));
        expect_share(ch, ch->level + level);
        assert(ch->exp == before + split);
        travel(pet, 3725);
        command(ch, "look");
        finish(pet, opponent(ch));
        expect_share(ch, ch->level + 2 * level);
        assert(pet->level == level && pet->exp == pet_exp);
        puts("PASS identical demon and companion splits, separate and together");

        /* A shared kill can level the owner. The animal grows just once. */
        ch->sub_class = 0;
        SET_BIT(ch->act, PLR_AUTOLEVEL);
        ch->pcdata->questpoints = 1000;
        ch->exp = level_table[ch->level].exp_total - 1;
        foe = opponent(ch);
        foe->hit = 1;
        assert(aggro_damage(pet, foe, 10));
        assert(ch->level == 12 && pet->level == level + 1 && pet->exp == pet_exp);
        puts("PASS a companion's lethal aggravated damage levels its owner and grows it once");
}

int main(int argc, char **argv)
{
        setbuf(stdout, NULL);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        if (argc == 2 && !strcmp(argv[1], "restart"))
        {
                after_restart();
                retreat_after_restart();
                return 0;
        }
        sleep_after_login();
        lifecycle();
        shops();
        growth();
        owner_death();
        combat();
        return 0;
}
