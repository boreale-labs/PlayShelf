// sim_lantern_telemetry — what the demo's Lantern server (sim_lantern) asks a
// console to share (§ 5.10, PULKA_SIM_SHARING), and what it was told. The
// document, what was stopped and the console's id on it stay in <data
// folder>/sim_lantern/telemetry.json, where the smoke test reads what left
// Pulka.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <string_view>

namespace sim_lantern::telemetry
{

// PULKA_SIM_SHARING=on: the server asks for everything, whatever Pulka reads of it.
bool offered();
// The server does not answer, while <data folder>/sim_lantern/down is there.
bool down();

// The handshake `text` with the offer and its limits.
std::string handshake(const std::string& text);

struct Answer
{
    int         status = 404;
    std::string body{};
};
// A request to /v1/telemetry…: `method` "GET", "PUT" or "DELETE", `rest` what
// follows ("/<console>/<homebrew>[/<choice>]", without the query).
Answer handle(std::string_view method, const std::string& rest, const std::string& body);

// The access that shared it is withdrawn: it goes too, and `withdrawn` says so.
void withdraw();

}   // namespace sim_lantern::telemetry
