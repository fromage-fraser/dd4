/* Socket and persistence tests run in a disposable world built by map_access.py. */
#define main five_area_tests
#include "map_sync.c"
#undef main

static AREA_DATA *find_area(const char *key)
{
        for (AREA_DATA *a = area_first; a; a = a->next)
                if (!strcmp(a->layout_key,key))
                        return a;
        abort();
}

static void stats(CHAR_DATA *ch, const char *needle)
{
        DESCRIPTOR_DATA *d = ch->desc;
        d->outtop = 0;
        map_stats(ch,NULL);
        puts(d->outbuf);
        assert(strstr(d->outbuf,needle));
        d->outtop = 0;
}

static void access_list(int count)
{
        next_frame("DDMap.Begin");
        char key[48];
        snprintf(key,sizeof key,"\"areas\":%d,",count);
        assert(strstr(wire,key) && strstr(wire,"\"kind\":\"access\""));
        field("\"id\":\"",receipt);
        do next_frame("DDMap."); while (!strstr(wire,"DDMap.End"));
        command_id("Ack",receipt);
        command_id("Ack",receipt);
}

static void connect_v2(CHAR_DATA *ch)
{
        descriptor_list = ch->desc;
        input(ch->desc,GMCP("Core.Supports.Add [\"DDMap.Access 1\",\"DDMap.Delta 1\"]"));
        assert(ch->desc->pProtocol->bGMCPSupport[GMCP_SUPPORT_DDMAP_ACCESS]);
        enrol(ch);
        ready(ch);
        assert(strstr(wire,"\"access\":1"));
}

static void capacity(CHAR_DATA *ch)
{
        AREA_DATA *save = area_first;
        AREA_DATA *list = calloc(MAP_MAX_AREAS+1,sizeof *list);
        assert(list);
        for (unsigned i = 0; i <= MAP_MAX_AREAS; ++i)
        {
                list[i].layout_slot = i;
                snprintf(list[i].layout_key,sizeof list[i].layout_key,"%064u",i);
                list[i].layout = save->layout ? save->layout : find_area("school")->layout;
                if (i)
                        list[i-1].next = &list[i];
        }
        area_first = list;
        for (int overflow = 0; overflow <= 1; ++overflow)
        {
                list[MAP_MAX_AREAS-1].next = overflow ? &list[MAP_MAX_AREAS] : NULL;
                MAP_SNAPSHOT *a = map_begin(NULL,NULL,NULL);
                MAP_DIRECTORY dir = {0};
                a->access = TRUE;
                memset(a->membership,1,sizeof a->membership);
                MAP_RESULT result = map_prepare(a,ch,sid,&dir,NULL,0);
                assert(result == (overflow ? FAILED : COMPLETE));
                if (!overflow)
                {
                        assert(a->count > 1 && a->areas == MAP_MAX_AREAS);
                        size_t largest = 0;
                        for (unsigned i = 1; i <= a->count; ++i)
                        {
                                char frame[MAP_FRAME_MAX+1];
                                assert(map_page(frame,a,sid,i));
                                if (strlen(frame)>largest) largest=strlen(frame);
                        }
                        printf("PASS capacity %u rows %u pages max %zu\n",a->areas,a->count,largest);
                }
                map_release(a);
        }
        area_first = save;
        free(list);
}

int main(int argc,char **argv)
{
        assert(argc==2);
        setbuf(stdout,NULL);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE,"r");
        boot_db();
        weather_info.sunlight=SUN_LIGHT;
        AREA_DATA *haon = find_area("haon"), *mid = find_area("midgaard");
        if (!strcmp(argv[1],"invalid"))
        {
                assert(!map_recording() && map_restricted(mid));
                return 0;
        }
        assert(map_recording());
        if (!strcmp(argv[1],"max"))
        {
                assert(map_requires_access());
                return 0;
        }
        if (!strcmp(argv[1],"mismatch"))
        {
                assert(haon->candidate && haon->candidate->revision==1 && !haon->layout);
                assert(map_restricted(haon) && !map_available(haon) && map_available(mid));
                return 0;
        }
        if (!strcmp(argv[1],"held"))
        {
                assert(map_restricted(haon) && !map_available(haon) && map_available(mid));
                return 0;
        }
        if (!strcmp(argv[1],"restored"))
        {
                assert(map_available(haon) && haon->layout->revision==2);
                return 0;
        }
        CHAR_DATA *ch = new_player("Nela",8,3001);
        exploration_prepare_id(ch->pcdata);
        ch->pcdata->id_saved = TRUE;
        DESCRIPTOR_DATA *d = descriptor_list = ch->desc;
        protocol_t *p = d->pProtocol;
        if (!strcmp(argv[1],"blocked") || !strcmp(argv[1],"forced"))
        {
                assert(getenv("TEST_GRANT") && strlen(getenv("TEST_GRANT"))==32);
                strcpy(ch->pcdata->char_id,getenv("TEST_GRANT"));
                input(d,GMCP("Core.Supports.Add [\"DDMap.Access 1\",\"DDMap.Delta 1\"]"));
                if (!strcmp(argv[1],"forced"))
                {
                        assert(!map_admitted(d) && map_recording());
                        return 0;
                }
                activate(ch);
                ready(ch);
                control(ch,"area midgaard off");
                assert(map_recording() && map_available(mid) && !map_authorized(d) && !p->maps);
                stats(ch,"policy errors 1");
                return 0;
        }
        if (!strcmp(argv[1],"all"))
        {
                unsigned n = 0;
                for (AREA_DATA *a = area_first; a; a = a->next)
                        if (map_available(a))
                        {
                                ++n;
                                int i = 0;
                                while (i<a->layout->count && !room_generation(room(a->layout->rooms[i].vnum)))
                                        ++i;
                                assert(i<a->layout->count);
                                exploration_note(ch,room(a->layout->rooms[i].vnum),EXPL_OBSERVED);
                        }
                printf("Active %u\n",n);
                assert(n==155);
                connect_v2(ch);
                updates=fopen("all.txt","w");
                access_list(155);
                fclose(updates);
                stats(ch,"access 1.");
                capacity(ch);
                return 0;
        }
        if (!strcmp(argv[1],"upgrade"))
        {
                assert(map_available(haon) && haon->layout->revision==1);
                control(ch,"publish haon 1");
                assert(haon->layout->revision==1);
                control(ch,"publish haon 2");
                assert(map_available(haon) && haon->layout->revision==2);
                return 0;
        }
        assert(haon->candidate && !haon->layout && !map_restricted(haon));
        assert(!map_requires_access() && map_available(mid) && !map_withdrawals());
        enrol(ch);
        ready(ch);
        assert(strstr(wire,"\"withdrawn\":0"));
        control(ch,"area haon on");
        control(ch,"publish haon 9");
        assert(!haon->layout);
        control(ch,"publish haon 1");
        assert(map_requires_access() && !map_authorized(d) && !p->maps && map_available(haon));
        input(d,GMCP("DDMap.Pilot \"on\""));
        assert(!*p->pilot_offer && !map_authorized(d));
        input(d,GMCP("Core.Supports.Add [\"DDMap.Access 2\"]"));
        assert(!p->bGMCPSupport[GMCP_SUPPORT_DDMAP_ACCESS]);
        connect_v2(ch);
        updates=fopen("access.txt","w");
        next_frame("DDMap.Begin");
        field("\"id\":\"",receipt);
        command_id("Repair",receipt);
        access_list(2);
        full_copy(mid);
        command_id("Ack",receipt);
        stats(ch,"Ack full 1 delta 0 list 0 access 1.");
        assert(strstr(d->outbuf,"repair 1 repeat 0 recovered 1"));
        /* A temporary preparation failure must never withdraw a drawing. */
        command_id("Repair",receipt);
        const AREA_LAYOUT *saved = mid->layout;
        mid->layout = NULL;
        next_frame("DDMap.Retry");
        assert(strstr(wire,"midgaard") && !strstr(wire,"Unavailable"));
        mid->layout = saved;
        char request[100];
        snprintf(request,sizeof request,GMCP("DDMap.Get {\"session\":\"%s\"}"),sid);
        input(d,request);
        full_copy(mid);
        command_id("Ack",receipt);
        stats(ch,"Failed 1");
        assert(!map_restricted(room(3504)->area));
        exploration_note(ch,room(3504),EXPL_OBSERVED);
        next_frame("DDMap.Begin");
        exploration_note(ch,room(haon->layout->rooms[0].vnum),EXPL_OBSERVED);
        next_frame("DDMap.Cancel");
        access_list(4);
        full_copy(haon);
        command_id("Ack",receipt);
        exploration_note(ch,room(3505),EXPL_OBSERVED);
        pulse(NULL);
        control(ch,"area haon off");
        assert(map_restricted(haon) && !p->maps);
        ready(ch);
        access_list(3);
        next_frame("DDMap.Begin");
        field("\"id\":\"",receipt);
        char old_id[33];
        strcpy(old_id,receipt);
        control(ch,"area haon on");
        assert(!map_restricted(haon));
        ready(ch);
        command_id("Ack",old_id);
        next_frame("DDMap.Begin");
        current_time += 46;
        next_frame("DDMap.Cancel");
        access_list(4);
        stats(ch,"timeout 1");
        control(ch,"area haon off");
        ready(ch);
        next_frame("DDMap.Begin");
        field("\"id\":\"",receipt);
        command_id("Repair",receipt);
        next_frame("DDMap.Begin");
        field("\"id\":\"",receipt);
        command_id("Repair",receipt);
        pulse(NULL);
        assert(!map_authorized(d));
        fclose(updates);
        puts("PASS staged publication, older clients, access reissue, timeout, withdrawal and bounded recovery");
        return 0;
}
