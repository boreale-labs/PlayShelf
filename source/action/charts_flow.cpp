// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/charts_flow.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <format>
#include <unordered_map>
#include <utility>

#include <aurore/cadran/ui/live_prefs.hpp>
#include <aurore.hpp>

#include "action/library_flow.hpp"
#include "action/popular_flow.hpp"
#include "kit_text.hpp"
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

bool on_console(const Entry& e)
{
    return library::state_of(e.pick.title(), e.pick.data->fetch.catalog, *library_flow::installed()).base;
}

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

// Each server's own, in the specification's order.
void add_servers(std::vector<List>& out, const insights::Snapshot& snap)
{
    // A game opens with every server's packages of it, whoever ranks it
    std::unordered_map<uint64_t, insights::Pick> everywhere;
    if (snap.servers.size() > 1)
        for (const insights::Pick& p : snap.games) everywhere.emplace(p.title().id, p);
    for (const auto& data : snap.servers) {
        List of;
        of.source = data->server.id;
        of.server = data->server.name;
        const auto& sections = data->fetch.catalog.sections;
        size_t      made = 0;
        bool        any = false;
        for (const library::Chart chart : library::SERVER_CHARTS) {
            const auto s = std::ranges::find(sections, std::string(library::chart_word(chart)), &library::Section::kind);
            if (s == sections.end()) continue;
            any = true;
            List list = of;
            list.chart = chart;
            list.day = s->calculated;
            for (const size_t i : library::select_titles(data->titles, "", library::Sort::Section, s->id))
                if (const uint64_t id = data->titles[i].id) {
                    const auto all = everywhere.find(id);
                    list.games.push_back({ all == everywhere.end() ? insights::Pick{ data, i } : all->second });
                }
            klog::verbose("charts", "a server's {}: {} game(s)", library::chart_word(chart), list.games.size());
            if (list.games.size() < library::CHART_MIN_GAMES) {
                klog::warn("charts", "a server's {} left out: {} of its {} game(s) in the catalogue read", library::chart_word(chart),
                           list.games.size(), s->items.size());
                continue;
            }
            out.push_back(std::move(list));
            made++;
        }
        if (!any && data->fetch.rankings) {
            of.waits = std::max<uint64_t>(*data->fetch.rankings, 1);
            out.push_back(std::move(of));
        }
        klog::debug("charts", "a server: {} chart(s), ranks games {}", made, data->fetch.rankings.has_value());
    }
}

void add_atlas(std::vector<List>& out, const insights::Snapshot& snap, const std::string& locale)
{
    const auto                            started = std::chrono::steady_clock::now();
    const std::vector<library::ChartGame> games = known_games(snap.games, locale);
    const size_t                          before = out.size();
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
        out.push_back(std::move(list));
    }
    klog::debug("charts", "Atlas: {} chart(s) of {} server game(s) for \"{}\" in {} ms", out.size() - before, games.size(), locale,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
}

// "21 December 2026", "" when `day` is not one.
std::string day_text(const std::string& day)
{
    unsigned y = 0, m = 0, d = 0;
    if (std::sscanf(day.c_str(), "%4u-%2u-%2u", &y, &m, &d) != 3 || m < 1 || m > 12) return "";
    return aurore::getStr("pulka/game/date", d, aurore::getStr(std::format("cadran/months/{}", m)), y, m);
}
}   // namespace

Lists lists()
{
    const auto        snap = insights::now();
    const bool        online = config::get().popular_online;
    const std::string locale = live_prefs::locale();
    if (snap == s_from && online == s_online && locale == s_locale) return s_lists;
    if (online != s_online) klog::debug("charts", "Atlas data {}", online ? "on" : "off: none of its charts");
    s_from = snap;
    s_online = online;
    s_locale = locale;
    auto made = std::make_shared<std::vector<List>>();
    add_servers(*made, *snap);
    if (online) add_atlas(*made, *snap, locale);
    s_lists = std::move(made);
    return s_lists;
}

const List* find(const std::vector<List>& lists, const std::string& id)
{
    const auto it = std::ranges::find_if(lists, [&id](const List& l) { return l.id() == id; });
    return it == lists.end() ? nullptr : &*it;
}

const List* shown(const std::vector<List>& lists)
{
    if (const List* chosen = find(lists, config::get().home_chart); chosen && !chosen->waits) return chosen;
    const auto first = std::ranges::find(lists, 0u, &List::waits);
    return first == lists.end() ? nullptr : &*first;
}

std::vector<Place> places_of(uint64_t title_id)
{
    std::vector<Place> out;
    const Lists        all = lists();
    for (const List& l : *all) {
        if (l.atlas()) continue;
        const auto it = std::ranges::find(l.games, title_id, [](const Entry& e) { return e.pick.title().id; });
        if (it != l.games.end()) out.push_back({ title(l), source_text(l), (size_t)(it - l.games.begin()) + 1 });
    }
    return out;
}

void choose(const std::string& id)
{
    if (config::get().home_chart == id) return;
    klog::info("charts", "chart looked at: {}", id.substr(id.find('/') + 1));   // not which server
    config::get().home_chart = id;
    ui::save_config();
}

std::string source_text(const List& list)
{
    return list.atlas() ? "pulka/charts/atlas"_i18n : aurore::getStr("pulka/charts/server", list.server);
}

std::string title(const List& list)
{
    if (list.waits) return "pulka/charts/empty_title"_i18n;
    return aurore::getStr(std::format("pulka/charts/names/{}", library::chart_word(list.chart)));
}

std::string line(const List& list)
{
    if (list.waits) return "pulka/charts/server_none"_i18n;
    return aurore::getStr(std::format("pulka/charts/lines/{}", library::chart_word(list.chart)));
}

std::string about(const List& list)
{
    if (list.waits) return "";
    const std::string day = day_text(list.day);
    if (list.atlas()) return day.empty() ? "pulka/charts/about"_i18n : aurore::getStr("pulka/charts/about_day", day);
    return day.empty() ? "pulka/charts/about_server"_i18n : aurore::getStr("pulka/charts/about_server_day", day);
}

std::string value_text(const List& list, const Entry& entry)
{
    if (!list.atlas()) return on_console(entry) ? "pulka/library/installed"_i18n : library_flow::size_text(entry.pick.title().size);
    return aurore::getStr(std::format("pulka/charts/values/{}", library::chart_word(list.chart)), entry.value);
}

const char* value_ink(const List& list, const Entry& entry)
{
    return list.atlas() || on_console(entry) ? "cadran/teal" : "cadran/text3";
}

std::string empty_text(const List& list)
{
    return aurore::getStr("pulka/charts/server_none_text", list.waits, kit_text::str("sharing/title"));
}

std::string section_text(const library::Section& section)
{
    if (const auto chart = library::server_chart(section.kind))
        return aurore::getStr(std::format("pulka/charts/names/{}", library::chart_word(*chart)));
    return section.title.empty() ? section.id : section.title;
}

}   // namespace charts_flow
