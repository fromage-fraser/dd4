/* Use the real snapshot writer and a disposable, fully enrolled client. */
#define main sync_test_entry
#include "map_sync.c"
#undef main

int main(int argc, char **argv)
{
        assert(argc == 2);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        weather_info.sunlight = SUN_LIGHT;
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
