/* DDMap 1 runs after ordinary traffic. The read path can ask for work,
 * but only the game loop can build or send a snapshot. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <openssl/evp.h>
#include "exploration.h"
#include "layout.h"
#include "map_snapshot.h"

#define REQUEST_MAX 192
#define FRAME_BUDGET 8
#define TIMEOUT 45

#define PREP_US 2000
#define RETRY_PULSES (3 * PULSE_PER_SECOND)

typedef struct
{
        AREA_DATA *area;
        MAP_VIEW confirmed;
        MAP_WORK pending;
        bool uncertain, repairing;
} TRACK;

typedef enum { IDLE, LIST, GET, UNAVAILABLE } REQUEST;
typedef struct map_session
{
        CHAR_DATA *owner;
        char id[33], cache[33], world[33], expired[33];
        bool preview, start_preview;
        bool test, temporary, ready, invalid, revoked, dirty, waiting;
        bool incremental, repeated, pending, obsolete, failed;
        MAP_DIRECTORY directory;
        MAP_SNAPSHOT *active;
        TRACK *areas[MAP_MAX_AREAS], *sending;
        AREA_DATA *introduced[MAP_MAX_AREAS], *withdrawn;
        unsigned next, cursor, waited;
        time_t deadline, next_list;
        AREA_DATA *last, *arrival, *refresh;
        REQUEST request;
        AREA_DATA *requested;
} SESSION;

static void discard(SESSION *s)
{
        free(s->directory.items);
        s->directory = (MAP_DIRECTORY){0};
        map_release(s->active);
        s->active = NULL;
        s->sending = NULL;
        for (unsigned i = 0; i < MAP_MAX_AREAS; ++i)
                if (s->areas[i])
                {
                        free(s->areas[i]->confirmed.mask);
                        free(s->areas[i]);
                        s->areas[i] = NULL;
                }
}

void map_disconnect(protocol_t *p)
{
        SESSION *s = p->maps;
        if (s)
        {
                discard(s);
                free(s);
                p->maps = NULL;
        }
}

static SESSION *session_of(CHAR_DATA *ch)
{
        protocol_t *p = ch && ch->desc ? ch->desc->pProtocol : NULL;
        return p ? p->maps : NULL;
}

void map_invalidate(CHAR_DATA *ch)
{
        SESSION *s = session_of(ch);
        if (s)
        {
                s->start_preview = FALSE;
                s->invalid = TRUE;
        }
}

/* A room and all its outgoing directions share one queue entry. */
static void remember(MAP_WORK *work, const ROOM_INDEX_DATA *room, int previous)
{
        if (work->full)
                return;
        for (unsigned i = 0; i < work->count; ++i)
                if (work->items[i].vnum == room->vnum)
                {
                        if (!work->items[i].previous)
                                work->items[i].previous = previous;
                        return;
                }
        if (work->count == MAP_MAX_CHANGES)
                work->full = TRUE;
        else
                work->items[work->count++] = (MAP_CHANGE){room->vnum, previous};
}

void map_changed(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int direction)
{
        SESSION *s = session_of(ch);
        if (!s || !s->ready || s->invalid || s->owner != ch)
                return;
        AREA_DATA *area = room->area;
        unsigned slot = area->layout_slot;
        if (!map_available(area) || slot >= MAP_MAX_AREAS)
                return;
        /* A direction can't make a new area visible in the directory. */
        if (direction < 0)
                s->directory.known[slot] = 1;
        /* A second move can leave this area before the first writable
         * pulse. Keep its name in the work queue even without a receipt. */
        if (s->incremental && !s->areas[slot])
        {
                s->introduced[slot] = area;
                s->pending = TRUE;
        }
        if (s->active && s->active->area == area)
        {
                if (!s->active->frozen)
                {
                        remember(&s->active->changes, room, 0);
                        return;
                }
                if (!s->incremental)
                        s->dirty = TRUE;
        }
        TRACK *t = s->areas[slot];
        if (t)
        {
                if (t->uncertain && s->sending != t)
                        t->pending.full = TRUE;
                else
                        remember(&t->pending, room, 0);
                s->pending = TRUE;
        }
}

/* Server-side drawing corrections only. The indexed room roster stays
 * fixed until reboot. An identity change can also remove incoming ways
 * from other drawings. Leave those checks to the background worker. */
void map_redraw(ROOM_INDEX_DATA *room, int previous_generation)
{
        const MAP_ROOM *r = room_layout(room);
        bool identity_changed = !r || r->exclusion || previous_generation != r->generation;
        for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next)
        {
                SESSION *s = d->pProtocol ? d->pProtocol->maps : NULL;
                if (!s || s->invalid)
                        continue;
                unsigned slot = room->area->layout_slot;
                if (slot < MAP_MAX_AREAS)
                        s->directory.known[slot] = 0;
                if (s->active && (!s->active->area || s->active->area == room->area || identity_changed))
                        s->obsolete = TRUE;
                for (unsigned i = 0; i < MAP_MAX_AREAS; ++i)
                {
                        TRACK *t = s->areas[i];
                        if (!t || (t->area != room->area && !identity_changed))
                                continue;
                        if (t->area == room->area)
                        {
                                if (!r || previous_generation <= 0)
                                        t->pending.full = TRUE;
                                else
                                        remember(&t->pending, room, previous_generation);
                        }
                        if (identity_changed)
                                t->pending.sweep = TRUE;
                        s->pending = TRUE;
                }
        }
}

bool map_authorized(const DESCRIPTOR_DATA *d)
{
        const protocol_t *p = d->pProtocol;
        return p && p->bGMCP && p->bGMCPSupport[GMCP_SUPPORT_DDMAP]
            && p->bGMCPSupport[GMCP_SUPPORT_DDMAP_PILOT] && p->pilot_active
            && map_admitted(d) && !strcmp(p->pilot_owner, d->character->pcdata->char_id);
}

void map_signoff(protocol_t *p)
{
        map_disconnect(p);
        p->pilot_active = FALSE;
        *p->pilot_owner = *p->pilot_offer = 0;
        p->bGMCPUpdatePackage[GMCP_ROOM] = true;
}

static void pilot_reply(DESCRIPTOR_DATA *d, const char *state)
{
        char body[120];
        snprintf(body, sizeof body, "{\"state\":\"%s\"}", state);
        GMCPEmit(d, "DDMap.Pilot", body);
}

static void stop_pilot(DESCRIPTOR_DATA *d)
{
        protocol_t *p = d->pProtocol;
        SESSION *s = p->maps;
        if (s && s->ready)
        {
                char body[80];
                snprintf(body, sizeof body, "{\"session\":\"%s\"}", s->id);
                GMCPEmit(d, "DDMap.Reset", body);
        }
        map_signoff(p);
        UpdateGMCPString(d, GMCP_ROOM_MAP, "");
        pilot_reply(d, "stopped");
}

void map_policy_changed(bool redraw)
{
        for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next)
        {
                protocol_t *p = d->pProtocol;
                if (!p || !*p->pilot_owner)
                        continue;
                if (!map_admitted(d) || strcmp(d->character->pcdata->char_id, p->pilot_owner))
                        stop_pilot(d);
                else if (redraw && p->pilot_active)
                {
                        /* Stop travel immediately, even behind a slow snapshot. */
                        pilot_reply(d, "refresh");
                        map_disconnect(p);
                        UpdateGMCPString(d, GMCP_ROOM_MAP, "");
                        p->bGMCPUpdatePackage[GMCP_ROOM] = true;
                }
        }
}

static bool eligible(DESCRIPTOR_DATA *d)
{
        CHAR_DATA *ch = d->character;
        if (d->descriptor < 0 || d->connected != CON_PLAYING || d->original
            || !ch || ch->desc != d || IS_NPC(ch) || ch->deleted || !ch->pcdata
            || !ch->in_room || ch->in_room->vnum == ROOM_VNUM_LIMBO)
                return FALSE;
        PC_DATA *pc = ch->pcdata;
        return pc->entered_world && !pc->map_blocked && !pc->switched
            && (IS_IMMORTAL(ch) || !pc->test_history) && can_observe_room(ch);
}

bool map_previewing(const CHAR_DATA *ch)
{
        DESCRIPTOR_DATA *d = ch ? ch->desc : NULL;
        SESSION *s = d && d->pProtocol ? d->pProtocol->maps : NULL;
        return s && s->preview && !s->invalid && s->owner == ch && d->character == ch
            && map_authorized(d) && eligible(d) && IS_IMMORTAL(d->character) && !ch->pcdata->test_history;
}

/* Only describe the visible room. A silent map stream can also mean
 * that the current drawing is still waiting its turn. */
void map_room_hint(DESCRIPTOR_DATA *d)
{
        if (!map_authorized(d))
        {
                UpdateGMCPString(d, GMCP_ROOM_MAP, "");
                return;
        }
        const char *value = "\"mode\":\"excluded\"";
        char fields[160];
        if (eligible(d) && !map_restricted(d->character->in_room->area))
        {
                ROOM_INDEX_DATA *room = d->character->in_room;
                if (!room->area->layout && room_generation(room))
                {
                        snprintf(fields, sizeof fields, "\"mode\":\"local\",\"area\":\"%s\",\"generation\":%d",
                                 room->area->layout_key, room_generation(room));
                        value = fields;
                }
                else if (exploration_mapped(d->character, room) || (map_previewing(d->character) && room_generation(room)))
                {
                        snprintf(fields, sizeof fields,
                                 "\"mode\":\"managed\",\"area\":\"%s\",\"generation\":%d",
                                 room->area->layout_key, room_layout(room)->generation);
                        value = fields;
                }
        }
        UpdateGMCPString(d, GMCP_ROOM_MAP, value);
}

static bool matches(SESSION *s, CHAR_DATA *ch)
{
        return !s->invalid && s->owner == ch && s->test == !!ch->pcdata->test_history
            && (!s->preview || (IS_IMMORTAL(ch) && !s->test))
            && s->temporary == (s->preview || s->test || !ch->pcdata->id_saved);
}

static bool digest(char out[33], const char *prefix, const char *name)
{
        unsigned char hash[EVP_MAX_MD_SIZE];
        unsigned n;
        EVP_MD_CTX *ctx = EVP_MD_CTX_new();
        bool ok = ctx && EVP_DigestInit_ex(ctx, EVP_sha256(), NULL) == 1
            && EVP_DigestUpdate(ctx, prefix, strlen(prefix) + 1) == 1
            && EVP_DigestUpdate(ctx, name, strlen(name)) == 1
            && EVP_DigestFinal_ex(ctx, hash, &n) == 1 && n >= 16;
        EVP_MD_CTX_free(ctx);
        if (ok)
                for (int i = 0; i < 16; ++i)
                        snprintf(out + 2*i, 3, "%02x", hash[i]);
        return ok;
}

static bool identity(SESSION *s, CHAR_DATA *ch)
{
        /* Copies of the live files on a development machine must not
         * select the live cache. Pin the instance across host moves. */
        extern int mudport;
        const char *instance = getenv("DD4_MAP_INSTANCE");
        char host[256], path[4096], fallback[4400], prefix[64];
        if (!instance || !*instance)
        {
                if (gethostname(host, sizeof host) || !getcwd(path, sizeof path))
                        return FALSE;
                host[sizeof host - 1] = 0;
                snprintf(fallback, sizeof fallback, "%s:%d:%s", host, mudport, path);
                instance = fallback;
        }
        snprintf(prefix, sizeof prefix, "DDMap/world/%u", (unsigned)DD4_WORLD_ID);
        s->owner = ch;
        s->test = ch->pcdata->test_history != NULL;
        s->temporary = s->test || s->preview || !ch->pcdata->id_saved;
        if (!map_token(s->id) || !digest(s->world, prefix, instance))
                return FALSE;
        if (s->temporary)
                return map_token(s->cache);
        const char *id = ch->pcdata->char_id;
        snprintf(prefix, sizeof prefix, "DDMap/character/%s", s->world);
        return strlen(id) == 32 && digest(s->cache, prefix, id);
}

static void finish(SESSION *s, bool accepted)
{
        TRACK *t = s->sending;
        if (accepted && t)
        {
                free(t->confirmed.mask);
                t->confirmed = s->active->view;
                s->active->view.mask = NULL;
                t->uncertain = t->repairing = FALSE;
        }
        else if (t)
                t->uncertain = TRUE;
        else if (accepted && s->dirty)
                s->refresh = s->active->area;
        map_release(s->active);
        s->active = NULL;
        s->sending = NULL;
        s->dirty = s->waiting = s->repeated = s->obsolete = FALSE;
        s->next = s->waited = 0;
}

/* A receipt identifies only an area the server already offered. A bad
 * replacement needs an explicit Get, never an automatic repair loop. */
static void repair(SESSION *s, const char *id)
{
        TRACK *t = NULL;
        if (s->active && s->sending && !strcmp(id, s->active->id))
        {
                t = s->sending;
                finish(s, FALSE);
        }
        else
                for (unsigned i = 0; i < MAP_MAX_AREAS; ++i)
                        if (s->areas[i] && !strcmp(id, s->areas[i]->confirmed.id))
                        {
                                t = s->areas[i];
                                break;
                        }
        if (t && !t->repairing)
        {
                t->repairing = t->pending.full = s->pending = TRUE;
                if (t == s->sending)
                        s->obsolete = TRUE;
        }
}

/* Requests are small flat JSON objects. Accept either field order and
 * ordinary JSON whitespace, but no extra fields, nesting or duplicates. */
static const char *space(const char *p)
{
        return p + strspn(p, " \t\r\n");
}

static bool fields(const char *p, char session[33], char id[33], char handle[65])
{
        if (*p++ != '{')
                return FALSE;
        p = space(p);
        for (int i = 0; *p != '}'; ++i)
        {
                if (i)
                {
                        if (*p++ != ',')
                                return FALSE;
                        p = space(p);
                }
                char *field;
                if (!strncmp(p, "\"session\"", 9))
                        field = session, p += 9;
                else if (!strncmp(p, "\"id\"", 4))
                        field = id, p += 4;
                else if (!strncmp(p, "\"handle\"", 8))
                        field = handle, p += 8;
                else
                        return FALSE;
                p = space(p);
                if (*field || *p != ':')
                        return FALSE;
                p = space(p + 1);
                if (*p++ != '"')
                        return FALSE;
                size_t n = strspn(p, "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-");
                if (!n || (field == handle ? n > 64 : n != 32) || p[n] != '"')
                        return FALSE;
                memcpy(field, p, n);
                field[n] = 0;
                p = space(p + n + 1);
        }
        return !*space(p + 1);
}

/* Advertising DDMap never starts a migration. An offer belongs to one
 * saved character on this connection and expires without opening a slot. */
static void pilot_request(DESCRIPTOR_DATA *d, const char *request)
{
        protocol_t *p = d->pProtocol;
        if (!p->bGMCP || !p->bGMCPSupport[GMCP_SUPPORT_DDMAP_PILOT])
                return;
        if (!strcmp(request, "\"off\""))
        {
                stop_pilot(d);
                return;
        }
        if (!map_admitted(d) || (*p->pilot_owner && strcmp(p->pilot_owner, d->character->pcdata->char_id)))
        {
                if (*p->pilot_owner)
                        stop_pilot(d);
                else
                        pilot_reply(d, "denied");
                return;
        }
        if (!strcmp(request, "\"status\""))
        {
                pilot_reply(d, map_authorized(d) ? "active" : "eligible");
                return;
        }
        if (!strcmp(request, "\"on\"") && !p->pilot_active && eligible(d)
            && !d->character->pcdata->test_history)
        {
                SESSION offer = {0};
                if (!identity(&offer, d->character))
                        return;
                strcpy(p->pilot_owner, d->character->pcdata->char_id);
                strcpy(p->pilot_offer, offer.id);
                p->pilot_until = current_time + 60;
                char body[224];
                snprintf(body, sizeof body, "{\"state\":\"offer\",\"world\":\"%s\",\"character\":\"%s\",\"token\":\"%s\"}",
                         offer.world, offer.cache, offer.id);
                GMCPEmit(d, "DDMap.Pilot", body);
                return;
        }
        char token[36];
        snprintf(token, sizeof token, "\"%s\"", p->pilot_offer);
        if (!p->pilot_active && *p->pilot_offer && !strcmp(request, token)
            && current_time < p->pilot_until && eligible(d) && !d->character->pcdata->test_history
            && !strcmp(p->pilot_owner, d->character->pcdata->char_id)
            && p->bGMCPSupport[GMCP_SUPPORT_DDMAP])
        {
                *p->pilot_offer = 0;
                p->pilot_active = TRUE;
                p->bGMCPUpdatePackage[GMCP_ROOM] = true;
                pilot_reply(d, "started");
        }
        else
                pilot_reply(d, "denied");
}

void map_request(DESCRIPTOR_DATA *d, const char *message)
{
        protocol_t *p = d->pProtocol;
        SESSION *s = p->maps;
        if (!strncmp(message, "DDMap.Pilot ", 12) && strlen(message) <= REQUEST_MAX)
        {
                pilot_request(d, message + 12);
                return;
        }
        if (!map_authorized(d)
            || !s || !s->ready || strlen(message) > REQUEST_MAX
            || !eligible(d) || !matches(s, d->character))
                return;
        char session[33] = "", id[33] = "", handle[65] = "";
        size_t n = strcspn(message, " \r\n\t");
        if (!fields(space(message + n), session, id, handle))
                return;
        if (n == 11 && !strncmp(message, "DDMap.Hello", n) && !*session && !*id && !*handle)
        {
                map_disconnect(p);
                p->bGMCPUpdatePackage[GMCP_ROOM] = true;
                return;
        }
        if (strcmp(session, s->id))
                return;
        bool show = n == 13 && !strncmp(message, "DDMap.ShowAll", n);
        bool hide = n == 13 && !strncmp(message, "DDMap.HideAll", n);
        if ((show || hide) && !*id && !*handle)
        {
                CHAR_DATA *ch = d->character;
                if (!IS_IMMORTAL(ch) || s->test)
                {
                        send_to_char("Show All is for immortals outside MAPTEST.\n\r", ch);
                        return;
                }
                if (show != s->preview)
                {
                        /* Retire the old view before issuing any new pages. */
                        s->start_preview = show;
                        s->invalid = TRUE;
                        p->bGMCPUpdatePackage[GMCP_ROOM] = true;
                }
                return;
        }
        if (*id)
        {
                if (s->incremental && !*handle && n == 12 && !strncmp(message, "DDMap.Repair", n))
                {
                        repair(s, id);
                        return;
                }
                if (!s->active || *handle || current_time >= s->deadline || strcmp(id, s->active->id))
                        return;
                if (n == 12 && !strncmp(message, "DDMap.Cancel", n))
                        finish(s, FALSE);
                else if (n == 9 && !strncmp(message, "DDMap.Ack", n) && s->waiting && !s->obsolete)
                        finish(s, TRUE);
                return;
        }
        if (s->request != IDLE)
                return;
        if (n == 10 && !strncmp(message, "DDMap.List", n) && !*handle
            && current_time >= s->next_list && (!s->active || s->active->area))
        {
                s->next_list = current_time + 1;
                s->request = LIST;
        }
        if (n == 9 && !strncmp(message, "DDMap.Get", n))
        {
                s->request = GET;
                s->requested = NULL;
                if (!*handle)
                        s->requested = d->character->in_room->area;
                else
                        for (unsigned i = 0; i < s->directory.count; ++i)
                                if (!strcmp(s->directory.items[i].id, handle))
                                        s->requested = s->directory.items[i].area;
                if (!map_available(s->requested))
                        s->request = UNAVAILABLE;
                else if (s->active && !s->active->delta && s->active->area == s->requested)
                        s->request = IDLE;
        }
}

static bool send_frame(DESCRIPTOR_DATA *d, const char *frame, int n)
{
        return n > 0 && n <= MAP_FRAME_MAX && write_map_frame(d, frame, n);
}

static bool work_due(const TRACK *t)
{
        return t && (t->pending.full || t->pending.sweep || t->pending.count);
}

static AREA_DATA *background(SESSION *s)
{
        if (s->pending)
        {
                for (unsigned i = 0; i < MAP_MAX_AREAS; ++i)
                {
                        unsigned slot = s->cursor;
                        s->cursor = (slot + 1) % MAP_MAX_AREAS;
                        if (s->introduced[slot])
                                return s->introduced[slot];
                        if (work_due(s->areas[slot]))
                                return s->areas[slot]->area;
                }
                s->pending = FALSE;
        }
        return NULL;
}

static bool start_transfer(SESSION *s, AREA_DATA *area, bool force)
{
        TRACK *t = NULL;
        if (area && s->incremental)
        {
                unsigned i = area->layout_slot;
                if (i >= MAP_MAX_AREAS)
                        return FALSE;
                s->introduced[i] = NULL;
                t = s->areas[i];
                if (!t)
                {
                        t = calloc(1, sizeof *t);
                        if (!t)
                                return FALSE;
                        s->areas[i] = t;
                        t->area = area;
                }
                if (force || t->uncertain)
                        t->pending.full = TRUE;
        }
        s->active = map_begin(area, t ? &t->confirmed : NULL, t ? &t->pending : NULL);
        if (t)
                t->pending = (MAP_WORK){0};
        if (!s->active)
        {
                if (t)
                        t->uncertain = TRUE;
                if (t && t->confirmed.mask)
                        s->withdrawn = t->area;
                return FALSE;
        }
        s->sending = t;
        s->deadline = current_time + TIMEOUT;
        return TRUE;
}

/* Stop queuing old pages before starting the area the player needs.
 * If its End crossed an Ack in transit, either copy might be on disk. */
static void interrupt(SESSION *s, bool resume)
{
        if (s->next)
                strcpy(s->expired, s->active->id);
        if (resume)
        {
                if (s->sending)
                        s->sending->pending.full = s->pending = TRUE;
                else if (s->active->area)
                        s->refresh = s->active->area;
                else if (!s->request)
                        s->request = LIST;
        }
        finish(s, FALSE);
}

static bool unavailable(SESSION *s, DESCRIPTOR_DATA *d)
{
        char frame[MAP_FRAME_MAX + 1];
        int n;
        if (s->withdrawn)
                n = snprintf(frame, sizeof frame, "%sDDMap.Unavailable {\"session\":\"%s\",\"area\":\"%s\"}%s",
                             iac_sb_gmcp, s->id, s->withdrawn->layout_key, iac_se);
        else
                n = snprintf(frame, sizeof frame, "%sDDMap.Unavailable {\"session\":\"%s\"}%s",
                             iac_sb_gmcp, s->id, iac_se);
        if (send_frame(d, frame, n))
        {
                s->failed = FALSE;
                s->withdrawn = NULL;
        }
        return TRUE;
}

static bool schedule(SESSION *s, TRACK *current)
{
        AREA_DATA *area;
        bool force = FALSE;
        if (s->incremental && (s->arrival || work_due(current)))
        {
                area = s->arrival ? s->arrival : current->area;
                if (s->request == GET && s->requested == area)
                {
                        s->request = IDLE;
                        force = TRUE;
                }
        }
        else if (s->request)
        {
                area = s->request == LIST ? NULL : s->requested;
                s->request = IDLE;
                force = TRUE;
        }
        else if (s->refresh || s->arrival)
                area = s->refresh ? s->refresh : s->arrival;
        else
        {
                area = background(s);
                if (!area)
                        return FALSE;
        }
        if (area == s->arrival)
                s->arrival = NULL;
        if (area == s->refresh)
                s->refresh = NULL;
        if (!start_transfer(s, area, force))
                s->failed = TRUE;
        return TRUE;
}

static bool transmit(SESSION *s, DESCRIPTOR_DATA *d)
{
        MAP_SNAPSHOT *a = s->active;
        char frame[MAP_FRAME_MAX + 1];
        int n;
        if (a->delta)
                n = snprintf(frame, sizeof frame, "%sDDMap.Delta {%s,\"data\":\"%s\",\"checksum\":%u}%s",
                             iac_sb_gmcp, a->header, a->pages[0], a->checksum, iac_se);
        else if (!s->next)
                n = snprintf(frame, sizeof frame, "%sDDMap.Begin {%s}%s", iac_sb_gmcp, a->header, iac_se);
        else if (s->next <= a->count)
        {
                if (!map_page(frame, a, s->id, s->next))
                {
                        s->invalid = TRUE;
                        return TRUE;
                }
                n = strlen(frame);
        }
        else
                n = snprintf(frame, sizeof frame, "%sDDMap.End {%s,\"checksum\":%u}%s",
                             iac_sb_gmcp, a->header, a->checksum, iac_se);
        if (send_frame(d, frame, n))
        {
                if (s->waiting)
                        s->repeated = TRUE;
                else
                {
                        s->deadline = current_time + TIMEOUT;
                        ++s->next;
                        s->waiting = a->delta || s->next > a->count + 1;
                }
        }
        return TRUE;
}

/* Spend one slot even when a socket stalls or building a copy fails. */
static bool serve(DESCRIPTOR_DATA *d, uint64_t stop)
{
        protocol_t *p = d->pProtocol;
        if (!map_authorized(d))
        {
                if (p && p->pilot_active)
                        stop_pilot(d);
                return FALSE;
        }
        SESSION *s = p->maps;
        CHAR_DATA *ch = d->character;
        char frame[MAP_FRAME_MAX + 1];
        int n;
        if (!eligible(d) || (s && !matches(s, ch)))
        {
                if (!s)
                        return FALSE;
                /* Revoke immediately. Hold only the old ID for notification. */
                if (!s->revoked)
                {
                        discard(s);
                        s->invalid = s->revoked = TRUE;
                }
                if (s->ready && d->connected == CON_PLAYING && (d->character == s->owner || d->original == s->owner))
                {
                        if (!d->map_writable)
                                return FALSE;
                        n = snprintf(frame, sizeof frame, "%sDDMap.Reset {\"session\":\"%s\"}%s",
                                     iac_sb_gmcp, s->id, iac_se);
                        if (!send_frame(d, frame, n))
                                return TRUE;
                }
                bool preview = s->start_preview && s->owner == ch && eligible(d)
                    && IS_IMMORTAL(ch) && !ch->pcdata->test_history;
                map_disconnect(p);
                if (preview)
                {
                        SESSION *fresh = calloc(1, sizeof *fresh);
                        if (fresh)
                        {
                                fresh->preview = TRUE;
                                fresh->incremental = p->bGMCPSupport[GMCP_SUPPORT_DDMAP_DELTA];
                                if (identity(fresh, ch))
                                        p->maps = fresh;
                                else
                                        free(fresh);
                        }
                }
                p->bGMCPUpdatePackage[GMCP_ROOM] = true;
                return TRUE;
        }
        if (s && s->active && current_time >= s->deadline)
        {
                /* A silent client must not start another full copy every
                 * 45 seconds. Free the bytes even if it still can't read. */
                interrupt(s, FALSE);
        }
        if (!d->map_writable || d->pending_output || d->outtop || d->write_failed)
                return FALSE;
        if (!s)
        {
                s = calloc(1, sizeof *s);
                if (!s || !identity(s, ch))
                {
                        free(s);
                        return TRUE;
                }
                s->incremental = p->bGMCPSupport[GMCP_SUPPORT_DDMAP_DELTA];
                p->maps = s;
        }
        if (!s->ready)
        {
                n = snprintf(frame, sizeof frame,
                             "%sDDMap.Ready {\"version\":1,\"world\":\"%s\",\"character\":\"%s\","
                             "\"session\":\"%s\",\"mode\":\"%s\",\"temporary\":%s,\"withdrawn\":%u}%s",
                             iac_sb_gmcp, s->world, s->cache, s->id, s->preview ? "preview" : s->test ? "test" : "player",
                             s->temporary ? "true" : "false", map_withdrawals(), iac_se);
                s->ready = send_frame(d, frame, n);
                return TRUE;
        }

        AREA_DATA *here = ch->in_room->area;
        TRACK *current = here->layout_slot < MAP_MAX_AREAS ? s->areas[here->layout_slot] : NULL;
        if (here != s->last)
        {
                s->arrival = s->last = NULL;
                if (map_available(here) && (exploration_mapped(ch, ch->in_room) || (s->preview && room_layout(ch->in_room) && room_generation(ch->in_room))))
                {
                        s->last = here;
                        if ((!s->active || s->active->area != here) &&
                            (!current || current->uncertain || !current->confirmed.mask))
                                s->arrival = here;
                }
        }
        if (s->active)
        {
                AREA_DATA *area = s->active->area;
                MAP_VIEW *view = &s->active->view;
                bool replaced = area && (!area->layout || area->layout != view->drawing
                                         || area->layout->revision != view->layout);
                bool urgent = s->incremental && area != here && (s->arrival ||
                              (s->waiting && s->repeated && work_due(current)));
                if (s->obsolete || replaced || urgent)
                        interrupt(s, TRUE);
        }
        if (*s->expired)
        {
                n = snprintf(frame, sizeof frame, "%sDDMap.Cancel {\"session\":\"%s\",\"id\":\"%s\"}%s",
                             iac_sb_gmcp, s->id, s->expired, iac_se);
                if (send_frame(d, frame, n))
                        *s->expired = 0;
                return TRUE;
        }
        if (s->waiting)
        {
                if (!s->incremental || s->repeated || ++s->waited < RETRY_PULSES)
                        return FALSE;
                return transmit(s, d);
        }
        if (!s->active)
        {
                if (s->request == UNAVAILABLE)
                {
                        s->request = IDLE;
                        s->failed = TRUE;
                }
                if (s->failed)
                        return unavailable(s, d);
                if (!schedule(s, current))
                        return FALSE;
                if (!s->active)
                        return unavailable(s, d);
        }
        if (!s->active->prepared)
        {
                TRACK *t = s->sending;
                MAP_RESULT result = map_prepare(s->active, ch, s->id, &s->directory,
                                                t ? &t->confirmed : NULL, stop);
                if (result == MORE_WORK)
                        return TRUE;
                if (result == UNCHANGED)
                {
                        /* Hidden edits and public walks need no new receipt. */
                        s->sending = NULL;
                        finish(s, FALSE);
                        return TRUE;
                }
                if (result == REPLACE)
                {
                        interrupt(s, TRUE);
                        return TRUE;
                }
                if (result == FAILED)
                {
                        if (t && t->confirmed.mask)
                                s->withdrawn = t->area;
                        finish(s, FALSE);
                        s->failed = TRUE;
                        return unavailable(s, d);
                }
        }
        return transmit(s, d);
}

void map_pulse(void)
{
        /* Remember a socket number, never a pointer to a closed descriptor. */
        static int cursor = -1;
        DESCRIPTOR_DATA *first = descriptor_list;
        for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next)
                if (d->descriptor == cursor)
                {
                        first = d;
                        break;
                }
        if (!first)
                return;
        uint64_t stop = map_clock() + PREP_US;
        unsigned slots = FRAME_BUDGET;
        DESCRIPTOR_DATA *d = first;
        do
        {
                if (serve(d, stop))
                        --slots;
                d = d->next ? d->next : descriptor_list;
        } while (d != first && slots && map_clock() < stop);
        cursor = d->descriptor;
}
