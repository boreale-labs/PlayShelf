// export_logic — the lists Pulka exports as tables (util/table_export): the games of the Library, what is to
// get for them, the wishlist, the homebrew installed. Which columns, in which order, and what a cell holds: a figure
// that is not known is an empty cell, never 0. The columns' keys (the JSON's) are never translated nor renamed
// (docs/contributing/formats.md).
//
// Nothing of a server goes in them (its name, its address, its id), nor of the console or its users: a row says only
// whether a server has the game. Plain C++, host-tested (tests/export_logic).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "homebrew/install.hpp"
#include "lantern_app/homebrew_map.hpp"
#include "library/titles.hpp"
#include "util/table_export.hpp"

namespace export_logic
{

// The words of a table, in the app's language.
struct Words
{
    std::string title, subtitle, sheet;
    std::function<std::string(const std::string& key)> column;   // a column's header, by its key
    std::string yes, no, update, dlc;                            // what a cell says
};

// `words` as this format writes them: a JSON file is read by programs, so its cells are the same in every language
// ("yes", "no", "update", "dlc").
Words words_for(table_export::Format format, Words words);

// A game of the Library, in the order shown.
struct Game
{
    std::string             name;
    uint64_t                id = 0;
    std::string             version;        // as shown, without the "v"
    bool                    listed = false; // a catalogue read has it: the next two are known
    bool                    update_available = false;
    size_t                  dlcs_missing = 0;
    size_t                  dlcs = 0;       // on the console
    uint64_t                size = 0;       // bytes, 0: not known
    std::optional<uint64_t> play_s;         // none: the console does not say
    std::string             last_played;    // a date and time, "" when never or not known
};
table_export::Table library_table(const std::vector<Game>& games, const Words& words);

// An update or add-ons the console has not.
struct ToGet
{
    std::string name;
    uint64_t    id = 0;        // the game's
    std::string version;       // the update's
    bool        dlc = false;   // add-ons, else an update
    size_t      count = 0;     // how many add-ons
    bool        on_server = false;
};
// What a server's catalogue has of a game that the console has not (`state`): its newest update, its add-ons, a row each.
void add_to_get(std::vector<ToGet>& rows, const std::string& name, const library::Title& title, const library::Catalog& catalog,
                const library::TitleState& state);
table_export::Table to_get_table(const std::vector<ToGet>& rows, const Words& words);

struct Wish
{
    std::string name;
    uint64_t    id = 0;
    bool        installed = false, on_server = false;
};
table_export::Table wishlist_table(const std::vector<Wish>& wishes, const Words& words);

struct Homebrew
{
    std::string name, id;
    std::string version;     // "" when its install was cut
    std::string available;   // the server's, "" when not known
};
// The homebrew installed (the book's records), by name; `list`: the server's catalogue read (nullptr: none), which names
// them and says the version it has; `of_sources`: the version the sources have, by the book's key.
std::vector<Homebrew> homebrew_rows(const std::map<std::string, homebrew::Record>& installed, const lantern_app::HomebrewList* list,
                                    const std::map<std::string, std::string>& of_sources = {});
table_export::Table homebrew_table(const std::vector<Homebrew>& rows, const Words& words);

}   // namespace export_logic
