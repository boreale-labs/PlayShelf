// A server in maintenance, opened from where it is said (the Catalogue's chip,
// the bell): until when, in its operator's words, what becomes of the downloads
// meanwhile, and "Try again".
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <vector>

#include "lantern_kit/servers.hpp"

namespace maintenance_sheet
{

void open(const lantern_kit::Server& server);
// Which one first, when several are.
void open(const std::vector<lantern_kit::Server>& servers);

}   // namespace maintenance_sheet
