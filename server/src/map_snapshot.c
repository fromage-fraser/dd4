/* Build only what this character can remember. A drawing never grants a
 * direction, and the checksum never sees the rest of the drawing. */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <time.h>
#include <openssl/rand.h>
#include "exploration.h"
#include "layout.h"
#include "map_snapshot.h"

extern AREA_DATA *area_first;

bool map_token(char id[33])
{
        unsigned char bytes[16];
        if (RAND_bytes(bytes, sizeof bytes) != 1)
                return FALSE;
        for (unsigned i = 0; i < sizeof bytes; ++i)
                snprintf(id + 2*i, 3, "%02x", bytes[i]);
        return TRUE;
}

void map_release(MAP_SNAPSHOT *s)
{
        if (!s)
                return;
        for (unsigned i = 0; i < s->count; ++i)
                free(s->pages[i]);
        free(s->view.mask);
        free(s);
}

typedef struct
{
        char text[MAP_FRAME_MAX + 1];
        size_t length;
} BUFFER;

static bool append(BUFFER *b, const char *format, ...) __attribute__((format(printf, 2, 3)));
static bool append(BUFFER *b, const char *format, ...)
{
        va_list args;
        size_t left = sizeof b->text - b->length;
        va_start(args, format);
        int n = vsnprintf(b->text + b->length, left, format, args);
        va_end(args);
        if (n < 0 || (size_t)n >= left)
                return FALSE;
        b->length += n;
        return TRUE;
}

/* ASCII JSON gives C and Lua the same checksum bytes. Decode UTF-8,
 * falling back to a single Latin-1 byte for legacy area text. */
static unsigned codepoint(const unsigned char **cursor)
{
        unsigned first = *(*cursor)++;
        if (first < 0xc2 || first > 0xf4)
                return first;
        unsigned extra = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        unsigned value = first & (0x3f >> extra);
        for (unsigned i = 0; i < extra; ++i)
        {
                unsigned c = (*cursor)[i];
                if ((c & 0xc0) != 0x80)
                        return first;
                value = (value << 6) | (c & 63);
        }
        if ((extra == 2 && value < 0x800) || (extra == 3 && value < 0x10000)
            || (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff)
                return first;
        *cursor += extra;
        return value;
}

static bool quoted(BUFFER *b, const char *value)
{
        const unsigned char *p = (const unsigned char *)value;
        if (!append(b, "\""))
                return FALSE;
        while (*p)
        {
                unsigned c = codepoint(&p);
                if (c > 0xffff)
                {
                        c -= 0x10000;
                        if (!append(b, "\\u%04x\\u%04x", 0xd800 + (c >> 10), 0xdc00 + (c & 1023)))
                                return FALSE;
                }
                else if (c < 32 || c > 126 || c == '!')
                {
                        if (!append(b, "\\u%04x", c))
                                return FALSE;
                }
                else if (!append(b, "%s%c", c == '"' || c == '\\' ? "\\" : "", c))
                        return FALSE;
        }
        return append(b, "\"");
}

static uint32_t adler(uint32_t sum, const char *data)
{
        unsigned a = sum & 65535, b = sum >> 16;
        while (*data)
        {
                a = (a + (unsigned char)*data++) % 65521;
                b = (b + a) % 65521;
        }
        return (b << 16) | a;
}

#define PAGE_FORMAT "%sDDMap.Page {\"session\":\"%s\",\"id\":\"%s\",\"page\":%u,\"data\":\"%s\"}%s"

bool map_page(char *frame, const MAP_SNAPSHOT *s, const char *session, unsigned page)
{
        if (!page || page > s->count)
                return FALSE;
        int n = snprintf(frame, MAP_FRAME_MAX + 1, PAGE_FORMAT, iac_sb_gmcp,
                         session, s->id, page, s->pages[page - 1], iac_se);
        return n > 0 && n <= MAP_FRAME_MAX;
}

/* Keep whole rows. Budget the second layer of JSON escaping and both
 * Telnet delimiters before accepting a byte onto this page. */
static bool pack(MAP_SNAPSHOT *s, BUFFER *row)
{
        if (!append(row, "]\n"))
                return FALSE;
        size_t encoded = row->length;
        for (const char *p = row->text; *p; ++p)
                if (*p == '"' || *p == '\\' || *p == '\n')
                        ++encoded;
        for (;;)
        {
                if (!s->count)
                        s->count = 1;
                char **slot = &s->pages[s->count - 1];
                size_t offset = *slot ? strlen(*slot) : 0;
                int overhead = snprintf(NULL, 0, PAGE_FORMAT, iac_sb_gmcp, s->id,
                                        s->id, s->count, "", iac_se);
                if (overhead < 0 || encoded + offset + overhead > MAP_FRAME_MAX)
                {
                        if (!offset || s->count == MAP_MAX_PAGES)
                                return FALSE;
                        ++s->count;
                        continue;
                }
                char *data = realloc(*slot, offset + encoded + 1);
                if (!data)
                        return FALSE;
                *slot = data;
                for (const char *p = row->text; *p; ++p)
                {
                        if (*p == '"' || *p == '\\' || *p == '\n')
                                data[offset++] = '\\';
                        data[offset++] = *p == '\n' ? 'n' : *p;
                }
                data[offset] = 0;
                s->bytes += row->length;
                s->checksum = adler(s->checksum, row->text);
                return TRUE;
        }
}

static bool room_row(MAP_SNAPSHOT *s, const ROOM_INDEX_DATA *room, const MAP_ROOM *r)
{
        BUFFER row = {0};
        ++s->rooms;
        return append(&row, "[\"r\",%d,%d,%d,%d,%d,%d,", r->vnum, r->generation,
                      r->east, r->north, r->level, room->sector_type)
            && quoted(&row, room->name) && append(&row, ",%d,", r->shaded)
            && quoted(&row, r->landmark) && pack(s, &row);
}

static bool link_row(MAP_SNAPSHOT *s, ROOM_INDEX_DATA *room, const MAP_ROOM *r, int dir, bool preview)
{
        ROOM_INDEX_DATA *to = room->exit[dir]->to_room;
        BUFFER row = {0};
        if (!append(&row, "[\"%c\",%d,\"%c\",%d,%d,\"%s\"", preview ? 'p' : 'e', r->vnum, "neswud"[dir],
                    to->vnum, room_generation(to),
                    to->area == room->area ? "" : to->area->layout_key))
                return FALSE;
        const MAP_LINE *line = r->lines[dir];
        if (line && line->to == to->vnum && room->area == to->area)
        {
                if (!append(&row, ",%d,%d,%d", line->offpage, line->above, line->bold))
                        return FALSE;
                for (int i = 0; i < line->count; ++i)
                        if (!append(&row, ",%d,%d", line->bends[i].east, line->bends[i].north))
                                return FALSE;
        }
        ++s->links;
        return pack(s, &row);
}


static bool area_row(MAP_SNAPSHOT *s, MAP_DIRECTORY *directory, AREA_DATA *area)
{
        unsigned i;
        for (i = 0; i < directory->count; ++i)
                if (directory->items[i].area == area)
                        break;
        if (i == directory->count)
        {
                if (i >= MAP_MAX_AREAS)
                        return FALSE;
                MAP_HANDLE *more = realloc(directory->items, (i + 1) * sizeof *more);
                if (!more)
                        return FALSE;
                directory->items = more;
                if (!map_token(more[i].id))
                        return FALSE;
                more[i].area = area;
                ++directory->count;
        }
        BUFFER row = {0};
        ++s->areas;
        return append(&row, "[\"a\",\"%s\",", area->layout_key) && quoted(&row, area->name)
            && append(&row, ",\"%s\"", directory->items[i].id) && pack(s, &row);
}

uint64_t map_clock(void)
{
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        return (uint64_t)now.tv_sec * 1000000 + now.tv_nsec / 1000;
}

MAP_SNAPSHOT *map_begin(AREA_DATA *area, const MAP_VIEW *base, const MAP_WORK *changes)
{
        MAP_SNAPSHOT *s = calloc(1, sizeof *s);
        if (!s)
                return NULL;
        if (!map_token(s->id))
                goto failed;
        s->area = area;
        if (!area)
        {
                s->listing = area_first;
                return s;
        }
        const AREA_LAYOUT *map = area->layout;
        if (!map_available(area) || !map || map->count <= 0)
                goto failed;
        s->view.drawing = map;
        s->view.layout = map->revision;
        s->view.size = map->count;
        s->view.mask = calloc(map->count, sizeof *s->view.mask);
        if (!s->view.mask)
                goto failed;
        strcpy(s->view.id, s->id);
        if (base && changes && !changes->full && base->mask && base->drawing == map
            && base->size == map->count && base->layout <= map->revision)
        {
                s->delta = TRUE;
                s->changes = *changes;
                memcpy(s->view.mask, base->mask, map->count * sizeof *s->view.mask);
        }
        return s;
failed:
        map_release(s);
        return NULL;
}

static unsigned char permitted(CHAR_DATA *ch, AREA_DATA *area, ROOM_INDEX_DATA *room)
{
        bool preview = map_previewing(ch);
        if (!room || room->area != area || !room_layout(room) || !room_generation(room)
            || (!preview && !exploration_mapped(ch, room)))
                return 0;
        unsigned bits = 1;
        for (int d = 0; d < MAX_DIR; ++d)
        {
                if (room->exit[d] && room->exit[d]->to_room && map_restricted(room->exit[d]->to_room->area))
                        continue;
                if (room->exit[d] && exploration_mapped_way(ch, room, d))
                        bits |= 2u << d;
                else if (preview && preview_way(room, d))
                        bits |= 128u << d;
        }
        return bits;
}

/* During a long capture a player might already have walked through a
 * room we scanned. Revisit just those sources before sealing the view. */
static void capture(MAP_SNAPSHOT *s, CHAR_DATA *ch, const MAP_CHANGE *change)
{
        ROOM_INDEX_DATA *room = get_room_index(change->vnum);
        const MAP_ROOM *r = room_layout(room);
        if (r && room->area == s->area)
                s->view.mask[r - s->view.drawing->rooms] = permitted(ch, s->area, room);
}

static void seal(MAP_SNAPSHOT *s, CHAR_DATA *ch, const char *session, const MAP_VIEW *base)
{
        s->revision = exploration_revision(ch);
        const char *key = s->area ? s->area->layout_key : "";
        const char *kind = s->area ? "area" : s->access ? "access" : "list";
        snprintf(s->header, sizeof s->header, "%s|%s|%s|%s|%d|%" PRIu64 "\n",
                 session, s->id, s->delta ? key : kind, s->delta ? base->id : key,
                 s->view.layout, s->revision);
        s->checksum = adler(1, s->header);
        s->cursor = 0;
        s->frozen = TRUE;
}

/* For a redraw, the previous generation came from the server. Never
 * emit a deletion for a room or direction this copy didn't contain. */
static bool difference(MAP_SNAPSHOT *s, const MAP_VIEW *base, unsigned index, int previous)
{
        const MAP_ROOM *r = &s->view.drawing->rooms[index];
        unsigned old = base ? base->mask[index] : 0, now = s->view.mask[index];
        if (old && now && previous && previous != r->generation)
                return FALSE; /* Replace both generations atomically with a fresh copy. */
        for (int d = 0; d < MAX_DIR; ++d)
                if ((old & (130u << d)) && !(now & (130u << d)))
                {
                        BUFFER row = {0};
                        if (!append(&row, "[\"d\",%d,\"%c\"", r->vnum, "neswud"[d]) || !pack(s, &row))
                                return FALSE;
                }
        if (old && !now)
        {
                BUFFER row = {0};
                return append(&row, "[\"x\",%d,%d", r->vnum, previous ? previous : r->generation)
                    && pack(s, &row);
        }
        if (!now || (old == now && !previous))
                return TRUE;
        ROOM_INDEX_DATA *room = get_room_index(r->vnum);
        if (!room || room->area != s->area || ((!old || previous) && !room_row(s, room, r)))
                return FALSE;
        for (int d = 0; d < MAX_DIR; ++d)
                if (((previous ? now : now & ~old) & (130u << d))
                    && (!room->exit[d] || !room_generation(room->exit[d]->to_room)
                        || !link_row(s, room, r, d, (now & (128u << d)) != 0)))
                        return FALSE;
        return TRUE;
}

static MAP_RESULT complete(MAP_SNAPSHOT *s, const char *session, const MAP_VIEW *base)
{
        int n;
        if (s->delta)
        {
                if (!s->count)
                        return UNCHANGED;
                if (s->count > 1)
                        return REPLACE;
                n = snprintf(s->header, sizeof s->header,
                             "\"session\":\"%s\",\"id\":\"%s\",\"area\":\"%s\",\"base\":\"%s\","
                             "\"layout\":\"%d\",\"revision\":\"%" PRIu64 "\"",
                             session, s->id, s->area->layout_key, base->id, s->view.layout, s->revision);
                int length = snprintf(NULL, 0, "%sDDMap.Delta {%s,\"data\":\"%s\",\"checksum\":%u}%s",
                                      iac_sb_gmcp, s->header, s->pages[0], s->checksum, iac_se);
                if (length <= 0 || length > MAP_FRAME_MAX)
                        return REPLACE;
        }
        else
        {
                if (s->area && !s->rooms)
                        return FAILED;
                n = snprintf(s->header, sizeof s->header,
                             "\"session\":\"%s\",\"id\":\"%s\",\"kind\":\"%s\",\"area\":\"%s\","
                             "\"layout\":\"%d\",\"revision\":\"%" PRIu64 "\",\"pages\":%u,"
                             "\"rooms\":%u,\"links\":%u,\"areas\":%u,\"bytes\":%u",
                             session, s->id, s->area ? "area" : s->access ? "access" : "list", s->area ? s->area->layout_key : "",
                             s->view.layout, s->revision, s->count, s->rooms, s->links, s->areas, s->bytes);
        }
        s->prepared = TRUE;
        return n > 0 && (size_t)n < sizeof s->header ? COMPLETE : FAILED;
}

MAP_RESULT map_prepare(MAP_SNAPSHOT *s, CHAR_DATA *ch, const char *session, MAP_DIRECTORY *directory,
                       const MAP_VIEW *base, uint64_t stop)
{
        if (!ch->desc || !map_authorized(ch->desc) || (s->area && !map_available(s->area)))
                return FAILED;
        if (!s->area)
        {
                if (!directory)
                        return FAILED;
                if (!s->frozen)
                        seal(s, ch, session, NULL);
                while (s->listing)
                {
                        AREA_DATA *area = s->listing;
                        if (map_available(area) || (s->access && !map_restricted(area)
                                && *area->layout_key && area->layout_slot < MAP_MAX_AREAS))
                        {
                                if (area->layout_slot >= MAP_MAX_AREAS)
                                        return FAILED;
                                signed char *known = s->access ? &s->membership[area->layout_slot] : &directory->known[area->layout_slot];
                                if (!*known)
                                        *known = exploration_area_known(ch, area, &s->search);
                                if (!*known)
                                {
                                        if (stop && map_clock() >= stop)
                                                return MORE_WORK;
                                        continue;
                                }
                                if (*known > 0 && s->access)
                                {
                                        BUFFER row = {0};
                                        if (!append(&row, "[\"%c\",\"%s\",\"%d\"", area->layout ? 'm' : 'l',
                                                    area->layout_key, area->layout ? area->layout->revision : 0)
                                            || !pack(s, &row))
                                                return FAILED;
                                        ++s->areas;
                                }
                                else if (*known > 0 && !area_row(s, directory, area))
                                        return FAILED;
                        }
                        s->search = 0;
                        s->listing = area->next;
                        if (stop && map_clock() >= stop)
                                return MORE_WORK;
                }
                return complete(s, session, NULL);
        }

        const AREA_LAYOUT *map = s->view.drawing;
        MAP_WORK *work = &s->changes;
        bool sparse = s->delta && !work->sweep;
        if (!s->frozen)
        {
                if (!sparse)
                        while (s->cursor < s->view.size)
                        {
                                unsigned i = s->cursor++;
                                s->view.mask[i] = permitted(ch, s->area, get_room_index(map->rooms[i].vnum));
                                if (stop && !(s->cursor % 4) && map_clock() >= stop)
                                        return MORE_WORK;
                        }
                if (work->full)
                        return REPLACE;
                for (unsigned i = 0; i < work->count; ++i)
                        capture(s, ch, &work->items[i]);
                seal(s, ch, session, base);
        }
        unsigned count = sparse ? work->count : (unsigned)s->view.size;
        while (s->cursor < count)
        {
                unsigned i = s->cursor++;
                int previous = 0;
                if (sparse)
                {
                        previous = work->items[i].previous;
                        ROOM_INDEX_DATA *room = get_room_index(work->items[i].vnum);
                        const MAP_ROOM *r = room_layout(room);
                        if (!r || room->area != s->area)
                                return REPLACE;
                        i = r - map->rooms;
                }
                else if (s->delta)
                        for (unsigned j = 0; j < work->count; ++j)
                                if (work->items[j].vnum == map->rooms[i].vnum)
                                        previous = work->items[j].previous;
                if (!difference(s, s->delta ? base : NULL, i, previous))
                        return s->delta ? REPLACE : FAILED;
                if (s->delta && s->count > 1)
                        return REPLACE;
                if (stop && map_clock() >= stop)
                        return MORE_WORK;
        }
        return complete(s, session, base);
}

/* Offline checks use the very same producer without a game-loop deadline. */
MAP_SNAPSHOT *map_snapshot(CHAR_DATA *ch, AREA_DATA *area, const char *session,
                           MAP_DIRECTORY *directory)
{
        MAP_SNAPSHOT *s = map_begin(area, NULL, NULL);
        if (!s)
                return NULL;
        MAP_RESULT result;
        do
                result = map_prepare(s, ch, session, directory, NULL, 0);
        while (result == MORE_WORK);
        if (result == COMPLETE)
                return s;
        map_release(s);
        return NULL;
}
