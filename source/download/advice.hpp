// advice — what would make a download go faster, once what slows it is known
// (download/time_spent): one step at most, true of this console, and none when
// there is nothing to do. What Pulka cannot see is not said: the band of the
// Wi-Fi, what an adapter is capable of, the kind of card.
//
// Plain C++ for the host tests (tests/download_advice).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>

#include "download/time_spent.hpp"

namespace download
{

// What of the console decides which step is a true one.
struct Around
{
    bool switch2 = false;
    bool album = false;      // opened from the Album: fewer connections (download_job::connections_here)
    bool boost = true;       // the processor made faster while installing (config cpu_boost)
    bool internal = false;   // where it is written: the internal memory, else the SD card
    bool limit_ends = false; // the server said when its limit ends
};

enum class Advice : uint8_t
{
    None,
    Until,      // the server's limit ends at a known time
    Quieter,    // others download too: later
    Next,       // fetched from a slower place: the next time is faster
    Closer,     // a weak signal: closer to the router
    Album,      // open Pulka over a game rather than from the Album
    Band,       // Wi-Fi below its usual speed: the router's 5 GHz network
    Cable,      // the usual speed of the Wi-Fi: a cable goes faster
    Hundred,    // a cable at the speed of a 100 Mb/s link
    Boost,      // the CPU boost was turned off
    Card,       // a card that writes slowly
};

// Bytes a second. The usual speed of the Wi-Fi, by console, and what a link of
// 100 Mb/s gives once its headers are taken off (workbench's study of 2026-12-24:
// published figures, not measured by Pulka).
constexpr double USUAL_WIFI = 6e6, USUAL_WIFI_2 = 20e6;
constexpr double HUNDRED_FROM = 9.5e6, HUNDRED_TO = 12e6;

Advice advice_for(Slow slow, const TimeSpent& spent, const LinkSeen& link, const Around& around);

const char* advice_name(Advice advice);   // "until"…, for the log and the texts' keys

}   // namespace download
