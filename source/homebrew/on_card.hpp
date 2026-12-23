// on_card — the homebrew programs on the SD card as the Homebrew Menu finds
// them: the .nro files of sd:/switch and of the folders in it, each with the
// name and the version it gives itself. One that names itself nothing is left
// out: a file's name is the user's own.
//
// Reads files only, a few hundred bytes of each. Host-tested
// (tests/console_telemetry).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

namespace homebrew
{

struct OnCard
{
    std::string path;      // from the SD root: "switch/foo/foo.nro"
    std::string name, version;   // its own; the version may be ""
};

// At most MAX_ON_CARD, in the order of their paths. Blocking.
constexpr size_t    MAX_ON_CARD = 1000;
std::vector<OnCard> on_card(const std::string& sd_root);

}   // namespace homebrew
