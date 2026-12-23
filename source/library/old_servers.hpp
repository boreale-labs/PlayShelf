// old_servers — servers.json of schema 1, from before Lantern, carried over
// once to the schema the kit reads (lantern_kit/servers): the same servers,
// without what they held for the other protocols (a user name, a sealed
// password, a pin, a format). They sign in again.
//
// Delete this with its call in main() and tests/old_servers on 2027-03-01, or
// two releases after the one that brings Lantern, whichever is later.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace library
{

// `text` as schema 2; "" when it is not schema 1's.
std::string old_servers_carried(const std::string& text);
// The same of the file at `path`, written whole. True when it was carried over;
// a file of another schema, or one that cannot be written, stays as it is.
bool carry_old_servers(const std::string& path);

}   // namespace library
