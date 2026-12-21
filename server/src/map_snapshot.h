#pragma once
#include "map_sync.h"

/* A snapshot owns the bytes it will send. No room lookup during paging. */
#define MAP_MAX_PAGES 128
#define MAP_MAX_AREAS 512
#define MAP_MAX_CHANGES 32

typedef struct
{
        int vnum;
        int previous; /* Old generation for an explicit redraw, zero for ordinary play. */
} MAP_CHANGE;

typedef struct
{
        unsigned count;
        bool full, sweep;
        MAP_CHANGE items[MAP_MAX_CHANGES];
} MAP_WORK;

typedef struct
{
        char id[33];
        const struct area_layout *drawing;
        int layout, size;
        uint16_t *mask; /* Room membership, six learned exits and six preview exits. */
} MAP_VIEW;

typedef enum { MORE_WORK, COMPLETE, UNCHANGED, REPLACE, FAILED } MAP_RESULT;

typedef struct
{
        AREA_DATA *area;
        char id[33];
} MAP_HANDLE;

typedef struct
{
        MAP_HANDLE *items;
        unsigned count;
        signed char known[MAP_MAX_AREAS];
} MAP_DIRECTORY;

typedef struct
{
        AREA_DATA *area; /* NULL for a directory */
        char id[33], header[512];
        char *pages[MAP_MAX_PAGES];
        unsigned count, rooms, links, areas, bytes;
        uint32_t checksum;
        MAP_VIEW view;
        uint64_t revision;
        unsigned cursor, search;
        AREA_DATA *listing;
        bool frozen, prepared, delta, access;
        signed char membership[MAP_MAX_AREAS];
        MAP_WORK changes;
} MAP_SNAPSHOT;

uint64_t map_clock(void);
MAP_SNAPSHOT *map_begin(AREA_DATA *area, const MAP_VIEW *base, const MAP_WORK *changes);
MAP_RESULT map_prepare(MAP_SNAPSHOT *s, CHAR_DATA *ch, const char *session, MAP_DIRECTORY *directory,
                       const MAP_VIEW *base, uint64_t stop);
bool map_token(char id[33]);
void map_release(MAP_SNAPSHOT *snapshot);
MAP_SNAPSHOT *map_snapshot(CHAR_DATA *ch, AREA_DATA *area, const char *session,
                           MAP_DIRECTORY *directory);
bool map_page(char *frame, const MAP_SNAPSHOT *snapshot, const char *session, unsigned page);
