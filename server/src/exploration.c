/* Each player remembers facts about the world. The drawing stays in layout.c. */
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include "exploration.h"
#include "map_sync.h"
#include "layout.h"
#include "save_files.h"

#define MAX_RECORDS 65536
#define HEADER 60
#define DIGEST 32
#define MAX_BYTES (HEADER + MAX_RECORDS * (69 + 10 + 4 * MAX_DIR) + DIGEST)
#define ALL_FLAGS (EXPL_VISITED | EXPL_OBSERVED | EXPL_IMPORTED | EXPL_STARTER)
#define ROOT PLAYER_DIR "exploration"

typedef struct discovery
{
        char area[65];
        int vnum, generation;
        unsigned flags, index;
        struct discovery *links[MAX_DIR];
} ENTRY;

struct exploration
{
        ENTRY **rooms;
        unsigned count, capacity;
        uint64_t revision;
        time_t checkpoint;
        bool dirty, recovered;
};
typedef struct exploration HISTORY;

static void release(HISTORY *h)
{
        if (!h)
                return;
        for (unsigned i = 0; i < h->count; i++)
                free(h->rooms[i]);
        free(h->rooms);
        free(h);
}

void exploration_free(PC_DATA *pc)
{
        release(pc->history);
        release(pc->test_history);
        pc->history = pc->test_history = NULL;
        pc->unseen_arrival = NULL;
}

static bool valid_id(const char *id)
{
        return strlen(id) == 32 && strspn(id, "0123456789abcdef") == 32
            && strspn(id, "0") < 32;
}

void exploration_read_id(PC_DATA *pc, FILE *fp)
{
        char line[128], id[34], extra;
        if (!fgets(line, sizeof line, fp) || !strchr(line, '\n')
            || sscanf(line, "%33s %c", id, &extra) != 1 || !valid_id(id) || *pc->char_id)
        {
                /* Keep a broken identifier distinct from a legacy character. */
                strcpy(pc->char_id, "invalid");
                pc->map_blocked = TRUE;
                log_string("Invalid or repeated *CharId. Exploration disabled for this player.");
                return;
        }
        strcpy(pc->char_id, id);
        pc->id_saved = TRUE;
}

void exploration_prepare_id(PC_DATA *pc)
{
        static const char hex[] = "0123456789abcdef";
        unsigned char bytes[16];
        if (*pc->char_id || !pc->entered_world)
                return;
        if (RAND_bytes(bytes, sizeof bytes) != 1)
        {
                log_string("Could not create character ID. Will retry at the next save.");
                return;
        }
        for (int i = 0; i < 16; i++)
        {
                pc->char_id[2*i] = hex[bytes[i] >> 4];
                pc->char_id[2*i+1] = hex[bytes[i] & 15];
        }
        pc->char_id[32] = '\0';
        if (!valid_id(pc->char_id))
                pc->char_id[0] = '\0';
}

static int compare(const ENTRY *a, const ENTRY *b)
{
        int order = strcmp(a->area, b->area);
        if (order)
                return order;
        if (a->vnum != b->vnum)
                return a->vnum - b->vnum;
        return a->generation - b->generation;
}

/* An ordered array keeps the file deterministic. Pointers stay stable as
 * the array grows, including when we discover an earlier room. */
static ENTRY *lookup(HISTORY *h, const ENTRY *key, bool add)
{
        unsigned low = 0, high = h->count;
        while (low < high)
        {
                unsigned mid = low + (high - low)/2;
                int order = compare(h->rooms[mid], key);
                if (!order)
                        return h->rooms[mid];
                if (order < 0)
                        low = mid + 1;
                else
                        high = mid;
        }
        if (!add || h->count == MAX_RECORDS)
                return NULL;
        if (h->count == h->capacity)
        {
                unsigned next = h->capacity ? h->capacity * 2 : 16;
                ENTRY **more = realloc(h->rooms, next * sizeof *more);
                if (!more)
                        return NULL;
                h->capacity = next;
                h->rooms = more;
        }
        ENTRY *e = malloc(sizeof *e);
        if (!e)
                return NULL;
        *e = *key;
        memmove(h->rooms + low + 1, h->rooms + low, (h->count - low) * sizeof e);
        h->rooms[low] = e;
        h->count++;
        return e;
}

static bool eligible(const CHAR_DATA *ch)
{
        return ch && !IS_NPC(ch) && !ch->deleted && ch->pcdata
            && ch->pcdata->entered_world && !ch->pcdata->map_blocked;
}

/* The writer and the checkpoint timer always use the permanent history. */
static HISTORY *current_history(const PC_DATA *pc)
{
        return pc->test_history ? pc->test_history : pc->history;
}

static bool recording(CHAR_DATA *ch)
{
        if (!eligible(ch) || ch->pcdata->switched || (ch->desc && ch->desc->original))
                return FALSE;
        return ch->pcdata->test_history ? IS_IMMORTAL(ch) : map_recording();
}

static ENTRY *entry(const CHAR_DATA *ch, const ROOM_INDEX_DATA *room, bool add)
{
        int generation = room_generation(room);
        if (!eligible(ch) || !generation || !current_history(ch->pcdata))
                return NULL;
        ENTRY key = {.vnum = room->vnum, .generation = generation};
        strcpy(key.area, room->area->layout_key);
        return lookup(current_history(ch->pcdata), &key, add);
}

static void changed(HISTORY *h)
{
        if (!h->dirty)
                h->checkpoint = current_time + 60;
        h->dirty = TRUE;
        ++h->revision;
}

uint64_t exploration_revision(const CHAR_DATA *ch)
{
        HISTORY *h = eligible(ch) ? current_history(ch->pcdata) : NULL;
        return h ? h->revision : 0;
}

unsigned exploration_known(const CHAR_DATA *ch, const ROOM_INDEX_DATA *room)
{
        ENTRY *e = entry(ch, room, FALSE);
        return e ? e->flags : 0;
}

bool exploration_note(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, unsigned flags)
{
        if (!recording(ch) || !flags || (flags & ~ALL_FLAGS))
                return FALSE;
        if (!current_history(ch->pcdata))
                ch->pcdata->history = calloc(1, sizeof(HISTORY));
        ENTRY *e = entry(ch, room, TRUE);
        if (!e || !(flags & ~e->flags))
                return FALSE;
        bool observed = (flags & ~e->flags & EXPL_OBSERVED) != 0;
        e->flags |= flags;
        changed(current_history(ch->pcdata));
        if (observed && room->vnum != ROOM_VNUM_LIMBO)
                map_changed(ch, room, -1);
        return TRUE;
}

static ENTRY *destination(const CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int dir)
{
        const MAP_ROOM *r = room_layout(room);
        if (!room || dir < 0 || dir >= MAX_DIR || room->shuffle[dir] || (r && r->shuffle[dir]))
                return NULL;
        const EXIT_DATA *ex = room->exit[dir];
        if (!ex || !ex->to_room || ex->vnum != ex->to_room->vnum)
                return NULL;
        return entry(ch, ex->to_room, FALSE);
}

bool exploration_linked(const CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int dir)
{
        ENTRY *to = destination(ch, room, dir);
        ENTRY *from = entry(ch, room, FALSE);
        return from && to && from->links[dir] == to;
}

bool exploration_connect(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int dir)
{
        ENTRY *to = destination(ch, room, dir);
        ENTRY *from = entry(ch, room, FALSE);
        if (!recording(ch) || !to || !from || from->links[dir] == to)
                return FALSE;
        from->links[dir] = to;
        changed(current_history(ch->pcdata));
        map_changed(ch, room, dir);
        return TRUE;
}

/* The supplied Mud School map is public. Its boundary exits, secret
 * doors and other areas don't inherit that exception. */
static bool starter_room(const ROOM_INDEX_DATA *room)
{
        return room && room->area && !strcmp(room->area->layout_key, "school")
            && room->vnum >= 3700 && room->vnum <= 3737 && room->vnum != 3727;
}

/* A remote snapshot doesn't borrow the viewer's current location, light
 * or temporary detection. Imports stay out until migration is enabled. */
bool exploration_mapped(const CHAR_DATA *ch, const ROOM_INDEX_DATA *room)
{
        const MAP_ROOM *r = room_layout(room);
        return r && room_generation(room)
            && (starter_room(room) || (exploration_known(ch, room) & EXPL_OBSERVED));
}

/* Search the sorted history once per drawing. A long run of imported or
 * retired records can wait for the next slice. Zero means still looking. */
int exploration_area_known(const CHAR_DATA *ch, AREA_DATA *area, unsigned *cursor)
{
        if (map_previewing(ch) && map_available(area))
                return 1;
        if (!strcmp(area->layout_key, "school"))
                for (int vnum = 3700; vnum <= 3737; ++vnum)
                {
                        ROOM_INDEX_DATA *room = get_room_index(vnum);
                        if (room && room->area == area && exploration_mapped(ch, room))
                                return 1;
                }
        HISTORY *h = eligible(ch) ? current_history(ch->pcdata) : NULL;
        if (!h)
                return -1;
        if (!*cursor)
        {
                unsigned high = h->count;
                while (*cursor < high)
                {
                        unsigned mid = *cursor + (high - *cursor)/2;
                        if (strcmp(h->rooms[mid]->area, area->layout_key) < 0)
                                *cursor = mid + 1;
                        else
                                high = mid;
                }
        }
        for (int i = 0; i < 16 && *cursor < h->count; ++i)
        {
                ENTRY *e = h->rooms[(*cursor)++];
                if (strcmp(e->area, area->layout_key))
                        return -1;
                if (!(e->flags & EXPL_OBSERVED))
                        continue;
                ROOM_INDEX_DATA *room = get_room_index(e->vnum);
                if (room && room->area == area && entry(ch, room, FALSE) == e
                    && e->vnum != ROOM_VNUM_LIMBO)
                        return 1;
        }
        return *cursor == h->count ? -1 : 0;
}

bool exploration_identifies(CHAR_DATA *ch, ROOM_INDEX_DATA *room)
{
        return starter_room(room)
            || (exploration_known(ch, room) & (EXPL_OBSERVED | EXPL_IMPORTED | EXPL_STARTER))
            || (room && ch->in_room == room && can_observe_room(ch));
}

static bool stable_exit(ROOM_INDEX_DATA *room, int dir)
{
        EXIT_DATA *ex = room->exit[dir];
        return ex && ex->to_room && !room->shuffle[dir] && ex->vnum == ex->to_room->vnum;
}

static bool public_way(ROOM_INDEX_DATA *room, int dir)
{
        EXIT_DATA *ex = room->exit[dir];
        return starter_room(room) && starter_room(ex->to_room)
            && !IS_SET(ex->exit_info, EX_SECRET | EX_WALL);
}

bool exploration_mapped_way(const CHAR_DATA *ch, ROOM_INDEX_DATA *room, int dir)
{
        return dir >= 0 && dir < MAX_DIR && exploration_mapped(ch, room)
            && stable_exit(room, dir) && !room_layout(room)->shuffle[dir]
            && (exploration_mapped(ch, room->exit[dir]->to_room)
                || (!room->exit[dir]->to_room->area->layout
                    && (exploration_known(ch, room->exit[dir]->to_room) & EXPL_OBSERVED)))
            && (public_way(room, dir) || exploration_linked(ch, room, dir));
}

/* A staff drawing is a view, never evidence for the compass or travel. */
bool preview_way(ROOM_INDEX_DATA *room, int dir)
{
        if (!room_generation(room) || !room_layout(room) || dir < 0 || dir >= MAX_DIR
            || !stable_exit(room, dir) || room_layout(room)->shuffle[dir])
                return FALSE;
        EXIT_DATA *ex = room->exit[dir];
        return !IS_SET(ex->exit_info, EX_SECRET | EX_WALL)
            && room_layout(ex->to_room) && room_generation(ex->to_room);
}

/* Seeing a way out and knowing where it leads are different facts. */
WAY_VIEW exit_view(CHAR_DATA *ch, ROOM_INDEX_DATA *room, int dir)
{
        if (!room || dir < 0 || dir >= MAX_DIR || !can_observe_location(ch, room))
                return WAY_HIDDEN;
        EXIT_DATA *ex = room->exit[dir];
        if (!ex || !ex->to_room)
                return WAY_HIDDEN;
        bool secret = IS_SET(ex->exit_info, EX_SECRET) != 0;
        if (stable_exit(room, dir)
            && (public_way(room, dir) || (exploration_linked(ch, room, dir)
                            && exploration_identifies(ch, ex->to_room))))
                return WAY_KNOWN;
        if (secret)
                return is_affected(ch, gsn_clairvoyance) ? WAY_SENSED : WAY_HIDDEN;
        return WAY_VISIBLE;
}

/* SCAN can pick up creatures in darkness without revealing geography. */
bool scan_through_exit(CHAR_DATA *ch, ROOM_INDEX_DATA *room, int dir)
{
        EXIT_DATA *ex = room->exit[dir];
        if (!ex || !ex->to_room)
                return FALSE;
        if (is_affected(ch, gsn_clairvoyance))
                return TRUE;
        return !IS_SET(ex->exit_info, EX_WALL)
            && (!IS_SET(ex->exit_info, EX_SECRET) || exit_view(ch, room, dir) == WAY_KNOWN);
}

bool can_fly_over_wall(CHAR_DATA *ch)
{
        return IS_AFFECTED(ch->mount ? ch->mount : ch, AFF_FLYING) != 0;
}

/* AT and FORCE can run another command, including one that removes its
 * caller. Scope this to the synchronous command stack, never a saved PC. */
static unsigned admin_depth;

void admin_interpret(CHAR_DATA *ch, char *command)
{
        ++admin_depth;
        interpret(ch, command);
        --admin_depth;
}

/* We can finish observing a genuine arrival later. A remote LOOK never
 * starts a visit, and recovered sight doesn't fill in a missed route. */
void exploration_observe(CHAR_DATA *ch)
{
        if (admin_depth || !recording(ch) || !ch->in_room
            || ch->pcdata->unseen_arrival != ch->in_room || !can_observe_room(ch))
                return;
        if (exploration_note(ch, ch->in_room, EXPL_OBSERVED)
            || (exploration_known(ch, ch->in_room) & EXPL_OBSERVED))
                ch->pcdata->unseen_arrival = NULL;
}

void exploration_arrive(CHAR_DATA *ch, TRAVEL_REASON reason)
{
        if (!ch || !ch->pcdata || IS_NPC(ch))
                return;
        ch->pcdata->unseen_arrival = NULL;
        if (admin_depth || reason == TRIP_ADMIN || !recording(ch)
            || !ch->in_room || ch->in_room->vnum == ROOM_VNUM_LIMBO)
                return;
        if (!room_generation(ch->in_room))
                return;
        bool visible = can_observe_room(ch);
        exploration_note(ch, ch->in_room, EXPL_VISITED | (visible ? EXPL_OBSERVED : 0));
        if (!visible && !(exploration_known(ch, ch->in_room) & EXPL_OBSERVED))
                ch->pcdata->unseen_arrival = ch->in_room;
}

/* A character can learn a passage while being pushed through it.
 * Tell the mapper why they moved before it tries the next step. */
static const char *crossing_cause(TRAVEL_REASON reason, int dir)
{
        switch (reason)
        {
        case TRIP_WALK:   return "walk";
        case TRIP_FOLLOW: return "follow";
        case TRIP_CLIMB:  return "climb";
        case TRIP_FLEE:   return "flee";
        case TRIP_PUSH:   return "push";
        case TRIP_FALL:   return dir == DIR_DOWN ? "fall" : NULL;
        default:          return NULL;
        }
}

void exploration_move(CHAR_DATA *ch, ROOM_INDEX_DATA *to, TRAVEL_REASON reason, int dir)
{
        ROOM_INDEX_DATA *from = ch->in_room;
        const char *cause = crossing_cause(reason, dir);
        bool route = from && to && from != to && !admin_depth && eligible(ch)
            && !ch->pcdata->switched && ch->desc && !ch->desc->original
            && cause && dir >= 0 && dir < MAX_DIR
            && stable_exit(from, dir) && from->exit[dir]->to_room == to && can_observe_room(ch);
        if (route)
                exploration_observe(ch);

        char_from_room(ch);
        char_to_room(ch, to);

        /* Record the crossing before followers and greeting scripts run.
         * A later transfer gets its own arrival. */
        if (from == to || ch->deleted || !to || ch->in_room != to)
                return;
        exploration_arrive(ch, reason);
        if (route && can_observe_room(ch)
            && (exploration_known(ch, from) & EXPL_OBSERVED)
            && (exploration_known(ch, to) & EXPL_OBSERVED))
        {
                exploration_connect(ch, from, dir);

                /* Check the way back even if we knew the outward route.
                 * A secret exit still needs to be crossed from its own side. */
                int back = directions[dir].reverse;
                EXIT_DATA *return_exit = to->exit[back];
                if (return_exit && return_exit->to_room == from
                    && !IS_SET(return_exit->exit_info, EX_SECRET))
                        exploration_connect(ch, to, back);
        }

        /* Annotate this crossing before any greeting moves the player again.
         * An ordinary visible walk still works without an installed map. */
        if (ch->desc && !IS_NPC(ch) && from)
        {
                protocol_t *p = ch->desc->pProtocol;
                if (route && can_observe_room(ch)
                    && (!IS_SET(from->exit[dir]->exit_info, EX_SECRET)
                        || exploration_linked(ch, from, dir)))
                {
                        GMCPSetArrival(ch->desc, from->vnum, to->vnum, dir,
                                       reason == TRIP_CLIMB ? "climb" : "walk");
                        if (p)
                                p->GMCPArrivalCause = cause;
                }
                else if (!p || !p->GMCPArrivalPending || p->GMCPArrivalFrom != from->vnum
                         || p->GMCPArrivalTo != to->vnum || p->GMCPArrivalDirection >= 0)
                        GMCPSetArrival(ch->desc, from->vnum, to->vnum, -1, "transfer");
        }
}

static void show_test(CHAR_DATA *ch)
{
        const HISTORY *h = ch->pcdata->test_history;
        if (!h)
        {
                send_to_char("Map testing is off. See HELP MAPTEST to get started.\n\r", ch);
                return;
        }
        unsigned visited = 0, observed = 0, links = 0;
        for (unsigned i = 0; i < h->count; i++)
        {
                const ENTRY *e = h->rooms[i];
                visited += !!(e->flags & EXPL_VISITED);
                observed += !!(e->flags & EXPL_OBSERVED);
                for (int d = 0; d < MAX_DIR; d++)
                        links += e->links[d] != NULL;
        }
        char buf[256];
        snprintf(buf, sizeof buf, "Map testing is on. Visited %u, observed %u, directed links %u.\n\r",
                 visited, observed, links);
        send_to_char(buf, ch);
        if (!can_observe_room(ch))
        {
                send_to_char("You can't see this room. Your visit still counts in eligible rooms.\n\r", ch);
                return;
        }
        if (!room_generation(ch->in_room))
        {
                send_to_char("This room is excluded. Nothing is recorded here.\n\r", ch);
                return;
        }
        unsigned known = exploration_known(ch, ch->in_room);
        snprintf(buf, sizeof buf, "Room %d is %s in your test map.\n\r", ch->in_room->vnum,
                 (known & EXPL_OBSERVED) ? "observed" : (known & EXPL_VISITED) ? "visited but unseen" : "unknown");
        send_to_char(buf, ch);
        for (int d = 0; d < MAX_DIR; d++)
                if (exploration_linked(ch, ch->in_room, d)
                    && exit_view(ch, ch->in_room, d) == WAY_KNOWN)
                {
                        snprintf(buf, sizeof buf, "  %s leads to %d.\n\r",
                                 directions[d].name, ch->in_room->exit[d]->to_room->vnum);
                        send_to_char(buf, ch);
                }
}

void do_maptest(CHAR_DATA *ch, char *argument)
{
        if (!eligible(ch) || !IS_IMMORTAL(ch) || ch->pcdata->switched
            || !ch->desc || ch->desc->original || admin_depth)
        {
                send_to_char("Map testing is unavailable here.\n\r", ch);
                return;
        }
        PC_DATA *pc = ch->pcdata;
        char arg[MAX_INPUT_LENGTH];
        argument = one_argument(argument, arg);
        if (!*argument && (!*arg || !str_cmp(arg, "status")))
        {
                exploration_observe(ch);
                show_test(ch);
                return;
        }
        if (!*argument && !str_cmp(arg, "off"))
        {
                map_invalidate(ch);
                release(pc->test_history);
                pc->test_history = NULL;
                pc->unseen_arrival = NULL;
                send_to_char("Map testing is off. Your temporary map has been discarded.\n\r", ch);
                return;
        }
        if (*argument || (str_cmp(arg, "on") && str_cmp(arg, "reset")))
        {
                send_to_char("Use MAPTEST ON, STATUS, RESET or OFF. See HELP MAPTEST.\n\r", ch);
                return;
        }
        if (!str_cmp(arg, "reset") && !pc->test_history)
        {
                show_test(ch);
                return;
        }
        if (!pc->test_history || !str_cmp(arg, "reset"))
        {
                HISTORY *fresh = calloc(1, sizeof *fresh);
                if (!fresh)
                {
                        send_to_char("Couldn't start a new test map.\n\r", ch);
                        return;
                }
                map_invalidate(ch);
                release(pc->test_history);
                pc->test_history = fresh;
                exploration_arrive(ch, TRIP_LOGIN);
        }
        show_test(ch);
}

/* Format 1 uses big-endian integers. All links point into this snapshot's
 * own room table, never into a particular version of a drawing. */
static void put32(unsigned char *p, uint32_t n)
{
        p[0] = n >> 24;
        p[1] = n >> 16;
        p[2] = n >> 8;
        p[3] = n;
}

static uint32_t get32(const unsigned char *p)
{
        return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static bool checksum(const unsigned char *bytes, size_t n, unsigned char *out)
{
        return EVP_Digest(bytes, n, out, NULL, EVP_sha256(), NULL) == 1;
}

static unsigned char *encode(HISTORY *h, const char *id, size_t *length)
{
        size_t cap = HEADER + h->count * (69 + 10 + 4 * MAX_DIR) + DIGEST;
        unsigned char *data = malloc(cap);
        if (!data)
                return NULL;
        memcpy(data, "DD4EXP\0\1", 8);
        put32(data + 8, DD4_WORLD_ID);
        memcpy(data + 12, id, 32);
        put32(data + 44, h->revision >> 32);
        put32(data + 48, h->revision);
        put32(data + 52, h->count);
        unsigned char *p = data + HEADER;
        unsigned areas = 0;
        for (unsigned i = 0; i < h->count; i++)
                h->rooms[i]->index = i;
        for (unsigned i = 0; i < h->count; )
        {
                const char *key = h->rooms[i]->area;
                unsigned end = i + 1;
                while (end < h->count && !strcmp(key, h->rooms[end]->area))
                        end++;
                areas++;
                size_t n = strlen(key);
                *p++ = n;
                memcpy(p, key, n);
                p += n;
                put32(p, end - i);
                p += 4;
                for (; i < end; i++)
                {
                        const ENTRY *e = h->rooms[i];
                        put32(p, e->vnum);
                        put32(p+4, e->generation);
                        p[8] = e->flags;
                        unsigned char *mask = p+9;
                        *mask = 0;
                        p += 10;
                        for (int d = 0; d < MAX_DIR; d++)
                                if (e->links[d])
                                {
                                        *mask |= 1u << d;
                                        put32(p, e->links[d]->index);
                                        p += 4;
                                }
                }
        }
        put32(data + 56, areas);
        if (!checksum(data, p-data, p))
        {
                free(data);
                return NULL;
        }
        *length = (size_t)(p-data) + DIGEST;
        return data;
}

static bool decode(HISTORY *h, const unsigned char *data, size_t length)
{
        const unsigned char *p = data + HEADER, *end = data + length - DIGEST;
        uint32_t count = get32(data+52), areas = get32(data+56);
        h->revision = ((uint64_t)get32(data+44) << 32) | get32(data+48);
        if (!count || count > MAX_RECORDS || !areas || areas > count
            || h->revision < count || h->revision == UINT64_MAX)
                return FALSE;
        for (unsigned a = 0; a < areas; ++a)
        {
                if (p == end)
                        return FALSE;
                unsigned n = *p++;
                if (!n || n > 64 || end-p < n+4)
                        return FALSE;
                ENTRY key = {0};
                memcpy(key.area, p, n);
                if (strspn(key.area, "abcdefghijklmnopqrstuvwxyz0123456789_-") != n
                    || (a && strcmp(key.area, h->rooms[h->count-1]->area) <= 0))
                        return FALSE;
                p += n;
                unsigned rows = get32(p);
                p += 4;
                if (!rows || rows > count - h->count)
                        return FALSE;
                for (unsigned j = 0; j < rows; j++)
                {
                        if (end-p < 10)
                                return FALSE;
                        key.vnum = get32(p);
                        key.generation = get32(p+4);
                        key.flags = p[8];
                        unsigned mask = p[9];
                        if (key.vnum <= 0 || key.generation <= 0 || !key.flags || (key.flags & ~ALL_FLAGS)
                            || mask >> MAX_DIR || (j && compare(&key, h->rooms[h->count-1]) <= 0))
                                return FALSE;
                        /* Keep the offset until forward references can be resolved. */
                        key.index = (unsigned)(p+9-data);
                        if (!lookup(h, &key, TRUE))
                                return FALSE;
                        p += 10;
                        for (int d = 0; d < MAX_DIR; d++)
                                if (mask & (1u << d))
                                {
                                        if (end-p < 4 || get32(p) >= count)
                                                return FALSE;
                                        p += 4;
                                }
                }
        }
        if (p != end || h->count != count)
                return FALSE;
        for (unsigned i = 0; i < count; i++)
        {
                ENTRY *e = h->rooms[i];
                p = data + e->index;
                unsigned mask = *p++;
                for (int d = 0; d < MAX_DIR; d++)
                        if (mask & (1u << d))
                        {
                                e->links[d] = h->rooms[get32(p)];
                                p += 4;
                        }
        }
        return TRUE;
}

enum load_result { ABSENT, DAMAGED, PROTECTED, LOADED };

static enum load_result load(const char *path, PC_DATA *pc)
{
        int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
        if (fd < 0)
                return errno == ENOENT ? ABSENT : PROTECTED;
        struct stat st;
        if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size > MAX_BYTES)
        {
                close(fd);
                return PROTECTED;
        }
        size_t size = st.st_size;
        if (size < HEADER + DIGEST)
        {
                close(fd);
                return DAMAGED;
        }
        unsigned char *bytes = malloc(size);
        FILE *fp = fdopen(fd, "rb");
        bool read_ok = fp && bytes && fread(bytes, 1, size, fp) == size;
        if (fp)
                fclose(fp);
        else
                close(fd);
        unsigned char hash[DIGEST];
        enum load_result result = PROTECTED;
        if (read_ok && checksum(bytes, size-DIGEST, hash))
        {
                if (memcmp(hash, bytes+size-DIGEST, DIGEST))
                        result = DAMAGED;
                else if (!memcmp(bytes, "DD4EXP\0\1", 8) && get32(bytes+8) == DD4_WORLD_ID
                         && !memcmp(bytes+12, pc->char_id, 32))
                {
                        HISTORY *h = calloc(1, sizeof *h);
                        if (h && decode(h, bytes, size))
                        {
                                pc->history = h;
                                result = LOADED;
                        }
                        else
                                release(h);
                }
        }
        free(bytes);
        return result;
}

static bool directory(const char *path, bool create)
{
        struct stat st;
        if (!lstat(path, &st))
                return S_ISDIR(st.st_mode);
        if (errno != ENOENT)
                return FALSE;
        return !create || (mkdir(path, 0700) == 0 && sync_parent(path));
}

static bool paths(const char *id, char *path, char *bak, bool create)
{
        char shard[128];
        if (!valid_id(id) || !directory(ROOT, create))
                return FALSE;
        snprintf(shard, sizeof shard, ROOT "/%.2s", id);
        if (!directory(shard, create))
                return FALSE;
        snprintf(path, PATH_MAX, ROOT "/%.2s/%s.map", id, id);
        snprintf(bak, PATH_MAX, ROOT "/%.2s/%s.map.bak", id, id);
        return TRUE;
}

void exploration_start(CHAR_DATA *ch)
{
        PC_DATA *pc = ch->pcdata;
        if (pc->entered_world)
                return;
        pc->entered_world = TRUE;
        if (!pc->id_saved || pc->map_blocked)
                return;
        for (CHAR_DATA *other = char_list; other; other = other->next)
                if (other != ch && !other->deleted && !IS_NPC(other) && other->pcdata
                    && !strcmp(pc->char_id, other->pcdata->char_id))
                {
                        pc->map_blocked = TRUE;
                        log_stringf("Duplicate character ID for %s and %s. Check the pfiles.",
                                    ch->name, other->name);
                        return;
                }
        char path[PATH_MAX], bak[PATH_MAX];
        if (paths(pc->char_id, path, bak, FALSE))
        {
                enum load_result active = load(path, pc);
                if (active == LOADED)
                        return;
                if (active != PROTECTED)
                {
                        enum load_result old = load(bak, pc);
                        if (old == LOADED)
                        {
                                pc->history->recovered = TRUE;
                                pc->history->dirty = TRUE;
                                pc->history->checkpoint = current_time + 60;
                                log_stringf("Recovered exploration for %s from backup.", ch->name);
                                return;
                        }
                        if (active == ABSENT && old == ABSENT)
                                return;
                }
        }
        pc->map_blocked = TRUE;
        log_stringf("Cannot load exploration for %s. Preserving files and continuing play.", ch->name);
}

bool exploration_save(CHAR_DATA *ch)
{
        PC_DATA *pc = ch->pcdata;
        HISTORY *h = pc->history;
        if (!eligible(ch) || !h || !h->dirty || ch->level < 2)
                return TRUE;
        char path[PATH_MAX], bak[PATH_MAX];
        size_t size = 0;
        unsigned char *data = NULL;
        if (pc->id_saved && paths(pc->char_id, path, bak, TRUE))
                data = encode(h, pc->char_id, &size);
        bool saved = data && store_map(path, data, size, h->recovered);
        free(data);
        if (saved)
                h->dirty = h->recovered = FALSE;
        else
        {
                map_checkpoint_error();
                log_stringf("Exploration save failed for %s. Keeping previous history.", ch->name);
                h->checkpoint = current_time + 60;
        }
        return saved;
}

void exploration_tick(void)
{
        bool wrote = FALSE;
        for (CHAR_DATA *ch = char_list; ch; ch = ch->next)
        {
                if (ch->pcdata && ch->pcdata->unseen_arrival)
                        exploration_observe(ch);
                if (wrote || !eligible(ch) || ch->level < 2)
                        continue;
                HISTORY *h = ch->pcdata->history;
                if (!h || !h->dirty || h->checkpoint > current_time)
                        continue;
                h->checkpoint = current_time + 60;
                if (ch->pcdata->id_saved)
                        exploration_save(ch);
                else
                        save_char_obj(ch);
                wrote = TRUE; /* Spread checkpoints over successive seconds. */
        }
}

void exploration_retire(const char *id)
{
        char path[PATH_MAX], bak[PATH_MAX];
        if (!*id || !paths(id, path, bak, FALSE))
                return;
        const char *files[] = {path, bak};
        for (int i = 0; i < 2; ++i)
        {
                char retired[PATH_MAX + sizeof ".retired"];
                snprintf(retired, sizeof retired, "%s.retired", files[i]);
                if (rename(files[i], retired) == 0)
                {
                        if (!sync_parent(files[i]))
                                log_string("Could not sync retired exploration.");
                }
                else if (errno != ENOENT)
                        log_stringf("Unable to retire %s.", files[i]);
        }
}
