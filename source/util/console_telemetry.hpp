// console_telemetry — the three sections Pulka writes in what a console tells
// a Lantern server (SPEC.md § 5.10), once its owner agreed to them: the system,
// the games installed, and the homebrew. The time played is PlayGuard's to say.
//
// Never in it: how much was played nor when, a file's name or place, the server
// a homebrew came from, a forwarder, the room left, the serial number, sysMMC
// or emuMMC.
//
// Pure: no file, no console. Host-tested (tests/console_telemetry).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <lantern/lantern.hpp>

#include "homebrew/install.hpp"
#include "homebrew/on_card.hpp"

namespace console_telemetry
{

struct System
{
    uint32_t    model = 0;     // setsysGetProductModel, 0 not read
    bool        switch2 = false;
    std::string version;       // "23.6.0", "" not known
    std::string atmosphere;    // "1.12.0", "" none or not known
    // The Boréale agent, when it runs: its name and its version ("" not known).
    std::string agent, agent_version;
};
lantern::TelemetrySystem system_of(const System& console);

// The games, updates and add-ons among `installed` (title id -> version).
// `shown`: the version a game shows as it runs ("1.3.0"), by its base game's id.
lantern::Vector<lantern::TelemetryApp> apps_of(const std::map<uint64_t, uint32_t>& installed, const std::map<uint64_t, std::string>& shown);

// Those `book` says came from a server, then the others of the card, each name
// and version once.
lantern::Vector<lantern::TelemetryHomebrew> homebrew_of(const std::map<std::string, homebrew::Record>& book, const std::vector<homebrew::OnCard>& card);

}   // namespace console_telemetry
