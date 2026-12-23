// charts — the rankings of the Charts screen and of Home's row
// (action/charts), made from what Atlas says of the servers' games: how
// widely known each is, read more lately, what critics and players gave it,
// the well rated and little known, those much read in the console's
// language. Which games enter each one, their order and the figure each
// shows; the thresholds are here, so they are tested. A server's own charts
// come made (a section of its catalogue, SPEC.md § 6.5): only their words
// are here.
//
// Plain C++ for the host tests (tests/library_charts).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "library/popular.hpp"
#include "library/signals.hpp"

namespace library
{

// In the order the screen lists them: Atlas', then a server's.
enum class Chart : uint8_t { Score, Trending, Critics, Players, Gems, Local, MostPlayed, Rising, MostInstalled, MostDownloaded };
constexpr Chart CHARTS[] = { Chart::Score, Chart::Trending, Chart::Critics, Chart::Players, Chart::Gems, Chart::Local };

constexpr Chart SERVER_CHARTS[] = { Chart::MostPlayed, Chart::Rising, Chart::MostInstalled, Chart::MostDownloaded };

// A chart's word in the i18n keys and in config.json ("score"); a server's is the specification's ("most-played").
const char* chart_word(Chart chart);
// The chart a section of this kind is (Section::kind), nothing for a shelf.
std::optional<Chart> server_chart(std::string_view kind);

constexpr int    CHART_SCORE = 20;      // the least score worth ranking
constexpr int    CHART_TREND = 25;      // read a quarter more than before, at least
constexpr int    GEM_RATING = 80;       // a gem: the players gave it this much at least,
constexpr int    GEM_SCORE = 40;        // and its score is under this
constexpr size_t CHART_MIN_GAMES = 3;   // a chart with fewer games is not one

// What is known of a game of the servers.
struct ChartGame
{
    uint64_t    id = 0;     // its base game's title id
    uint64_t    game = 0;   // the game it is an edition of, else `id` (EditionBook::game_of)
    std::string name;       // equal ones are ranked by it
    Renown      renown;
    int         players = 0;   // IGDB players' rating, 0 when none or too few voted (igdb_rating)
    int         local = 0;     // its share of readers in the console's language, in percent; 0: not much read in it
};

struct Ranked
{
    size_t index = 0;   // in the games given
    int    value = 0;   // the figure the chart ranks by
};

// IGDB players' rating of a game, 0..100; 0 when none, or fewer than IGDB_TRUSTED voted.
int igdb_rating(const GameSignals& game);

// The figure `chart` ranks a game by, 0 when the game is not in it (a server says none of its own).
int chart_value(Chart chart, const ChartGame& game);

// The games of `chart`, the first one first: by its figure, then the better known, then by name. One for a game
// and its editions: the game's own when Atlas knows it, else the first of them. Empty under CHART_MIN_GAMES games.
std::vector<Ranked> rank_chart(Chart chart, const std::vector<ChartGame>& games);

}   // namespace library
