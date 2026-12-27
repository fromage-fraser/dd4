/* Boot a throwaway world. Never point this harness at a real player tree. */
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "exploration.h"
#include "layout.h"
#include "save_files.h"

#define PLAYER "../player/t/Talora"
extern ROOM_INDEX_DATA *room_index_hash[MAX_KEY_HASH];
static const char *interrupt, *fail;
int __real_rename(const char *, const char *);
int __wrap_rename(const char *from, const char *to)
{
        if (interrupt && !strcmp(to, interrupt))
                _exit(73);
        if (fail && !strcmp(to, fail))
        {
                errno = ENOSPC;
                return -1;
        }
        return __real_rename(from, to);
}

static double now(void)
{
        struct timespec t;
        assert(clock_gettime(CLOCK_MONOTONIC, &t) == 0);
        return 1000.0 * t.tv_sec + 0.000001 * t.tv_nsec;
}

static void measure(CHAR_DATA *ch, const char *scenario, int limit)
{
        unsigned rooms = 0, links = 0;
        ROOM_INDEX_DATA *extras[10];
        for (int i = 0; i < MAX_KEY_HASH; i++)
                for (ROOM_INDEX_DATA *r = room_index_hash[i]; r; r = r->next)
                {
                        const MAP_ROOM *m = room_layout(r);
                        if (!m || r->vnum == ROOM_VNUM_LIMBO || (limit && rooms >= limit))
                                continue;
                        if (m->exclusion)
                        {
                                assert(!exploration_note(ch, r, EXPL_VISITED | EXPL_OBSERVED));
                                continue;
                        }
                        assert(exploration_note(ch, r, EXPL_VISITED | EXPL_OBSERVED));
                        if (rooms < 10)
                                extras[rooms] = r;
                        ++rooms;
                }
        assert(rooms >= 10);
        for (int i = 0; i < MAX_KEY_HASH; i++)
                for (ROOM_INDEX_DATA *r = room_index_hash[i]; r; r = r->next)
                        for (int d = 0; d < MAX_DIR; d++)
                                if (exploration_connect(ch, r, d))
                                {
                                        ++links;
                                        assert(exploration_linked(ch, r, d));
                                        assert(!exploration_connect(ch, r, d));
                                }
        assert(exploration_revision(ch) == rooms + links);
        double start = now();
        for (int i = 0; i < 10; ++i)
        {
                assert(exploration_note(ch, extras[i], EXPL_IMPORTED));
                assert(save_char_obj(ch));
        }
        printf("BENCH %s %u rooms %u links %.3f ms/save (10 dirty saves)\n",
               scenario, rooms, links, (now()-start)/10);
}

static void check_all(CHAR_DATA *ch)
{
        unsigned rooms = 0, links = 0;
        for (int i = 0; i < MAX_KEY_HASH; i++)
                for (ROOM_INDEX_DATA *r = room_index_hash[i]; r; r = r->next)
                {
                        const MAP_ROOM *m = room_layout(r);
                        if (!m || m->exclusion || r->vnum == ROOM_VNUM_LIMBO)
                                continue;
                        assert(exploration_known(ch, r) & EXPL_VISITED);
                        ++rooms;
                        for (int d = 0; d < MAX_DIR; d++)
                        {
                                EXIT_DATA *ex = r->exit[d];
                                const MAP_ROOM *to = ex ? room_layout(ex->to_room) : NULL;
                                bool stable = to && to->vnum != ROOM_VNUM_LIMBO && !to->exclusion && !m->shuffle[d];
                                assert(exploration_linked(ch, r, d) == stable);
                                links += stable;
                        }
                }
        assert(exploration_revision(ch) == rooms + links + 10);
        printf("PASS reloaded %u rooms and %u links\n", rooms, links);
}

int main(int argc, char **argv)
{
        assert(argc >= 2);
        const char *mode = argv[1];
        char *name = argc > 2 ? argv[2] : "Talora";
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        /* Loader tests exercise the supplied drawings independently of publication. */
        extern AREA_DATA *area_first;
        for (AREA_DATA *a = area_first; a; a = a->next)
                a->layout = a->installed;
        DESCRIPTOR_DATA desc = {0};
        double start = now();
        bool old = load_char_obj(&desc, name);
        CHAR_DATA *ch = desc.character;
        if (!strcmp(mode, "reject"))
        {
                assert(!old && !ch);
                return 0;
        }
        assert(ch && !ch->pcdata->entered_world && !ch->pcdata->history);
        PC_DATA *pc = ch->pcdata;
        ROOM_INDEX_DATA *a = get_room_index(3700);
        ROOM_INDEX_DATA *b = a->exit[5]->to_room;
        assert(a && b);
        if (!old)
        {
                ch->level = 1;
                ch->in_room = a;
                ch->class = 3;
                ch->hit = ch->max_hit = 200;
                ch->move = ch->max_move = 100;
                pc->perm_str = pc->perm_int = pc->perm_wis = pc->perm_dex = pc->perm_con = 15;
        }
        assert(!save_char_obj(ch));
        assert(!exploration_note(ch, a, EXPL_VISITED));
        ch->desc = NULL;
        exploration_start(ch);
        printf("LOAD %s %.3f ms\n", mode, now()-start);
        if (!strcmp(mode, "seed"))
        {
                assert(!old && !*pc->char_id);
                assert(exploration_note(ch, a, EXPL_STARTER));
                assert(!save_char_obj(ch) && !*pc->char_id && access(PLAYER, F_OK) != 0);
                ch->level = 20;
                OBJ_DATA *obj = create_object(get_obj_index(OBJ_VNUM_SCHOOL_CLUB), 1, "common", CREATED_NO_RANDOMISER);
                assert(obj);
                obj_to_char(obj, ch);
                assert(save_char_obj(ch) && pc->id_saved && strlen(pc->char_id) == 32);
                assert(exploration_revision(ch) == 1);
                assert(exploration_note(ch, a, EXPL_IMPORTED | EXPL_VISITED));
                assert(!exploration_note(ch, a, EXPL_VISITED));
                assert(!exploration_connect(ch, a, 5));
                assert(exploration_note(ch, b, EXPL_OBSERVED));
                assert(!exploration_linked(ch, a, 5));
                assert(exploration_connect(ch, a, 5));
                assert(!exploration_linked(ch, b, 4));
                assert(exploration_revision(ch) == 4);
                exploration_start(ch);
                assert(exploration_revision(ch) == 4);
                ch->next = char_list;
                char_list = ch;
                current_time += 61;
                exploration_tick();
                assert(save_char_obj(ch));
        }
        else if (!strcmp(mode, "verify"))
        {
                assert(old && !pc->map_blocked && pc->id_saved);
                assert(exploration_known(ch, a) == (EXPL_IMPORTED | EXPL_VISITED | EXPL_STARTER));
                assert(exploration_revision(ch) == 4);
                assert(exploration_linked(ch, a, 5) && !exploration_linked(ch, b, 4));
                assert(ch->carrying && !pc->vault);
                MAP_ROOM *m = (MAP_ROOM *)room_layout(b);
                ++m->east;
                assert(exploration_linked(ch, a, 5));
                ++m->generation;
                assert(!exploration_known(ch, b) && !exploration_linked(ch, a, 5));
                --m->generation;
                m = (MAP_ROOM *)room_layout(a);
                m->shuffle[5] = 6;
                assert(!exploration_linked(ch, a, 5) && !exploration_connect(ch, a, 5));
                m->shuffle[5] = 0;
                a->exit[5]->to_room = a;
                a->exit[5]->vnum = a->vnum;
                assert(!exploration_linked(ch, a, 5));
                assert(save_char_obj(ch));
        }
        else if (!strcmp(mode, "crash") || !strcmp(mode, "disk"))
        {
                assert(old && ch->carrying && !pc->vault);
                OBJ_DATA *obj = ch->carrying;
                obj_from_char(obj);
                obj_to_charvault(obj, ch);
                if (!strcmp(mode, "crash"))
                        interrupt = PLAYER;
                else
                        fail = PLAYER ".vault.bak";
                assert(!save_char_obj(ch) && !interrupt);
        }
        else if (!strcmp(mode, "vault"))
        {
                assert(old && !ch->carrying && pc->vault);
                assert(pc->vault->pIndexData->vnum == OBJ_VNUM_SCHOOL_CLUB);
                assert(exploration_revision(ch) == 4);
        }
        else if (!strcmp(mode, "retire"))
        {
                assert(old && pc->id_saved && !pc->map_blocked);
                assert(retire_player_file(PLAYER));
                exploration_retire(pc->char_id);
        }
        else if (!strcmp(mode, "mapcrash"))
        {
                char path[256];
                snprintf(path, sizeof path, "../player/exploration/%.2s/%s.map", pc->char_id, pc->char_id);
                interrupt = path;
                assert(exploration_note(ch, a, EXPL_OBSERVED));
                exploration_save(ch);
                abort();
        }
        else if (!strcmp(mode, "recover"))
        {
                assert(old && !pc->map_blocked && exploration_revision(ch) == 1);
                assert(exploration_known(ch, a) == EXPL_STARTER && save_char_obj(ch));
        }
        else if (!strcmp(mode, "blocked"))
        {
                assert(old && pc->map_blocked && !exploration_note(ch, a, EXPL_IMPORTED));
                assert(save_char_obj(ch));
        }
        else if (!strcmp(mode, "dormant"))
        {
                assert(old && !room_layout(a) && exploration_known(ch, a) == (EXPL_IMPORTED | EXPL_VISITED | EXPL_STARTER));
                assert(exploration_revision(ch) == 4 && save_char_obj(ch));
        }
        else if (!strcmp(mode, "empty"))
        {
                assert(!pc->history && !*pc->char_id);
                ch->level = 20;
                start = now();
                for (int i = 0; i < 10; i++)
                        assert(save_char_obj(ch));
                printf("BENCH empty %.3f ms/save (10 paired saves)\n", (now()-start)/10);
        }
        else if (!strcmp(mode, "full") || !strcmp(mode, "partial"))
        {
                assert(!old);
                ch->level = 20;
                measure(ch, mode, !strcmp(mode, "full") ? 0 : 500);
        }
        else if (!strcmp(mode, "all"))
                check_all(ch);
        else
                abort();
        exploration_free(pc);
        return 0;
}
