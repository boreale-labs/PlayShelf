// group_progress — how a game's packages go in the downloads, together: how
// much of them is there, what is said beside it, what they wait for, and the
// one thing to do when they do not go on by themselves. The same on the
// Downloads of the Horizon look (activity/shore_downloads) and on a game's
// page (activity/shore_page, activity/game_activity). UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "action/download_flow.hpp"

namespace group_progress
{

// The packages of a game that are not all installed; nothing when it has none in the downloads.
std::optional<download::Group> of_game(uint64_t title_id);

// Its failed package, the one given up before the one Pulka tries again by itself. Null: none.
const download::Job* failed_of(const download::Group& group);
// The package it waits for because its server is in maintenance or has this console wait for its turn,
// running or not; null when something of it can go.
const download::Job* held_of(const download::Group& group);
// Its place in its server's line when it waits for its turn there, nothing for any other.
std::optional<waiting_line::Place> place_of(const download::Group& group);
// Trying again is all there is to do: done at once, without the list of a package's actions.
bool only_retry(const download::Group& group);
uint64_t size_of(const download::Group& group);

struct Progress
{
    download::State          state = download::State::Waiting;
    double                   done = 0;          // 0 to 1
    std::vector<std::string> said;              // "3 min left", "1.2 GB of 3.4 GB", "12 MB/s"; why it failed; what it waits for
    bool                     held = false;      // it waits for its server, and goes on by itself
    bool                     pausing = false;   // asked to pause, not stopped yet
    bool                     again = false;     // failed, tried again by itself
};
Progress of(const download::Group& group);
int      percent(const Progress& progress);
// One line of `said`.
std::string line(const Progress& progress);
// "Paused", "On its way", "Failed", "In line": a word for it.
std::string word(const Progress& progress, const download::Group& group);
// The ink of what is said: amber for what waits for the user or is tried again, coral for a failure left there.
const char* ink(const Progress& progress);

// What gets it going when it does not go by itself: tried again, what to do about a failure, first in
// the line, its server asked again. Nothing for one that goes, waits its turn after others or is paused.
struct Way
{
    std::string           id, icon, text;
    std::function<void()> run;
};
std::optional<Way> way_on(const download::Group& group);

}   // namespace group_progress
