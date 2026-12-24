// game_info_screens — Connections › Game information: where the names, the
// icons, the pictures and the suggestions come from. The title database
// (action/titledb_flow: fetched, its sources in their order), what is asked of
// Nlib API, what is read of Atlas (action/popular_flow) with the pictures that
// go with it, and Home's suggestions put away (action/not_interested).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include "util/settings_lines.hpp"

namespace game_info_screens
{

// The line that opens the screen: the title database's state at its end.
settings_lines::Line line();

}   // namespace game_info_screens
