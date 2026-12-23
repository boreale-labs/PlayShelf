// charts_flow — the rankings of the servers' games, for the Charts screen
// (activity/charts_activity) and Home's row: what each one is called and
// says, its games in order. First each server's own, which it counts among
// the people who agreed to it (its catalogue's sections, SPEC.md § 5.10):
// their order alone is known, never a figure, and one server's are never
// mixed with another's. Then Atlas' six (library/charts), made from the
// games action/insights knows, with the figure they are ranked by; one
// without enough games is not in the list, and none is with config
// popular_online off. A server that ranks games but has no list yet has a
// line that says why. No view here: a screen lays them out as it likes.
// UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "action/insights.hpp"
#include "library/charts.hpp"

namespace charts_flow
{

// The source of Atlas' charts, the first half of their ids; a server's is its id in servers.json.
constexpr const char* ATLAS = "atlas";

struct Entry
{
    insights::Pick pick;
    int            value = 0;   // what the chart ranks by; 0 in a server's
};

struct List
{
    std::string        source;   // who ranks: ATLAS, or a server's id
    std::string        server;   // the server's name, "" for Atlas
    library::Chart     chart = library::Chart::Score;
    std::string        day;      // the day its data was made, or counted ("2026-12-21")
    uint64_t           waits = 0;   // no chart of this server yet: how many accounts it wants for a game (0: this is a chart)
    std::vector<Entry> games;    // the first one first: a game's number is its place, whatever a filter hides

    bool        atlas() const { return this->source == ATLAS; }
    std::string id() const { return this->source + "/" + (this->waits ? "none" : library::chart_word(this->chart)); }
};

using Lists = std::shared_ptr<const std::vector<List>>;

// The charts there are, each source's together, the servers' first (made
// again when insights were; empty before that).
Lists lists();

// The chart `id` names, nullptr when it is not there.
const List* find(const std::vector<List>& lists, const std::string& id);
// The one Home shows: the last one looked at, else the first; nullptr for none.
const List* shown(const std::vector<List>& lists);

// Where a game stands in the servers' own charts.
struct Place
{
    std::string title, source;   // "Most played", "On Attic Shelf"
    size_t      number = 0;      // from 1
};
std::vector<Place> places_of(uint64_t title_id);
// `id` is the one looked at: Home shows it from now on.
void choose(const std::string& id);

// Their words.
std::string source_text(const List& list);   // "According to Atlas", "On Attic Shelf"
std::string title(const List& list);         // "Top Atlas score"
std::string line(const List& list);          // what it ranks, in a few words
std::string about(const List& list);         // which games, or who counted them, and the day of the data
// Under a cover: the figure, or in a server's chart, which has none, whether the console has the game, else its size.
std::string value_text(const List& list, const Entry& entry);
const char* value_ink(const List& list, const Entry& entry);   // a theme key
std::string empty_text(const List& list);    // why a server has no chart yet
// A section of a server's catalogue: a ranking by its name here, a shelf by its title.
std::string section_text(const library::Section& section);

}   // namespace charts_flow
