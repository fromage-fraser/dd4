/* Read Builder's private drawings once, before the first area reset. */
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <iconv.h>
#include <openssl/evp.h>
#include "layout.h"
#include "map_snapshot.h"

#define MAX_MAP_BYTES (8 * 1024 * 1024)
#define MAX_COORD 1000000
#define MAX_FIELDS (7 + 2 * LAYOUT_MAX_BENDS)

static const char *const map_directions[] = {"north", "east", "south", "west", "up", "down"};
static const int alphabetical[] = {5, 1, 0, 2, 4, 3};
static const char *const exclusions[] = {"staff", "puzzle", "offmap"};

typedef struct
{
        const char *key;
        int line, fields;
        char *start, *next, *end;
        char row[2049], *field[MAX_FIELDS];
} INPUT;

static bool reject(const INPUT *in, const char *why)
{
        log_stringf("Layout %s line %d: %s. Drawing not loaded.", in->key, in->line, why);
        return FALSE;
}

void layout_area_key(AREA_DATA *area, const char *filename)
{
        size_t n = strlen(filename);
        area->installed = area->candidate = area->layout = NULL;
        area->layout_held = area->candidate_error = area->layout_error = FALSE;
        area->layout_key[0] = '\0';
        if (n < 5 || n - 4 >= sizeof area->layout_key || strcmp(filename + n - 4, ".are"))
                return;
        n -= 4;
        if (strspn(filename, "abcdefghijklmnopqrstuvwxyz0123456789_-") != n)
                return;
        memcpy(area->layout_key, filename, n);
        area->layout_key[n] = '\0';
        const char *key = area->layout_key;
        if (!strcmp(key, "con") || !strcmp(key, "prn") || !strcmp(key, "aux") || !strcmp(key, "nul")
            || (n == 4 && (!strncmp(key, "com", 3) || !strncmp(key, "lpt", 3)) && key[3] >= '1' && key[3] <= '9'))
                area->layout_key[0] = '\0';
}

static int compare_int(int a, int b)
{
        return (a > b) - (a < b);
}

static int compare_vnum(const void *a, const void *b)
{
        return compare_int(((const MAP_ROOM *)a)->vnum, ((const MAP_ROOM *)b)->vnum);
}

static MAP_ROOM *find_room(const AREA_LAYOUT *map, int id)
{
        MAP_ROOM key = {.vnum = id};
        return bsearch(&key, map->rooms, map->count, sizeof *map->rooms, compare_vnum);
}

const MAP_ROOM *room_layout(const ROOM_INDEX_DATA *room)
{
        if (!room || !room->area || !room->area->layout)
                return NULL;
        return find_room(room->area->layout, room->vnum);
}

static void discard(AREA_LAYOUT *map)
{
        if (!map)
                return;
        if (map->rooms)
                for (int i = 0; i < map->count; ++i)
                        for (int d = 0; d < 6; ++d)
                                free(map->rooms[i].lines[d]);
        free(map->rooms);
        free(map->retired);
        free(map);
}

static bool digest_matches(const unsigned char *digest, const char *text)
{
        static const char hex[] = "0123456789abcdef";
        if (strlen(text) != 64)
                return FALSE;
        for (int i = 0; i < 32; i++)
                if (text[i * 2] != hex[digest[i] >> 4] || text[i * 2 + 1] != hex[digest[i] & 15])
                        return FALSE;
        return TRUE;
}

/* An R reset can be authored in another file. Match it to the room that
 * owns the exits and keep the last applicable rule for each slot. */
static void mark_shuffles(AREA_DATA *areas, ROOM_INDEX_DATA **rooms)
{
        for (AREA_DATA *a = areas; a; a = a->next)
                for (RESET_DATA *r = a->reset_first; r; r = r->next)
                {
                        if (r->command != 'R' || r->arg2 < -6 || r->arg2 > 6)
                                continue;
                        if (r->arg1 <= 0)
                                continue;
                        ROOM_INDEX_DATA *room = rooms[r->arg1 % MAX_KEY_HASH];
                        while (room && room->vnum != r->arg1)
                                room = room->next;
                        if (!room)
                                continue;
                        int limit = abs(r->arg2), occupied = 0;
                        for (int d = 0; d < limit; d++)
                                occupied += room->exit[d] != NULL;
                        if (limit < 2 || (r->arg2 < 0 && occupied < 2))
                                continue;
                        for (int d = 0; d < limit; d++)
                                if (r->arg2 > 0 || room->exit[d])
                                        room->shuffle[d] = r->arg2;
                }
}

/* Only vnums collected from the loaded room table go to get_room_index.
 * During boot, asking it about a missing vnum would terminate the MUD. */
static bool topology_matches(const AREA_LAYOUT *map, const char *expected)
{
        char row[128];
        unsigned char digest[EVP_MAX_MD_SIZE];
        EVP_MD_CTX *ctx = EVP_MD_CTX_new();
        bool ok = ctx && EVP_DigestInit_ex(ctx, EVP_sha256(), NULL) == 1
                  && EVP_DigestUpdate(ctx, "DDTOPO 1\n", sizeof "DDTOPO 1\n" - 1) == 1;
        for (int i = 0; ok && i < map->count; ++i)
        {
                int len = snprintf(row, sizeof row, "R %d\n", map->rooms[i].vnum);
                ok = EVP_DigestUpdate(ctx, row, len) == 1;
        }
        for (int i = 0; ok && i < map->count; ++i)
        {
                const MAP_ROOM *item = &map->rooms[i];
                ROOM_INDEX_DATA *room = get_room_index(item->vnum);
                for (int j = 0; ok && j < 6; j++)
                {
                        int d = alphabetical[j];
                        EXIT_DATA *ex = room->exit[d];
                        if (!ex)
                                continue;
                        int flags = ((ex->exit_info & EX_ISDOOR) ? 1 : 0)
                                    | ((ex->exit_info & EX_SECRET) ? 2 : 0)
                                    | ((ex->exit_info & EX_WALL) ? 4 : 0);
                        int len = snprintf(row, sizeof row, "D %d %s %d %d %d\n", item->vnum,
                                           map_directions[d], ex->vnum, flags, item->shuffle[d]);
                        ok = EVP_DigestUpdate(ctx, row, len) == 1;
                }
        }
        ok = ok && EVP_DigestFinal_ex(ctx, digest, NULL) == 1 && digest_matches(digest, expected);
        EVP_MD_CTX_free(ctx);
        return ok;
}

static bool read_row(INPUT *in)
{
        in->line++;
        char *end = memchr(in->next, '\n', in->end - in->next);
        if (!end || end == in->next || end - in->next >= (int)sizeof in->row)
                return FALSE;
        size_t n = end - in->next;
        memcpy(in->row, in->next, n);
        in->row[n] = '\0';
        in->next = end + 1;
        in->fields = 1;
        in->field[0] = in->row;
        for (size_t i = 0; i < n; i++)
        {
                if (in->row[i] < ' ' || in->row[i] > '~')
                        return FALSE;
                if (in->row[i] == ' ')
                {
                        if (!i || i + 1 == n || !in->row[i-1] || in->fields == MAX_FIELDS)
                                return FALSE;
                        in->row[i] = '\0';
                        in->field[in->fields++] = &in->row[i+1];
                }
        }
        return TRUE;
}

static bool record(INPUT *in, const char *name, int count)
{
        return read_row(in) && in->fields == count && !strcmp(in->field[0], name);
}

static bool number(const char *s, int low, int high, int *value)
{
        char *end;
        if (!*s || *s == '+' || (*s == '0' && s[1]) || (*s == '-' && s[1] == '0'))
                return FALSE;
        errno = 0;
        long n = strtol(s, &end, 10);
        if (errno || *end || n < low || n > high)
                return FALSE;
        *value = (int)n;
        return TRUE;
}

static bool positive(const char *s, int *v)
{
        return number(s, 1, INT_MAX, v);
}

static bool coordinate(const char *s, int *v)
{
        return number(s, -MAX_COORD, MAX_COORD, v);
}

/* Decode lowercase hex without relying on the server's current locale.
 * Builder counts label length in UTF-16 units. */
static bool whitespace(uint16_t ch)
{
        return ch == 32 || ch == 160 || ch == 0x1680 || (ch >= 0x2000 && ch <= 0x200a)
               || ch == 0x2028 || ch == 0x2029 || ch == 0x202f || ch == 0x205f || ch == 0x3000;
}

static bool label(const char *s, char *dest)
{
        static const char hex[] = "0123456789abcdef";
        if (!strcmp(s, "-"))
                return TRUE;
        size_t n = strlen(s);
        if (!n || n % 2 || n > LAYOUT_MAX_LABEL * 2)
                return FALSE;
        for (size_t i = 0; i < n; i += 2)
        {
                const char *a = strchr(hex, s[i]), *b = strchr(hex, s[i+1]);
                if (!a || !b)
                        return FALSE;
                dest[i/2] = (char)((a - hex) * 16 + (b - hex));
        }
        iconv_t conv = iconv_open("UTF-16LE", "UTF-8");
        if (conv == (iconv_t)-1)
                return FALSE;
        unsigned char text[72];
        size_t left = n / 2, space = sizeof text;
        char *out = (char *)text;
        size_t result = iconv(conv, &dest, &left, &out, &space);
        iconv_close(conv);
        if (result != 0 || left || space == sizeof text)
                return FALSE;
        for (size_t i = 0; i < sizeof text - space; i += 2)
        {
                uint16_t ch = text[i] | (text[i+1] << 8);
                if (ch < 32 || (ch >= 127 && ch < 160)
                    || ((i == 0 || i + 2 == sizeof text - space) && whitespace(ch)))
                        return FALSE;
        }
        return TRUE;
}

typedef struct { int east, north, level, line; } CELL;
static int compare_cell(const void *a, const void *b)
{
        const CELL *x = a, *y = b;
        if (x->level != y->level)
                return compare_int(x->level, y->level);
        if (x->east != y->east)
                return compare_int(x->east, y->east);
        return compare_int(x->north, y->north);
}

static bool read_rooms(INPUT *in, AREA_LAYOUT *map, CELL *cells, int placed)
{
        char **f = in->field;
        int used = 0;
        for (int i = 0; i < map->count; i++)
        {
                MAP_ROOM *room = &map->rooms[i];
                int expected = room->generation;
                int id;
                if (!read_row(in) || in->fields < 4 || !positive(f[1], &id) || id != room->vnum
                    || !positive(f[2], &room->generation))
                        return reject(in, "check room ownership, order and generation");
                if (expected && (room->generation != abs(expected)
                    || (expected < 0) != !strcmp(f[0], "EXCLUDE")))
                        return reject(in, "drawing disagrees with map-identities.txt");
                if (!strcmp(f[0], "EXCLUDE") && in->fields == 4)
                {
                        for (int j = 0; j < 3; j++)
                                if (!strcmp(exclusions[j], f[3]))
                                        room->exclusion = exclusions[j];
                        if (!room->exclusion)
                                return reject(in, "invalid exclusion");
                        continue;
                }
                if (used == placed || strcmp(f[0], "ROOM") || in->fields != (map->version == 1 ? 6 : 8)
                    || !coordinate(f[3], &room->east) || !coordinate(f[4], &room->north)
                    || !coordinate(f[5], &room->level))
                        return reject(in, "invalid room position or count");
                if (map->version == 2)
                {
                        int shade;
                        if (!number(f[6], 0, 1, &shade) || !label(f[7], room->landmark))
                                return reject(in, "invalid shading or landmark");
                        room->shaded = shade;
                }
                cells[used++] = (CELL){room->east, room->north, room->level, in->line};
        }
        if (used != placed)
                return reject(in, "wrong number of positions");
        qsort(cells, used, sizeof *cells, compare_cell);
        for (int i = 1; i < used; i++)
                if (!compare_cell(&cells[i-1], &cells[i]))
                {
                        in->line = cells[i].line;
                        return reject(in, "two rooms occupy one cell");
                }
        return TRUE;
}

static bool read_links(INPUT *in, AREA_LAYOUT *map, CELL *cells, int placed, int links)
{
        char **f = in->field;
        int last = 0, previous = -1;
        for (int i = 0; i < links; i++)
        {
                int from, to, order = 0, style = 0, count = 0;
                if (!read_row(in) || in->fields < 5 || strcmp(f[0], "LINK")
                    || !positive(f[1], &from) || !positive(f[3], &to))
                        return reject(in, "invalid line");
                while (order < 6 && strcmp(f[2], map_directions[alphabetical[order]]))
                        order++;
                if (order == 6 || from < last || (from == last && order <= previous))
                        return reject(in, "unknown, repeated or unordered direction");
                last = from;
                previous = order;
                int d = alphabetical[order];
                MAP_ROOM *a = find_room(map, from), *b = find_room(map, to);
                if (!a || !b || a == b || a->exclusion || b->exclusion || a->shuffle[d])
                        return reject(in, "expected a stable local connection");
                EXIT_DATA *exit = get_room_index(from)->exit[d];
                if (!exit || exit->vnum != to)
                        return reject(in, "line disagrees with the area exit");
                bool offpage = !strcmp(f[4], "offpage");
                if (offpage)
                {
                        if (d >= 4 || (in->fields != 5 && (in->fields != 6 || strcmp(f[5], "bold"))))
                                return reject(in, "invalid offpage marker");
                        style = in->fields == 6 ? 2 : 0;
                }
                else if (strcmp(f[4], "line") || in->fields < 7 || !number(f[5], 0, 3, &style)
                         || !number(f[6], 0, LAYOUT_MAX_BENDS, &count) || in->fields != 7 + 2 * count
                         || (!count && !style) || ((d >= 4 || a->level != b->level) && (count || (style & 1))))
                        return reject(in, "invalid line style or floor");
                if (style & 2)
                {
                        ROOM_INDEX_DATA *other = get_room_index(to);
                        for (int k = 0; k < 6; k++)
                                if (other->exit[k] && other->exit[k]->vnum == from && !b->shuffle[k])
                                        return reject(in, "bold arrow has a fixed return");
                }
                MAP_LINE *line = calloc(1, sizeof *line + count * sizeof(MAP_BEND));
                if (!line)
                        return reject(in, "cannot allocate route");
                a->lines[d] = line;
                line->to = to;
                line->offpage = offpage;
                line->above = (style & 1) != 0;
                line->bold = (style & 2) != 0;
                line->count = count;
                for (int j = 0; j < count; j++)
                {
                        MAP_BEND *bend = &line->bends[j];
                        if (!coordinate(f[7 + 2*j], &bend->east) || !coordinate(f[8 + 2*j], &bend->north))
                                return reject(in, "invalid bend");
                        for (int k = 0; k < j; k++)
                                if (line->bends[k].east == bend->east && line->bends[k].north == bend->north)
                                        return reject(in, "repeated bend");
                        int x = 2*a->east + bend->east, y = 2*a->north + bend->north;
                        CELL point = {x/2, y/2, a->level, 0};
                        if (abs(x) > 2*MAX_COORD || abs(y) > 2*MAX_COORD
                            || (!(x % 2) && !(y % 2) && bsearch(&point, cells, placed, sizeof *cells, compare_cell)))
                                return reject(in, "bend outside the drawing or inside a room");
                }
        }
        return TRUE;
}

static int compare_id(const void *a, const void *b)
{
        const MAP_ID *x = a, *y = b;
        return x->vnum == y->vnum ? compare_int(x->generation, y->generation) : compare_int(x->vnum, y->vnum);
}

/* A chain of renumbers must have a beginning and cannot merge with
 * another chain. Walk from each beginning once, even for long histories. */
static bool valid_history(AREA_LAYOUT *map, int *next, unsigned char *incoming, int *bad)
{
        int left = map->retired_count;
        for (int i = 0; i < map->retired_count; i++)
        {
                MAP_ID id = map->retired[i].successor;
                next[i] = -1;
                if (!id.vnum)
                        continue;
                *bad = i;
                MAP_ROOM *room = find_room(map, id.vnum);
                int slot;
                if (room && id.generation == room->generation)
                        slot = map->retired_count + (int)(room - map->rooms);
                else
                {
                        MAP_RETIREMENT *r = bsearch(&id, map->retired, map->retired_count,
                                                   sizeof *map->retired, compare_id);
                        if (!r)
                                return FALSE;
                        slot = next[i] = (int)(r - map->retired);
                }
                if (incoming[slot])
                        return FALSE;
                incoming[slot] = 1;
        }
        for (int i = 0; i < map->retired_count; i++)
                if (!incoming[i])
                        for (int j = i; j >= 0; j = next[j])
                        {
                                incoming[j] = 2;
                                left--;
                        }
        if (left)
                for (int i = 0; i < map->retired_count; i++)
                        if (incoming[i] != 2)
                        {
                                *bad = i;
                                return FALSE;
                        }
        return TRUE;
}

static bool trailer(INPUT *in, AREA_LAYOUT *map)
{
        int capacity = 0, first = in->line + 1;
        char **f = in->field;
        char *checksum_start = in->next;
        for (;;)
        {
                if (!read_row(in))
                        return reject(in, "expected a retirement or checksum");
                if (strcmp(f[0], "RETIRE"))
                        break;
                MAP_RETIREMENT row = {0};
                if ((in->fields != 3 && in->fields != 5) || !positive(f[1], &row.old.vnum)
                    || !positive(f[2], &row.old.generation)
                    || (in->fields == 5 && (!positive(f[3], &row.successor.vnum)
                        || !positive(f[4], &row.successor.generation) || row.successor.vnum == row.old.vnum)))
                        return reject(in, "invalid retired identity");
                MAP_ROOM *current = find_room(map, row.old.vnum);
                if ((current && current->generation <= row.old.generation)
                    || (map->retired_count && compare_id(&map->retired[map->retired_count-1].old, &row.old) >= 0))
                        return reject(in, "check retirement order or generation");
                if (capacity == map->retired_count)
                {
                        capacity = capacity ? 2*capacity : 16;
                        void *more = realloc(map->retired, capacity * sizeof *map->retired);
                        if (!more)
                                return reject(in, "cannot allocate retirement history");
                        map->retired = more;
                }
                map->retired[map->retired_count++] = row;
                checksum_start = in->next;
        }
        unsigned char digest[EVP_MAX_MD_SIZE];
        if (in->fields != 2 || strcmp(f[0], "SHA256")
            || !EVP_Digest(in->start, checksum_start - in->start, digest, NULL, EVP_sha256(), NULL)
            || !digest_matches(digest, f[1]))
                return reject(in, "missing or invalid checksum");
        if (!record(in, "END", 1) || in->next != in->end)
                return reject(in, "expected final END");
        if (map->retired_count)
        {
                int bad = 0;
                int *next = calloc(map->retired_count, sizeof *next);
                unsigned char *incoming = calloc(map->retired_count + map->count, 1);
                bool ok = next && incoming && valid_history(map, next, incoming, &bad);
                free(next);
                free(incoming);
                if (!ok)
                {
                        in->line = first + bad;
                        return reject(in, "cannot resolve retirement history");
                }
        }
        return TRUE;
}

static bool decode(INPUT *in, AREA_LAYOUT *map)
{
        char **f = in->field;
        int placed, excluded, links;
        if (!record(in, "DDMAP", 2) || !number(f[1], 1, 2, &map->version))
                return reject(in, "unsupported layout version");
        if (!record(in, "AREA", 2) || strcmp(f[1], in->key))
                return reject(in, "wrong area key");
        if (!record(in, "REVISION", 2) || !positive(f[1], &map->revision))
                return reject(in, "invalid revision");
        if (!record(in, "TOPOLOGY", 2) || !topology_matches(map, f[1]))
                return reject(in, "rooms or exits differ from the drawing");
        if (!record(in, "COUNTS", 4) || !number(f[1], 1, map->count, &placed)
            || !number(f[2], 0, map->count, &excluded) || excluded != map->count - placed
            || !number(f[3], 0, 6 * placed, &links))
                return reject(in, "wrong room or link counts");
        CELL *cells = calloc(placed, sizeof *cells);
        if (!cells)
                return reject(in, "cannot allocate coordinates");
        bool ok = read_rooms(in, map, cells, placed)
                  && read_links(in, map, cells, placed, links) && trailer(in, map);
        free(cells);
        return ok;
}

static bool read_layout(INPUT *in, FILE *fp, AREA_LAYOUT *map)
{
        if (fseek(fp, 0, SEEK_END))
                return reject(in, "cannot measure file");
        long bytes = ftell(fp);
        if (bytes <= 0 || bytes > MAX_MAP_BYTES || fseek(fp, 0, SEEK_SET))
                return reject(in, "empty or oversized file");
        in->start = in->next = malloc(bytes);
        if (!in->start)
                return reject(in, "cannot allocate input");
        in->end = in->start + bytes;
        bool ok = fread(in->start, 1, bytes, fp) == (size_t)bytes && getc(fp) == EOF && !ferror(fp);
        ok = ok ? decode(in, map) : reject(in, "cannot read whole file");
        unsigned char digest[32];
        if (ok && EVP_Digest(in->start, bytes, digest, NULL, EVP_sha256(), NULL))
        {
                for (int i = 0; i < 32; ++i)
                        snprintf(map->fingerprint + 2*i, 3, "%02x", digest[i]);
        }
        else if (ok)
                ok = reject(in, "cannot fingerprint drawing");
        free(in->start);
        return ok;
}

static AREA_LAYOUT *load_one(AREA_DATA *area, ROOM_INDEX_DATA **rooms, int count, FILE *fp)
{
        INPUT in = {.key = area->layout_key, .line = 0};
        AREA_LAYOUT *map = calloc(1, sizeof *map);
        if (!map || !(map->rooms = calloc(count, sizeof *map->rooms)))
        {
                discard(map);
                reject(&in, "cannot allocate drawing");
                return NULL;
        }
        for (int i = 0; i < MAX_KEY_HASH; ++i)
                for (ROOM_INDEX_DATA *r = rooms[i]; r; r = r->next)
                        if (r->area == area)
                                {
                                        MAP_ROOM *entry = &map->rooms[map->count++];
                                        entry->vnum = r->vnum;
                                        entry->generation = r->map_generation;
                                        for (int d = 0; d < MAX_DIR; ++d)
                                                entry->shuffle[d] = r->shuffle[d];
                                }
        qsort(map->rooms, count, sizeof *map->rooms, compare_vnum);
        if (!read_layout(&in, fp, map))
        {
                discard(map);
                return NULL;
        }
        log_stringf("Layout %s r%d: %d rooms (DDMAP %d).", in.key, map->revision, count, map->version);
        return map;
}

/* Vnums start at generation one. Keep exceptions with the world, so
 * replacing or withdrawing a drawing can't revive an old discovery. */
int room_generation(const ROOM_INDEX_DATA *room)
{
        if (!room || !room->area || !room->area->layout_key[0] || room->vnum == ROOM_VNUM_LIMBO
            || room->map_generation <= 0)
                return 0;
        const MAP_ROOM *r = room_layout(room);
        return r ? (r->exclusion ? 0 : r->generation) : room->map_generation;
}

static bool read_identities(ROOM_INDEX_DATA **rooms)
{
        FILE *file = fopen("map-identities.txt", "r");
        if (!file)
                return errno == ENOENT;
        char line[192], key[65], id[16], gen[16], mode[12], extra;
        bool ok = TRUE;
        while (fgets(line, sizeof line, file))
        {
                if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
                        continue;
                int vnum, generation;
                if (!strchr(line, '\n')
                    || sscanf(line, "%64s %15s %15s %11s %c", key, id, gen, mode, &extra) != 4
                    || !positive(id, &vnum) || !positive(gen, &generation)
                    || (strcmp(mode, "exclude") && strcmp(mode, "room")))
                {
                        ok = FALSE;
                        break;
                }
                ROOM_INDEX_DATA *r = rooms[vnum % MAX_KEY_HASH];
                while (r && r->vnum != vnum)
                        r = r->next;
                if (!r || !r->area || strcmp(r->area->layout_key, key) || r->map_generation)
                {
                        ok = FALSE;
                        break;
                }
                r->map_generation = !strcmp(mode, "exclude") ? -generation : generation;
        }
        ok = ok && !ferror(file);
        fclose(file);
        return ok;
}

static const AREA_LAYOUT *read_candidate(AREA_DATA *area, ROOM_INDEX_DATA **rooms,
                                         int count, const char *folder, bool *error)
{
        char path[96];
        snprintf(path, sizeof path, "%s/%s.map", folder, area->layout_key);
        int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW);
        if (fd < 0)
        {
                if (errno != ENOENT)
                {
                        *error = TRUE;
                        log_stringf("Layout %s line 0: %s. Drawing not loaded.", path, strerror(errno));
                }
                return NULL;
        }
        struct stat st;
        FILE *fp;
        if (fstat(fd, &st) || !S_ISREG(st.st_mode) || !(fp = fdopen(fd, "rb")))
        {
                *error = TRUE;
                close(fd);
                log_stringf("Layout %s line 0: expected a regular file. Drawing not loaded.", path);
                return NULL;
        }
        const AREA_LAYOUT *result = load_one(area, rooms, count, fp);
        fclose(fp);
        *error = !result;
        return result;
}

static bool catalog_ready;

bool layout_catalog_ready(void)
{
        return catalog_ready;
}

void load_area_layouts(AREA_DATA *areas, ROOM_INDEX_DATA **rooms)
{
        mark_shuffles(areas, rooms);
        bool valid = read_identities(rooms);
        if (!valid)
                log_string("Invalid map-identities.txt. Discovery paused until the file is repaired.");
        catalog_ready = valid;
        int total = 0, slots = 0, missing = 0, groups = 0, loaded = 0;
        for (AREA_DATA *area = areas; area; area = area->next)
        {
                int count = 0;
                for (int i = 0; i < MAX_KEY_HASH; ++i)
                        for (ROOM_INDEX_DATA *r = rooms[i]; r; r = r->next)
                                if (r->area == area)
                                {
                                        count++;
                                        for (int d = 0; d < 6; d++)
                                                if (r->exit[d])
                                                {
                                                        slots++;
                                                        missing += r->exit[d]->vnum <= 0;
                                                }
                                }
                area->layout_slot = MAP_MAX_AREAS;
                if (!count)
                        continue;
                area->layout_slot = groups++;
                if (!*area->layout_key || area->layout_slot >= MAP_MAX_AREAS)
                        catalog_ready = FALSE;
                for (AREA_DATA *prev = areas; prev != area; prev = prev->next)
                        if (prev->layout_slot < MAP_MAX_AREAS && !strcmp(prev->layout_key,area->layout_key))
                                catalog_ready = FALSE;
                total += count;
                if (!*area->layout_key)
                        continue;
                area->installed = read_candidate(area, rooms, count, "layouts", &area->layout_error);
                area->candidate = read_candidate(area, rooms, count, "layout-staging", &area->candidate_error);
                /* Policy binds the active pointer before the first reset. */
                if (area->installed)
                        loaded++;
        }
        /* While reading a drawing, zero means there is no explicit override. */
        for (int i = 0; i < MAX_KEY_HASH; ++i)
                for (ROOM_INDEX_DATA *r = rooms[i]; r; r = r->next)
                        if (!valid || !r->map_generation)
                                r->map_generation = valid ? 1 : 0;
        log_stringf("Layouts: %d loaded, %d areas, %d rooms, %d exit slots, %d without a destination.",
                    loaded, groups, total, slots, missing);
}
