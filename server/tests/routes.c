/* Reuse the socket harness to exercise the actual healer to Miden'nir walk. */
#define main other_main
#include "map_sync.c"
#undef main
static int route[]={3054,3001,3005,3014,3025,3030,3504,3505};
static void journey(CHAR_DATA *ch, bool repeat)
{
  for(int s=0;s<7;s++) {
    assert(ch->in_room==room(route[s]));
    assert((exit_view(ch,ch->in_room,DIR_SOUTH)==WAY_KNOWN)==repeat);
    move_char(ch,DIR_SOUTH);
    ch->desc->outtop=0;gmcp_update();
    assert(ch->in_room==room(route[s+1]));
    assert(exploration_linked(ch,room(route[s]),DIR_SOUTH));
    assert(exit_view(ch,ch->in_room,DIR_NORTH)==WAY_KNOWN);
  }
  for(int s=7;s>0;s--) {
    move_char(ch,DIR_NORTH);
    assert(ch->in_room==room(route[s-1]));
    assert(exploration_linked(ch,room(route[s]),DIR_NORTH));
    assert(exit_view(ch,ch->in_room,DIR_SOUTH)==WAY_KNOWN);
  }
}
static void stream(const char *file)
{
    FILE *fp = fopen(file, "w");
    assert(fp);
    if (strstr(wire, "DDMap.Ready")) record(fp);
    /* Preparing a drawing can span pulses. The first frame must still be Begin. */
    clear();
    for (int i = 0; i < 16 && !used; ++i)
        map_pulse();
    assert(used <= MAP_FRAME_MAX && strstr(wire, "DDMap.Begin"));
    record(fp);
    for (int i=0; i<1024; i++) {
        pulse("DDMap.");
        record(fp);
        if (strstr(wire, "DDMap.End")) {
            char sid[33], id[33], msg[256];
            field("\"session\":\"",sid);
            field("\"id\":\"",id);
            snprintf(msg,sizeof msg,GMCP("DDMap.Ack {\"session\":\"%s\",\"id\":\"%s\"}"),sid,id);
            input(descriptor_list,msg);
            assert(!fclose(fp));
            return;
        }
    }
    assert(0);
}

static void preview(CHAR_DATA *ch, bool staff)
{
    char sid[33], msg[256];
    DESCRIPTOR_DATA *d = ch->desc;
    unsigned long long revision = exploration_revision(ch);
    field("\"session\":\"",sid);
    snprintf(msg,sizeof msg,GMCP("DDMap.ShowAll {\"session\":\"%s\"}"),sid);
    input(d,msg);
    if (!staff) {
        assert(!map_previewing(ch) && strstr(d->outbuf,"for immortals"));
        return;
    }
    pulse("DDMap.Reset");
    pulse("\"mode\":\"preview\"");
    assert(map_previewing(ch) && strstr(wire,"\"temporary\":true"));
    field("\"session\":\"",sid);
    input(d,msg); /* Old session tokens are ignored. */
    if (room_layout(ch->in_room)) stream("preview.txt");
    assert(!exploration_known(ch,room(3700)));
    snprintf(msg,sizeof msg,GMCP("DDMap.HideAll {\"session\":\"%s\"}"),sid);
    input(d,msg);
    assert(!map_previewing(ch));
    pulse("DDMap.Reset");
    pulse("\"mode\":\"player\"");
    assert(!map_previewing(ch) && exploration_revision(ch)==revision);
    assert(!exploration_known(ch,room(3700)));
    assert(exploration_linked(ch,room(3054),DIR_SOUTH));
}

/* Make the shuffled way out point south, directly opposite Filleg's lock. */
static void shuffled_door(CHAR_DATA *ch)
{
    ROOM_INDEX_DATA *maze = room(361);
    EXIT_DATA *front = room(360)->exit[DIR_NORTH];
    int back = 0;
    while (back < 4 && maze->exit[back]->to_room != room(360))
        back++;
    assert(back < 4 && maze->shuffle[DIR_SOUTH]);
    EXIT_DATA *way_out = maze->exit[back];
    maze->exit[back] = maze->exit[DIR_SOUTH];
    maze->exit[DIR_SOUTH] = way_out;

    char_from_room(ch);
    char_to_room(ch, maze);
    assert(IS_SET(way_out->exit_info, EX_CLOSED));
    do_open(ch, "south");
    assert(!IS_SET(way_out->exit_info, EX_CLOSED));
    assert(IS_SET(front->exit_info, EX_LOCKED));
    assert(IS_SET(front->exit_info, EX_CLOSED));
}

int main(int argc, char **argv)
{
    setbuf(stdout,NULL);
    boot_time=current_time=time(NULL);
    fpReserve=fopen(NULL_FILE,"r");
    boot_db();
    weather_info.sunlight=SUN_LIGHT;
    extern ROOM_INDEX_DATA *room_index_hash[MAX_KEY_HASH];
    unsigned total=0,missing=0,mapped=0;
    for (int i=0;i<MAX_KEY_HASH;i++)
        for (ROOM_INDEX_DATA *r=room_index_hash[i];r;r=r->next) {
            total++;
            assert(get_room_index(r->vnum)==r);
            if (!r->area || !r->area->layout_key[0] || r->vnum<=0) missing++;
            if(room_layout(r)) mapped++;
        }
    printf("CENSUS rooms=%u missing=%u drawn=%u\n",total,missing,mapped);
    assert(argc==3);
    bool repeat=!strcmp(argv[2],"reload"),staff=!strcmp(argv[1],"staff");
    CHAR_DATA *ch=new_player("Datura",staff?106:53,3054);
    DESCRIPTOR_DATA *d=descriptor_list=ch->desc;
    ch->move=ch->max_move=750;
    ch->hit=ch->max_hit=400;
    PC_DATA *pc=ch->pcdata;
    pc->perm_str=pc->perm_dex=pc->perm_wis=pc->perm_con=pc->perm_int=17;
    strcpy(pc->char_id,staff?"a1111111111111111111111111111111":"b2222222222222222222222222222222");
    pc->id_saved=TRUE;
    control(ch,"publish midgaard 2");
    control(ch,"publish school 2");
    enrol(ch);
    if(repeat || !strcmp(argv[2],"replacement")) {
        exploration_free(pc);
        pc->entered_world=FALSE;
        exploration_start(ch);
        assert(!pc->map_blocked && pc->history);
        exploration_arrive(ch,TRIP_LOGIN);
    }
    if (!strcmp(argv[2],"replacement")) {
        assert(room_generation(room(3504))==2 && !room_generation(room(3505)));
        assert(!exploration_known(ch,room(3504)) && !exploration_known(ch,room(3505)));
        assert(!exploration_linked(ch,room(3030),DIR_SOUTH));
        assert(exploration_linked(ch,room(3054),DIR_SOUTH));
        return 0;
    }
    pulse("DDMap.Ready");
    assert(strstr(wire,"\"mode\":\"player\"") && strstr(wire,"\"temporary\":false"));
    if (repeat && room_layout(ch->in_room)) stream("learned.txt");
    if (!repeat) {
        for (int j=0;j<15;j++) {
            d->outtop=0;
            d->outbuf[0]=0;
            gmcp_update();
            char *start=strstr(d->outbuf,"\xff\xfa\xc9Room.Info ");
            assert(start);
            const char *end=strstr(start,"\xff\xf0");
            assert(end);
            printf("FIRST %.*s\n",(int)(end-start)-3,start+3);
            if (j<14) move_char(ch,j<7?DIR_SOUTH:DIR_NORTH);
            if (j<7) assert(exploration_linked(ch,room(route[j+1]),DIR_NORTH));
        }
    }
    journey(ch,TRUE);
    journey(ch,TRUE);
    assert(ch->in_room==room(3054));
    for (int j=0;j<8;j++) {
        d->outtop=0;
        d->outbuf[0]=0;
        gmcp_update();
        char *start=strstr(d->outbuf,"\xff\xfa\xc9Room.Info ");
        assert(start);
        const char *end=strstr(start,"\xff\xf0");
        assert(end);
        printf("CAPTURE %.*s\n",(int)(end-start)-3,start+3);
        if(j<7) move_char(ch,DIR_SOUTH);
    }
    if (repeat && map_available(room(3505)->area)) {
        d->outtop=0;
        stream("far.txt");
    }
    for(int j=0;j<7;j++) move_char(ch,DIR_NORTH);
    assert(ch->in_room==room(3054));
    assert(exploration_save(ch));
    if (repeat) {
        input(d,GMCP("DDMap.Hello {}"));
        d->outtop=0;
        pulse("DDMap.Ready");
        preview(ch,staff);
    }
    if(staff) {
        unsigned long long revision=exploration_revision(ch);
        do_maptest(ch,"on");
        d->outtop=0;
        pulse("DDMap.Reset");
        pulse("\"mode\":\"test\"");
        char sid[33], msg[256];
        field("\"session\":\"",sid);
        snprintf(msg,sizeof msg,GMCP("DDMap.ShowAll {\"session\":\"%s\"}"),sid);
        input(d,msg);
        assert(!map_previewing(ch) && strstr(d->outbuf,"for immortals"));
        assert(!exploration_linked(ch,room(3054),DIR_SOUTH));
        move_char(ch,DIR_SOUTH);
        assert(exploration_linked(ch,room(3054),DIR_SOUTH));
        do_maptest(ch,"off");
        d->outtop=0;
        pulse("DDMap.Reset");
        pulse("\"mode\":\"player\"");
        assert(revision==exploration_revision(ch));
        assert(exploration_linked(ch,room(3504),DIR_SOUTH));
        exploration_move(ch,room(3700),TRIP_ADMIN,-1);
        assert(!exploration_known(ch,room(3700)));
        assert(exploration_revision(ch)==revision);
    }
    shuffled_door(ch);
    printf("PASS %s %s mode=player regular round trips, 7 south, 7 north, directed confirmations%s\n",argv[1],argv[2],staff?", MAPTEST on/off, admin jump excluded":"");
    return 0;
}
