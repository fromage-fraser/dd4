/* Link with DD4's objects and a renamed comm.c entry point. This program
 * boots a disposable copy of the real world without opening a listener. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "layout.h"

extern AREA_DATA *area_first;
extern ROOM_INDEX_DATA *room_index_hash[MAX_KEY_HASH];

static void check_pilots(void)
{
        int rooms = 0, landmarks = 0, shaded = 0, shuffled = 0;
        for (int i = 0; i < MAX_KEY_HASH; i++)
                for (ROOM_INDEX_DATA *r = room_index_hash[i]; r; r = r->next)
                {
                        const MAP_ROOM *item = room_layout(r);
                        if (!item)
                                continue;
                        assert(r->vnum == item->vnum && item->generation == 1 && !item->exclusion);
                        rooms++;
                        landmarks += !!item->landmark[0];
                        shaded += item->shaded;
                        for (int d = 0; d < 6; d++)
                                shuffled += !!item->shuffle[d];
                }
        assert(rooms == 296 && landmarks == 29 && shaded == 22 && shuffled == 306);
        assert(!strcmp(room_layout(get_room_index(3700))->landmark, "Starting point"));
        assert(!strcmp(room_layout(get_room_index(29959))->landmark, "Carpenter’s workshop"));
        assert(room_layout(get_room_index(254))->shaded);
        const MAP_ROOM *ledge = room_layout(get_room_index(29953));
        assert(ledge->level == -2 && ledge->lines[3]->offpage && ledge->lines[3]->to == 29954);
        assert(room_layout(get_room_index(29954))->level == -3);
        assert(get_room_index(29955)->exit[5]->vnum == -1 && !get_room_index(29955)->exit[5]->to_room);

        ROOM_INDEX_DATA *start = get_room_index(7500);
        const MAP_ROOM *fixed = room_layout(start);
        EXIT_DATA *original[6];
        memcpy(original, start->exit, sizeof original);
        int changed = 0;
        for (int n = 0; n < 6; n++)
        {
                reset_area(start->area);
                assert(room_layout(start) == fixed && fixed->east == 0 && fixed->north == 0);
                changed |= memcmp(start->exit, original, sizeof original) != 0;
                int matches = 0;
                for (int d = 0; d < 6; d++)
                {
                        assert(fixed->shuffle[d] == 6 && !fixed->lines[d]);
                        matches += start->exit[d]->vnum == 7399;
                }
                assert(matches == 1);
        }
        assert(changed);
        puts("Verified 296 positions, 29 landmarks, 22 shaded rooms, the drop and six independent Abyss resets.");
}

int main(int argc, char **argv)
{
        assert(argc == 2);
        boot_time = current_time = time(NULL);
        fpReserve = fopen(NULL_FILE, "r");
        assert(fpReserve);
        boot_db();
        /* Loader tests exercise the supplied drawings independently of publication. */
        extern AREA_DATA *area_first;
        for (AREA_DATA *a = area_first; a; a = a->next)
                a->layout = a->installed;
        int count = 0;
        for (AREA_DATA *a = area_first; a; a = a->next)
                if (a->layout)
                        count++;
        assert(count == atoi(argv[1]));
        if (count == 5)
                check_pilots();
        return 0;
}
