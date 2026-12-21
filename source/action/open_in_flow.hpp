// open_in_flow — "Open in…": hands the SD card over to a launcher that runs
// the NUP packages PlayShelf placed (lantern_app/launchers.hpp). PlayShelf
// quits and hbloader starts the launcher; nothing of the launcher is shipped.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace open_in_flow
{

// Lists the launchers found on the card for the game `name` and opens the one
// picked. For SeedSwap the deposit folder is added to its dump_dirs first
// when it does not read it, after the user agreed. Says so when none is there.
void open(const std::string& name);

}   // namespace open_in_flow
