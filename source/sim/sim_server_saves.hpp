// sim_server_saves — the saves the simulators' demo server keeps (SPEC § 9):
// a few of the demo's games to begin with, then what the simulated console
// sends, in memory. Each is a real archive (saves/archive.hpp), so putting one
// back works as it would on a console.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>

#include <lantern/transport.hpp>

namespace sim_server_saves
{

struct Answer
{
    uint16_t    status = 200;
    std::string body;   // the archive's bytes, for one save asked
};

// The answer to `r`, `rest` being its path past "/saves" without its query.
Answer answer(const lantern::Request& r, const std::string& rest);

// The demo's player and the saves of some of the installed games, on the
// simulated console (source/sim/sim_saves.cpp's folders).
void seed_console();

}   // namespace sim_server_saves
