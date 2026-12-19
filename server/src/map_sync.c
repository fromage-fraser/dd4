/* DDMap 1 runs after ordinary traffic. The read path can ask for work,
 * but only the game loop can build or send a snapshot. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <openssl/evp.h>
#include "exploration.h"
#include "map_snapshot.h"

#define REQUEST_MAX 192
#define FRAME_BUDGET 8
#define TIMEOUT 45

typedef enum { IDLE, LIST, GET, UNAVAILABLE } REQUEST;
typedef struct map_session
{
        CHAR_DATA *owner;
        char id[33], cache[33], world[33], expired[33];
        bool test, temporary, ready, invalid, dirty, waiting;
        MAP_DIRECTORY directory;
        MAP_SNAPSHOT *active;
        unsigned next;
        time_t deadline;
        AREA_DATA *last, *arrival, *refresh;
        REQUEST request;
        AREA_DATA *requested;
} SESSION;

void map_disconnect(protocol_t *p)
{
        SESSION *s = p->maps;
        if (s)
        {
                free(s->directory.items);
                map_release(s->active);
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
                s->invalid = TRUE;
}

/* Discovery only marks a pending copy for refresh. Never walk a layout
 * or call the socket code from a movement or observation hook. */
void map_changed(CHAR_DATA *ch, AREA_DATA *area)
{
        SESSION *s = session_of(ch);
        if (s && s->active && s->active->area == area)
                s->dirty = TRUE;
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
            && (!!IS_IMMORTAL(ch) == !!pc->test_history) && can_observe_room(ch);
}

static bool matches(SESSION *s, CHAR_DATA *ch)
{
        return !s->invalid && s->owner == ch && s->test == !!ch->pcdata->test_history
            && s->temporary == (s->test || !ch->pcdata->id_saved);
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
        s->temporary = s->test || !ch->pcdata->id_saved;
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
        if (accepted && s->dirty)
                s->refresh = s->active->area;
        map_release(s->active);
        s->active = NULL;
        s->dirty = s->waiting = FALSE;
        s->next = 0;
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

void map_request(DESCRIPTOR_DATA *d, const char *message)
{
        protocol_t *p = d->pProtocol;
        SESSION *s = p->maps;
        if (!p->bGMCP || !p->bGMCPSupport[GMCP_SUPPORT_DDMAP]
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
                return;
        }
        if (strcmp(session, s->id))
                return;
        if (*id)
        {
                if (!s->active || *handle || current_time >= s->deadline || strcmp(id, s->active->id))
                        return;
                if (n == 12 && !strncmp(message, "DDMap.Cancel", n))
                        finish(s, FALSE);
                else if (n == 9 && !strncmp(message, "DDMap.Ack", n) && s->waiting)
                        finish(s, TRUE);
                return;
        }
        if (s->request != IDLE)
                return;
        if (n == 10 && !strncmp(message, "DDMap.List", n) && !*handle)
                s->request = LIST;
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
                if (!s->requested)
                        s->request = UNAVAILABLE;
        }
}

static bool send_frame(DESCRIPTOR_DATA *d, const char *frame, int n)
{
        return n > 0 && n <= MAP_FRAME_MAX && write_map_frame(d, frame, n);
}

/* Spend one slot even when a socket stalls or building a copy fails. */
static bool serve(DESCRIPTOR_DATA *d)
{
        protocol_t *p = d->pProtocol;
        if (!p || !p->bGMCP || !p->bGMCPSupport[GMCP_SUPPORT_DDMAP])
                return FALSE;
        SESSION *s = p->maps;
        CHAR_DATA *ch = d->character;
        char frame[MAP_FRAME_MAX + 1];
        int n;
        if (!eligible(d) || (s && !matches(s, ch)))
        {
                if (!s)
                        return FALSE;
                /* Revoke immediately. Hold only the old ID for notification. */
                if (!s->invalid || s->active || s->directory.items)
                {
                        finish(s, FALSE);
                        free(s->directory.items);
                        s->directory = (MAP_DIRECTORY){0};
                        s->invalid = TRUE;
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
                map_disconnect(p);
                return TRUE;
        }
        if (s && s->active && current_time >= s->deadline)
        {
                /* A silent client must not start another full copy every
                 * 45 seconds. Free the bytes even if it still can't read. */
                strcpy(s->expired, s->active->id);
                finish(s, FALSE);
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
                p->maps = s;
        }
        if (!s->ready)
        {
                n = snprintf(frame, sizeof frame,
                             "%sDDMap.Ready {\"version\":1,\"world\":\"%s\",\"character\":\"%s\","
                             "\"session\":\"%s\",\"mode\":\"%s\",\"temporary\":%s}%s",
                             iac_sb_gmcp, s->world, s->cache, s->id, s->test ? "test" : "player",
                             s->temporary ? "true" : "false", iac_se);
                s->ready = send_frame(d, frame, n);
                return TRUE;
        }

        if (*s->expired)
        {
                n = snprintf(frame, sizeof frame, "%sDDMap.Cancel {\"session\":\"%s\",\"id\":\"%s\"}%s",
                             iac_sb_gmcp, s->id, s->expired, iac_se);
                if (send_frame(d, frame, n))
                        *s->expired = 0;
                return TRUE;
        }

        AREA_DATA *here = ch->in_room->area;
        if (here != s->last)
        {
                s->arrival = NULL;
                s->last = NULL;
                if (exploration_mapped(ch, ch->in_room))
                {
                        s->last = here;
                        if (!s->active || s->active->area != here)
                                s->arrival = here;
                }
        }
        if (s->waiting)
                return FALSE;
        if (!s->active)
        {
                if (!s->request && !s->refresh && !s->arrival)
                        return FALSE;
                if (s->request != UNAVAILABLE)
                {
                        AREA_DATA *area = s->request == LIST ? NULL : s->request == GET ? s->requested
                                        : s->refresh ? s->refresh : s->arrival;
                        if (area == s->arrival)
                                s->arrival = NULL;
                        if (area == s->refresh)
                                s->refresh = NULL;
                        s->active = map_snapshot(ch, area, s->id, &s->directory);
                        s->request = s->active ? IDLE : UNAVAILABLE;
                        s->deadline = current_time + TIMEOUT;
                }
                if (!s->active)
                {
                        n = snprintf(frame, sizeof frame, "%sDDMap.Unavailable {\"session\":\"%s\"}%s",
                                     iac_sb_gmcp, s->id, iac_se);
                        if (send_frame(d, frame, n))
                                s->request = IDLE;
                        return TRUE;
                }
        }

        MAP_SNAPSHOT *a = s->active;
        if (!s->next)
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
                s->deadline = current_time + TIMEOUT;
                if (s->next++ > a->count)
                        s->waiting = TRUE;
        }
        return TRUE;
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
        unsigned slots = FRAME_BUDGET;
        DESCRIPTOR_DATA *d = first;
        do
        {
                if (serve(d))
                        --slots;
                d = d->next ? d->next : descriptor_list;
        } while (d != first && slots);
        cursor = d->descriptor;
}
