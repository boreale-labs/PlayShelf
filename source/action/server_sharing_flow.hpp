// server_sharing_flow — what Pulka tells the Lantern servers of this console,
// once the user agreed to it for each: the kit's question and setting
// (action/sharing_flow) given what Pulka reads, the system, the games installed
// and the homebrew (util/console_telemetry), and the messages seen. The time
// played is PlayGuard's to say.
//
// Nothing is sent while a game is open. UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <vector>

#include "lantern_kit/servers.hpp"

namespace aurore
{
class Activity;
}

namespace server_sharing_flow
{

// Once the first screen is there: what each server signed in to asks for, and
// the question over `main` when one asks for something new, one a start.
void start(aurore::Activity* main);
// The main screen's minute, and each time it is back on top: in the
// background, the documents of the day that are due, once the console's games
// are read, and the servers that did not say yet what they ask for.
void tick();

// Just signed in to `server`: the same question, over what is there.
void ask(const lantern_kit::Server& server);
// Signed out of it, or signed in again: what it asks for is to be read again.
void forget(const lantern_kit::Server& server);

// Whether a menu names it: the server asks for something, or something is
// shared with it still, whatever it answers now.
bool offered_by(const lantern_kit::Server& server);
// Its access is older than the accounts: open() signs in again first.
bool again(const lantern_kit::Server& server);
std::vector<lantern_kit::Server> offering();

// The setting: what is on, to change or stop.
void open(const lantern_kit::Server& server);
void choose();   // the server first, when several ask

}   // namespace server_sharing_flow
