#pragma once
#include "merc.h"

#define MAP_FRAME_MAX 3072

void map_room_hint(DESCRIPTOR_DATA *d);
void map_pulse(void);
void map_request(DESCRIPTOR_DATA *d, const char *message);
void map_disconnect(protocol_t *p);
void map_invalidate(CHAR_DATA *ch);
void map_changed(CHAR_DATA *ch, const ROOM_INDEX_DATA *room, int direction);
void map_redraw(ROOM_INDEX_DATA *room, int previous_generation);
bool map_previewing(const CHAR_DATA *ch);
