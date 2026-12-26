// game_answer — where the console stands on a game (action/game_stand), in the words, the icon and the ink
// its page shows under its name: the update to install and the add-ons to get, up to date, not installed and
// which server has it, how its download goes. The same in both looks. UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "action/game_stand.hpp"
#include "action/library_flow.hpp"

namespace game_answer
{

// A game as its page knows it.
struct Game
{
    uint64_t                                    title_id = 0;
    const library_flow::GameLines&              lines;
    std::shared_ptr<const library_flow::Loaded> data;   // nullptr: no server read has it
    size_t                                      index = 0;
};
game_stand::Known known(const Game& game);

struct Answer
{
    std::string text;
    const char* icon = "info";
    const char* ink  = "cadran/text2";
};
Answer of(const Game& game);

// Why nothing of it can come now: every server that has it is in maintenance. "" when one can give it.
std::string closed(const Game& game);

}   // namespace game_answer
