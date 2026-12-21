/* A draft can sit on disk for weeks before a builder publishes it.
 * Never use a slot number as an identity across boots. */
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "exploration.h"
#include "layout.h"
#include "map_snapshot.h"
#include "save_files.h"

#define POLICY "../map-pilot.conf"
#define LIMIT 32
#define LEGACY 5
#define CAP (512 + 68 * LIMIT + 148 * MAP_MAX_AREAS)
static const char *const keys[LEGACY] = {"school", "midgaard", "gloomy", "lemmings", "abyss"};
extern AREA_DATA *area_first;

typedef struct { char name[33], id[33]; } MEMBER;
typedef struct {
        char key[65], fingerprint[65];
        int revision;
        unsigned enabled;
} APPROVAL;
typedef struct {
        unsigned revision, record, deliver, count, used;
        MEMBER members[LIMIT];
        APPROVAL items[MAP_MAX_AREAS];
} POLICY_DATA;

/* Only the main thread reads or changes this small registry. */
static POLICY_DATA policy = {.record = 1}, draft, check;
static char data[CAP], canonical[CAP];
static bool forced, damaged, extended, general_allowed;
static const char *const modes[]={"off","pilot","auto","general"};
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
        map_fault(TRUE);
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

static int legacy(const char *k)
{
        for (int i = 0; i < LEGACY; ++i)
                if (!strcmp(keys[i], k))
                        return i;
        return -1;
}

static AREA_DATA *lookup(const char *k)
{
        for (AREA_DATA *a = area_first; a; a = a->next)
                if (*k && a->layout_slot < MAP_MAX_AREAS && !strcmp(k, a->layout_key))
                        return a;
        return NULL;
}

static APPROVAL *find(POLICY_DATA *p, const char *k)
{
        for (unsigned i = 0; i < p->used; ++i)
                if (!strcmp(p->items[i].key, k))
                        return &p->items[i];
        return NULL;
}

static bool matches(const AREA_LAYOUT *map, const APPROVAL *r)
{
        return map && r && map->revision == r->revision && !strcmp(map->fingerprint, r->fingerprint);
}

/* A missing published map stays restricted. A never-published one
 * remains local, even when it has a perfectly good candidate. */
static void bind_maps(void)
{
        extended = FALSE;
        for (unsigned i = 0; i < policy.used; ++i)
                if (legacy(policy.items[i].key) < 0)
                        extended = TRUE;
        for (AREA_DATA *a = area_first; a; a = a->next)
        {
                APPROVAL *r = find(&policy, a->layout_key);
                a->layout = matches(a->installed,r) ? a->installed :
                            matches(a->candidate,r) ? a->candidate : NULL;
                a->layout_held = damaged || (r && (!r->enabled || !a->layout));
        }
}

bool map_requires_access(void) { return extended; }
bool map_available(const AREA_DATA *a) { return a && a->layout && !a->layout_held; }
bool map_restricted(const AREA_DATA *a) { return a && a->layout_held; }
bool map_recording(void) { return policy.record; }

unsigned map_withdrawals(void)
{
        unsigned mask = 0;
        for (int i = 0; i < LEGACY; ++i)
                if (!map_available(lookup(keys[i])))
                        mask |= 1u << i;
        return mask;
}

static bool valid_key(const char *k)
{
        return *k && strspn(k, "abcdefghijklmnopqrstuvwxyz0123456789_-") == strlen(k);
}

static void approve(APPROVAL *r, const char *key, const AREA_LAYOUT *m, unsigned enabled)
{
        strcpy(r->key, key);
        r->enabled = enabled;
        r->revision = m ? m->revision : 0;
        strcpy(r->fingerprint, m ? m->fingerprint : "-");
}

/* A canonical round trip rejects extra fields, embedded NULs, malformed
 * numbers and truncated lines. Keep the original five positions for v1. */
static size_t encode(const POLICY_DATA *p, char *dst, int mask)
{
        size_t n = 0;
#define ADD(...) do { int wrote = snprintf(dst+n, CAP-n, __VA_ARGS__); \
        if (wrote < 0 || (size_t)wrote >= CAP-n) return 0; \
        n += (size_t)wrote; } while (0)
        if (mask >= 0)
                ADD("DDMAP1 %u %u %u %d %u\n", p->revision,p->record,p->deliver,mask,p->count);
        else
                ADD("DDMAP%u %u %u %u %u %u\n", p->deliver>=MAP_AUTO ? 3u:2u, p->revision,p->record,p->deliver,p->count,p->used);
        for (unsigned i = 0; i < p->count; ++i)
                ADD("%s %s\n", p->members[i].name,p->members[i].id);
        if (mask < 0)
                for (unsigned i = 0; i < p->used; ++i)
                {
                        const APPROVAL *r = &p->items[i];
                        ADD("%s %u %d %s\n", r->key,r->enabled,r->revision,r->fingerprint);
                }
        ADD("END\n");
#undef ADD
        return n;
}

static bool decode(const char *bytes, size_t size, POLICY_DATA *p, bool *old)
{
        memset(p, 0, sizeof *p);
        int pos = 0, mask = -1;
        unsigned count = 0, used = 0;
        *old = !strncmp(bytes,"DDMAP1 ",7);
        if (*old)
        {
                if (sscanf(bytes,"DDMAP1 %9u %1u %1u %2d %2u\n%n",
                           &p->revision,&p->record,&p->deliver,&mask,&count,&pos)!=5 ||
                    mask < 0 || mask >= (1 << LEGACY))
                        return FALSE;
        }
        else if (sscanf(bytes, !strncmp(bytes,"DDMAP3 ",7) ? "DDMAP3 %9u %1u %1u %2u %3u\n%n" : "DDMAP2 %9u %1u %1u %2u %3u\n%n",
                        &p->revision,&p->record,&p->deliver,&count,&used,&pos)!=5)
                return FALSE;
        if (!p->revision || p->revision > 999999999 || p->record>1 || p->deliver>(*old ? MAP_PILOT : MAP_GENERAL) ||
            count>LIMIT || used>MAP_MAX_AREAS)
                return FALSE;
        for (; p->count < count; ++p->count)
        {
                MEMBER *m = &p->members[p->count];
                int n = 0;
                if (sscanf(bytes+pos,"%32s %32s\n%n",m->name,m->id,&n)!=2 || !valid(m)
                    || member(p,m->name,m->id)>=0)
                        return FALSE;
                pos += n;
        }
        for (; p->used < used; ++p->used)
        {
                APPROVAL *r = &p->items[p->used];
                int n = 0;
                long long rev;
                if (sscanf(bytes+pos,"%64s %1u %10lld %64s\n%n",r->key,&r->enabled,&rev,r->fingerprint,&n)!=4
                    || !valid_key(r->key) || find(p,r->key) || r->enabled>1 || rev<0 || rev>INT_MAX)
                        return FALSE;
                if (rev ? (strlen(r->fingerprint)!=64 || strspn(r->fingerprint,"0123456789abcdef")!=64)
                        : strcmp(r->fingerprint,"-")!=0)
                        return FALSE;
                r->revision = (int)rev;
                pos += n;
        }
        if (!size || encode(p,canonical,mask)!=size || memcmp(bytes,canonical,size))
                return FALSE;
        if (*old)
                for (int i=0; i<LEGACY; ++i)
                {
                        AREA_DATA *a=lookup(keys[i]);
                        approve(&p->items[p->used++],keys[i],a ? a->installed : NULL,(mask >> i)&1);
                }
        return TRUE;
}

static bool persist(const POLICY_DATA *p)
{
        bool old;
        size_t n = encode(p,data,-1);
        return n && decode(data,n,&check,&old) && !old
            && store_map(POLICY,(const unsigned char *)data,n,FALSE);
}

void map_policy_load(void)
{
        struct stat st;
        const char *override = getenv("DD4_MAP_DELIVERY_OFF");
        forced = override && *override && strcmp(override,"0");
        const char *general = getenv("DD4_MAP_ALLOW_GENERAL");
        general_allowed = general && !strcmp(general,"1");
        damaged = FALSE;
        memset(&policy,0,sizeof policy);
        policy.record = 1;
        bool ok = FALSE, old = FALSE;
        if (lstat(POLICY,&st)!=0)
                ok = errno == ENOENT;
        else if (S_ISREG(st.st_mode) && st.st_uid==geteuid() && !(st.st_mode & 077))
        {
                FILE *fp=fopen(POLICY,"rb");
                if (fp)
                {
                        size_t size=fread(data,1,CAP-1,fp);
                        data[size]=0;
                        bool read_ok=feof(fp) && !ferror(fp);
                        if (!fclose(fp) && read_ok && decode(data,size,&draft,&old))
                        {
                                /* Preserve the exact legacy file before the first rewrite. */
                                ok = !old || (store_map(POLICY ".v1",(const unsigned char *)data,size,FALSE)
                                              && persist(&draft));
                                if (ok)
                                        policy = draft;
                        }
                }
        }
        if (!layout_catalog_ready())
        {
                forced = TRUE;
                map_fault(FALSE);
                problem("Check room identities and area keys. Delivery needs at most 512 distinct room areas.");
        }
        if (!ok)
        {
                damaged = TRUE;
                policy.record = 0;
                map_fault(FALSE);
                problem("Invalid or unreadable policy. Recording and delivery paused. Repair and restart.");
        }
        bind_maps();
        for (unsigned i = 0; i < policy.used; ++i)
                if (policy.items[i].enabled && !map_available(lookup(policy.items[i].key)))
                        log_stringf("Map unavailable: %s r%d", policy.items[i].key,policy.items[i].revision);
}

unsigned map_delivery(void)
{
        if (forced || damaged || (policy.deliver==MAP_GENERAL && !general_allowed))
                return MAP_OFF;
        return policy.deliver;
}

bool map_admitted(const DESCRIPTOR_DATA *d)
{
        CHAR_DATA *ch = d->character;
        return map_delivery()!=MAP_OFF && d->connected == CON_PLAYING && !d->original
            && ch && !IS_NPC(ch) && ch->desc == d && !ch->deleted && ch->pcdata
            && ch->pcdata->entered_world && !ch->pcdata->map_blocked && !ch->pcdata->switched
            && ch->pcdata->id_saved && (member(&policy, NULL, ch->pcdata->char_id) >= 0
                || (map_delivery()==MAP_GENERAL && d->pProtocol && *d->pProtocol->auto_probe
                    && d->pProtocol->bGMCPSupport[GMCP_SUPPORT_DDMAP_AUTO]));
}

static const char *state_of(AREA_DATA *a, const APPROVAL *r)
{
        if (!r)
                return "local";
        if (!r->enabled)
                return "withdrawn";
        return map_available(a) ? "enabled" : "unavailable";
}

static const AREA_LAYOUT *candidate(AREA_DATA *a)
{
        if (!a || a->candidate_error)
                return NULL;
        return a->candidate ? a->candidate : a->installed;
}

static void detail(CHAR_DATA *ch, const char *key)
{
        AREA_DATA *a = lookup(key);
        APPROVAL *r = find(&policy,key);
        const AREA_LAYOUT *m = candidate(a);
        if (!a && !r)
        {
                send_to_char("No such area.\n\r",ch);
                return;
        }
        char msg[520];
        snprintf(msg,sizeof msg,"%s  %s  approved r%d  loaded r%d  candidate r%d\n\r"
                 "  Approved %s\n\r  Candidate %s\n\r  %s\n\r",
                 key,state_of(a,r),r?r->revision:0,a && a->layout?a->layout->revision:0,m?m->revision:0,
                 r?r->fingerprint:"-",m?m->fingerprint:"-",
                 !a ? "Area no longer loaded." : a->candidate_error ? "Staged file failed validation." :
                 a->layout_error ? "Installed file failed validation." :
                 r && !a->layout ? "Approved bytes missing or changed." :
                 !m ? "No candidate." : "Validated at startup.");
        send_to_char(msg,ch);
        if (a)
                map_stats(ch,a);
}

static void listing(CHAR_DATA *ch, const char *filter, unsigned page)
{
        unsigned count=0, start=(page-1)*12;
        char buf[200];
        for (int pass=0;pass<2;++pass)
        {
                AREA_DATA *a=area_first;
                for (unsigned i=0;pass ? i<policy.used : a!=NULL; ++i)
                {
                        const char *k;
                        AREA_DATA *row;
                        if (pass)
                        {
                                k=policy.items[i].key;
                                if (lookup(k)) continue;
                                row=NULL;
                        }
                        else
                        {
                                k=a->layout_key;
                                row=a;
                                a=a->next;
                                if (!*k || row->layout_slot >= MAP_MAX_AREAS) continue;
                        }
                        APPROVAL *r=find(&policy,k);
                        const char *state=state_of(row,r);
                        if (*filter && strcmp(filter,state) && !strstr(k,filter))
                                continue;
                        if (count++ < start || count>start+12)
                                continue;
                        const AREA_LAYOUT *m=candidate(row);
                        snprintf(buf,sizeof buf,"%s  %-11s approved r%d  loaded r%d  candidate r%d%s\n\r",
                                 k,state,r?r->revision:0,row && row->layout?row->layout->revision:0,
                                 m?m->revision:0,row && (row->candidate_error||row->layout_error)?"  invalid file":"");
                        send_to_char(buf,ch);
                }
        }
        snprintf(buf,sizeof buf,"%u areas. Page %u of %u. Use mapcontrol area <key> for details.\n\r",
                 count,page,(count+11)/12);
        send_to_char(buf,ch);
}

static void status(CHAR_DATA *ch)
{
        unsigned active=0, enabled=0, unavailable=0;
        for (DESCRIPTOR_DATA *d=descriptor_list;d;d=d->next)
                if (d->pProtocol && map_authorized(d)) ++active;
        for (unsigned i=0;i<policy.used;++i)
                if (policy.items[i].enabled)
                {
                        if (map_available(lookup(policy.items[i].key))) ++enabled;
                        else ++unavailable;
                }
        char msg[512];
        snprintf(msg,sizeof msg,"Map policy %u. Recording %s. Delivery %s%s. Active %u. Errors %u. Last %s.\n\r"
                 "Approved %u. Enabled %u. Unavailable %u. Withdrawn %u. Grants %u.\n\r",
                 policy.revision,policy.record?"on":"off",modes[policy.deliver],(forced || policy.deliver!=map_delivery())?" (forced off)":"",
                 active,errors,last_error,policy.used,enabled,unavailable,policy.used-enabled-unavailable,policy.count);
        send_to_char(msg,ch);
}

static bool publication(CHAR_DATA *ch, const char *key, const char *version)
{
        AREA_DATA *a=lookup(key);
        const AREA_LAYOUT *m=candidate(a);
        APPROVAL *r=find(&draft,key);
        char want[20];
        snprintf(want,sizeof want,"%d",m?m->revision:0);
        if (!m || !valid_key(key) || strcmp(version,want) || (r && m->revision<=r->revision))
        {
                send_to_char("Check the validated candidate and publish its newer revision.\n\r",ch);
                return FALSE;
        }
        if (!r)
        {
                if (draft.used>=MAP_MAX_AREAS)
                {
                        send_to_char("Drawing registry full.\n\r",ch);
                        return FALSE;
                }
                r=&draft.items[draft.used++];
        }
        approve(r,key,m,1);
        return TRUE;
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
        if (!strcmp(op,"roster") && !*key)
        {
                send_to_char(policy.count?"Allowed":"No characters allowed",ch);
                for (unsigned i=0;i<policy.count;++i)
                {
                        send_to_char(" ",ch);
                        send_to_char(policy.members[i].name,ch);
                }
                send_to_char(".\n\r",ch);
                return;
        }
        if (!strcmp(op,"area") && *key && !*val)
        {
                detail(ch,key);
                return;
        }
        if (!strcmp(op,"areas"))
        {
                if (*key && !*val && is_number(key))
                {
                        strcpy(val,key);
                        *key=0;
                }
                if (*val && (strlen(val)>3 || !is_number(val) || atoi(val)<1))
                        goto usage;
                listing(ch,key,*val ? atoi(val):1);
                return;
        }
        if (!strcmp(op,"stats") && !*val)
        {
                AREA_DATA *a=lookup(key);
                if (*key && !a)
                        send_to_char("No such loaded area.\n\r",ch);
                else
                        map_stats(ch,a);
                return;
        }
        if (damaged)
        {
                send_to_char("Repair the private map policy and restart first.\n\r", ch);
                return;
        }
        draft = policy;
        bool redraw=FALSE;
        if (!strcmp(op,"publish"))
        {
                if (!publication(ch,key,val))
                        return;
                redraw=TRUE;
        }
        else if (!strcmp(op,"area"))
        {
                APPROVAL *r=find(&draft,key);
                if (!r)
                {
                        send_to_char("Inspect and publish this drawing first.\n\r",ch);
                        return;
                }
                if (strcmp(val,"on") && strcmp(val,"off"))
                        goto usage;
                AREA_DATA *a=lookup(key);
                if (!strcmp(val,"on") && (!a || !matches(a->layout,r)))
                {
                        send_to_char("The approved drawing is missing or changed.\n\r",ch);
                        return;
                }
                unsigned on=!strcmp(val,"on");
                if (r->enabled==on)
                {
                        detail(ch,key);
                        return;
                }
                r->enabled=on;
                redraw=TRUE;
        }
        else if (!*key || *val)
                goto usage;
        else if (!strcmp(op, "record") && (!strcmp(key, "off") || !strcmp(key, "on")))
                draft.record = !strcmp(key, "on");
        else if (!strcmp(op, "delivery"))
        {
                unsigned i=0;
                while (i<=MAP_GENERAL && strcmp(key,modes[i])) ++i;
                if (i>MAP_GENERAL) goto usage;
                if (i==MAP_GENERAL && !general_allowed)
                {
                        send_to_char("General delivery is disabled at startup. No change.\n\r",ch);
                        return;
                }
                draft.deliver=i;
        }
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
                if (draft.count >= LIMIT || member(&draft, key, target->pcdata->char_id) >= 0)
                {
                        send_to_char("List full or already listed. Revoke the old entry first.\n\r", ch);
                        return;
                }
                MEMBER *m = &draft.members[draft.count++];
                strcpy(m->name, target->name);
                strcpy(m->id, target->pcdata->char_id);
        }
        else if (!strcmp(op, "revoke"))
        {
                int i = member(&draft, key, NULL);
                if (i < 0)
                {
                        send_to_char("That name isn't on the list.\n\r", ch);
                        return;
                }
                draft.members[i] = draft.members[--draft.count];
        }
        else
                goto usage;

        if (policy.record && !draft.record)
                for (CHAR_DATA *v = char_list; v; v = v->next)
                        if (!IS_NPC(v) && v->pcdata && !exploration_save(v))
                        {
                                send_to_char("A discovery save needs a retry. See the log.\n\r", ch);
                        }

        if (!draft.record)
                for (CHAR_DATA *v = char_list; v; v = v->next)
                        if (!IS_NPC(v) && v->pcdata && !v->pcdata->test_history)
                                v->pcdata->unseen_arrival = NULL;

        ++draft.revision;
        if (draft.revision>999999999 || !persist(&draft))
        {
                forced = TRUE;
                if (!draft.record)
                        policy.record=0;
                map_fault(FALSE);
                problem("Cannot save policy. Delivery forced off until restart. Check disk before restarting.");
                send_to_char(last_error,ch);
                send_to_char("\n\r",ch);
                map_policy_changed(FALSE);
                return;
        }
        policy=draft;
        log_stringf("Map policy %u by %s: %s %s %s",policy.revision,ch->name,op,
                    !strcmp(op,"allow") || !strcmp(op,"revoke") ? "(roster)" : key,val);
        if (redraw)
                bind_maps();
        map_policy_changed(redraw);
        status(ch);
        return;
usage:
        send_to_char("Mapcontrol status | roster | record on/off | delivery off/pilot/auto/general | allow/revoke <name>\n\r"
                     "Mapcontrol areas [filter] [page] | area <key> [on/off] | publish <key> <revision> | stats [key]\n\r",ch);
}
