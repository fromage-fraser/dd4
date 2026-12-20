#pragma once
#include <stdio.h>
#include "merc.h"

#ifndef DD4_WORLD_ID
#define DD4_WORLD_ID 1
#endif

/* Independent facts, so an imported room can also be visited later. */
enum { EXPL_VISITED = 1, EXPL_OBSERVED = 2, EXPL_IMPORTED = 4, EXPL_STARTER = 8 };

void exploration_read_id(PC_DATA *pc, FILE *fp);
void exploration_prepare_id(PC_DATA *pc);
void exploration_start(CHAR_DATA *ch);
void exploration_free(PC_DATA *pc);
bool exploration_save(CHAR_DATA *ch);
void exploration_tick(void);
void exploration_retire(const char *id);

unsigned exploration_known(const CHAR_DATA *ch, const ROOM_INDEX_DATA *room);
bool exploration_linked(const CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int dir);
uint64_t exploration_revision(const CHAR_DATA *ch);

/* Supply a reason only for a real trip. Calls to char_to_room for a
 * remote look, a message or housekeeping never imply a discovery. */
typedef enum
{
        TRIP_WALK, TRIP_FOLLOW, TRIP_CLIMB, TRIP_FLEE, TRIP_PUSH, TRIP_FALL,
        TRIP_CONFUSION, TRIP_RECALL, TRIP_TELEPORT, TRIP_PORTAL, TRIP_SOAR,
        TRIP_SCRIPT, TRIP_TOURNAMENT, TRIP_LOGIN, TRIP_RESPAWN, TRIP_ADMIN
} TRAVEL_REASON;

void move_char_reason(CHAR_DATA *ch, int door, TRAVEL_REASON reason);
void exploration_move(CHAR_DATA *ch, ROOM_INDEX_DATA *to, TRAVEL_REASON reason, int dir);
void exploration_arrive(CHAR_DATA *ch, TRAVEL_REASON reason);
void exploration_observe(CHAR_DATA *ch);
void admin_interpret(CHAR_DATA *ch, char *command);
bool can_observe_room(CHAR_DATA *ch);
bool can_observe_location(CHAR_DATA *ch, ROOM_INDEX_DATA *room);
bool exploration_mapped(const CHAR_DATA *ch, const ROOM_INDEX_DATA *room);
int exploration_area_known(const CHAR_DATA *ch, AREA_DATA *area, unsigned *cursor);
bool exploration_mapped_way(const CHAR_DATA *ch, ROOM_INDEX_DATA *room, int dir);
bool exploration_identifies(CHAR_DATA *ch, ROOM_INDEX_DATA *room);

typedef enum { WAY_HIDDEN, WAY_SENSED, WAY_VISIBLE, WAY_KNOWN } WAY_VIEW;
WAY_VIEW exit_view(CHAR_DATA *ch, ROOM_INDEX_DATA *room, int dir);
bool scan_through_exit(CHAR_DATA *ch, ROOM_INDEX_DATA *room, int dir);
bool can_fly_over_wall(CHAR_DATA *ch);


/* Only a trusted server decision may grant knowledge.
 * Return true for a change, false for a repeat or an ineligible request. */
bool exploration_note(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, unsigned flags);
bool exploration_connect(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int dir);

bool preview_way(ROOM_INDEX_DATA *room, int dir);
