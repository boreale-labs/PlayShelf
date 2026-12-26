// core/games — what Pulka adds to the kit's core/game_control (an installed
// game's name, version and icon, and the room it takes): the SD card's room,
// a game deleted, and one started.
//
// On the Switch this is libnx (games.c); the desktop build reads a folder,
// for both headers (sim/sim_games.cpp).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include "core/game_control.h"
#include "core/nx_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The SD card's size and its room left (ns' GetTotalSpaceSize and
// GetFreeSpaceSize). False when the console does not say.
bool core_sd_space(u64 *total, u64 *free_bytes);

// Deletes the game from the console: its base game, its update, its
// add-ons and its record (ns' DeleteApplicationCompletely). Its saves stay.
Result core_game_delete(u64 app_id);

// Asks the console to start the game (applet's CreateApplicationAndPushAndRequestToStart): it asks who
// plays when the game wants a user, then closes this program. Only what the console refuses at once is said.
Result core_game_launch(u64 app_id);

#ifdef __cplusplus
}
#endif
