#pragma once
#include <stdio.h>
#include "merc.h"

/* Only the game process writes player data. All paths are private. */
typedef void (*player_writer)(FILE *fp, CHAR_DATA *ch, bool vault);
bool finish_player_save(const char *path);
bool store_player(const char *path, CHAR_DATA *ch, player_writer write_file);
bool store_map(const char *path, const unsigned char *bytes, size_t len, bool keep_backup);
bool retire_player_file(const char *path);
bool sync_parent(const char *path);
