/* Build only what this character can remember. A drawing never grants a
 * direction, and the checksum never sees the rest of the drawing. */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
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

static bool link_row(MAP_SNAPSHOT *s, ROOM_INDEX_DATA *room, const MAP_ROOM *r, int dir)
{
        ROOM_INDEX_DATA *to = room->exit[dir]->to_room;
        BUFFER row = {0};
        if (!append(&row, "[\"e\",%d,\"%c\",%d,%d,\"%s\"", r->vnum, "neswud"[dir],
                    to->vnum, room_layout(to)->generation,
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

static bool collect(MAP_SNAPSHOT *s, CHAR_DATA *ch, AREA_DATA *area, MAP_DIRECTORY *directory)
{
        const AREA_LAYOUT *map = area->layout;
        if (!map)
                return TRUE;
        for (int i = 0; i < map->count; ++i)
        {
                const MAP_ROOM *r = &map->rooms[i];
                ROOM_INDEX_DATA *room = get_room_index(r->vnum);
                if (!room || room->area != area || !exploration_mapped(ch, room))
                        continue;
                if (!s->area)
                        return area_row(s, directory, area);
                if (!room_row(s, room, r))
                        return FALSE;
                for (int d = 0; d < MAX_DIR; ++d)
                        if (exploration_mapped_way(ch, room, d) && !link_row(s, room, r, d))
                                return FALSE;
        }
        return TRUE;
}

MAP_SNAPSHOT *map_snapshot(CHAR_DATA *ch, AREA_DATA *area, const char *session,
                           MAP_DIRECTORY *directory)
{
        MAP_SNAPSHOT *s = calloc(1, sizeof *s);
        if (!s)
                return NULL;
        if (!map_token(s->id) || (area && !area->layout))
                goto failed;
        s->area = area;
        const char *key = area ? area->layout_key : "";
        const char *kind = area ? "area" : "list";
        int layout = area ? area->layout->revision : 0;
        uint64_t revision = exploration_revision(ch);
        snprintf(s->header, sizeof s->header, "%s|%s|%s|%s|%d|%" PRIu64 "\n",
                 session, s->id, kind, key, layout, revision);
        s->checksum = adler(1, s->header);
        if (area)
        {
                if (!collect(s, ch, area, directory) || !s->rooms)
                        goto failed;
        }
        else
        {
                for (AREA_DATA *a = area_first; a; a = a->next)
                        if (!collect(s, ch, a, directory))
                                goto failed;
        }
        int n = snprintf(s->header, sizeof s->header,
                         "\"session\":\"%s\",\"id\":\"%s\",\"kind\":\"%s\",\"area\":\"%s\","
                         "\"layout\":\"%d\",\"revision\":\"%" PRIu64 "\",\"pages\":%u,"
                         "\"rooms\":%u,\"links\":%u,\"areas\":%u,\"bytes\":%u",
                         session, s->id, kind, key, layout, revision, s->count,
                         s->rooms, s->links, s->areas, s->bytes);
        if (n > 0 && (size_t)n < sizeof s->header)
                return s;
failed:
        map_release(s);
        return NULL;
}
