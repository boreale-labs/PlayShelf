// sim_lantern_wishes — the wish list of the account on the demo's Lantern
// server (sim_lantern; SPEC.md § 20, PULKA_SIM_WISHES), kept in
// <data folder>/sim_lantern/wishes.json and read again at each request: the
// smoke test changes it there as another device of the account would.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <ctime>
#include <string>
#include <string_view>

namespace sim_lantern::wishes
{

// PULKA_SIM_WISHES: "on" the account has a list; "old" the same, and the
// console signed in before Pulka asked for it. The server has no such thing
// unless it is set.
bool offered();
bool old();     // the access at the start is an old one

// The handshake `text` with it; `may`: this access has the right to it.
std::string handshake(const std::string& text, bool may);

struct Answer
{
    int         status = 404;
    std::string body{};
};
// A request to /v1/sync…: `method` "GET", "PATCH" or "DELETE", `rest` what
// follows without the query, `now` the simulated console's clock.
Answer handle(std::string_view method, const std::string& rest, const std::string& query, const std::string& body, std::time_t now);

}   // namespace sim_lantern::wishes
