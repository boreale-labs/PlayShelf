// sim_lantern_pickups — the games sent to the simulated console from the
// demo's Lantern server (sim_lantern; SPEC.md § 23, PULKA_SIM_SENT), and what
// it was told of them, kept in <data folder>/sim_lantern/pickups.json, where
// the smoke test reads what became of each.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <ctime>
#include <string>
#include <string_view>

namespace sim_lantern::pickups
{

// PULKA_SIM_SENT: "on" three games wait for the console; "child" the same, for
// an account with an age limit; "old" the console signed in before Pulka asked
// for them. The server has no such thing unless it is set.
bool offered();
bool old();     // the access at the start is an old one
bool capped();

// The handshake `text` with them; `may`: this access has the right to them.
std::string handshake(const std::string& text, bool may);

struct Answer
{
    int         status = 404;
    std::string body{};
};
// A request to /v1/pickups…: `method` "GET" or "PUT", `rest` what follows
// without the query, `now` the simulated console's clock.
Answer handle(std::string_view method, const std::string& rest, const std::string& body, std::time_t now);

}   // namespace sim_lantern::pickups
