// game_stand — where the console stands on a game, in one answer: what its page says first
// (activity/shore_page, activity/game_activity) and what its first button does. Plain C++,
// host-tested (tests/game_stand); its words are in action/game_answer.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>

namespace game_stand
{

// What is known of it when the page is laid out.
struct Known
{
    bool   installed = false;   // its base game is on the console, or placed in Games for a launcher
    bool   placed    = false;   // only placed there: the launcher starts it, not the console
    bool   served    = false;   // a server read has it
    bool   base      = false;   // its base game is among what there is to get
    size_t updates   = 0;       // to get
    size_t dlcs      = 0;       // to get
    bool   queued    = false;   // something of it is in the downloads, not installed yet
};

enum class Stand : uint8_t
{
    Coming,      // in the downloads: how it goes says the rest
    Absent,      // not on the console, a server has it
    Baseless,    // not on the console, and no server has its base game: an update or add-ons alone
    Unknown,     // neither on the console nor on a server read
    ToUpdate,    // an update to get, add-ons perhaps
    ToComplete,  // add-ons to get, nothing else
    UpToDate,    // it has all a server has
    Alone,       // on the console, on no server read: nothing says whether it is up to date
};
Stand of(const Known& known);

// Whether the console can start it from here.
bool can_play(const Known& known);

// What A does on opening the page.
enum class First : uint8_t
{
    Follow,   // its download: paused, resumed, tried again
    Get,      // what there is to get
    Play,
    Read,     // its whole page
};
First first(const Known& known);

}   // namespace game_stand
