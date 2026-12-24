/* Run via trade_coins.py with disposable world and player data. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"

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
        ch->level = 50;
        ch->position = POS_STANDING;
        ch->next = char_list;
        char_list = ch;
        char_to_room(ch, get_room_index(3700));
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

static void expect_purse(CHAR_DATA *ch, int plat, int gold, int silver, int copper)
{
        if (ch->plat != plat || ch->gold != gold
        ||  ch->silver != silver || ch->copper != copper)
                fprintf(stderr, "Purse %d/%d/%d/%d; expected %d/%d/%d/%d; output: %s\n",
                        ch->plat, ch->gold, ch->silver, ch->copper,
                        plat, gold, silver, copper, ch->desc->outbuf);
        assert(ch->plat == plat && ch->gold == gold);
        assert(ch->silver == silver && ch->copper == copper);
        assert(ch->coin_weight == ((int64_t)plat + gold + silver + copper) / 10);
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

int main(void)
{
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();

        CHAR_DATA *ch = player();
        ROOM_INDEX_DATA *room = ch->in_room;
        room->light = 1;
        CHAR_DATA *keeper = create_mobile(get_mob_index(141));
        SHOP_DATA shop = {0};
        shop.profit_sell = 100;
        shop.close_hour = 24;
        keeper->pIndexData->pShop = &shop;
        char_to_room(keeper, room);

        OBJ_DATA *buy = stock(keeper, "testpurchase", 203, 1110);
        shop.buy_type[0] = buy->item_type;
        purse(ch, 1, 12, 12, 12);
        command(ch, "buy testpurchase");
        expect_purse(ch, 0, 11, 11, 12);
        expect_output(ch, "You pay 1 platinum, 1 gold, 1 silver.");
        assert(buy->carried_by == ch);

        buy = stock(keeper, "testchange", 205, 111);
        purse(ch, 1, 0, 0, 0);
        command(ch, "buy testchange");
        expect_purse(ch, 0, 8, 8, 9);
        expect_output(ch, "You receive 8 gold, 8 silver, 9 copper in change.");
        assert(buy->carried_by == ch);

        buy = stock(keeper, "testtooexpensive", 205, 890);
        command(ch, "buy testtooexpensive");
        expect_purse(ch, 0, 8, 8, 9);
        assert(buy->carried_by == keeper);

        OBJ_DATA *sell = stock(ch, "testsale", 203, 1110);
        purse(ch, 0, 0, 0, 0);
        command(ch, "sell testsale");
        expect_purse(ch, 1, 1, 1, 0);
        expect_output(ch, "pays you 1 platinum, 1 gold, 1 silver.");
        assert(sell->carried_by == keeper);

        sell = stock(ch, "testdebtsale", 203, 2220);
        purse(ch, 0, 0, 0, 0);
        ch->pcdata->bank = -1000;
        command(ch, "sell testdebtsale");
        expect_purse(ch, 0, 5, 5, 5);
        expect_output(ch, "pays you 5 gold, 5 silver, 5 copper.");
        expect_output(ch, "sending 555 copper to the bank");
        assert(sell->carried_by == keeper && ch->pcdata->bank == -445);

        command(ch, "exchange 1 gold for 100 copper");
        expect_output(ch, "There is no banker here.");
        SET_BIT(keeper->pIndexData->act, ACT_BANKER);
        purse(ch, 0, 0, 0, 0);
        ch->pcdata->bank = 3000;
        command(ch, "withdraw 1110");
        expect_purse(ch, 1, 1, 1, 0);
        expect_output(ch, "hands you 1 platinum, 1 gold, 1 silver.");
        assert(ch->pcdata->bank == 1890);
        command(ch, "withdraw 2 gold");
        expect_purse(ch, 1, 3, 1, 0);
        assert(ch->pcdata->bank == 1690);
        command(ch, "withdraw all");
        expect_purse(ch, 2, 9, 10, 0);
        assert(ch->pcdata->bank == 0);

        command(ch, "exchange 1 platinum for 9 gold 10 silver");
        expect_purse(ch, 1, 18, 20, 0);
        expect_output(ch, "hands you 9 gold, 10 silver.");
        command(ch, "exchange 10 silver 10 gold");
        expect_purse(ch, 2, 9, 10, 0);
        assert(ch->pcdata->bank == 0);

        command(ch, "exchange 1 platinum for 9 gold 9 silver");
        expect_output(ch, "must have the same value");
        command(ch, "exchange 3 platinum for 30 gold");
        expect_output(ch, "do not have those coins");
        command(ch, "exchange 1 platinum for 100 silver extra");
        expect_output(ch, "Syntax: exchange");
        command(ch, "exchange 2147483648 silver");
        expect_output(ch, "Syntax: exchange");
        expect_purse(ch, 2, 9, 10, 0);
        assert(ch->pcdata->bank == 0);

        purse(ch, 2, INT_MAX, 0, 0);
        command(ch, "exchange 1 platinum for 10 gold");
        expect_output(ch, "cannot carry that many coins");
        expect_purse(ch, 2, INT_MAX, 0, 0);
        ch->pcdata->bank = 1110;
        command(ch, "withdraw all");
        expect_output(ch, "cannot carry that many coins");
        expect_purse(ch, 2, INT_MAX, 0, 0);
        assert(ch->pcdata->bank == 1110);
        puts("PASS shop tenders and change, sale proceeds, withdrawals and exchanges");

        CHAR_DATA *croupier = create_mobile(get_mob_index(4453));
        char_to_room(croupier, room);
        GAME_DATA *game = croupier->pIndexData->pGame;
        assert(game && game->bankroll == INT64_C(1000000) * COIN_GOLD);
        purse(ch, 2, 11, 20, 200);
        const char *bets[] = {"bet 101 copper", "bet 11 silver", "bet 1 platinum", "bet 2"};
        const int64_t stakes[] = {101, 110, 1000, 200};
        const char *amounts[] = {"1.01 gold", "1.10 gold", "10 gold", "2 gold"};
        for (size_t i = 0; i < sizeof bets / sizeof bets[0]; ++i)
        {
                int64_t total = total_coins_char(ch), bank = game->bankroll;
                command(ch, bets[i]);
                expect_output(ch, amounts[i]);
                int64_t change = total_coins_char(ch) - total;
                assert(change == stakes[i] || change == -stakes[i]);
                assert(game->bankroll - bank == -change);
        }
        int64_t total = total_coins_char(ch), bank = game->bankroll;
        command(ch, "bet 2 copper junk");
        assert(total_coins_char(ch) == total && game->bankroll == bank);
        puts("PASS wager syntax and exact copper accounting");
        return 0;
}
