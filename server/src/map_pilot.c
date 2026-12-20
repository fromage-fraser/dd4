/* Pilot permissions live outside the published trees. Only the game
 * writes this file. Names help staff revoke a grant after logout. */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "exploration.h"
#include "layout.h"
#include "map_sync.h"
#include "save_files.h"

#define POLICY "../map-pilot.conf"
#define LIMIT 32
#define KEYS 5
static const char *const keys[KEYS] = {"school", "midgaard", "gloomy", "lemmings", "abyss"};
extern AREA_DATA *area_first;

typedef struct { char name[33], id[33]; } MEMBER;
typedef struct
{
        unsigned revision, record, deliver, areas, count;
        MEMBER members[LIMIT];
} POLICY_DATA;

static POLICY_DATA policy = {.record = 1};
static bool forced, damaged;
static unsigned errors;
static const char *last_error = "none";

static void problem(const char *message)
{
        ++errors;
        last_error = message;
        log_stringf("Map pilot: %s", message);
}

void map_checkpoint_error(void)
{
        problem("Discovery checkpoint failed. Dirty records retained for retry.");
}

static bool valid(const MEMBER *m)
{
        return *m->name && strspn(m->name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") == strlen(m->name)
            && strlen(m->id) == 32 && strspn(m->id, "0123456789abcdef") == 32 && strspn(m->id, "0") < 32;
}

static int member(const POLICY_DATA *p, const char *name, const char *id)
{
        for (unsigned i = 0; i < p->count; ++i)
                if ((name && !strcasecmp(name, p->members[i].name)) || (id && !strcmp(id, p->members[i].id)))
                        return (int)i;
        return -1;
}

static size_t encode(const POLICY_DATA *p, char data[4096])
{
        int n = snprintf(data, 4096, "DDMAP1 %u %u %u %u %u\n",
                         p->revision, p->record, p->deliver, p->areas, p->count);
        for (unsigned i = 0; i < p->count; ++i)
                n += snprintf(data + n, 4096 - n, "%s %s\n", p->members[i].name, p->members[i].id);
        return n + snprintf(data + n, 4096 - n, "END\n");
}

static bool decode(const char *data, size_t size, POLICY_DATA *p)
{
        int pos = 0;
        if (sscanf(data, "DDMAP1 %9u %1u %1u %2u %2u\n%n", &p->revision, &p->record,
                   &p->deliver, &p->areas, &p->count, &pos) != 5 || !p->revision
            || p->record > 1 || p->deliver > 1 || p->areas >= (1u << KEYS) || p->count > LIMIT)
                return FALSE;
        unsigned count = p->count;
        p->count = 0;
        while (p->count < count)
        {
                MEMBER *m = &p->members[p->count];
                int n = 0;
                if (sscanf(data + pos, "%32s %32s\n%n", m->name, m->id, &n) != 2
                    || !valid(m) || member(p, m->name, m->id) >= 0)
                        return FALSE;
                ++p->count;
                pos += n;
        }
        char check[4096];
        return encode(p, check) == size && !memcmp(data, check, size);
}

void map_policy_load(void)
{
        struct stat st;
        const char *override = getenv("DD4_MAP_DELIVERY_OFF");
        forced = override && *override && strcmp(override, "0");
        damaged = FALSE;
        policy = (POLICY_DATA){.record = 1};
        if (lstat(POLICY, &st) != 0)
        {
                if (errno == ENOENT)
                        return;
        }
        else if (S_ISREG(st.st_mode) && st.st_uid == geteuid() && !(st.st_mode & 077))
        {
                FILE *fp = fopen(POLICY, "rb");
                if (fp)
                {
                        char data[4097];
                        size_t size = fread(data, 1, sizeof data - 1, fp);
                        data[size] = 0;
                        bool ok = !ferror(fp) && feof(fp);
                        POLICY_DATA parsed = {0};
                        if (!fclose(fp) && ok && decode(data, size, &parsed))
                        {
                                policy = parsed;
                                return;
                        }
                }
        }
        damaged = TRUE;
        policy.record = 0;
        problem("Invalid or unreadable policy. Recording and delivery paused. Repair and restart.");
}

bool map_recording(void)
{
        return policy.record;
}

static int index_of(const char *key)
{
        for (int i = 0; i < KEYS; ++i)
                if (!strcmp(key, keys[i]))
                        return i;
        return -1;
}

static AREA_DATA *lookup(int i)
{
        for (AREA_DATA *a = area_first; a; a = a->next)
                if (!strcmp(a->layout_key, keys[i]))
                        return a;
        return NULL;
}

bool map_available(const AREA_DATA *a)
{
        int i = a ? index_of(a->layout_key) : -1;
        return i >= 0 && (policy.areas & (1u << i)) && a->layout;
}

bool map_restricted(const AREA_DATA *a)
{
        return a && (a->layout || index_of(a->layout_key) >= 0) && !map_available(a);
}

/* The five fixed pilot slots are public. This contains no room data or
 * discovery information, even for a character who knows no areas yet. */
unsigned map_withdrawals(void)
{
        unsigned mask = 0;
        for (int i = 0; i < KEYS; ++i)
                if (!map_available(lookup(i)))
                        mask |= 1u << i;
        return mask;
}

bool map_admitted(const DESCRIPTOR_DATA *d)
{
        CHAR_DATA *ch = d->character;
        return !forced && policy.deliver && d->connected == CON_PLAYING && !d->original
            && ch && !IS_NPC(ch) && ch->desc == d && !ch->deleted && ch->pcdata
            && ch->pcdata->entered_world && !ch->pcdata->map_blocked && !ch->pcdata->switched
            && ch->pcdata->id_saved && member(&policy, NULL, ch->pcdata->char_id) >= 0;
}

static void status(CHAR_DATA *ch)
{
        char msg[512];
        unsigned active = 0;
        for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next)
                if (d->pProtocol && map_authorized(d))
                        ++active;
        snprintf(msg, sizeof msg, "Map policy %u. Recording %s. Delivery %s%s. Active %u. Errors %u. Last %s.\n\r",
                 policy.revision, policy.record ? "on" : "off", policy.deliver ? "pilot" : "off",
                 forced ? " (forced off)" : "", active, errors, last_error);
        send_to_char(msg, ch);
        for (int i = 0; i < KEYS; ++i)
        {
                AREA_DATA *a = lookup(i);
                snprintf(msg, sizeof msg, "  %s  revision %d  %s\n\r", keys[i],
                         a && a->layout ? a->layout->revision : 0,
                         map_available(a) ? "enabled" : policy.areas & (1u << i) ? "unavailable" : "off");
                send_to_char(msg, ch);
        }
        send_to_char(policy.count ? "Allowed" : "No characters allowed", ch);
        for (unsigned i = 0; i < policy.count; ++i)
        {
                send_to_char(" ", ch);
                send_to_char(policy.members[i].name, ch);
        }
        send_to_char(".\n\r", ch);
}

void do_mapcontrol(CHAR_DATA *ch, char *argument)
{
        if (IS_NPC(ch) || !ch->desc || ch->desc->original || get_trust(ch) < L_SEN)
                return;
        char op[MAX_INPUT_LENGTH], key[MAX_INPUT_LENGTH], val[MAX_INPUT_LENGTH];
        argument = one_argument(argument, op);
        argument = one_argument(argument, key);
        argument = one_argument(argument, val);
        if (*argument)
                goto usage;
        if ((!*op || !strcmp(op, "status")) && !*key)
        {
                status(ch);
                return;
        }
        if (damaged)
        {
                send_to_char("Repair the private map policy and restart first.\n\r", ch);
                return;
        }
        POLICY_DATA next = policy;
        if (!strcmp(op, "area"))
        {
                int i = index_of(key);
                if (i < 0 || (strcmp(val, "on") && strcmp(val, "off")))
                        goto usage;
                if (!strcmp(val, "on"))
                {
                        AREA_DATA *a = lookup(i);
                        if (!a || !a->layout)
                        {
                                send_to_char("That drawing didn't load.\n\r", ch);
                                return;
                        }
                        next.areas |= 1u << i;
                }
                else
                        next.areas &= ~(1u << i);
        }
        else if (!*key || *val)
                goto usage;
        else if (!strcmp(op, "record") && (!strcmp(key, "off") || !strcmp(key, "on")))
                next.record = !strcmp(key, "on");
        else if (!strcmp(op, "delivery") && (!strcmp(key, "off") || !strcmp(key, "pilot")))
                next.deliver = !strcmp(key, "pilot");
        else if (!strcmp(op, "allow"))
        {
                CHAR_DATA *target = NULL;
                for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next)
                        if (d->connected == CON_PLAYING && !d->original && d->character
                            && !IS_NPC(d->character) && !strcasecmp(d->character->name, key))
                                target = d->character;
                if (!target || target->deleted || !target->pcdata || !target->pcdata->entered_world
                    || !target->pcdata->id_saved || target->pcdata->map_blocked || strlen(target->name) > 32)
                {
                        send_to_char("Choose a connected character with a normally saved ID.\n\r", ch);
                        return;
                }
                if (next.count >= LIMIT || member(&next, key, target->pcdata->char_id) >= 0)
                {
                        send_to_char("List full or already listed. Revoke the old entry first.\n\r", ch);
                        return;
                }
                MEMBER *m = &next.members[next.count++];
                strcpy(m->name, target->name);
                strcpy(m->id, target->pcdata->char_id);
        }
        else if (!strcmp(op, "revoke"))
        {
                int i = member(&next, key, NULL);
                if (i < 0)
                {
                        send_to_char("That name isn't on the list.\n\r", ch);
                        return;
                }
                next.members[i] = next.members[--next.count];
        }
        else
                goto usage;

        if (policy.record && !next.record)
                for (CHAR_DATA *v = char_list; v; v = v->next)
                        if (!IS_NPC(v) && v->pcdata && !exploration_save(v))
                        {
                                send_to_char("A discovery save needs a retry. See the log.\n\r", ch);
                        }

        if (!next.record)
                for (CHAR_DATA *v = char_list; v; v = v->next)
                        if (!IS_NPC(v) && v->pcdata && !v->pcdata->test_history)
                                v->pcdata->unseen_arrival = NULL;

        char data[4096];
        ++next.revision;
        size_t n = encode(&next, data);
        POLICY_DATA check = {0};
        if (!decode(data, n, &check) || !store_map(POLICY, (unsigned char *)data, n, FALSE))
        {
                /* An emergency stop must still work on a full disk. */
                forced = TRUE;
                if (!next.record)
                        policy.record = 0;
                problem("Cannot save policy. Delivery forced off until restart. Check disk before restarting.");
                send_to_char(last_error, ch);
                send_to_char("\n\r", ch);
                map_policy_changed(FALSE);
                return;
        }
        bool redraw = policy.areas != next.areas;
        policy = next;
        map_policy_changed(redraw);
        status(ch);
        return;
usage:
        send_to_char("Mapcontrol status | record on/off | delivery off/pilot | allow/revoke <name> | area <key> on/off\n\r", ch);
}
