#pragma once
#include <stdio.h>
#include "merc.h"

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

/* Only a trusted server decision may grant knowledge.
 * Return true for a change, false for a repeat or an ineligible request. */
bool exploration_note(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, unsigned flags);
bool exploration_connect(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int dir);
