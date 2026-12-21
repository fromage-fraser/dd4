#pragma once

#include "merc.h"

/* Boot-time drawing data. A layout cannot grant travel or discovery. */
#define LAYOUT_MAX_BENDS 64
#define LAYOUT_MAX_LABEL 108 /* 36 UTF-16 units, encoded as UTF-8 */

typedef struct
{
        int east, north;
} MAP_BEND;

typedef struct
{
        int to, count;
        bool offpage, above, bold;
        MAP_BEND bends[];
} MAP_LINE;

typedef struct
{
        int vnum, generation;
        int east, north, level;
        const char *exclusion;
        bool shaded;
        char landmark[LAYOUT_MAX_LABEL + 1];
        int shuffle[6];
        MAP_LINE *lines[6];
} MAP_ROOM;

typedef struct
{
        int vnum, generation;
} MAP_ID;

typedef struct
{
        MAP_ID old, successor;
} MAP_RETIREMENT;

typedef struct area_layout
{
        int version, revision, count, retired_count;
        char fingerprint[65];
        MAP_ROOM *rooms;
        MAP_RETIREMENT *retired;
} AREA_LAYOUT;

bool layout_catalog_ready(void);
void layout_area_key(AREA_DATA *area, const char *filename);
void load_area_layouts(AREA_DATA *areas, ROOM_INDEX_DATA **rooms);
const MAP_ROOM *room_layout(const ROOM_INDEX_DATA *room);

int room_generation(const ROOM_INDEX_DATA *room);
