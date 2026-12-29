/* Run via recall_sounds.py. No player or world changes leave the test. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "exploration.h"
#include "sound.h"

/* Choose the next combat recall roll without changing the game build. */
static int combat_roll = -1;
extern int __real_number_bits(int width);
int __wrap_number_bits(int width)
{
        if (width == 1 && combat_roll >= 0)
        {
                int roll = combat_roll;
                combat_roll = -1;
                return roll;
        }
        return __real_number_bits(width);
}

static CHAR_DATA *player(char *name, int vnum)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->outsize = 2000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->connected = CON_PLAYING;
        assert(!load_char_obj(d, name));
        CHAR_DATA *ch = d->character;
        ch->level = 20;
        ch->position = POS_STANDING;
        ch->move = ch->max_move = 500;
        ch->hit = ch->max_hit = 200;
        ch->next = char_list;
        char_list = ch;
        exploration_start(ch);
        char_to_room(ch, get_room_index(vnum));
        d->pProtocol->bGMCP = TRUE;
        d->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] = TRUE;
        ch->pcdata->snd_enabled = TRUE;
        ch->pcdata->snd_master = ch->pcdata->snd_sfx = 100;
        return ch;
}

/* Check exactly one correctly scaled play, or none, then clear the capture. */
static void expect(CHAR_DATA *ch, const char *file, int volume)
{
        DESCRIPTOR_DATA *d = ch->desc;
        const char *hit = strstr(d->outbuf, "sfx/misc/recall");
        if (file)
        {
                char payload[256];
                snprintf(payload, sizeof payload,
                         "Client.Media.Play { \"name\":\"sfx/misc/%s.mp3\", "
                         "\"type\":\"sound\",\"tag\":\"sfx\",\"volume\":%d,\"loops\":1", file, volume);
                assert(hit && strstr(d->outbuf, payload));
                assert(!strstr(hit + 1, "sfx/misc/recall"));
        }
        else
                assert(!hit);
        d->outtop = 0;
        d->outbuf[0] = '\0';
}

static void queued_mutes(CHAR_DATA *ch)
{
        DESCRIPTOR_DATA *d = ch->desc;
        int i;

        ch->pcdata->snd_foley = ch->pcdata->snd_sfx = 100;
        sfx_queue_clear(d);
        d->sfx_head = d->sfx_tail = MAX_SFX_QUEUE - 1;
        d->sfx_cooldown = 2;
        sfx_enqueue(d, "first.mp3", 50, "combat", 1);
        sound_foley_sfx(ch, "sfx.foley.step.generic");
        sfx_enqueue(d, "last.mp3", 50, "door", 0);
        assert(d->sfx_tail == 2);

        do_sconfig(ch, "foley 0");
        assert(d->sfx_tail == 1 && d->sfx_cooldown == 2);
        i = d->sfx_head;
        assert(!strcmp(d->sfx_q[i].file, "first.mp3"));
        assert(!strcmp(d->sfx_q[(i + 1) % MAX_SFX_QUEUE].file, "last.mp3"));
        do_sconfig(ch, "+foley");
        sound_foley_sfx(ch, "sfx.foley.step.generic");
        assert(d->sfx_tail == 2);
        do_sconfig(ch, "-sfx");
        assert(d->sfx_tail == 0 && d->sfx_cooldown == 2);
        assert(!strcmp(d->sfx_q[d->sfx_head].tag, "foley"));
        do_sconfig(ch, "+sfx");
        assert(d->sfx_tail == 0);
        puts("PASS muting a mixer bucket drops only its queued events");
}

int main(void)
{
        setbuf(stdout, NULL);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        ROOM_INDEX_DATA *from = get_room_index(3700);
        ROOM_INDEX_DATA *to = get_room_index(3701);
        CHAR_DATA *ch = player("Beryl", 3700);
        CHAR_DATA *witness = player("Talora", 3700);
        CHAR_DATA *other = player("Mira", 3701);
        PC_DATA *pc = ch->pcdata;
        pc->recall_points[1] = to->vnum;
        do_recall(ch, "list");
        do_recall(ch, "set 1");
        do_recall(ch, "set bad");
        do_recall(ch, "bad");
        assert(pc->current_recall == 1 && ch->in_room == from);
        expect(ch, NULL, 0);

        SET_BIT(from->room_flags, ROOM_NO_RECALL);
        do_recall(ch, "");
        assert(ch->in_room == from && ch->move == 500);
        expect(ch, "recall_fail_generic", 70);
        pc->snd_sfx = 0;
        do_recall(ch, "");
        pc->snd_sfx = 100;
        pc->snd_master = 0;
        do_recall(ch, "");
        pc->snd_master = 100;
        pc->snd_enabled = FALSE;
        do_recall(ch, "");
        pc->snd_enabled = TRUE;
        ch->desc->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] = FALSE;
        do_recall(ch, "");
        ch->desc->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] = TRUE;
        ch->desc->pProtocol->MediaSuppress = TRUE;
        do_recall(ch, "");
        ch->desc->pProtocol->MediaSuppress = FALSE;
        expect(ch, NULL, 0);
        REMOVE_BIT(from->room_flags, ROOM_NO_RECALL);
        OBJ_DATA *sword = create_object(get_obj_index(OBJ_VNUM_SCHOOL_SWORD),
                                        10, "common", CREATED_NO_RANDOMISER);
        SET_BIT(sword->extra_flags, ITEM_CURSED);
        obj_to_char(sword, ch);
        do_recall(ch, "");
        assert(ch->in_room == from && ch->move == 500);
        expect(ch, "recall_fail_generic", 70);
        extract_obj(sword);
        SET_BIT(ch->affected_by, AFF_NON_CORPOREAL);
        do_recall(ch, "list");
        expect(ch, NULL, 0);
        do_recall(ch, "");
        expect(ch, "recall_fail_generic", 70);
        REMOVE_BIT(ch->affected_by, AFF_NON_CORPOREAL);
        pc->snd_sfx = 50;
        pc->snd_master = 80;
        pc->snd_notify = pc->snd_ui = pc->snd_foley = 0;
        SET_BIT(ch->affected_by, AFF_CURSE);
        do_recall(ch, "");
        expect(ch, "recall_fail_generic", 28);
        REMOVE_BIT(ch->affected_by, AFF_CURSE);
        char shortcut[] = "/";
        interpret(ch, shortcut);
        assert(ch->in_room == to && ch->move == 250);
        expect(ch, "recall_generic", 28);
        do_recall(ch, "");
        expect(ch, NULL, 0);
        expect(witness, NULL, 0);
        expect(other, NULL, 0);
        puts("PASS recall, blocked room, curse, volume, mute, bystanders and silent non-travel commands");

        pc->snd_sfx = pc->snd_master = 100;
        pc->recall_points[1] = from->vnum;
        REMOVE_BIT(to->room_flags, ROOM_NO_RECALL);
        spell_word_of_recall(0, 20, other, ch);
        assert(ch->in_room == from);
        expect(ch, "recall_generic", 70);
        expect(other, NULL, 0);
        ch->clan = 1;
        SET_BIT(ch->affected_by, AFF_NO_RECALL);
        do_home(ch, "");
        expect(ch, "recall_fail_generic", 70);
        REMOVE_BIT(ch->affected_by, AFF_NO_RECALL);
        do_home(ch, "");
        assert(ch->in_room == get_room_index(clan_table[1].hall));
        expect(ch, "recall_generic", 70);
        do_home(ch, "");
        expect(ch, NULL, 0);
        puts("PASS Word of Recall recipient and clan Home outcomes");

        char_from_room(ch);
        char_to_room(ch, from);
        pc->recall_points[1] = to->vnum;
        CHAR_DATA *mob = create_mobile(get_mob_index(141));
        char_to_room(mob, from);
        set_fighting(ch, mob);
        combat_roll = 1;
        do_recall(ch, "");
        assert(combat_roll == -1 && ch->in_room == from && ch->fighting == mob);
        expect(ch, "recall_fail_generic", 70);
        combat_roll = 0;
        do_recall(ch, "");
        assert(combat_roll == -1 && ch->in_room == to && !ch->fighting);
        expect(ch, "recall_generic", 70);
        expect(witness, NULL, 0);
        expect(other, NULL, 0);
        puts("PASS failed and successful combat recall");
        queued_mutes(ch);
        return 0;
}
