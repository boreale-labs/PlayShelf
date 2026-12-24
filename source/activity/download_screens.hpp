// download_screens — Preferences › Downloads: how downloads run (the
// connections of one, the packages fetched ahead, the screen turned off), the
// saves copied before an update, the packages a launcher runs, the compression.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include "util/settings_lines.hpp"

namespace download_screens
{

// The line of Preferences that opens the screen.
settings_lines::Line line();

}   // namespace download_screens
