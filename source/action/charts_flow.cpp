// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/charts_flow.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <format>
#include <utility>

#include <aurore/cadran/ui/live_prefs.hpp>
#include <aurore.hpp>

#include "action/popular_flow.hpp"
#include "library/rows.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace charts_flow
{

namespace
{
Lists                                     s_lists = std::make_shared<std::vector<List>>();
// What they were made from: the snapshot (insights makes another one when
// Atlas' files, the catalogues or the console's games change), the setting
// and the language.
std::shared_ptr<const insights::Snapshot> s_from;
bool                                      s_online = false;
std::string                               s_locale;

// The day of the file a chart is read from.
std::string day_of(library::Chart chart)
{
    using library::Chart;
    if (chart == Chart::Players || chart == Chart::Gems) return popular_flow::signals()->generated();
    if (chart == Chart::Local) return popular_flow::reach()->generated();
    return popular_flow::popular_day();
}

// What Atlas knows of the servers' games. An edition it does not know by itself goes by the game it is one of.
std::vector<library::ChartGame> known_games(const std::vector<insights::Pick>& picks, const std::string& locale)
{
    const auto        signals = popular_flow::signals();
    const auto        editions = popular_flow::editions();
    const auto        reach = popular_flow::reach();
    const std::string language = library::language_of(locale);

    std::vector<library::ChartGame> out;
    out.reserve(picks.size());
    for (const insights::Pick& p : picks) {
        library::ChartGame g;
        g.id = library::base_of(p.title().id);
        g.game = editions->game_of(g.id);
        g.name = p.title().name;
        g.renown = popular_flow::of(g.id);
        if (!g.renown.score) g.renown = popular_flow::of(g.game);
        const library::GameSignals* sig = signals->find(g.id);
        if (!sig || !library::igdb_rating(*sig)) sig = signals->find(g.game);
        g.players = sig ? library::igdb_rating(*sig) : 0;
        for (const uint64_t id : { g.id, g.game })
            if (!g.local && library::read_in_language(*reach, id, language)) g.local = reach->share(id, language);
        out.push_back(std::move(g));
    }
    return out;
}

Lists make(const insights::Snapshot& snap, const std::string& locale)
{
    const auto                            started = std::chrono::steady_clock::now();
    const std::vector<library::ChartGame> games = known_games(snap.games, locale);
    auto                                  out = std::make_shared<std::vector<List>>();
    for (const library::Chart chart : library::CHARTS) {
        const std::vector<library::Ranked> ranked = library::rank_chart(chart, games);
        klog::verbose("charts", "{}: {} game(s)", library::chart_word(chart), ranked.size());
        if (ranked.empty()) continue;
        List list;
        list.source = ATLAS;
        list.chart = chart;
        list.day = day_of(chart);
        list.games.reserve(ranked.size());
        for (const library::Ranked& r : ranked) list.games.push_back({ snap.games[r.index], r.value });
        out->push_back(std::move(list));
    }
    klog::debug("charts", "made: {} chart(s) of {} server game(s) for \"{}\" in {} ms", out->size(), games.size(), locale,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    return out;
}
}   // namespace

Lists lists()
{
    const auto        snap = insights::now();
    const bool        online = config::get().popular_online;
    const std::string locale = live_prefs::locale();
    if (snap == s_from && online == s_online && locale == s_locale) return s_lists;
    if (online != s_online) klog::debug("charts", "Atlas data {}", online ? "on" : "off: no chart");
    s_from = snap;
    s_online = online;
    s_locale = locale;
    s_lists = online ? make(*snap, locale) : std::make_shared<std::vector<List>>();
    return s_lists;
}

const List* find(const std::vector<List>& lists, const std::string& id)
{
    const auto it = std::ranges::find_if(lists, [&id](const List& l) { return l.id() == id; });
    return it == lists.end() ? nullptr : &*it;
}

const List* shown(const std::vector<List>& lists)
{
    if (const List* chosen = find(lists, config::get().home_chart)) return chosen;
    return lists.empty() ? nullptr : &lists.front();
}

void choose(const std::string& id)
{
    if (config::get().home_chart == id) return;
    klog::info("charts", "chart looked at: {} -> {}", config::get().home_chart, id);
    config::get().home_chart = id;
    ui::save_config();
}

std::string source_text(const List&)
{
    return "pulka/charts/atlas"_i18n;
}

std::string title(const List& list)
{
    return aurore::getStr(std::format("pulka/charts/names/{}", library::chart_word(list.chart)));
}

std::string line(const List& list)
{
    return aurore::getStr(std::format("pulka/charts/lines/{}", library::chart_word(list.chart)));
}

std::string about(const List& list)
{
    unsigned y = 0, m = 0, d = 0;
    if (std::sscanf(list.day.c_str(), "%4u-%2u-%2u", &y, &m, &d) != 3 || m < 1 || m > 12) return "pulka/charts/about"_i18n;
    const std::string month = aurore::getStr(std::format("cadran/months/{}", m));
    return aurore::getStr("pulka/charts/about_day", aurore::getStr("pulka/game/date", d, month, y, m));
}

std::string value_text(const List& list, const Entry& entry)
{
    return aurore::getStr(std::format("pulka/charts/values/{}", library::chart_word(list.chart)), entry.value);
}

}   // namespace charts_flow
