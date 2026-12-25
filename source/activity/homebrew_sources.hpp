// homebrew_sources — Connections › Homebrew sources: Bivouac, which can be
// turned off but not removed, and the others a user added, each with how many
// homebrew it has for this console or why it was not read. Adding one reads
// its address first, then says who publishes it and that Bivouac does not
// check it, and asks. One that says it moved is followed only when asked.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include "util/settings_lines.hpp"

namespace homebrew_sources
{

// The line that opens the screen: the names of those turned on at its end.
settings_lines::Line line();
void                 open();
// Asks for an address, then for a yes.
void add();

}   // namespace homebrew_sources
