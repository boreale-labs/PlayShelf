// wish_sync_flow — one wish list for this console and the player's account on
// a server (SPEC.md § 20): what is wished for here goes there, and what is
// wished for on the server's pages, on Atlas or on another console comes here.
// The player is asked first, for each server, on the bell and where the list
// is; until then, and once stopped, nothing of it is sent nor read.
//
// A change made here goes at once, or once the server answers
// (library/wish_book keeps it); what changed there is looked for when Pulka
// opens, when the console wakes and every few minutes. A list deleted on the
// server is never sent back: this console keeps its own and asks again.
//
// What is installed is never part of it. Nothing is looked for while a game is
// open or Pulka is read-only. UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "lantern_kit/servers.hpp"

namespace wish_sync_flow
{

// Before what reads the names of the games wished for (action/insights).
void load();
// Once the main screen is there; `open`: the screen of the wish list.
void start(std::function<void()> open);
// The main screen's minute, and each time it is back on top.
void tick();
// Now, whatever the time of the last look: the screen of the list is shown.
void look();
// Signed in to it again: what is known of its access is read again.
void renew(const lantern_kit::Server& server);
// Signed out of it, or removed: all of it forgotten, this console's list kept.
void forget(const lantern_kit::Server& server);

// A server that has it, or would once signed in to again.
bool                             offered_by(const lantern_kit::Server& server);
bool                             again(const lantern_kit::Server& server);
std::vector<lantern_kit::Server> offering();
// The player agreed for it, or was not asked yet.
bool                             on(const lantern_kit::Server& server);
bool                             to_answer(const lantern_kit::Server& server);
// How it stands, in words; and the choice, over the screen (`from_list`: the
// one of the list, which it does not offer to open).
std::string                      state_text(const lantern_kit::Server& server);
void                             choose(const lantern_kit::Server& server, bool from_list = false);
void                             choose();   // the server first, when several have it

// The name a server gives to a game wished for, "" for none.
std::string name_of(uint64_t title_id);

// Told of every change, on the UI thread.
int  listen(std::function<void()> changed);
void unlisten(int id);

}   // namespace wish_sync_flow
