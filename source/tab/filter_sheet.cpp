// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/filter_sheet.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <memory>

#include <aurore/cadran/ui/live_prefs.hpp>

#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/safe_sheet.hpp"
#include "library/titles.hpp"
#include "titledb/nlib.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace filter_sheet
{
namespace
{
using State = library::Filter::State;

struct Sheet
{
    library::Filter*      filter;
    std::vector<uint64_t> games;
    States                states;
    Order                 order;
    std::function<void()> changed;
};

const char* state_key(State s)
{
    switch (s) {
        case State::Missing: return "pulka/filters/state_missing";
        case State::Installed: return "pulka/filters/state_installed";
        case State::ToUpdate: return "pulka/filters/state_to_update";
        case State::DlcsMissing: return "pulka/filters/state_dlcs_missing";
        case State::NeverPlayed: return "pulka/filters/state_never_played";
        default: return "pulka/filters/any";
    }
}

// The game modes of Atlas' games.json worth asking for (Wikidata's ids), as the
// i18n key naming each; nullptr for the others (single-player is nearly every game).
const char* mode_key(const std::string& id)
{
    if (id == "Q1758804") return "pulka/filters/mode_coop";
    if (id == "Q61005756") return "pulka/filters/mode_same_screen";
    if (id == "Q719798") return "pulka/filters/mode_versus";
    if (id == "Q6895044") return "pulka/filters/mode_multi";
    return nullptr;
}

std::string players_text(int players)
{
    return players == 1 ? "pulka/filters/players_one"_i18n
         : players >= 2 ? "pulka/filters/players_many"_i18n
                        : "pulka/filters/any"_i18n;
}

// The language Pulka speaks, as Nlib API names it.
std::string own_language()
{
    return titledb::nlib_language(live_prefs::locale());
}

void show(std::shared_ptr<Sheet> sheet);
std::string summary_of(const library::Filter& f);

// A choice made: applied, told, the sheet open again.
std::function<void()> then(const std::shared_ptr<Sheet>& sheet, std::function<void(library::Filter&)> change)
{
    return [sheet, change]() {
        const std::string before = summary_of(*sheet->filter);
        change(*sheet->filter);
        klog::info("filters", "filter changed: \"{}\" -> \"{}\"", before, summary_of(*sheet->filter));
        if (sheet->changed) sheet->changed();
        show(sheet);
    };
}

// How many of the games have each value.
using Counts = std::map<std::string, size_t>;
constexpr size_t SEARCHED = 12;   // values from which a list has a search

// A picker among the values of `counts`, the ones most games have first, each with how many
// (`name`: its words), for the field `field` of the filter; "any" before them.
void pick_value(const std::shared_ptr<Sheet>& sheet, const std::string& title, const Counts& counts,
                const std::function<std::string(const std::string&)>& name, std::string library::Filter::*field)
{
    struct Value
    {
        std::string id, label, key;
        size_t      games;
    };
    std::vector<Value> known;
    for (const auto& [id, games] : counts) {
        const std::string label = name ? name(id) : id;
        known.push_back({ id, label, library::fold(label), games });
    }
    std::ranges::sort(known, [](const Value& a, const Value& b) { return a.games != b.games ? a.games > b.games : a.key < b.key; });
    std::vector<std::string> values = { "" }, labels = { "pulka/filters/any"_i18n };
    for (const Value& v : known) {
        values.push_back(v.id);
        labels.push_back(std::format("{} · {}", v.label, v.games));   // as the chips of Games count theirs
    }
    ui::PickOptions options;
    if (known.size() >= SEARCHED) {
        options.search = "pulka/home/search"_i18n;
        options.clear = "pulka/filters/any"_i18n;
    }
    const auto at = std::find(values.begin(), values.end(), sheet->filter->*field);
    ui::pick(title, labels, at == values.end() ? 0 : (int)(at - values.begin()), [sheet, values, field](int i) {
        then(sheet, [&](library::Filter& f) { f.*field = values[(size_t)i]; })();
    }, true, {}, {}, {}, options);
}

void show(std::shared_ptr<Sheet> sheet)
{
    using Choice = ui::Choice;
    library::Filter&    f = *sheet->filter;
    std::vector<Choice> lines;
    klog::debug("filters", "sheet shown over {} game(s), filter active {}", sheet->games.size(), f.active());

    // The genres and publishers the games' facts know.
    Counts genres, publishers;
    for (uint64_t id : sheet->games) {
        const library::Facts facts = nlib_flow::facts(id);
        for (const std::string& g : facts.categories)
            if (g != "Other") genres[g]++;
        if (!facts.publisher.empty()) publishers[facts.publisher]++;
    }

    // The series and studios Atlas knows of these games, by their English names.
    Counts series, studios, modes, themes;   // modes: Wikidata ids of the ones worth asking for
    {
        const auto signals = popular_flow::signals();
        for (uint64_t id : sheet->games)
            if (const library::GameSignals* g = signals->find(library::base_of(id))) {
                for (const library::Trait& t : g->series)
                    if (!t.label.empty()) series[t.label]++;
                for (const library::Trait& t : g->developers)
                    if (!t.label.empty()) studios[t.label]++;
                for (const library::Trait& t : g->themes)
                    if (!t.label.empty()) themes[t.label]++;
                for (const library::Trait& t : g->modes)
                    if (mode_key(t.id)) modes[t.id]++;
            }
    }

    klog::debug("filters", "choices: {} genre(s), {} publisher(s), {} mode(s), {} theme(s), {} series, {} studio(s)", genres.size(),
                publishers.size(), modes.size(), themes.size(), series.size(), studios.size());
    if (!sheet->order.labels.empty()) {
        const Order& o = sheet->order;
        lines.emplace_back("pulka/library/sort"_i18n, [sheet]() {
            const Order& order = sheet->order;
            ui::pick("pulka/library/sort"_i18n, order.labels, order.chosen, [sheet](int i) {
                klog::info("filters", "order {} -> {}", sheet->order.chosen, i);
                sheet->order.chosen = i;
                if (sheet->order.pick) sheet->order.pick(i);
                show(sheet);
            });
        }, "list", o.labels[(size_t)std::min<int>(o.chosen, (int)o.labels.size() - 1)]);
    }
    const std::string any = "pulka/filters/any"_i18n;
    lines.emplace_back("pulka/filters/genre"_i18n, [sheet, genres]() {
        pick_value(sheet, "pulka/filters/genre"_i18n, genres, nlib_flow::genre_name, &library::Filter::genre);
    }, "folder", f.genre.empty() ? any : nlib_flow::genre_name(f.genre));

    // What few ask for: in a sheet of its own, unless there is only one.
    std::vector<Choice> finer;
    std::string         asked;   // what is set of them
    const auto          fine = [&](const char* key, const char* icon, const Counts& counts, std::string library::Filter::*field,
                          const std::function<std::string(const std::string&)>& name = {}) {
        const std::string& now = f.*field;
        if (counts.empty() && now.empty()) return;
        const std::string title = aurore::getStr(key), shown = now.empty() ? "" : name ? name(now) : now;
        if (!shown.empty()) asked += (asked.empty() ? "" : " · ") + shown;
        finer.emplace_back(title, [sheet, title, counts, name, field]() { pick_value(sheet, title, counts, name, field); }, icon,
                           shown.empty() ? any : shown);
    };
    fine("pulka/filters/publisher", "server", publishers, &library::Filter::publisher);
    fine("pulka/filters/studio", "server", studios, &library::Filter::studio);
    fine("pulka/filters/series", "folder", series, &library::Filter::series);
    fine("pulka/filters/theme", "sparkle", themes, &library::Filter::theme, nlib_flow::theme_name);
    fine("pulka/filters/mode", "gamepad", modes, &library::Filter::mode, [](const std::string& id) {
        const char* key = mode_key(id);
        return aurore::getStr(key ? key : "pulka/filters/any");
    });
    lines.emplace_back("pulka/filters/players"_i18n, [sheet]() {
        const std::vector<std::string> labels = { players_text(0), players_text(1), players_text(2) };
        ui::pick("pulka/filters/players"_i18n, labels, std::min(sheet->filter->players, 2), [sheet](int i) {
            then(sheet, [i](library::Filter& x) { x.players = i; })();
        });
    }, "gamepad", players_text(f.players));
    const std::string own = own_language();
    lines.emplace_back("pulka/game/language_chip"_i18n, then(sheet, [own](library::Filter& x) {
        x.language = x.language.empty() ? own : "";
    }), "globe").switched(!f.language.empty());

    // What the console has of them.
    std::vector<State> states = { State::Any };
    if (sheet->states == States::Catalogue) states.insert(states.end(), { State::Missing, State::Installed });
    states.insert(states.end(), { State::ToUpdate, State::DlcsMissing });
    if (sheet->states == States::Library) states.push_back(State::NeverPlayed);
    lines.emplace_back("pulka/filters/state"_i18n, [sheet, states]() {
        std::vector<std::string> labels;
        for (State s : states) labels.push_back(aurore::getStr(state_key(s)));
        const auto at = std::find(states.begin(), states.end(), sheet->filter->state);
        ui::pick("pulka/filters/state"_i18n, labels, at == states.end() ? 0 : (int)(at - states.begin()),
                 [sheet, states](int i) { then(sheet, [&](library::Filter& x) { x.state = states[(size_t)i]; })(); });
    }, "download", aurore::getStr(state_key(f.state)));
    lines.emplace_back("pulka/filters/hide_demos"_i18n, then(sheet, [](library::Filter& x) {
        x.hide_demos = !x.hide_demos;
    }), "eye").switched(f.hide_demos);
    if (finer.size() == 1) lines.push_back(finer.front());
    else if (!finer.empty())
        lines.emplace_back("pulka/filters/more"_i18n, [finer]() {
            klog::debug("filters", "the finer ones: {} line(s)", finer.size());
            safe_sheet::open("pulka/filters/more"_i18n, finer, "pulka/filters/note"_i18n);
        }, "tools", asked.empty() ? any : asked);
    if (f.active())
        lines.emplace_back("pulka/filters/clear"_i18n, then(sheet, [](library::Filter& x) { x = library::Filter(); }),
                           "trash", "", "", Choice::Tone::DANGER);
    safe_sheet::open(sheet->order.labels.empty() ? "pulka/filters/title"_i18n : "pulka/shore/sort"_i18n, lines, "pulka/filters/note"_i18n);
}
std::string summary_of(const library::Filter& f)
{
    return summary(f);
}
}   // namespace

void open(library::Filter* filter, std::vector<uint64_t> games, States states, Order order, std::function<void()> changed)
{
    if (!filter) {
        klog::debug("filters", "sheet not opened: no filter");
        return;
    }
    klog::info("filters", "filter sheet opened, {} game(s)", games.size());
    show(std::make_shared<Sheet>(Sheet{ filter, std::move(games), states, std::move(order), std::move(changed) }));
}

std::string summary(const library::Filter& f)
{
    std::vector<std::string> parts;
    if (!f.genre.empty()) parts.push_back(nlib_flow::genre_name(f.genre));
    if (!f.publisher.empty()) parts.push_back(f.publisher);
    if (!f.series.empty()) parts.push_back(f.series);
    if (!f.studio.empty()) parts.push_back(f.studio);
    if (const char* key = f.mode.empty() ? nullptr : mode_key(f.mode)) parts.push_back(aurore::getStr(key));
    if (!f.theme.empty()) parts.push_back(nlib_flow::theme_name(f.theme));
    if (f.players) parts.push_back(players_text(f.players));
    if (!f.language.empty()) parts.push_back("pulka/game/language_chip"_i18n);
    if (f.state != State::Any) parts.push_back(aurore::getStr(state_key(f.state)));
    if (f.hide_demos) parts.push_back("pulka/filters/no_demos"_i18n);
    std::string out;
    for (size_t i = 0; i < parts.size() && i < 2; i++) out += (i ? " · " : "") + parts[i];
    if (parts.size() > 2) out += " · +" + std::to_string(parts.size() - 2);
    return out;
}

bool needs_facts(const library::Filter& f)
{
    return !f.genre.empty() || !f.publisher.empty() || !f.language.empty() || f.players || f.hide_demos;
}

library::Selection selection(const library::Filter& filter, const std::shared_ptr<const library_flow::Loaded>& data,
                             const std::shared_ptr<const library_flow::Installed>& installed)
{
    library::Selection pick;
    pick.filter = filter;
    pick.facts = [](uint64_t title_id) { return nlib_flow::facts(title_id); };
    pick.state = [data, installed](const library::Title& t) { return library::state_of(t, data->fetch.catalog, *installed); };
    // Atlas' scores and traits, for the Best... sorts and the series and studio filters.
    const auto signals = popular_flow::signals();
    pick.score = [signals](uint64_t title_id, library::Sort sort) {
        const uint64_t base = library::base_of(title_id);
        switch (sort) {
            case library::Sort::BestKnown: return popular_flow::of(base).score;
            case library::Sort::BestReviewed: return popular_flow::of(base).critics;
            case library::Sort::BestRated: {
                const library::GameSignals* g = signals->find(base);
                return g ? library::players_rating(*g) : 0;
            }
            default: return 0;
        }
    };
    // A search also finds a game by its series or its developers.
    pick.related = [signals](uint64_t title_id) {
        const library::GameSignals* g = signals->find(library::base_of(title_id));
        return g ? library::related_names(*g) : std::string();
    };
    pick.traits = [signals](uint64_t title_id, const library::Filter& asked) {
        const library::GameSignals* g = signals->find(library::base_of(title_id));
        auto has = [](const std::vector<library::Trait>& traits, const std::string& label) {
            return std::ranges::any_of(traits, [&label](const library::Trait& t) { return t.label == label; });
        };
        auto has_id = [](const std::vector<library::Trait>& traits, const std::string& wanted) {
            return std::ranges::any_of(traits, [&wanted](const library::Trait& t) { return t.id == wanted; });
        };
        return g && (asked.series.empty() || has(g->series, asked.series)) && (asked.studio.empty() || has(g->developers, asked.studio)) &&
               (asked.mode.empty() || has_id(g->modes, asked.mode)) && (asked.theme.empty() || has(g->themes, asked.theme));
    };
    return pick;
}

}   // namespace filter_sheet
