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

/* Only a trusted server decision may grant knowledge. No movement hooks yet.
 * Return true for a change, false for a repeat or an ineligible request. */
bool exploration_note(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, unsigned flags);
bool exploration_connect(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int dir);
