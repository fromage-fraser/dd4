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

static void control(CHAR_DATA *ch, char *cmd)
{
        int level = ch->level;
        ch->level = MAX_LEVEL;
        do_mapcontrol(ch, cmd);
        ch->level = level;
        ch->desc->outtop = 0;
}

static void activate(CHAR_DATA *ch)
{
        DESCRIPTOR_DATA *d = ch->desc;
        input(d, GMCP("Core.Supports.Add [\"DDMap.Pilot 1\",\"DDMap 1\"]"));
        input(d, GMCP("DDMap.Pilot \"on\""));
        assert(*d->pProtocol->pilot_offer && !map_authorized(d));
        char cmd[128];
        snprintf(cmd, sizeof cmd, GMCP("DDMap.Pilot \"%s\""), d->pProtocol->pilot_offer);
        input(d, cmd);
        assert(map_authorized(d));
        d->outtop = 0;
}

static void enrol(CHAR_DATA *ch)
{
        DESCRIPTOR_DATA *old = descriptor_list;
        descriptor_list = ch->desc;
        char cmd[100];
        snprintf(cmd, sizeof cmd, "revoke %s", ch->name);
        control(ch, cmd);
        snprintf(cmd, sizeof cmd, "allow %s", ch->name);
        control(ch, cmd);
        if (!map_admitted(ch->desc))
                control(ch, "delivery pilot");
        assert(map_admitted(ch->desc));
        activate(ch);
        descriptor_list = old;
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
        if (strcmp(name, "Nela") && strcmp(name, "Datura"))
        {
                exploration_prepare_id(ch->pcdata);
                ch->pcdata->id_saved = TRUE;
                enrol(ch);
        }
        return ch;
}

static void transport(void)
{
        DESCRIPTOR_DATA *a = client(), *b = client();
        protocol_t *p = a->pProtocol;
        /* Mudlet can subscribe before a character has entered the world. */
        p->bGMCPSupport[GMCP_SUPPORT_ROOM] = TRUE;
        p->bGMCPUpdatePackage[GMCP_ROOM] = TRUE;
        SendUpdatedGMCP(a);
        assert(a->outtop == 0);
        p->bGMCPSupport[GMCP_SUPPORT_ROOM] = FALSE;
        puts("PASS room subscription before login sends no room zero");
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

extern void gmcp_update(void);

static void capture_room(DESCRIPTOR_DATA *d, FILE *out)
{
        d->outtop = 0;
        d->outbuf[0] = '\0';
        gmcp_update();
        const char *start = strstr(d->outbuf, "\xff\xfa\xc9Room.");
        assert(start);
        start += 3;
        const char *end = strstr(start, "\xff\xf0");
        assert(end && !strstr(end, "\xff\xfa\xc9Room."));
        fprintf(out, "%.*s\n", (int)(end - start), start);
}

static void controls(bool layouts)
{
        CHAR_DATA *ch = new_player("Nela", 1, 3700);
        DESCRIPTOR_DATA *d = descriptor_list = ch->desc;
        protocol_t *p = d->pProtocol;
        assert(map_recording() && !map_admitted(d));
        control(ch, "allow Nela");
        assert(!ch->pcdata->id_saved);
        control(ch, "delivery pilot");
        input(d, GMCP("Core.Supports.Add [\"DDMap.Pilot 1\",\"DDMap.Delta 1\"]"));
        input(d, GMCP("DDMap.Pilot \"on\""));
        assert(!*p->pilot_offer && !map_admitted(d));
        ch->level = 22;
        exploration_prepare_id(ch->pcdata);
        ch->pcdata->id_saved = TRUE;
        do_mapcontrol(ch, "allow Nela");
        assert(!map_admitted(d));
        for (size_t i = 0; i < 8; ++i)
        {
                char *ops[] = {"Hello","Get","List","ShowAll","HideAll","Ack","Cancel","Repair"};
                char buf[180];
                snprintf(buf, sizeof buf, GMCP("DDMap.%s {}"), ops[i]);
                input(d, buf);
        }
        map_room_hint(d);
        assert(!*p->GMCPVariable[GMCP_ROOM_MAP]);
        d->outtop = 0;
        pulse(NULL);
        assert(!p->maps);
        puts("PASS unsaved and nonparticipant clients denied, no room hints or queued requests");
        control(ch, "allow Nela");
        input(d, GMCP("DDMap.Pilot \"status\""));
        assert(!map_authorized(d) && !*p->pilot_offer);
        input(d, GMCP("DDMap.Pilot \"on\""));
        char stale[100];
        snprintf(stale, sizeof stale, GMCP("DDMap.Pilot \"%s\""), p->pilot_offer);
        current_time += 61;
        input(d, stale);
        assert(!map_authorized(d));
        control(ch, "publish school 2");
        control(ch, "publish midgaard 2");
        control(ch, "publish gloomy 2");
        control(ch, "publish lemmings 2");
        control(ch, "publish abyss 2");
        activate(ch);
        pulse("DDMap.Ready");
        if (layouts)
        {
                assert(!map_withdrawals());
                pulse("DDMap.Begin");
                control(ch, "area school off");
                assert(!p->maps && map_restricted(ch->in_room->area));
                pulse("\"withdrawn\":1");
                pulse(NULL);
                control(ch, "area school on");
                pulse("\"withdrawn\":0");
                pulse("DDMap.Begin");
        }
        control(ch, "revoke Nela");
        assert(!p->maps && !map_authorized(d) && !*p->pilot_owner);
        pulse(NULL);
        puts("PASS explicit confirmation, expiry, withdrawal and immediate revocation");
        control(ch, "allow Nela");
        char *id = ch->pcdata->char_id;
        char first = id[0];
        id[0] = first == 'a' ? 'b' : 'a';
        assert(!map_admitted(d));
        id[0] = first;
        ch->pcdata->unseen_arrival = ch->in_room;
        control(ch, "record off");
        map_policy_load();
        assert(!map_recording() && !ch->pcdata->unseen_arrival && map_admitted(d));
        assert(!exploration_note(ch, room(3001), EXPL_OBSERVED));
        assert(exploration_known(ch, room(3700)));
        setenv("DD4_MAP_DELIVERY_OFF", "1", 1);
        map_policy_load();
        assert(!map_admitted(d) && !map_recording());
        unsetenv("DD4_MAP_DELIVERY_OFF");
        map_policy_load();
        control(ch, "record on");
        assert(map_recording() && !exploration_known(ch, room(3001)));
        control(ch, "delivery off");
        map_policy_load();
        assert(map_recording() && !map_admitted(d));
        control(ch, "delivery pilot");
        assert(map_admitted(d));
        control(ch, "revoke Nela");
        assert(!rename("../map-pilot.conf", "../map-pilot.saved"));
        FILE *bad = fopen("../map-pilot.conf", "w");
        assert(bad && fputs("DDMAP1 1 1 1 31 1\nNela broken\n", bad) >= 0 && !fclose(bad));
        map_policy_load();
        assert(!map_recording() && !map_admitted(d));
        control(ch, "record on");
        assert(!map_recording());
        assert(!rename("../map-pilot.saved", "../map-pilot.conf"));
        map_policy_load();
        assert(map_recording() && !map_admitted(d));
        puts("PASS persistent delivery stop, broken policy closes safely and resists replacement");
        descriptor_list = NULL;
        puts("PASS recording persists independently, old observations readable, ID reuse and emergency override");
}

static void location_hint(bool layouts)
{
        CHAR_DATA *ch = new_player("Tavin", 8, 3700);
        DESCRIPTOR_DATA *d = descriptor_list = ch->desc;
        protocol_t *p = d->pProtocol;
        FILE *out = fopen("room-hints.txt", "w");
        assert(out);
        char **v = p->GMCPVariable;
        capture_room(d, out);
        const char *expected = layouts
            ? "\"mode\":\"managed\",\"area\":\"school\",\"generation\":1"
            : "\"mode\":\"local\",\"area\":\"school\",\"generation\":1";
        assert(!strcmp(v[GMCP_ROOM_MAP], expected));
        assert(strstr(d->outbuf, "Room.Info") && strstr(d->outbuf, expected));
        if (layouts)
        {
                MAP_ROOM *r = (MAP_ROOM *)room_layout(ch->in_room);
                assert(r && !r->exclusion);
                r->exclusion = "private";
                capture_room(d, out);
                assert(!strcmp(v[GMCP_ROOM_MAP], "\"mode\":\"excluded\""));
                r->exclusion = NULL;
        }
        SET_BIT(ch->affected_by, AFF_BLIND);
        capture_room(d, out);
        assert(!*v[GMCP_ROOM_MAP]);
        assert(strstr(d->outbuf, "Room.Visibility") && !strstr(d->outbuf, "generation"));
        REMOVE_BIT(ch->affected_by, AFF_BLIND);
        input(d, GMCP("Core.Supports.Remove [\"DDMap\"]"));
        capture_room(d, out);
        assert(strstr(d->outbuf, "Room.Info") && !strstr(d->outbuf, "\"map\""));
        input(d, OPT);
        activate(ch);
        capture_room(d, out);
        assert(!strcmp(v[GMCP_ROOM_MAP], expected));
        assert(!fclose(out));
        descriptor_list = NULL;
        puts("PASS visible map hint, opt out, blindness and resubscription");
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
        activate(ch);
        pulse("DDMap.Ready");
        assert(strstr(wire, "\"temporary\":false"));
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
        pulse("\"mode\":\"player\"");
        do_maptest(imm, "on");
        d->outtop = 0;
        pulse("DDMap.Reset");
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
        pulse(NULL);
        assert(!d->pProtocol->maps);
        pulse(NULL);
        imm->pcdata->switched = FALSE;
        do_maptest(imm, "off");
        activate(imm);
        pulse("DDMap.Ready");
        do_maptest(imm, "on");
        d->outtop = 0;
        pulse("DDMap.Reset");
        pulse("DDMap.Ready");
        do_maptest(imm, "off");
        d->outtop = 0;
        pulse("DDMap.Reset");
        pulse("\"mode\":\"player\"");
        assert(imm->pcdata->history && !imm->pcdata->test_history);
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
        /* Slow or instrumented builds may yield before spending eight slots. */
        int delivered = 0;
        for (int i = 0; i < 12 && delivered < 12; ++i)
        {
                clear();
                map_pulse();
                assert(calls <= 8);
                delivered += calls;
        }
        assert(delivered >= 12);
        for (d = descriptor_list; d; d = d->next)
                assert(d->pProtocol->maps);
        for (d = descriptor_list; d; d = d->next)
                input(d,GMCP("Core.Supports.Add [\"DDMap.Access 1\"]"));
        descriptor_list->map_writable = FALSE;
        unsigned ends = 0;
        uint64_t peak = 0;
        int pulses = 0;
        while (ends < 11 && ++pulses <= 100)
        {
                clear();
                uint64_t begin = map_clock();
                map_pulse();
                uint64_t elapsed = map_clock()-begin;
                if (elapsed > peak)
                        peak = elapsed;
                assert(calls <= 8);
                for (char *p = wire; (p = strstr(p,"DDMap.End")); ++p)
                        ++ends;
        }
        assert(ends == 11 && !descriptor_list->pProtocol->maps);
        descriptor_list->map_writable = TRUE;
        for (int i=0; i<8 && !descriptor_list->pProtocol->maps; ++i)
        {
                clear();
                map_pulse();
                assert(calls <= 8);
        }
        assert(descriptor_list->pProtocol->maps);
        descriptor_list = NULL;
        printf("PASS twelve simultaneous clients share eight slots in rotation. 11 access lists, one stall, %d pulses, peak %llu us\n",
               pulses,(unsigned long long)peak);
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

static char sid[33], receipt[33];
static FILE *updates, *oracle;

static void command_id(const char *command, const char *id)
{
        char buf[256];
        snprintf(buf, sizeof buf, GMCP("DDMap.%s {\"session\":\"%s\",\"id\":\"%s\"}"), command, sid, id);
        input(descriptor_list, buf);
}

static void ready(CHAR_DATA *ch)
{
        DESCRIPTOR_DATA *d = descriptor_list = ch->desc;
        d->outtop = 0;
        input(d, GMCP("Core.Supports.Add [\"DDMap.Delta 1\"]"));
        pulse("DDMap.Ready");
        field("\"session\":\"", sid);
        if (updates)
                record(updates);
}

static void next_frame(const char *event)
{
        for (int i = 0; i < 100; ++i)
        {
                clear();
                map_pulse();
                if (!used)
                        continue;
                assert(used <= MAP_FRAME_MAX && calls == 1);
                assert(strstr(wire, event));
                if (updates)
                        record(updates);
                return;
        }
        assert(0 && "no progress");
}

static void reference(AREA_DATA *area)
{
        emit(oracle, map_snapshot(descriptor_list->character, area, session, NULL));
}

static void full_copy(AREA_DATA *area)
{
        next_frame("DDMap.Begin");
        assert(strstr(wire, area->layout_key));
        field("\"id\":\"", receipt);
        while (!strstr(wire, "DDMap.End"))
                next_frame("DDMap.");
        if (oracle)
                reference(area);
}

static void delta(AREA_DATA *area, const char *parent)
{
        next_frame("DDMap.Delta");
        assert(strstr(wire, area->layout_key));
        if (parent)
                assert(strstr(wire, parent));
        field("\"id\":\"", receipt);
        reference(area);
}

static void walk(int to, int dir)
{
        CHAR_DATA *ch = descriptor_list->character;
        assert(ch->in_room->exit[dir]->to_room == room(to));
        exploration_move(ch, room(to), TRIP_WALK, dir);
        assert(ch->in_room == room(to));
        descriptor_list->outtop = 0;
}

static void delta_tests(void)
{
        AREA_DATA *mid = room(3001)->area, *school = room(3725)->area;
        char saved[MAP_FRAME_MAX+1], other[33];
        CHAR_DATA *ch = new_player("Dalen", 20, 3001);
        updates = fopen("updates.txt", "w");
        oracle = fopen("oracle.txt", "w");
        assert(updates && oracle);
        ready(ch);
        full_copy(mid);
        strcpy(saved, wire);
        walk(3005, DIR_SOUTH);
        descriptor_list->map_writable = FALSE;
        for (int i = 0; i < 14; ++i)
                pulse(NULL);
        descriptor_list->map_writable = TRUE;
        for (int i = 0; i < 11; ++i)
                pulse(NULL);
        next_frame("DDMap.End");
        assert(!strcmp(saved, wire));
        command_id("Ack", receipt);
        delta(mid, receipt);
        assert(strstr(wire, "\\\"r\\\",3005,") && strstr(wire, "\\\"e\\\",3001,"));
        assert(strstr(wire, "\\\"e\\\",3005,\\\"n\\\",3001,"));
        printf("PASS new room and both directions in %d bytes\n", used);
        strcpy(saved, wire);
        walk(3001, DIR_NORTH);
        command_id("Ack", session);
        next_frame("DDMap.Delta");
        assert(!strcmp(saved, wire));
        command_id("Ack", receipt);
        pulse(NULL);
        puts("PASS no duplicate return update, exact End and Delta repeats");
        walk(3005, DIR_SOUTH);
        walk(3001, DIR_NORTH);
        pulse(NULL);
        assert(exploration_note(ch, room(3002), EXPL_VISITED));
        assert(exploration_note(ch, room(3054), EXPL_IMPORTED));
        pulse(NULL);

        strcpy(other, receipt);
        walk(3725, DIR_UP);
        assert(exploration_mapped_way(ch, room(3725), DIR_DOWN));
        full_copy(school);
        assert(exploration_note(ch, room(3701), EXPL_OBSERVED));
        command_id("Ack", receipt);
        delta(mid, other);
        command_id("Ack", receipt);
        strcpy(other, receipt);
        walk(3001, DIR_DOWN);
        pulse(NULL);
        walk(3725, DIR_UP);
        pulse(NULL);
        walk(3001, DIR_DOWN);
        pulse(NULL);
        assert(exploration_note(ch, room(3003), EXPL_OBSERVED));
        assert(exploration_note(ch, room(3004), EXPL_OBSERVED));
        delta(mid, other);
        assert(!strstr(wire, "3002,") && !strstr(wire, "3054,"));
        command_id("Ack", receipt);
        puts("PASS active and inactive areas, revision gaps, public walks, coalescing, familiar returns");

        /* Already seeing the rooms doesn't teach the two streets between them. */
        walk(3005, DIR_SOUTH);
        walk(3004, DIR_WEST);
        delta(mid, receipt);
        assert(!strstr(wire, "\\\"r\\\"") && strstr(wire, "\\\"e\\\",3004,\\\"e\\\",3005,"));
        command_id("Ack", receipt);
        walk(3003, DIR_NORTH);
        delta(mid, receipt);
        assert(!strstr(wire, "\\\"r\\\"") && strstr(wire, "\\\"e\\\",3003,\\\"s\\\",3004,"));
        command_id("Ack", receipt);
        walk(3004, DIR_SOUTH);
        walk(3005, DIR_EAST);
        walk(3001, DIR_NORTH);
        pulse(NULL);
        puts("PASS links between previously observed rooms in both directions");

        MAP_ROOM *r = (MAP_ROOM *)room_layout(room(3005));
        MAP_ROOM original = *r;
        AREA_LAYOUT *layout = (AREA_LAYOUT *)mid->layout;
        int version = layout->revision;
        ++layout->revision;
        ++r->east;
        r->shaded = !r->shaded;
        strcpy(r->landmark, "Moved");
        map_redraw(room(3005), r->generation);
        delta(mid, receipt);
        assert(strstr(wire, "Moved"));
        command_id("Ack", receipt);
        map_redraw(room(3002), room_layout(room(3002))->generation);
        pulse(NULL);
        room(3005)->shuffle[DIR_NORTH] = 1;
        map_redraw(room(3005), r->generation);
        delta(mid, receipt);
        assert(strstr(wire, "\\\"d\\\",3005,"));
        command_id("Ack", receipt);
        room(3005)->shuffle[DIR_NORTH] = 0;
        r->generation++;
        map_redraw(room(3005), original.generation);
        delta(mid, receipt);
        assert(strstr(wire, "\\\"x\\\",3005,") && strstr(wire, "\\\"d\\\",3001,"));
        command_id("Ack", receipt);
        assert(exploration_note(ch, room(3005), EXPL_OBSERVED));
        delta(mid, receipt);
        assert(!strstr(wire, "\\\"e\\\","));
        command_id("Ack", receipt);
        MAP_ROOM *gate = (MAP_ROOM *)room_layout(room(3001));
        int generation = gate->generation++;
        map_redraw(room(3001), generation);
        delta(mid, receipt);
        command_id("Ack", receipt);
        delta(school, NULL);
        command_id("Ack", receipt);
        puts("PASS redraw, private edit, direction loss, retired and reused vnums, inbound boundary invalidation");
        assert(!fclose(updates) && !fclose(oracle));
        updates = oracle = NULL;
        *r = original;
        gate->generation = generation;
        layout->revision = version;
        map_disconnect(ch->desc->pProtocol);

        ch = new_player("Darin", 20, 3001);
        ready(ch);
        full_copy(mid);
        /* A secret return still needs its own crossing and update. */
        EXIT_DATA *stair = room(3725)->exit[DIR_DOWN];
        int flags = stair->exit_info;
        SET_BIT(stair->exit_info, EX_SECRET);
        walk(3725, DIR_UP);
        assert(!exploration_linked(ch, room(3725), DIR_DOWN));
        pulse("DDMap.Cancel");
        full_copy(school);
        command_id("Ack", receipt);
        full_copy(mid);
        command_id("Ack", receipt);
        walk(3001, DIR_DOWN);
        next_frame("DDMap.Delta");
        assert(exploration_linked(ch, room(3725), DIR_DOWN));
        stair->exit_info = flags;
        field("\"id\":\"", receipt);
        command_id("Repair", receipt);
        full_copy(school);
        command_id("Repair", receipt);
        pulse(NULL);
        pulse(NULL);
        assert(exploration_note(ch, room(3004), EXPL_OBSERVED));
        next_frame("DDMap.Delta");
        field("\"id\":\"", receipt);
        command_id("Ack", receipt);
        command_id("Repair", receipt);
        next_frame("DDMap.Begin");
        ++layout->revision;
        map_redraw(room(3004), room_layout(room(3004))->generation);
        pulse("DDMap.Cancel");
        full_copy(mid);
        command_id("Ack", receipt);
        puts("PASS current priority, abandoned copy, repair by active and accepted ID, no repair loop, revision change mid-copy");
        for (int i = 0; i < layout->count; ++i)
                exploration_note(ch, room(layout->rooms[i].vnum), EXPL_OBSERVED);
        full_copy(mid);
        command_id("Ack", receipt);
        pulse(NULL);
        AREA_LAYOUT *drawing = (AREA_LAYOUT *)mid->layout;
        mid->layout = NULL;
        map_redraw(room(3001), 1);
        next_frame("DDMap.Unavailable");
        assert(!strstr(wire, mid->layout_key));
        mid->layout = drawing;
        layout->revision = version;
        input(ch->desc, GMCP("Core.Supports.Remove [\"DDMap.Delta\"]"));
        pulse("DDMap.Ready");
        full_copy(mid);
        for (int i = 0; i < 13; ++i)
                pulse(NULL);
        current_time += 46;
        pulse("DDMap.Cancel");
        puts("PASS queue overflow, missing drawing, plain DDMap 1 has no repeat");
        descriptor_list = NULL;
}

static void recovery_tests(void)
{
        CHAR_DATA *ch = new_player("Evra", 20, 3725);
        DESCRIPTOR_DATA *d = descriptor_list = ch->desc;
        AREA_DATA *mid = room(3001)->area, *school = room(3725)->area;
        input(d, GMCP("Core.Supports.Set [\"Room 1\",\"DDMap.Delta 1\"]"));
        pulse(NULL);
        input(d, OPT);
        activate(ch);
        ready(ch);
        next_frame("DDMap.Begin");
        char stale[33], old_session[33];
        field("\"id\":\"", stale);
        strcpy(old_session, sid);
        next_frame("DDMap.Page");
        map_disconnect(d->pProtocol);
        ready(ch);
        assert(strcmp(sid, old_session));
        full_copy(school);
        command_id("Ack", stale);
        pulse(NULL);
        command_id("Ack", receipt);
        d->map_writable = FALSE;
        walk(3001, DIR_DOWN);
        walk(3725, DIR_UP);
        pulse(NULL);
        d->map_writable = TRUE;
        next_frame("DDMap.Delta");
        assert(strstr(wire, "3725,") && strstr(wire, "3001,"));
        field("\"id\":\"", receipt);
        command_id("Ack", receipt);
        full_copy(mid);
        command_id("Ack", receipt);
        walk(3001, DIR_DOWN);
        pulse(NULL);
        puts("PASS dual opt-in, interrupted pages, stale Ack and a whole area crossed between writable pulses");

        /* A batch can fit the change queue yet exceed one Telnet frame. */
        char title[202], *saved[20];
        ROOM_INDEX_DATA *rooms[20];
        memset(title, 'T', sizeof title - 1);
        title[sizeof title - 1] = 0;
        int count = 0;
        for (int i = 0; i < mid->layout->count && count < 20; ++i)
        {
                ROOM_INDEX_DATA *r = room(mid->layout->rooms[i].vnum);
                if (!exploration_note(ch, r, EXPL_OBSERVED))
                        continue;
                rooms[count] = r;
                saved[count++] = r->name;
                r->name = title;
        }
        assert(count == 20);
        full_copy(mid);
        assert(strstr(wire, "\"rooms\":21"));
        command_id("Ack", receipt);
        for (int i = 0; i < count; ++i)
                rooms[i]->name = saved[i];
        pulse(NULL);
        SET_BIT(ch->affected_by, AFF_BLIND);
        pulse("DDMap.Reset");
        REMOVE_BIT(ch->affected_by, AFF_BLIND);
        pulse("DDMap.Ready");
        next_frame("DDMap.Begin");
        assert(strstr(wire, "\"rooms\":21"));
        puts("PASS oversized change falls back to one area, sight recovery starts fresh");
        map_disconnect(d->pProtocol);
        descriptor_list = NULL;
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
        controls(layouts);
        location_hint(layouts);
        session_tests(layouts);
        if (layouts)
        {
                privacy();
                archive();
                delta_tests();
                recovery_tests();
        }
        return 0;
}
