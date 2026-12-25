// source_words — what a source of homebrew says (homebrew/open_source), in the
// player's language, with its mark and its ink: the scale's level, the risks,
// how it is kept up, what its file says of the system. The same words
// wherever a homebrew is shown.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include <aurore.hpp>

#include "action/source_flow.hpp"

namespace source_words
{

// A few words, how they are drawn: its icon, its ink, the tint of a chip or a round of them.
struct Word
{
    std::string text;
    const char* icon = "info";
    const char* ink = "cadran/text2";
    const char* tint = "cadran/surf2";
};

Word level(open_source::Level level);
Word risk(open_source::Risk risk);        // None: none known; Unread: nobody looked
Word upkeep(open_source::Upkeep upkeep);  // "" when it is not known
Word status(open_source::Status status);  // "" when it is not said
std::string category(const std::string& key);
// How it stands on this console; "" when it is new.
Word standing(source_flow::Standing standing);

// "2026-12-01" in the language's words.
std::string day(const std::string& ymd);
// Whether this console's system is out of what its author asks, in words; "" when it is not.
std::string firmware(const std::string& min, const std::string& max);

}   // namespace source_words
