// game_page — a catalogue's game opened on its page (activity/game_activity),
// from the Catalogue and the Home tab: its lines, its icon (the server's,
// else the title database's, else Nlib API's), and more of the catalogue's
// games of its publisher and of its genre (as far as their facts are known
// yet), each opening its own page. And a game of the console's, from the
// Library and the main screen.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "action/installed_flow.hpp"
#include "action/library_flow.hpp"
#include "ui/ui.hpp"

namespace game_page
{

// The game `index` of data->titles.
void open(const std::shared_ptr<const library_flow::Loaded>& data, size_t index);

// A game of the console: what a catalogue that has it offers, else what the
// console has of it; and to delete it, asked first, `deleted` told what is
// left once it is done.
using Games = std::shared_ptr<const std::vector<installed_flow::Game>>;
void open_console(uint64_t game_id, const std::function<void(const Games&)>& deleted = {});


// What can be done with a game of the console's, from its page and the storage screen: its saves
// copied and put back, its files checked, compressed, and deleted, last, asked first.
std::vector<ui::Choice> console_lines(uint64_t game_id, const std::string& name, const std::function<void(const Games&)>& deleted = {});

}   // namespace game_page
