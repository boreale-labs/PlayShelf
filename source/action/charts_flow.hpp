// charts_flow — the rankings of the servers' games, for the Charts screen
// (activity/charts_activity) and Home's row: what each one is called and
// says, its games in order with the figure they are ranked by. Atlas' six
// (library/charts), made from the games action/insights knows; a chart
// without enough games is not in the list, and none is with config
// popular_online off. What a server ranks itself will be other sources in
// the same list. No view here: a screen lays them out as it likes.
// UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "action/insights.hpp"
#include "library/charts.hpp"

namespace charts_flow
{

// The source of Atlas' charts, the first half of their ids.
constexpr const char* ATLAS = "atlas";

struct Entry
{
    insights::Pick pick;
    int            value = 0;   // what the chart ranks by
};

struct List
{
    std::string        source;   // who ranks: ATLAS
    library::Chart     chart = library::Chart::Score;
    std::string        day;      // the day its data was made ("2026-12-21")
    std::vector<Entry> games;    // the first one first: a game's number is its place, whatever a filter hides

    std::string id() const { return this->source + "/" + library::chart_word(this->chart); }
};

using Lists = std::shared_ptr<const std::vector<List>>;

// The charts there are, each source's together (made again when insights
// were; empty before that).
Lists lists();

// The chart `id` names, nullptr when it is not there.
const List* find(const std::vector<List>& lists, const std::string& id);
// The one Home shows: the last one looked at, else the first; nullptr for none.
const List* shown(const std::vector<List>& lists);
// `id` is the one looked at: Home shows it from now on.
void choose(const std::string& id);

// Their words.
std::string source_text(const List& list);   // "According to Atlas"
std::string title(const List& list);         // "Top Atlas score"
std::string line(const List& list);          // what it ranks, in a few words
std::string about(const List& list);         // which games, and the day of the data
std::string value_text(const List& list, const Entry& entry);

}   // namespace charts_flow
