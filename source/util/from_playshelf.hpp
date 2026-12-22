// from_playshelf — Pulka was called PlayShelf: what it kept under that name
// is taken over once, and what is left of that name is removed.
//
// - plan(): its files and secrets, for the kit's app_rename::run(), at every
//   start before anything reads or writes the data folder. Another homebrew,
//   Playshelf, writes in the same folder of the SD card (names there do not
//   tell upper from lower case): only what this closed list names is moved.
// - tidy(): what the earlier name is written in: the settings' theme file,
//   the user's theme files, the console's name on the servers, the Boréale
//   homebrews' registry and bell, sphaira's entry, SeedSwap's copy. The step
//   4 of the migrations (source/main.cpp).
// - remove_app(): the earlier .nro, once this build has reached its first
//   screen, and only when its own name and author say it is ours: the other
//   Playshelf installs itself at the same place.
//
// All of this goes with the first release after 1.0.0 (plans:
// pulka/suivi.md). Plain C++ for the host tests (tests/from_playshelf).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "util/app_rename.hpp"

namespace from_playshelf
{

// As app_rename::Report's: 'I', 'W'…, and the line. The journal is not open
// yet when they are made. Nothing of what the files hold.
using Lines = std::vector<std::pair<char, std::string>>;

app_rename::Plan plan();

// How many files it changed, moved or removed. What cannot be written is left
// as it is, and said. Does nothing the second time. `data_dir`: this app's,
// once the files are in it; `sd_root`: "/" on the console.
size_t tidy(const std::string& data_dir, const std::string& sd_root, Lines* lines);

// `self`: the running .nro ("/switch/pulka/pulka.nro"), "" when it was not
// started from the SD card: nothing is removed then, the earlier one may be
// the only one installed. How many files went.
size_t remove_app(const std::string& sd_root, const std::string& self, Lines* lines);

// Whether the .nro at `path` says it is PlayShelf by JigSawFr (its NACP).
bool is_our_nro(const std::string& path);

}   // namespace from_playshelf
