// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_catalogue.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include <aurore/cadran/ui/guarded.hpp>

#include "action/charts_flow.hpp"
#include "action/game_page.hpp"
#include "action/library_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/safe_sheet.hpp"
#include "activity/charts_activity.hpp"
#include "activity/homebrew_sources.hpp"
#include "activity/maintenance_sheet.hpp"
#include "kit_text.hpp"
#include "lantern_kit/servers.hpp"
#include "library/server_reason.hpp"
#include "library/titles.hpp"
#include "tab/filter_sheet.hpp"
#include "tab/homebrew_origin.hpp"
#include "tab/server_menu.hpp"
#include "tab/shelf_choice.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/maintenance_text.hpp"

using namespace aurore::literals;

namespace
{
constexpr size_t SHELF_MAX = 12;   // covers a shelf, "See all" after them
constexpr size_t FACTS = 40;       // games whose facts are asked at a time

uint64_t s_game = 0;   // the one last under the focus

shelf_choice::Catalogue& choice()
{
    return shelf_choice::catalogue();
}

using State = library::Filter::State;

bool needs_facts()
{
    return filter_sheet::needs_facts(choice().filter) || choice().order == shelf_choice::SHELVES ||
           shelf_choice::sort_of(choice().order) == library::Sort::Publisher;
}

std::string filter_key(const library::Filter& f)
{
    return std::format("{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}", f.genre, f.publisher, f.language, f.series, f.studio, f.mode, f.theme, f.players,
                       std::to_underlying(f.state), f.hide_demos);
}
}   // namespace

ShoreCatalogue::ShoreCatalogue(shore_parts::Home, horizon_scene::Canvas& laid, horizon_scene::Scene&) : ShoreShelf(laid, s_game)
{
    this->set_keys("pulka/library/search"_i18n);
    this->nlib_listener = nlib_flow::listen(ui::guarded(this->alive, [this]() { this->facts_came(); }));
    this->maintenance_listener = maintenance_flow::listen(ui::guarded(this->alive, [this]() { this->refresh(); }));
    this->refresh();
}

ShoreCatalogue::~ShoreCatalogue()
{
    nlib_flow::unlisten(this->nlib_listener);
    maintenance_flow::unlisten(this->maintenance_listener);
}

const lantern_kit::Server* ShoreCatalogue::alone() const
{
    if (const lantern_kit::Server* s = lantern_kit::find_server(this->servers, choice().server_id)) return s;
    return this->servers.size() == 1 ? &this->servers.front() : nullptr;
}

std::vector<lantern_kit::Server> ShoreCatalogue::closed_ones() const
{
    const lantern_kit::Server*       one = this->alone();
    std::vector<lantern_kit::Server> out;
    for (const lantern_kit::Server& s : this->servers)
        if ((!one || one->id == s.id) && maintenance_flow::closed(s)) out.push_back(s);
    return out;
}

bool ShoreCatalogue::sections() const
{
    return this->alone() && this->read_ones.size() == 1 && this->read_ones.front()->fetch.catalog.sections.size() > 1;
}

// ---- Read

void ShoreCatalogue::refresh()
{
    this->servers = lantern_kit::load_servers();
    this->read_servers();
    std::string now = this->state_key();
    if (now == this->key && installed_flow::games() == this->games) return;
    this->key = std::move(now);
    this->read();
    this->present();
}

void ShoreCatalogue::again()
{
    this->key.clear();
    this->refresh();
}

void ShoreCatalogue::read_servers()
{
    const lantern_kit::Server* one = this->alone();
    this->read_ones.clear();
    const lantern_kit::Server* next = nullptr;
    for (const lantern_kit::Server& s : this->servers) {
        if (one && s.id != one->id) continue;
        // Its maintenance is over: read again, the kept one shown until it is
        if (!next && library_flow::stale(s) && !this->why.contains(s.id)) next = &s;
        if (const auto it = this->why.find(s.id); it != this->why.end() && it->second.maintenance && !maintenance_flow::closed(s)) this->why.erase(it);
        if (auto data = library_flow::loaded(s.id)) this->read_ones.push_back(std::move(data));
        else if (!next && !this->why.contains(s.id)) next = &s;
    }
    this->source = one ? (this->read_ones.empty() ? nullptr : this->read_ones.front()) : library_flow::together();
    if (!next || this->asked) return;
    // A read already running (the start's) may be another server's: this one's is asked after it
    this->asked = true;
    const std::string id = next->id, running = library_flow::reading();
    klog::debug("catalogue", "shore: a catalogue asked, {}", running.empty() ? "now" : running == id ? "being read already" : "after another one's");
    library_flow::load(*next, ui::guarded(this->alive, [this, id, joined = !running.empty() && running != id](const Loaded& l, const std::string& reason) {
        this->asked = false;
        if (!l && !joined) {
            if (library::in_maintenance(reason)) klog::info("catalogue", "catalogue not loaded: its server is in maintenance");
            else klog::warn("catalogue", "catalogue not loaded: {}", reason.empty() ? "not trusted" : reason);
            this->why[id] = { reason.empty() ? "pulka/library/not_trusted"_i18n : library_flow::reason_text(reason), library::reason_key(reason) == library::NO_ANSWER,
                                library::in_maintenance(reason) };
        }
        insights::refresh();
        this->refresh();
    }), one ? library_flow::Ask::Always : library_flow::Ask::Once);
}

std::string ShoreCatalogue::state_key() const
{
    const shelf_choice::Catalogue& c = choice();
    std::string out = std::format("{} {} {} {} {} {} {} {}|{}\n{}\n{}\n{}\n{}|", this->servers.size(), this->asked, c.homebrew, c.homebrew_order, c.homebrew_from, c.homebrew_category, c.order,
                                  (const void*)library_flow::installed().get(), c.server_id, c.query, c.section, c.open_homebrew, filter_key(c.filter));
    out += std::format("{},", (const void*)this->source.get());
    for (const auto& [id, unread] : this->why) out += id + unread.text;
    for (const lantern_kit::Server& s : this->closed_ones()) out += s.id + maintenance_flow::sentence_and_words(s);
    return out;
}

void ShoreCatalogue::read()
{
    perf::Timed timed("Games list");   // the diagnostic report's timings
    this->read_console();
    this->all.clear();
    this->titles.clear();
    const auto installed = library_flow::installed();
    if (const Loaded& l = this->source)
        for (size_t i = 0; i < l->titles.size(); i++) {
            const library::Title& t = l->titles[i];
            Entry e;
            e.id = t.id;
            e.found = { l, i };
            e.own = this->own_of(t.id);
            e.state = library::state_of(t, l->fetch.catalog, *installed);
            e.name = t.name;
            e.size = t.size;
            this->all.push_back(std::move(e));
            this->titles.push_back(t);
        }
    klog::debug("catalogue", "shore: {} game(s) of {} catalogue(s)", this->all.size(), this->read_ones.size());
}

std::vector<size_t> ShoreCatalogue::select() const
{
    const shelf_choice::Catalogue& c = choice();
    library::Selection             by = filter_sheet::selection(c.filter, nullptr, library_flow::installed());
    by.state = [this](const library::Title& t) { return this->all[(size_t)(&t - this->titles.data())].state; };
    return library::select_titles(this->titles, c.query, shelf_choice::sort_of(c.order), this->sections() ? c.section : "", by);
}

// ---- Shown

void ShoreCatalogue::present()
{
    shelf_choice::Catalogue& c = choice();
    if (c.homebrew) {
        this->show_homebrew(homebrew_origin::shown());
        if (!c.open_homebrew.empty()) this->homebrew->open(std::exchange(c.open_homebrew, ""));
        return;
    }
    std::vector<size_t> kept = this->select();
    if (needs_facts()) {
        std::vector<uint64_t> unknown;
        for (const Entry& e : this->all)
            if (e.id && nlib_flow::waiting(e.id) && unknown.size() < FACTS) unknown.push_back(e.id);
        nlib_flow::enrich(unknown);
    }
    if (c.order == shelf_choice::SHELVES && !kept.empty()) return this->show_shelves(kept);

    Why              reason{ "pulka/shore/none_kept"_i18n, "" };
    std::vector<Way> offered;
    if (this->servers.empty()) {
        reason = { "pulka/library/empty_title"_i18n, "pulka/library/empty_text"_i18n };
        const auto saved = ui::guarded(this->alive, [this](const std::string& id) { this->server_saved(id); });
        offered.push_back({ "add_server", "server", "pulka/library/add_server"_i18n, [saved]() { library_flow::add(saved); } });
        offered.push_back({ "discover", "search", "pulka/library/discover"_i18n, [saved]() { library_flow::discover(saved); } });
    } else if (this->all.empty()) {
        if (this->asked || library_flow::loading()) reason.title = "pulka/library/loading"_i18n;
        else if (!this->why.empty()) {
            const auto one = this->alone() ? this->why.find(this->alone()->id) : this->why.begin();
            const Unread& unread = (one == this->why.end() ? this->why.begin() : one)->second;
            reason = { aurore::getStr("pulka/library/failed", unread.text), unread.silent ? "pulka/library/why_no_answer_help"_i18n : "" };
            // In maintenance and never read yet: nothing failed
            if (const auto closed = this->closed_ones(); !closed.empty() && unread.maintenance) {
                reason = { maintenance_flow::sentence(closed.front()), maintenance_text::quote(maintenance_flow::said(closed.front()).value_or(maintenance::Said{})) };
                if (reason.title.empty()) reason.title = kit_text::str("maintenance/now");
            }
            offered.push_back({ "again", "refresh", "pulka/downloads/retry"_i18n, ui::guarded(this->alive, [this]() { this->reload(); }) });
        }
    } else {
        offered.push_back({ "clear", "restore", "pulka/filters/clear"_i18n, ui::guarded(this->alive, [this]() {
            klog::info("catalogue", "shore: filters cleared");
            choice().filter = {};
            choice().query.clear();
            choice().choose_section("");
            this->refresh();
        }) });
    }
    this->show(std::move(kept), false, reason, std::move(offered));
}

void ShoreCatalogue::show_shelves(const std::vector<size_t>& kept)
{
    // The games of each genre, on each of its genres' shelves, the fullest first; "Other", then those not known yet, last
    std::map<std::string, std::vector<size_t>> by_genre;
    std::vector<size_t>                        unknown;
    for (const size_t i : kept) {
        const library::Facts facts = nlib_flow::facts(this->all[i].id);
        if (facts.categories.empty()) unknown.push_back(i);
        for (const std::string& genre : facts.categories) by_genre[genre].push_back(i);
    }
    std::vector<std::pair<std::string, std::vector<size_t>>> sorted(by_genre.begin(), by_genre.end());
    std::ranges::stable_sort(sorted, [](const auto& a, const auto& b) {
        if ((a.first == "Other") != (b.first == "Other")) return b.first == "Other";
        return a.second.size() > b.second.size();
    });
    if (!unknown.empty()) sorted.emplace_back("", std::move(unknown));
    std::vector<Shelf> shelves;
    for (auto& [genre, of] : sorted) {
        Shelf shelf;
        shelf.name = genre.empty() ? "pulka/library/shelf_unknown"_i18n : nlib_flow::genre_name(genre);
        shelf.count = of.size();
        if (of.size() > SHELF_MAX) {
            of.resize(SHELF_MAX);
            if (!genre.empty())
                shelf.see_all = ui::guarded(this->alive, [this, genre]() {
                    klog::info("catalogue", "A: whole genre \"{}\" opened", genre);
                    choice().filter.genre = genre;
                    choice().order = 0;
                    this->refresh();
                });
        }
        shelf.games = std::move(of);
        shelves.push_back(std::move(shelf));
    }
    this->ShoreShelf::show(std::move(shelves));
    this->shown = kept;
}

void ShoreCatalogue::make_chips()
{
    shelf_choice::Catalogue& c = choice();
    const bool               missing = c.filter.state == State::Missing;
    const auto pick = [this](bool others, State state) {
        return [this, others, state]() {
            choice().homebrew = others;
            choice().filter.state = state;
            this->refresh();
        };
    };
    const auto again = ui::guarded(this->alive, [this]() { this->refresh(); });
    if (c.homebrew) {
        this->chip("from", homebrew_origin::one_chosen() ? "globe" : "home", homebrew_origin::text(), false, [again]() { homebrew_origin::pick(again); });
        if (!c.query.empty()) this->chip("query", "search", c.query, true, [this]() { this->search(); });
        std::string category = homebrew_origin::category_text();
        // Bivouac's "Games" beside the pill of the servers' games: say which is the category
        if (category == "pulka/library/kind_games"_i18n) category = "pulka/sources/category_of"_i18n + " · " + category;
        this->chip("category", "tag", category.empty() ? "pulka/sources/category_of"_i18n : category, !category.empty(), [again]() { homebrew_origin::pick_category(again); });
        this->chip("all", "", "pulka/library/kind_games"_i18n, false, pick(false, State::Any));
        this->chip("homebrew", "", "pulka/tabs/homebrew"_i18n, true, pick(true, c.filter.state));
        return this->chip("more", "", "…", false, [this]() { this->open_menu(); });
    }
    if (this->servers.empty()) {
        // No server: the games say how to add one, the homebrew needs none
        this->chip("all", "", "pulka/library/kind_games"_i18n, true, pick(false, State::Any));
        return this->chip("homebrew", "", "pulka/tabs/homebrew"_i18n, false, pick(true, State::Any));
    }
    const lantern_kit::Server* one = this->alone();
    // One that did not answer is not missed in silence: its menu says which, and why
    const bool silent = !this->read_ones.empty() && std::ranges::any_of(this->servers, [&](const lantern_kit::Server& s) {
        const auto it = this->why.find(s.id);
        return it != this->why.end() && !it->second.maintenance && (!one || one->id == s.id);
    });
    this->chip("server", silent ? "alert" : "server", one ? one->name : "pulka/shore/every_server"_i18n, false, [this]() { this->server_menu(); });
    // In maintenance: what is shown is as it was last read. Until when, what it says of it and "Try again" from there
    if (const auto closed = this->closed_ones(); !closed.empty()) {
        const std::string said = maintenance_flow::sentence(closed.front());
        this->chip("maintenance", "tools", one && !said.empty() ? said : closed.size() > 1 ? kit_text::str("maintenance/now") + " · " + std::to_string(closed.size())
                                                                                : closed.front().name + " · " + kit_text::str("maintenance/now"), false,
                   [closed]() { maintenance_sheet::open(closed); });
    }
    // What is chosen is said first, and changed from there
    if (!c.query.empty()) this->chip("query", "search", c.query, true, [this]() { this->search(); });
    if (this->sections() && !c.section.empty())
        for (const library::Section& section : this->read_ones.front()->fetch.catalog.sections)
            if (section.id == c.section) this->chip("section", "folder", charts_flow::section_text(section), true, [this]() { this->pick_section(); });
    library::Filter finer = c.filter;
    if (missing) finer.state = State::Any;
    if (const std::string by = filter_sheet::summary(finer); !by.empty())
        this->chip("filter", "tools", by, true, [this]() { this->sort_and_filter(); });
    const auto absent = std::ranges::count_if(this->all, [](const Entry& e) { return !e.state.base; });
    // Nothing read: no count to give
    if (!this->all.empty()) this->chip("all", "", aurore::getStr("pulka/shore/chip_all", this->all.size()), !missing, pick(false, State::Any));
    if (absent || missing) this->chip("missing", "", aurore::getStr("pulka/shore/chip_missing", absent), missing, pick(false, State::Missing));
    this->chip("homebrew", "", "pulka/tabs/homebrew"_i18n, false, pick(true, c.filter.state));
    this->chip("more", "", "…", false, [this]() { this->open_menu(); });
}

std::string ShoreCatalogue::line_of(const Entry& e, const char** ink) const
{
    if (std::string lacking = lacks(e); !lacking.empty()) {
        *ink = "cadran/amber";
        return lacking;
    }
    if (e.state.base) {
        *ink = "cadran/teal";
        return "pulka/library/installed"_i18n;
    }
    const library::Title& t = e.found.title();
    if (t.base < 0) return "pulka/library/no_base"_i18n;
    std::string text = e.size ? library_flow::size_text(e.size) : "";
    if (!t.dlcs.empty())
        text += (text.empty() ? "" : " · ") + (t.dlcs.size() == 1 ? "pulka/library/dlc_count_one"_i18n : aurore::getStr("pulka/library/dlc_count", t.dlcs.size()));
    return text;
}

void ShoreCatalogue::open_page(const Entry& e)
{
    klog::info("catalogue", "A: page of {:016X}", e.id);
    // The console's page says it all too, from every server
    if (e.own && insights::found_of(e.id).data == e.found.data) game_page::open_console(e.id);
    else game_page::open(e.found.data, e.found.index);
}

// ---- Chosen

void ShoreCatalogue::search()
{
    if (this->servers.empty() && !choice().homebrew) return;
    ui::prompt_text("pulka/library/search"_i18n, choice().query, 64, ui::guarded(this->alive, [this](const std::string& query) {
        klog::info("catalogue", "search set: {} char(s)", query.size());
        choice().query = query;
        this->refresh();
    }));
}

void ShoreCatalogue::sort_and_filter()
{
    shelf_choice::Catalogue& c = choice();
    if (c.homebrew) return homebrew_origin::pick_order(ui::guarded(this->alive, [this]() { this->refresh(); }));
    if (this->servers.empty()) return;
    std::vector<uint64_t> ids;
    for (const Entry& e : this->all)
        if (e.id) ids.push_back(e.id);
    filter_sheet::Order order;
    const size_t        orders = this->sections() && !c.section.empty() ? shelf_choice::CATALOGUE_ORDERS : shelf_choice::IN_SECTION;
    for (size_t i = 0; i < orders; i++) order.labels.push_back(shelf_choice::catalogue_order_text(i));
    order.chosen = (int)std::min(c.order, orders - 1);
    const auto changed = ui::guarded(this->alive, [this]() { this->refresh(); });
    order.pick = [changed](int i) {
        klog::info("catalogue", "order {} -> {}", choice().order, i);
        choice().order = (size_t)i;
        changed();
    };
    filter_sheet::open(&c.filter, std::move(ids), filter_sheet::States::Catalogue, std::move(order), changed);
}

void ShoreCatalogue::pick_section()
{
    std::vector<std::string> labels = { "pulka/library/section_all"_i18n }, ids = { "" };
    int                      selected = 0;
    for (const library::Section& section : this->read_ones.front()->fetch.catalog.sections) {
        if (section.id == choice().section) selected = (int)ids.size();
        labels.push_back(charts_flow::section_text(section));
        ids.push_back(section.id);
    }
    ui::pick("pulka/library/section"_i18n, labels, selected, ui::guarded(this->alive, [this, ids](int i) {
        klog::info("catalogue", "section {} chosen", i);
        choice().choose_section(ids[(size_t)i]);
        this->refresh();
    }));
}

void ShoreCatalogue::open_menu()
{
    std::vector<ui::Choice> choices;
    if (!choice().homebrew && this->sections())
        choices.emplace_back("pulka/library/section"_i18n, ui::guarded(this->alive, [this]() { this->pick_section(); }), "folder");
    if (choice().homebrew) {
        choices.emplace_back("pulka/library/sort"_i18n, ui::guarded(this->alive, [this]() { this->sort_and_filter(); }), "list",
                             shelf_choice::homebrew_order_text(choice().homebrew_order));
        choices.emplace_back("pulka/sources/title"_i18n, []() { homebrew_sources::open(); }, "globe");
    }
    if (!choice().homebrew && !charts_flow::lists()->empty())
        choices.emplace_back("pulka/charts/title"_i18n, []() {
            klog::info("catalogue", "A: charts");
            ChartsActivity::open();
        }, "activity");
    choices.emplace_back("pulka/library/reload"_i18n, ui::guarded(this->alive, [this]() { this->reload(); }), "refresh");
    safe_sheet::open(choice().homebrew ? "pulka/tabs/homebrew"_i18n : "pulka/tabs/catalogue"_i18n, choices);
}

void ShoreCatalogue::server_menu()
{
    const lantern_kit::Server* one = this->alone();
    server_menu::Menu          menu;
    menu.servers = this->servers;
    menu.shown = one ? one->id : "";
    menu.every = true;
    if (one) menu.about = one->name;
    // Planned or under way
    for (const lantern_kit::Server& s : this->servers)
        if (const std::string said = maintenance_flow::sentence(s); !said.empty() && (!one || one->id == s.id))
            menu.about += (menu.about.empty() ? "" : "\n") + (one ? "" : s.name + " · ") + said;
    // How it answers and what it has to say, once read; which ones did not answer
    if (one && !this->read_ones.empty()) {
        menu.data = this->read_ones.front();
        const lantern_app::Fetched& f = menu.data->fetch;
        menu.about += "\n" + aurore::getStr(f.on_lan ? "pulka/library/count_lan" : "pulka/library/count_wan", this->select().size(), menu.data->titles.size());
        if (f.catalog.truncated) menu.about += "\n" + "pulka/library/truncated"_i18n;
        if (!f.catalog.motd.empty()) menu.about += "\n" + f.catalog.motd;
    }
    for (const lantern_kit::Server& s : this->servers)
        if (const auto it = this->why.find(s.id); it != this->why.end() && !it->second.maintenance && (!one || one->id == s.id))
            menu.about += (menu.about.empty() ? "" : "\n") + (one ? "" : s.name + " · ") + aurore::getStr("pulka/library/failed", it->second.text);
    menu.choose = ui::guarded(this->alive, [this](const std::string& id) {
        choice().server_id = id;
        choice().choose_section("");
        if (!id.empty()) this->why.erase(id);
        this->refresh();
    });
    menu.saved = ui::guarded(this->alive, [this](const std::string& id) { this->server_saved(id); });
    menu.access_changed = ui::guarded(this->alive, [this](const std::string& id, bool signed_in) {
        klog::info("catalogue", "the server's access changed: {}", signed_in ? "signed in again" : "signed out");
        // Signed out on purpose: said in place, rather than asked to sign in
        this->why.erase(id);
        if (!signed_in) this->why[id] = { "pulka/pairing/not_paired"_i18n };
        this->again();
    });
    menu.reload = ui::guarded(this->alive, [this]() { this->reload(); });
    server_menu::open(std::move(menu));
}

void ShoreCatalogue::server_saved(const std::string& id)
{
    // Saved: shown, and read again; deleted: those left
    klog::info("catalogue", "server saved or removed: {}", id.empty() ? "removed" : "saved");
    choice().server_id = id;
    choice().choose_section("");
    this->why.clear();
    this->again();
    insights::refresh();
}

void ShoreCatalogue::reload()
{
    klog::info("catalogue", "reload, {}", choice().homebrew ? "homebrew" : "games");
    if (choice().homebrew) return this->homebrew->reload();
    if (this->asked || library_flow::loading()) return;
    const lantern_kit::Server* one = this->alone();
    for (const lantern_kit::Server& s : this->servers)
        if (!one || one->id == s.id) library_flow::forget(s.id);
    this->why.clear();
    this->again();
}

void ShoreCatalogue::built(const std::vector<uint64_t>& ids)
{
    if (!needs_facts()) nlib_flow::enrich(ids);
}

void ShoreCatalogue::facts_came()
{
    // Made again only when what it shows changed: a cover may have the focus
    if (choice().homebrew || !needs_facts() || this->all.empty()) return;
    if (choice().order == shelf_choice::SHELVES || this->select() != this->shown) this->present();
}
