/* Run with map_sync.py. No live sockets or player files. */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "exploration.h"
#include "layout.h"
#include "map_snapshot.h"

extern AREA_DATA *area_first;
extern bool process_output(DESCRIPTOR_DATA *, bool);
extern ssize_t __real_write(int, const void *, size_t);

#define room(v) get_room_index(v)
#define GMCP(x) "\xff\xfa\xc9" x "\xff\xf0"
#define OPT GMCP("Core.Supports.Add [\"Room 1\",\"DDMap 1\"]")
#define TEST_FD 9000
static char wire[65536];
static int budget = sizeof wire, calls, used;

ssize_t __wrap_write(int fd, const void *bytes, size_t size)
{
        if (fd < TEST_FD)
                return __real_write(fd, bytes, size);
        ++calls;
        if (!budget)
        {
                errno = EAGAIN;
                return -1;
        }
        int n = UMIN(budget, (int)size);
        assert(used + n < sizeof wire);
        memcpy(wire + used, bytes, n);
        budget -= n;
        used += n;
        wire[used] = 0;
        return n;
}

static void clear(void)
{
        calls = used = 0;
        budget = sizeof wire;
        *wire = 0;
}

static DESCRIPTOR_DATA *client(void)
{
        DESCRIPTOR_DATA *d = calloc(1, sizeof *d);
        assert(d);
        d->descriptor = TEST_FD;
        d->connected = CON_PLAYING;
        d->map_writable = TRUE;
        d->outsize = 2000;
        d->outbuf = alloc_mem(d->outsize);
        d->pProtocol = ProtocolCreate();
        d->pProtocol->bGMCP = TRUE;
        return d;
}

static void input(DESCRIPTOR_DATA *d, char *frame)
{
        assert(ProtocolInput(d, frame, strlen(frame), d->inbuf));
}

static CHAR_DATA *new_player(char *name, int level, int vnum)
{
        DESCRIPTOR_DATA *d = client();
        assert(!load_char_obj(d, name));
        CHAR_DATA *ch = d->character;
        ch->level = level;
        ch->position = POS_STANDING;
        ch->class = CLASS_THIEF;
        ch->next = char_list;
        char_list = ch;
        exploration_start(ch);
        char_to_room(ch, room(vnum));
        exploration_arrive(ch, TRIP_LOGIN);
        input(d, OPT);
        d->outtop = 0;
        return ch;
}

static void transport(void)
{
        DESCRIPTOR_DATA *a = client(), *b = client();
        protocol_t *p = a->pProtocol;
        char frame[] = "\xff\xfd\xc9" OPT;
        for (int i = 0; i <= (int)strlen(frame); ++i)
        {
                p->bGMCP = FALSE;
                p->bGMCPSupport[GMCP_SUPPORT_DDMAP] = FALSE;
                assert(ProtocolInput(a, frame, i, a->inbuf));
                input(b, GMCP("Core.Supports.Set [\"Char 1\"]"));
                input(a, frame + i);
                assert(p->bGMCP && p->bGMCPSupport[GMCP_SUPPORT_DDMAP]);
                assert(b->pProtocol->bGMCPSupport[GMCP_SUPPORT_CHAR]);
                assert(!*a->inbuf && !*b->inbuf);
        }
        input(b, "a\xff");
        input(b, "\xff" "b");
        assert(!strcmp(b->inbuf, "a\xff" "b"));
        input(a, "\xff\xfa\xc9");
        char big[MAX_PROTOCOL_BUFFER + 5];
        memset(big, 'X', sizeof big);
        assert(ProtocolInput(a, big, sizeof big, a->inbuf));
        input(a, "\xff\xf0" GMCP("Core.Supports.Set [\"Room 1\"]") "look\n");
        assert(!strcmp(a->inbuf, "look\n") && !p->bGMCPSupport[GMCP_SUPPORT_DDMAP]);
        assert(!ProtocolInput(a, big, sizeof big, a->inbuf));
        *a->inbuf = 0;
        puts("PASS all Telnet splits, interleaved clients, escaped IAC, overflow recovery, bounded text");

        strcpy(big, "\xff\xfa\xc9" "Core.Supports.Set [\"DDMap 1\",\"Client.Media 1\"");
        for (int i = 2; i < 256; ++i)
                strcat(big, ",\"Another 1\"");
        strcat(big, "]\xff\xf0");
        input(a, big);
        assert(p->bGMCPSupport[GMCP_SUPPORT_DDMAP] && !p->bGMCPSupport[GMCP_SUPPORT_ROOM]);
        assert(p->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA]);
        input(a, GMCP("Core.Supports.Set [\"Room 1\", 3]"));
        input(a, GMCP("Core.Supports.Set [\"Room 1\" \"Char 1\"]"));
        assert(p->bGMCPSupport[GMCP_SUPPORT_DDMAP] && !p->bGMCPSupport[GMCP_SUPPORT_ROOM]);
        input(a, GMCP("Core.Supports.Remove [\"Client.Media\"]"));
        assert(!p->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA]);
        input(a, GMCP("Core.Supports.Add [\"DDMap 2\"]"));
        assert(!p->bGMCPSupport[GMCP_SUPPORT_DDMAP]);
        input(a, OPT);
        input(a, "\xff\xfe\xc9");
        assert(!p->bGMCP && !p->bGMCPSupport[GMCP_SUPPORT_DDMAP]);
        p->bGMCP = p->bMSP = TRUE;
        a->outtop = 0;
        input(a, GMCP("External.Discord.Hello"));
        assert(strstr(a->outbuf, "External.Discord.Info"));
        puts("PASS 256 subscriptions, atomic replacement, removal, unsupported version, DONT and Discord");

        a->outtop = b->outtop = 0;
        a->snoop_by = b;
        a->fcommand = TRUE;
        GMCPEmit(a, "Room.Test", "{\"value\":\"!!SOUND(test)\"}");
        write_to_buffer(a, "ordinary", 0);
        clear();
        budget = 7;
        assert(process_output(a, FALSE) && a->pending_output && used == 7 && calls == 2);
        write_to_buffer(a, "next", 0);
        assert(process_output(a, FALSE) && calls == 3 && used == 7);
        budget = 500;
        assert(process_output(a, FALSE) && !a->pending_output);
        assert(!strcmp(wire, GMCP("Room.Test {\"value\":\"!!SOUND(test)\"}") "ordinarynext"));
        assert(!strstr(b->outbuf, "Room.Test") && strstr(b->outbuf, "ordinary"));
        clear();
        budget = 0;
        assert(!write_map_frame(a, OPT, strlen(OPT)) && calls == 1 && !a->pending_output);
        budget = 3;
        assert(write_map_frame(a, OPT, strlen(OPT)) && a->pending_output);
        write_to_buffer(a, "after", 0);
        assert(!write_map_frame(a, OPT, strlen(OPT)));
        budget = 500;
        assert(process_output(a, FALSE) && !strcmp(wire, OPT "after"));
        assert(!strstr(b->outbuf, "DDMap"));
        puts("PASS blocked writers yield, resume exact tails, preserve MSP bytes, isolate snoop");
}

static void pulse(const char *expected)
{
        clear();
        map_pulse();
        assert(!expected ? !used : strstr(wire, expected) != NULL);
        assert(used <= MAP_FRAME_MAX);
}

static void field(const char *key, char id[33])
{
        const char *start = strstr(wire, key);
        assert(start);
        memcpy(id, start + strlen(key), 32);
        id[32] = 0;
}

static void record(FILE *fp)
{
        assert(!memcmp(wire, iac_sb_gmcp, 3) && !strcmp(wire + used - 2, iac_se));
        fprintf(fp, "%.*s\n", used - 5, wire + 3);
}

static void session_tests(bool layouts)
{
        CHAR_DATA *ch = new_player("Berin", 1, 3700);
        DESCRIPTOR_DATA *d = descriptor_list = ch->desc;
        d->connected = CON_GET_NAME;
        pulse(NULL);
        d->connected = CON_PLAYING;
        ch->pcdata->map_blocked = TRUE;
        pulse(NULL);
        ch->pcdata->map_blocked = FALSE;
        pulse("DDMap.Ready");
        assert(strstr(wire, "\"temporary\":true"));
        char sid[33], id[33], msg[300];
        field("\"session\":\"", sid);
        if (!layouts)
        {
                pulse(NULL);
                snprintf(msg, sizeof msg, GMCP("DDMap.Get {\"session\":\"%s\"}"), sid);
                input(d, msg);
                pulse("DDMap.Unavailable");
                snprintf(msg, sizeof msg, GMCP("DDMap.List {\"session\":\"%s\"}"), sid);
                input(d, msg);
                pulse("\"areas\":0");
                pulse("DDMap.End");
                puts("PASS empty list, missing layouts and private login state");
                return;
        }
        FILE *capture = fopen("socket.txt", "w");
        assert(capture);
        record(capture);
        pulse("DDMap.Begin");
        field("\"id\":\"", id);
        record(capture);
        assert(strstr(wire, "\"rooms\":37") && strstr(wire, "\"links\":76"));
        d->map_writable = FALSE;
        pulse(NULL);
        d->map_writable = TRUE;
        snprintf(msg, sizeof msg, GMCP("DDMap.Ack {\"session\":\"%s\",\"id\":\"%s\"}"), sid, id);
        input(d, msg);
        pulse("\"page\":1");
        record(capture);
        assert(exploration_note(ch, room(3701), EXPL_OBSERVED));
        pulse("\"page\":2");
        record(capture);
        pulse("DDMap.End");
        record(capture);
        assert(!fclose(capture));
        assert(strstr(wire, id) && strstr(wire, "\"revision\":\"1\""));
        pulse(NULL);
        input(d, msg);
        pulse("DDMap.Begin");
        assert(!strstr(wire, id) && strstr(wire, "\"revision\":\"2\""));
        field("\"id\":\"", id);
        snprintf(msg, sizeof msg, GMCP("DDMap.Cancel {\"session\":\"%s\",\"id\":\"%s\"}"), sid, id);
        input(d, msg);
        pulse(NULL);
        snprintf(msg, sizeof msg, GMCP("DDMap.List {\"session\":\"%s\",\"session\":\"%s\"}"), sid, sid);
        input(d, msg);
        input(d, GMCP("DDMap.List {\"session\":true}"));
        input(d, GMCP("DDMap.Get {\"session\":\"0123456789abcdef0123456789abcdef\"}"));
        pulse(NULL);
        SET_BIT(ch->affected_by, AFF_BLIND);
        pulse("DDMap.Reset");
        pulse(NULL);
        REMOVE_BIT(ch->affected_by, AFF_BLIND);
        pulse("DDMap.Ready");
        assert(!strstr(wire, sid));
        input(d, GMCP("DDMap.Hello {}"));
        pulse("DDMap.Ready");
        pulse("DDMap.Begin");
        current_time += 46;
        d->map_writable = FALSE;
        pulse(NULL);
        d->map_writable = TRUE;
        pulse("DDMap.Cancel");
        pulse(NULL);
        input(d, GMCP("Core.Supports.Remove [\"DDMap 1\"]"));
        pulse(NULL);
        assert(!d->pProtocol->maps && exploration_revision(ch) == 2);
        puts("PASS session isolation, early Ack, bounded pace, consistent mid-copy discovery, Cancel, timeout, sight");

        CHAR_DATA *imm = new_player("Elvi", 106, 3700);
        d = descriptor_list = imm->desc;
        pulse(NULL);
        do_maptest(imm, "on");
        d->outtop = 0;
        pulse("\"mode\":\"test\"");
        field("\"session\":\"", sid);
        pulse("DDMap.Begin");
        do_maptest(imm, "reset");
        d->outtop = 0;
        pulse("DDMap.Reset");
        pulse("DDMap.Ready");
        assert(!strstr(wire, sid));
        imm->pcdata->switched = TRUE;
        pulse("DDMap.Reset");
        pulse(NULL);
        imm->pcdata->switched = FALSE;
        pulse("DDMap.Ready");
        do_maptest(imm, "off");
        d->outtop = 0;
        pulse("DDMap.Reset");
        pulse(NULL);
        assert(!imm->pcdata->history);
        puts("PASS staff opt-in, MAPTEST reset, switching and off");

        descriptor_list = NULL;
        for (int i = 0; i < 12; ++i)
        {
                char name[] = "Yana";
                name[3] += i;
                d = new_player(name, 1, 3700)->desc;
                d->descriptor += i;
                d->next = descriptor_list;
                descriptor_list = d;
        }
        clear();
        map_pulse();
        assert(calls == 8);
        clear();
        map_pulse();
        assert(calls == 8);
        for (d = descriptor_list; d; d = d->next)
                assert(d->pProtocol->maps);
        descriptor_list = NULL;
        puts("PASS twelve simultaneous clients share eight slots in rotation");
}

static const char session[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

static void privacy(void)
{
        CHAR_DATA *a = new_player("Tia", 1, 3001);
        CHAR_DATA *b = new_player("Tilo", 1, 3700);
        MAP_DIRECTORY directory = {0};
        AREA_DATA *mid = room(3001)->area;
        assert(!map_snapshot(b, mid, session, &directory));
        assert(exploration_note(a, room(3002), EXPL_VISITED));
        assert(exploration_note(a, room(3054), EXPL_IMPORTED));
        MAP_SNAPSHOT *s = map_snapshot(a, mid, session, &directory);
        assert(s && s->rooms == 1 && !s->links);
        char *old = room(3002)->name;
        room(3002)->name = "Unseen landmark";
        MAP_SNAPSHOT *other = map_snapshot(a, mid, session, &directory);
        assert(other && other->count == 1 && !strcmp(s->pages[0], other->pages[0]));
        room(3002)->name = old;
        map_release(s);
        map_release(other);

        assert(exploration_note(a, room(3005), EXPL_OBSERVED));
        assert(room(3001)->exit[DIR_SOUTH]->to_room == room(3005));
        assert(!exploration_mapped_way(a, room(3001), DIR_SOUTH));
        assert(exploration_connect(a, room(3001), DIR_SOUTH));
        EXIT_DATA *ex = room(3001)->exit[DIR_SOUTH];
        int flags = ex->exit_info;
        SET_BIT(ex->exit_info, EX_SECRET | EX_CLOSED);
        assert(exploration_mapped_way(a, room(3001), DIR_SOUTH));
        assert(!exploration_mapped_way(a, room(3005), DIR_NORTH));
        room(3001)->shuffle[DIR_SOUTH] = 2;
        assert(!exploration_mapped_way(a, room(3001), DIR_SOUTH));
        room(3001)->shuffle[DIR_SOUTH] = 0;
        ex->exit_info = flags;
        assert(exploration_note(a, room(3725), EXPL_OBSERVED));
        assert(!exploration_mapped_way(a, room(3725), DIR_DOWN));
        assert(exploration_connect(a, room(3725), DIR_DOWN));
        assert(exploration_mapped_way(a, room(3725), DIR_DOWN));
        assert(!exploration_mapped_way(a, room(3001), DIR_UP));
        assert(!exploration_mapped_way(b, room(3725), DIR_DOWN));
        s = map_snapshot(a, room(3725)->area, session, &directory);
        assert(s && s->links == 77);
        map_release(s);
        puts("PASS withheld endpoints, unseen edits, unapproved imports, learned secret, shuffle and school boundary");
}

static void emit(FILE *fp, MAP_SNAPSHOT *s)
{
        char buf[MAP_FRAME_MAX + 1];
        assert(s);
        fprintf(fp, "DDMap.Begin {%s}\n", s->header);
        for (unsigned i = 1; i <= s->count; ++i)
        {
                assert(map_page(buf, s, session, i));
                assert(strlen(buf) <= MAP_FRAME_MAX);
                buf[strlen(buf) - 2] = 0;
                fprintf(fp, "%s\n", buf + 3);
        }
        fprintf(fp, "DDMap.End {%s,\"checksum\":%u}\n", s->header, s->checksum);
        map_release(s);
}

static void archive(void)
{
        CHAR_DATA *ch = new_player("Flora", 1, 3700);
        MAP_DIRECTORY directory = {0};
        for (AREA_DATA *a = area_first; a; a = a->next)
                if (a->layout)
                        for (int i = 0; i < a->layout->count; ++i)
                                exploration_note(ch, room(a->layout->rooms[i].vnum), EXPL_OBSERVED);
        for (AREA_DATA *a = area_first; a; a = a->next)
                if (a->layout)
                        for (int i = 0; i < a->layout->count; ++i)
                                for (int j = 0; j < MAX_DIR; ++j)
                                        exploration_connect(ch, room(a->layout->rooms[i].vnum), j);

        uint64_t before = exploration_revision(ch);
        FILE *fp = fopen("frames.txt", "w");
        assert(fp);
        emit(fp, map_snapshot(ch, NULL, session, &directory));
        for (unsigned i = 0; i < directory.count; ++i)
                emit(fp, map_snapshot(ch, directory.items[i].area, session, &directory));
        assert(exploration_revision(ch) == before && !fclose(fp));
        free(directory.items);

        MAP_ROOM *r = (MAP_ROOM *)room_layout(room(3700));
        char *original = room(3700)->name;
        room(3700)->name = "\"!!SOUND(\\)\t\n\xc3\xa9\xf0\x9f\x90\x89";
        MAP_LINE *line = calloc(1, sizeof *line + LAYOUT_MAX_BENDS * sizeof(MAP_BEND));
        assert(line);
        line->to = 3701;
        line->count = LAYOUT_MAX_BENDS;
        for (int i = 0; i < line->count; ++i)
                line->bends[i] = (MAP_BEND){-90000, i};
        MAP_LINE *saved = r->lines[DIR_DOWN];
        r->lines[DIR_DOWN] = line;
        fp = fopen("stress.txt", "w");
        assert(fp);
        emit(fp, map_snapshot(ch, room(3700)->area, session, NULL));
        assert(!fclose(fp));
        char huge[4000];
        memset(huge, 'X', sizeof huge - 1);
        huge[sizeof huge - 1] = 0;
        room(3700)->name = huge;
        assert(!map_snapshot(ch, room(3700)->area, session, NULL));
        room(3700)->name = original;
        r->lines[DIR_DOWN] = saved;
        free(line);
        puts("PASS all known areas, no grants, Unicode, 64 bends and oversize refusal");
}

int main(int argc, char **argv)
{
        assert(argc == 2);
        setbuf(stdout, NULL);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        weather_info.sunlight = SUN_LIGHT;
        bool layouts = strcmp(argv[1], "none") != 0;
        transport();
        session_tests(layouts);
        if (layouts)
        {
                privacy();
                archive();
        }
        return 0;
}
