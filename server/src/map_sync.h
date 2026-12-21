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

void map_policy_load(void);
void map_checkpoint_error(void);
void map_policy_changed(bool redraw);
bool map_recording(void);
enum { MAP_OFF, MAP_PILOT, MAP_AUTO, MAP_GENERAL };
unsigned map_delivery(void);
bool map_admitted(const DESCRIPTOR_DATA *d);
bool map_authorized(const DESCRIPTOR_DATA *d);
bool map_available(const AREA_DATA *area);
bool map_restricted(const AREA_DATA *area);
unsigned map_withdrawals(void);
bool map_requires_access(void);
void map_fault(bool checkpoint);
void map_stats(CHAR_DATA *ch, AREA_DATA *area);
void map_signoff(protocol_t *p);
