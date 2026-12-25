// without_server_screen — what the player is told of a server that does not answer while its mirrors give its games
// (lantern_app/without_server), and Connections › When a server doesn't answer: whether Pulka goes on without it, and for
// each server until when it lets this console do so and how many mirrors take its word.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>

#include "lantern_kit/servers.hpp"
#include "util/settings_lines.hpp"

namespace without_server_screen
{

// The line that opens the screen: the servers it works for at its end.
settings_lines::Line line();
// `server` does not answer, and its games are shown as last read: in a few words, then in full. "" when it has no word of its own.
std::string short_text(const lantern_kit::Server& server);
std::string full_text(const lantern_kit::Server& server);
// All of it, and asking the server again.
void open(const lantern_kit::Server& server, std::function<void()> again);

}   // namespace without_server_screen
