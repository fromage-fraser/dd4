/* Run via mob_death_sounds.py with disposable world and player data. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sound.h"

static CHAR_DATA *listener(char *name, int room)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->outsize = 2000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->connected = CON_PLAYING;
        assert(!load_char_obj(d, name));
        CHAR_DATA *ch = d->character;
        ch->level = 50;
        ch->position = POS_STANDING;
        ch->next = char_list;
        char_list = ch;
        char_to_room(ch, get_room_index(room));
        d->pProtocol->bGMCP = TRUE;
        d->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] = TRUE;
        ch->pcdata->snd_enabled = TRUE;
        ch->pcdata->snd_master = ch->pcdata->snd_sfx = 100;
        d->next = descriptor_list;
        descriptor_list = d;
        return ch;
}

static void reset_listeners(void)
{
        for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next)
        {
                sfx_queue_clear(d);
                d->outtop = 0;
                d->outbuf[0] = '\0';
        }
}

static void expect_play(CHAR_DATA *ch, const char *stem, int volume)
{
        DESCRIPTOR_DATA *d = ch->desc;
        char file[128];
        snprintf(file, sizeof file, "sfx/combat/mobdeath/%s.mp3", stem);
        assert(d->sfx_head == 1 && d->sfx_tail == 1);
        assert(!strcmp(d->sfx_q[0].file, file));
        assert(d->sfx_q[0].volume == volume);
        assert(!strcmp(d->sfx_q[0].tag, "sfx"));
        assert(strstr(d->outbuf, "Client.Media.Play"));
        assert(strstr(d->outbuf, file));
}

int main(void)
{
        static const struct { int vnum; const char *stem; } cases[] = {
                {18400, "stone_shatter"}, {1303, "shatter"}, {1602, "crumble"},
                {4510, "dissipate"}, {4508, "extinguish"}, {140, "disintegrate"},
                {1606, "wither"}, {1311, "collapse"}, {28028, "fade"},
                {19041, "scatter"}, {9212, "splash"}, {11201, "subside"},

                /* Trees, rooted plants and the drifting colony of siph. */
                {11319, "wither"}, {2301, "wither"}, {8318, "wither"},
                {8304, "wither"}, {8825, "wither"}, {8821, "wither"},
                {21589, "wither"}, {2447, "wither"}, {7506, "scatter"},
                {21601, "collapse"}, /* Already dead wood. */

                /* Liquid bodies, including the jelly-like photophore. */
                {1614, "splash"}, {8824, "splash"}, {8823, "splash"},
                {16814, "splash"}, {21576, "splash"}, {3817, "splash"},
                {25425, "splash"}, {7500, "splash"}, {27313, "splash"},

                /* Constructs, stone bodies and manifestations. */
                {25000, "collapse"}, {17025, "collapse"}, {17707, "disintegrate"},
                {10401, "crumble"}, {16108, "crumble"}, {17006, "fade"},
                {2456, "fade"}, {56058, "fade"}, {27108, "fade"},

                /* Mimic, flesh golem and ordinary ship share broad body types. */
                {5203, "1"}, {1344, "1"}, {17002, "2"},
                {141, "1"}, {3603, "2"}
        };
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        CHAR_DATA *here = listener("Beryl", 3700);
        CHAR_DATA *near = listener("Talora", 3701);
        near->pcdata->snd_sfx = 50;
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        {
                CHAR_DATA *mob = create_mobile(get_mob_index(cases[i].vnum));
                char_to_room(mob, here->in_room);
                reset_listeners();
                death_cry(mob);
                sound_sfx_update();
                expect_play(here, cases[i].stem, 70);
                expect_play(near, cases[i].stem, 35);
                extract_char(mob, TRUE);
                printf("PASS %d %s in both rooms\n", cases[i].vnum, cases[i].stem);
        }

        CHAR_DATA *baaz = create_mobile(get_mob_index(10004));
        char_to_room(baaz, here->in_room);
        reset_listeners();
        death_cry(baaz);
        assert(!here->desc->sfx_tail && !near->desc->sfx_tail);
        raw_kill(here, baaz, TRUE);
        sound_sfx_update();
        expect_play(here, "2", 70);
        assert(!near->desc->sfx_tail && !strstr(near->desc->outbuf, "mobdeath/"));
        puts("PASS stone_death only at the site of death");

        reset_listeners();
        death_cry(here);
        assert(!here->desc->sfx_tail && !near->desc->sfx_tail);
        CHAR_DATA *mob = create_mobile(get_mob_index(1606));
        char_to_room(mob, here->in_room);
        here->pcdata->snd_enabled = FALSE;
        near->pcdata->snd_master = 0;
        death_cry(mob);
        assert(!here->desc->sfx_tail && !near->desc->sfx_tail);
        here->pcdata->snd_enabled = TRUE;
        here->pcdata->snd_sfx = 0;
        near->pcdata->snd_master = 100;
        near->desc->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] = FALSE;
        death_cry(mob);
        assert(!here->desc->sfx_tail && !near->desc->sfx_tail);
        puts("PASS player deaths, mute, volume and Client.Media preferences");
        return 0;
}
