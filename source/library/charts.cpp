// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/charts.hpp"

#include <algorithm>
#include <unordered_set>

#include "library/titles.hpp"

namespace library
{

const char* chart_word(Chart chart)
{
    switch (chart) {
        case Chart::Trending: return "trending";
        case Chart::Critics: return "critics";
        case Chart::Players: return "players";
        case Chart::Gems: return "gems";
        case Chart::Local: return "local";
        case Chart::MostPlayed: return "most-played";
        case Chart::Rising: return "rising";
        case Chart::MostInstalled: return "most-installed";
        case Chart::MostDownloaded: return "most-downloaded";
        default: return "score";
    }
}

std::optional<Chart> server_chart(std::string_view kind)
{
    for (const Chart c : SERVER_CHARTS)
        if (kind == chart_word(c)) return c;
    return {};
}

int igdb_rating(const GameSignals& game)
{
    return game.igdb.count >= IGDB_TRUSTED ? std::clamp((int)game.igdb.rating, 0, 100) : 0;
}

int chart_value(Chart chart, const ChartGame& game)
{
    const Renown& r = game.renown;
    switch (chart) {
        case Chart::Score: return r.score >= CHART_SCORE ? r.score : 0;
        case Chart::Trending: return r.score >= CHART_SCORE && r.trend >= CHART_TREND ? r.trend : 0;
        case Chart::Critics: return r.critics;
        case Chart::Players: return game.players;
        // Not known at all is not little known: Atlas says nothing of it.
        case Chart::Gems: return game.players >= GEM_RATING && r.score > 0 && r.score < GEM_SCORE ? game.players : 0;
        case Chart::Local: return game.local;
        case Chart::MostPlayed:
        case Chart::Rising:
        case Chart::MostInstalled:
        case Chart::MostDownloaded: return 0;
    }
    return 0;
}

std::vector<Ranked> rank_chart(Chart chart, const std::vector<ChartGame>& games)
{
    // The games there themselves, when Atlas says something of them: their editions leave them the place, and do not
    // enter a chart they are not in (a known game's edition is not a gem).
    std::unordered_set<uint64_t> own;
    std::vector<Ranked>          out;
    for (size_t i = 0; i < games.size(); i++) {
        const ChartGame& g = games[i];
        if (g.id == g.game && (g.renown.score || g.renown.critics || g.players || g.local)) own.insert(g.game);
        if (const int value = chart_value(chart, g); value > 0) out.push_back({ i, value });
    }
    std::vector<std::string> names(games.size());
    for (const Ranked& r : out) names[r.index] = fold(games[r.index].name);
    std::ranges::stable_sort(out, [&](const Ranked& a, const Ranked& b) {
        if (a.value != b.value) return a.value > b.value;
        const int x = games[a.index].renown.score, y = games[b.index].renown.score;
        return x != y ? x > y : names[a.index] < names[b.index];
    });
    std::unordered_set<uint64_t> kept;
    std::erase_if(out, [&](const Ranked& r) {
        const ChartGame& g = games[r.index];
        return (g.id != g.game && own.contains(g.game)) || !kept.insert(g.game).second;
    });
    if (out.size() < CHART_MIN_GAMES) out.clear();
    return out;
}

}   // namespace library
