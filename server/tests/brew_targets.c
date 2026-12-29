/* Run via brew_targets.py against a disposable world. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"

int __wrap_number_percent(void) { return 1; }

static void command(CHAR_DATA *ch, const char *input)
{
        char argument[MAX_INPUT_LENGTH];
        ch->desc->outtop = 0;
        ch->desc->outbuf[0] = '\0';
        snprintf(argument, sizeof argument, "%s", input);
        interpret(ch, argument);
}

static OBJ_DATA *held(CHAR_DATA *ch, int type)
{
        OBJ_DATA *obj = create_object(get_obj_index(203), 1, "common",
                                      CREATED_NO_RANDOMISER);
        obj->item_type = type;
        for (int i = 1; i < 4; i++)
                obj->value[i] = -1;
        obj_to_char(obj, ch);
        obj->wear_loc = WEAR_HOLD;
        return obj;
}

int main(void)
{
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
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
        ch->pcdata->perm_int = 25;
        ch->pcdata->perm_wis = 25;
        ch->mana = 9999;
        ch->pcdata->learned[gsn_brew] = 100;
        ch->pcdata->learned[gsn_scribe] = 100;
        const int water = skill_lookup("create water");
        const int heal = skill_lookup("cure light");
        const int room_spell = skill_lookup("decay");
        assert(water >= 0 && heal >= 0 && skill_table[water].target == TAR_OBJ_INV);
        ch->pcdata->learned[water] = 100;
        ch->pcdata->learned[heal] = 100;
        assert(room_spell >= 0 && skill_table[room_spell].target == TAR_OBJ_ROOM);
        ch->pcdata->learned[room_spell] = 100;
        ch->next = char_list;
        char_list = ch;
        char_to_room(ch, get_room_index(3700));
        OBJ_DATA *vial = held(ch, ITEM_POTION);
        command(ch, "brew 'create water'");
        assert(!vial->deleted && vial->value[1] == -1 && ch->mana == 9999 && ch->wait == 0);
        assert(strstr(d->outbuf, "You can't brew a spell that targets an object."));
        puts("PASS BREW refuses Create Water without spending mana, lag, or the vial");
        command(ch, "brew decay");
        assert(!vial->deleted && vial->value[1] == -1 && ch->mana == 9999 && ch->wait == 0);
        assert(strstr(d->outbuf, "You can't brew a spell that targets an object."));
        puts("PASS BREW refuses room-target magic without spending resources");
        command(ch, "brew 'cure light'");
        assert(!vial->deleted && vial->value[1] == heal && ch->mana < 9999 && ch->wait > 0);
        puts("PASS BREW still imprints Cure Light");
        vial->wear_loc = WEAR_NONE;
        ch->wait = 0;
        OBJ_DATA *scroll = held(ch, ITEM_SCROLL);
        const int before_scribe = ch->mana;
        command(ch, "scribe decay");
        assert(!scroll->deleted && scroll->value[1] == -1);
        assert(ch->mana == before_scribe && ch->wait == 0);
        assert(strstr(d->outbuf, "You can't scribe a spell that targets an object in the room."));
        puts("PASS SCRIBE refuses room-target magic without spending resources");
        command(ch, "scribe 'create water'");
        assert(!scroll->deleted && scroll->value[1] == water);
        puts("PASS SCRIBE still permits Create Water");
}
