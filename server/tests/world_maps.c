/* Use the real snapshot writer and a disposable, fully enrolled client. */
#define main sync_test_entry
#include "map_sync.c"
#undef main

extern void gmcp_update(void);

static void starter(void)
{
        CHAR_DATA *ch = new_player("Nela", 1, 3700);
        DESCRIPTOR_DATA *d = ch->desc;
        descriptor_list = d;
        input(d, GMCP("Core.Supports.Add [\"DDMap.Auto 1\",\"Room 1\"]"));
        input(d, GMCP("DDMap.Auto \"watch:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\""));
        d->outtop = 0;
        d->pProtocol->bGMCPUpdatePackage[GMCP_ROOM] = false;
        map_pulse();
        assert(d->outtop && strstr(d->outbuf, "DDMap.Auto {\"state\":\"saving\""));
        assert(strstr(d->outbuf, "\"school\":\"") && strstr(d->outbuf, room(3700)->area->layout->fingerprint));
        assert(!strstr(d->outbuf, "\"character\"") && !strstr(d->outbuf, "\"world\""));
        assert(!ch->pcdata->id_saved && !map_admitted(d) && !map_authorized(d));
        assert(d->pProtocol->bGMCPUpdatePackage[GMCP_ROOM]);
        assert(!save_char_obj(ch));
        gmcp_update();
        SendUpdatedGMCP(d);
        const char *info = strstr(d->outbuf, "Room.Info ");
        assert(info && strstr(info, "\"vnum\": \"3700\"") && strstr(info, "\"visibility\": \"visible\""));
        assert(!strstr(info, "\"map\":"));
        d->outtop = 0;
        map_pulse();
        assert(!d->outtop);

        for (int i = 0; i < 4; i++)
        {
                if (i == 0) SET_BIT(ch->affected_by, AFF_BLIND);
                if (i == 1) room(3700)->area->layout_held = TRUE;
                if (i == 2) exploration_move(ch, room(3001), TRIP_ADMIN, -1);
                if (i == 3) ch->level = 2;
                map_pulse();
                assert(d->outtop && strstr(d->outbuf, "\"saving\"") && !strstr(d->outbuf, "\"school\""));
                d->outtop = 0;
                if (i == 3) break;
                REMOVE_BIT(ch->affected_by, AFF_BLIND);
                room(3700)->area->layout_held = FALSE;
                if (i == 2) exploration_move(ch, room(3700), TRIP_ADMIN, -1);
                map_pulse();
                assert(d->outtop && strstr(d->outbuf, "\"school\":\""));
                d->outtop = 0;
        }
        assert(save_char_obj(ch) && ch->pcdata->id_saved);
        d->outtop = 0;
        map_pulse();
        assert(d->outtop && strstr(d->outbuf, "\"offer\"") && strstr(d->outbuf, "\"character\""));
        assert(!strstr(d->outbuf, "\"school\""));
        puts("PASS school before first save, visibility, withdrawal, departure and permanent offer");
}

int main(int argc, char **argv)
{
        assert(argc == 2);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        weather_info.sunlight = SUN_LIGHT;
        if (!strcmp(argv[1], "starter"))
        {
                starter();
                return 0;
        }
        CHAR_DATA *ch = new_player("Datura", 106, 3001);
        SET_BIT(ch->act, PLR_HOLYLIGHT);
        exploration_prepare_id(ch->pcdata);
        ch->pcdata->id_saved = TRUE;
        input(ch->desc, GMCP("Core.Supports.Add [\"DDMap.Access 1\",\"DDMap.Delta 1\"]"));
        enrol(ch);
        assert(map_recording() && map_requires_access());

        FILE *fp = fopen("expected.txt", "r");
        assert(fp);
        int id, count = 0;
        bool missing = !strcmp(argv[1], "missing");
        bool held = missing || !strcmp(argv[1], "withdrawn");
        while (fscanf(fp, "%d", &id) == 1)
        {
                ROOM_INDEX_DATA *r = room(id);
                assert(r && !!r->area->layout == !missing);
                assert(!!map_restricted(r->area) == held);
                assert(!room_generation(r));
                exploration_move(ch, r, TRIP_ADMIN, -1);
                exploration_arrive(ch, TRIP_LOGIN);
                assert(!exploration_known(ch, r));
                count++;
        }
        assert(feof(fp) && !fclose(fp));
        assert(exploration_known(ch, room(3001)));
        archive_player(ch);
        printf("PASS %s, %d exclusions\n", argv[1], count);
        return 0;
}
