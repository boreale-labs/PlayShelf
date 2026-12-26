// play_flow — a game of the console started from Pulka, which the console closes then: asked first while a
// download is under way, since it stops there and waits, paused, for the next time. UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>

namespace play_flow
{

void play(uint64_t game_id, const std::string& name);

}   // namespace play_flow
