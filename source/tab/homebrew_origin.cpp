// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/homebrew_origin.hpp"

#include <algorithm>
#include <set>

#include "action/safe_sheet.hpp"
#include "activity/camp_activity.hpp"
#include "activity/homebrew_sources.hpp"
#include "tab/shelf_choice.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "view/source_words.hpp"

using namespace aurore::literals;

namespace homebrew_origin
{

namespace
{
shelf_choice::Catalogue& choice() { return shelf_choice::catalogue(); }

bool is_source(const std::string& from) { return from.starts_with("https://"); }

std::string name_of(const homebrew::Source& source) { return source.name.empty() ? open_source::host_of(source.address) : source.name; }

// The place chosen may be gone since: everywhere then.
void settle()
{
    std::string& from = choice().homebrew_from;
    if (from.empty()) return;
    if (is_source(from)) {
        const homebrew::Source* source = source_flow::sources().find(from);
        if (source && source->on) return;
    } else if (std::ranges::contains(homebrew_flow::paired(), from, &lantern_kit::Server::id)) {
        return;
    }
    klog::debug("homebrew", "the place chosen is gone: everywhere");
    from.clear();
}
}   // namespace

HomebrewPanel::What shown()
{
    settle();
    const shelf_choice::Catalogue& c = choice();
    HomebrewPanel::What            what;
    what.sources = c.homebrew_from.empty() || is_source(c.homebrew_from);
    if (is_source(c.homebrew_from)) what.source = c.homebrew_from;
    else
        for (lantern_kit::Server& server : homebrew_flow::paired())
            if (c.homebrew_from.empty() || server.id == c.homebrew_from) what.servers.push_back(std::move(server));
    what.query = c.query;
    if (what.sources) what.category = c.homebrew_category;   // the servers have none
    what.order = (HomebrewPanel::Order)c.homebrew_order;
    return what;
}

bool one_chosen()
{
    settle();
    return !choice().homebrew_from.empty();
}

std::string text()
{
    settle();
    const std::string& from = choice().homebrew_from;
    std::string        only;
    size_t             places = 0;
    for (const homebrew::Source& source : source_flow::sources().all()) {
        if (!source.on) continue;
        if (source.address == from) return name_of(source);
        only = name_of(source);
        places++;
    }
    for (const lantern_kit::Server& server : homebrew_flow::paired()) {
        if (server.id == from) return server.name;
        only = server.name;
        places++;
    }
    return places == 1 ? only : "pulka/sources/everywhere"_i18n;
}

void pick(const std::function<void()>& changed)
{
    settle();
    std::vector<ui::Choice> choices;
    const auto              place = [&](const std::string& name, const std::string& from, const char* icon, const std::string& detail) {
        const bool here = choice().homebrew_from == from;
        choices.emplace_back(name, [from, changed]() {
            klog::info("homebrew", "shown from {}", from.empty() ? "everywhere" : is_source(from) ? open_source::host_of(from) : "a server");
            choice().homebrew_from = from;
            changed();
        }, here ? "check" : icon, detail, "", here ? ui::Choice::Tone::ON : ui::Choice::Tone::PLAIN);
    };
    place("pulka/sources/everywhere"_i18n, "", "home", "");
    for (const homebrew::Source& source : source_flow::sources().all())
        if (source.on) {
            const source_flow::Data read = source_flow::read_of(source.address);
            place(name_of(source), source.address, "globe", read ? std::to_string(read->rows.size()) : "");
        }
    for (const lantern_kit::Server& server : homebrew_flow::paired()) place(server.name, server.id, "server", "");
    if (auto camp = CampActivity::choice()) choices.push_back(std::move(*camp));
    choices.emplace_back("pulka/sources/add"_i18n, []() { homebrew_sources::add(); }, "plus");
    choices.emplace_back("pulka/sources/manage"_i18n, []() { homebrew_sources::open(); }, "list");
    safe_sheet::open("pulka/sources/from"_i18n, std::move(choices));
}

void pick_order(const std::function<void()>& changed)
{
    std::vector<std::string> names;
    for (size_t i = 0; i < shelf_choice::HOMEBREW_ORDERS; i++) names.push_back(shelf_choice::homebrew_order_text(i));
    ui::pick("pulka/library/sort"_i18n, names, (int)choice().homebrew_order, [changed](int i) {
        klog::info("homebrew", "homebrew order {} -> {}", choice().homebrew_order, i);
        choice().homebrew_order = (size_t)i;
        changed();
    });
}

std::string category_text()
{
    return choice().homebrew_category.empty() ? "" : source_words::category(choice().homebrew_category);
}

void pick_category(const std::function<void()>& changed)
{
    std::set<std::string> there;
    for (const source_flow::Data& from : source_flow::read())
        if (!is_source(choice().homebrew_from) || from->address == choice().homebrew_from)
            for (const open_source::Row& row : from->rows)
                if (!row.category.empty()) there.insert(row.category);
    std::vector<std::pair<std::string, std::string>> named;   // the word, its key
    for (const std::string& key : there) named.emplace_back(source_words::category(key), key);
    std::ranges::sort(named);
    named.insert(named.begin(), { "pulka/sources/all_categories"_i18n, "" });
    std::vector<std::string> names;
    int                      selected = 0;
    for (size_t i = 0; i < named.size(); i++) {
        names.push_back(named[i].first);
        if (named[i].second == choice().homebrew_category) selected = (int)i;
    }
    ui::pick("pulka/sources/category_of"_i18n, names, selected, [named, changed](int i) {
        klog::info("homebrew", "homebrew category \"{}\"", named[(size_t)i].second);
        choice().homebrew_category = named[(size_t)i].second;
        changed();
    });
}

}   // namespace homebrew_origin
