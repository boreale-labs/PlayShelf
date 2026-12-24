// export_lists — "Export" of the Library: which list (the games shown, the updates and add-ons to get, the wishlist;
// the ones with nothing in them are not offered), or the homebrew installed, then the format and the file, as PlayGuard's
// Activity does (the kit's action/export_flow). The tables are action/export_logic's. UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include "action/export_logic.hpp"
#include "action/installed_flow.hpp"
#include "library/titles.hpp"

namespace export_lists
{

// Asks which list to export; `shown`: the Library's games, its filter and order applied.
void choose(std::vector<export_logic::Game> shown);

// A game of the console as a line of these lists; `state`: what a catalogue has that it has not, `listed`: one has it.
export_logic::Game row_of(const installed_flow::Game& g, const std::string& name, const library::TitleState& state, bool listed);

// The homebrew installed.
void homebrew();

}   // namespace export_lists
