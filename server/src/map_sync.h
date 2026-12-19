#pragma once
#include "merc.h"

#define MAP_FRAME_MAX 3072

void map_pulse(void);
void map_request(DESCRIPTOR_DATA *d, const char *message);
void map_disconnect(protocol_t *p);
void map_invalidate(CHAR_DATA *ch);
void map_changed(CHAR_DATA *ch, AREA_DATA *area);
