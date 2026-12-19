#pragma once
#include "map_sync.h"

/* A snapshot owns the bytes it will send. No room lookup during paging. */
#define MAP_MAX_PAGES 128
#define MAP_MAX_AREAS 512

typedef struct
{
        AREA_DATA *area;
        char id[33];
} MAP_HANDLE;

typedef struct
{
        MAP_HANDLE *items;
        unsigned count;
} MAP_DIRECTORY;

typedef struct
{
        AREA_DATA *area; /* NULL for a directory */
        char id[33], header[512];
        char *pages[MAP_MAX_PAGES];
        unsigned count, rooms, links, areas, bytes;
        uint32_t checksum;
} MAP_SNAPSHOT;

bool map_token(char id[33]);
void map_release(MAP_SNAPSHOT *snapshot);
MAP_SNAPSHOT *map_snapshot(CHAR_DATA *ch, AREA_DATA *area, const char *session,
                           MAP_DIRECTORY *directory);
bool map_page(char *frame, const MAP_SNAPSHOT *snapshot, const char *session, unsigned page);
