// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/catalogue_tab.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <map>
#include <utility>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/view/tool_chip.hpp>

#include "action/account_flow.hpp"
#include "action/charts_flow.hpp"
#include "action/download_flow.hpp"
#include "action/game_page.hpp"
#include "action/library_icons.hpp"
#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/server_backup_flow.hpp"
#include "action/server_messages_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/services_flow.hpp"
#include "activity/charts_activity.hpp"
#include "activity/tabs.hpp"
#include "kit_text.hpp"
#include "lantern_kit/servers.hpp"
#include "tab/filter_sheet.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/game_tile.hpp"

using namespace aurore::literals;

namespace
{
constexpr size_t PAGE = 40;   // covers built at a time

// What is chosen stays for this run (a tab is made again each time it opens).
std::string   s_server_id;
std::string   s_query;
size_t        s_order = 0;   // in ORDERS
std::string   s_section;
bool          s_homebrew = false;   // the server's homebrew shown, not its games
size_t        s_horder = 0;         // its order, as HomebrewPanel::Order
std::string   s_open_homebrew;      // the one whose sheet opens once they are read (show_homebrew)
library::Filter s_filter;
CatalogueTab*   s_live = nullptr;   // the one on screen, when there is one

// The orders, as library::Sort's, then the shelves: a row of covers a
// genre, by name.
const char* const ORDERS[] = { "name", "newest", "largest", "publisher", "best_known", "best_reviewed", "best_rated", "shelves", "section" };
constexpr size_t  SHELVES = 7;
constexpr size_t  IN_SECTION = 8;   // the server's own order, with a section chosen only
constexpr size_t  SHELF_MAX = 12;   // covers a shelf, "See all" after them

bool shelves()
{
    return s_order == SHELVES;
}

library::Sort sort_of()
{
    if (s_order == IN_SECTION) return library::Sort::Section;
    return shelves() ? library::Sort::Name : (library::Sort)s_order;
}

// A section is shown in the server's order until another one is chosen.
void choose_section(const std::string& id)
{
    s_section = id;
    if (!id.empty()) s_order = IN_SECTION;
    else if (s_order == IN_SECTION) s_order = 0;
}

// A filter or an order that needs the games' facts (Nlib API's, gathered
// as games show): the ones not known yet are asked meanwhile.
bool needs_facts()
{
    return filter_sheet::needs_facts(s_filter) || sort_of() == library::Sort::Publisher || shelves();
}

// The homebrew's orders, as HomebrewPanel::Order: by name, the updates first, the largest first.
constexpr const char* HORDERS[] = { "name", "updates", "largest" };

std::string homebrew_order_text(size_t order)
{
    return aurore::getStr(std::string("pulka/library/sort_values/") + HORDERS[order]);
}

std::string order_text(size_t order)
{
    return aurore::getStr(std::string("pulka/library/sort_values/") + ORDERS[order]);
}

// What a cover says under the name: installed (an update to get, in
// amber), else its size and what the server has besides the base game.
void show_detail(GameTile* tile, const library::Title& t, const library::Catalog& catalog,
                 const library_flow::Installed& installed)
{
    const library::TitleState st = library::state_of(t, catalog, installed);
    if (st.base) {
        tile->set_detail(st.update_available ? "pulka/library/update_available"_i18n : "pulka/library/installed"_i18n);
        tile->set_detail_color(st.update_available ? "cadran/amber" : "cadran/teal");
        tile->set_badge(st.update_available ? "download" : "check", st.update_available ? "cadran/amber" : "cadran/teal");
        return;
    }
    tile->set_badge(nullptr, nullptr);
    tile->set_detail_color("cadran/text3");
    std::string text = library_flow::size_text(t.size);
    if (t.base < 0) text = "pulka/library/no_base"_i18n;   // alone: both do not fit under a cover
    else if (t.dlcs.size() == 1) text += " · " + "pulka/library/dlc_count_one"_i18n;
    else if (!t.dlcs.empty()) text += " · " + aurore::getStr("pulka/library/dlc_count", t.dlcs.size());
    tile->set_detail(text);
}


bool inside(aurore::View* view, aurore::View* parent)
{
    for (aurore::View* v = view; v; v = v->getParent())
        if (v == parent) return true;
    return false;
}
}   // namespace

CatalogueTab::CatalogueTab()
    : TabBase("xml/tab/catalogue.xml", false), list(this)
{
    s_live = this;
    klog::debug("catalogue", "catalogue tab built");
    homebrew_panel = std::make_unique<HomebrewPanel>(homebrew, status);
    cadran::kit::Empty empty = cadran::kit::empty("shelf");
    empty.title->setText("pulka/library/empty_title"_i18n);
    empty.text->setText("pulka/library/empty_text"_i18n);
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setMarginTop(20);
    row->setJustifyContent(aurore::JustifyContent::CENTER);
    auto button = [row](const std::string& text, const std::function<void()>& run) {
        auto* b = new aurore::Button();
        b->setText(text);
        cadran::style_button(b);
        b->setMarginLeft(8);
        b->setMarginRight(8);
        b->registerClickAction([run](aurore::View*) {
            klog::info("catalogue", "A: empty-state button pressed");
            run();
            return true;
        });
        row->addView(b);
        cadran::kit::fit_button(b);
    };
    auto saved = ui::guarded(this->alive, [this](const std::string& saved_id) { this->after_saved(saved_id); });
    button("pulka/library/add_server"_i18n, [saved]() { library_flow::add(saved); });
    button("pulka/library/discover"_i18n, [saved]() { library_flow::discover(saved); });
    cadran::kit::wrap(row);
    empty.box->addView(row);
    empty.box->setMarginTop(40);
    empty_box->addView(empty.box);

    // The queue's changes: the header's line, and the covers once an
    // install ended.
    this->downloads_listener = download_flow::listen(ui::guarded(this->alive, [this]() {
        klog::verbose("catalogue", "downloads changed, tab shown {}", this->shown());
        if (this->shown()) this->refresh();
    }));
    // The controls, a pill each.
    server_cell = new ToolChip("server", "");
    kind_cell = new ToolChip("gamepad", "pulka/library/kind"_i18n);
    search_cell = new ToolChip("eye", "pulka/library/search"_i18n);
    sort_cell = new ToolChip("list", "pulka/library/sort"_i18n);
    filter_cell = new ToolChip("tools", "pulka/filters/row"_i18n);
    section_cell = new ToolChip("folder", "pulka/library/section"_i18n);
    charts_cell = new ToolChip("activity", "");
    charts_cell->set_value("pulka/charts/title"_i18n);
    for (ToolChip* c : { server_cell, kind_cell, search_cell, sort_cell, filter_cell, section_cell, charts_cell }) bar->addView(c);
    cadran::kit::wrap(bar);
    server_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: server menu");
        this->server_sheet();
        return true;
    });
    kind_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: kind picker");
        this->pick_kind();
        return true;
    });
    search_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: search");
        this->search();
        return true;
    });
    sort_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: sort picker");
        this->pick_sort();
        return true;
    });
    filter_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: filter sheet");
        this->pick_filter();
        return true;
    });
    // Facts came while a filter or an order needs them: the games again.
    this->nlib_listener = nlib_flow::listen(ui::guarded(this->alive, [this]() { this->facts_came(); }));
    section_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: section picker");
        this->pick_section();
        return true;
    });
    charts_cell->registerClickAction([](aurore::View*) {
        klog::info("catalogue", "A: charts");
        ChartsActivity::open();
        return true;
    });
    // The charts come once insights are made.
    this->insights_listener = insights::listen(ui::guarded(this->alive, [this]() {
        if (this->shown()) this->show_charts();
    }));
    more->registerClickAction([this](aurore::View*) {
        // The focus stays on the button's place: the first new cover takes it.
        const size_t first = this->built;
        klog::info("catalogue", "A: more covers, {} of {} shown so far", this->built, this->selection.size());
        this->add_page();
        if (first < this->built && this->grid_row) {
            aurore::View* line = this->grid->getChildren()[first / (size_t)GameTile::columns()];
            aurore::Application::giveFocus(dynamic_cast<aurore::Box*>(line)->getChildren()[first % (size_t)GameTile::columns()]);
        }
        return true;
    });
    this->registerAction("pulka/library/search"_i18n, aurore::BUTTON_Y, [this](aurore::View*) {
        klog::info("catalogue", "Y: search");
        if (this->server()) this->search();
        return true;
    });
    this->registerAction("pulka/library/reload"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        klog::info("catalogue", "X: reload, {}", s_homebrew ? "homebrew" : "games");
        if (!this->server()) return true;
        if (s_homebrew) this->homebrew_panel->reload();
        else this->load(true);
        return true;
    });
    cadran::style_button(more);
}

const lantern_kit::Server* CatalogueTab::server() const
{
    if (const lantern_kit::Server* s = lantern_kit::find_server(this->servers, s_server_id)) return s;
    return this->servers.empty() ? nullptr : &this->servers.front();
}

CatalogueTab::~CatalogueTab()
{
    klog::debug("catalogue", "catalogue tab deleted");
    if (s_live == this) s_live = nullptr;
    download_flow::unlisten(this->downloads_listener);
    nlib_flow::unlisten(this->nlib_listener);
    insights::unlisten(this->insights_listener);
}

void CatalogueTab::browse(const library::Filter& filter)
{
    // A tab is made again when it opens: it reads these.
    klog::info("catalogue", "browse with a filter, tab already shown {}", s_live && s_live->shown());
    s_query.clear();
    choose_section("");
    s_order = 0;
    s_homebrew = false;
    s_filter = filter;
    // The Catalogue already on screen reads them again; another tab opens it anew.
    if (s_live && s_live->shown()) s_live->refresh();
    else ui::open_tab(tabs::catalogue);
}

void CatalogueTab::show_homebrew(const std::string& server_id, const std::string& id)
{
    klog::info("catalogue", "a homebrew's sheet asked, tab already shown {}", s_live && s_live->shown());
    s_server_id = server_id;
    s_query.clear();
    s_homebrew = true;
    s_open_homebrew = id;
    if (s_live && s_live->shown()) s_live->refresh();
    else ui::open_tab(tabs::catalogue);
}

void CatalogueTab::refresh()
{
    perf::Timed timed("Catalogue refresh");   // the diagnostic report's timings
    download_flow::show_pill();
    this->servers = lantern_kit::load_servers();
    const lantern_kit::Server* s = this->server();
    klog::debug("catalogue", "refresh: {} server(s), one shown {}, {}, sort {}, query {} char(s)", this->servers.size(), s != nullptr,
                s_homebrew ? "homebrew" : "games", s_homebrew ? s_horder : s_order, s_query.size());
    if (s) s_server_id = s->id;
    ui::set_visible_all({ { empty_box, !s }, { server_cell, s != nullptr }, { kind_cell, s != nullptr },
                          { search_cell, s != nullptr }, { sort_cell, s != nullptr },
                          { filter_cell, s != nullptr && !s_homebrew }, { homebrew, s && s_homebrew } });
    this->show_charts();
    if (!s) {
        klog::debug("catalogue", "no server: empty state shown");
        ui::set_visible_all({ { section_cell, false }, { status, false }, { grid, false }, { more, false } });
        this->shown_data = nullptr;
        return;
    }
    server_cell->set_value(s->name);
    homebrew_kind::show(kind_cell, s_homebrew);
    search_cell->set_value(s_query.empty() ? "pulka/library/search_all"_i18n : s_query);
    search_cell->set_active(!s_query.empty());
    sort_cell->set_value(s_homebrew ? homebrew_order_text(s_horder) : order_text(s_order));
    const std::string filtered = filter_sheet::summary(s_filter);
    filter_cell->set_value(filtered.empty() ? "pulka/filters/none"_i18n : filtered);
    filter_cell->set_active(!filtered.empty());
    if (s_homebrew) {
        // The homebrew in place of the games: nothing of the games' view.
        ui::set_visible_all({ { section_cell, false }, { status, true }, { grid, false }, { more, false } });
        this->homebrew_panel->show(*s, s_query, false, (HomebrewPanel::Order)s_horder);
        if (!s_open_homebrew.empty()) this->homebrew_panel->open(std::exchange(s_open_homebrew, ""));
        this->list.sync();
        return;
    }
    ui::set_visible_all({ { status, true }, { grid, true } });

    this->shown_data = library_flow::loaded(s->id);
    if (!this->shown_data && this->why_failed.empty()) this->load(false);
    this->build_grid(false);
    this->show_status();
    this->list.sync();
}

void CatalogueTab::show_charts()
{
    ui::set_visible(charts_cell, this->server() && !s_homebrew && !charts_flow::lists()->empty());
}

void CatalogueTab::load(bool again)
{
    const lantern_kit::Server* s = this->server();
    // A fetch already running (this tab made again meanwhile): told when
    // it ends, once.
    if (!s || this->waiting || (again && library_flow::loading())) {
        klog::debug("catalogue", "load skipped: server {}, waiting {}, another fetch running {}", s != nullptr, this->waiting,
                    library_flow::loading());
        return;
    }
    klog::debug("catalogue", "load of the catalogue, {}", again ? "forced again" : "first time");
    if (again) library_flow::forget(s->id);
    this->why_failed.clear();
    this->shown_data = nullptr;
    this->waiting = true;
    const std::string asked = s->id;
    library_flow::load(*s, ui::guarded(this->alive, [this, asked](const std::shared_ptr<const library_flow::Loaded>& l, const std::string& why) {
        this->waiting = false;
        if (!l) klog::warn("catalogue", "catalogue not loaded: {}", why.empty() ? "not trusted" : why);
        else klog::debug("catalogue", "catalogue loaded: {} title(s)", l->titles.size());
        // Another server shown meanwhile: its catalogue read now (this one's
        // stays for when it comes back).
        if (asked == s_server_id) this->why_failed = l ? "" : why.empty() ? "pulka/library/not_trusted"_i18n : why;
        this->refresh();
    }));
    this->show_status();
    this->build_grid(true);
}

void CatalogueTab::show_status()
{
    if (s_homebrew) return;   // the homebrew view has its own line
    std::string text;
    const char* color = "cadran/text3";
    if (library_flow::loading()) {
        text = "pulka/library/loading"_i18n;
    } else if (!this->why_failed.empty()) {
        text = aurore::getStr("pulka/library/failed", this->why_failed);
        color = "cadran/coral";
    } else if (this->shown_data) {
        const lantern_app::Fetched& f = this->shown_data->fetch;
        text = aurore::getStr(f.on_lan ? "pulka/library/count_lan" : "pulka/library/count_wan",
                            this->selection.size(), this->shown_data->titles.size());
        if (f.catalog.truncated) text += "\n" + "pulka/library/truncated"_i18n;
        if (needs_facts()) {
            size_t known = 0;
            for (const library::Title& t : this->shown_data->titles)
                if (t.id && nlib_flow::book().find(t.id)) known++;
            text += "\n" + aurore::getStr("pulka/filters/known", known, this->shown_data->titles.size());
        }
        if (!f.catalog.motd.empty()) text += "\n" + f.catalog.motd;
    }
    status->setThemeColor("textColor", color);
    ui::set_text(status, text.empty() ? " " : text);
}

void CatalogueTab::build_grid(bool force)
{
    perf::Timed timed("Catalogue grid");   // the diagnostic report's timings
    const auto* data = this->shown_data.get();
    const library::Filter& f = s_filter;
    const std::string      key = std::format("{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}{}{}", s_query, s_order, s_section, f.genre, f.publisher,
                                             f.language, f.series, f.studio, f.mode, f.theme, f.players, std::to_underlying(f.state), f.hide_demos);
    // Its sections: a choice only when the server has several.
    const bool sections = data && data->fetch.catalog.sections.size() > 1;
    ui::set_visible(section_cell, sections);
    if (sections) {
        std::string name = "pulka/library/section_all"_i18n;
        for (const library::Section& sec : data->fetch.catalog.sections)
            if (sec.id == s_section) name = charts_flow::section_text(sec);
        section_cell->set_value(name);
        section_cell->set_active(!s_section.empty());
    }
    const auto installed = library_flow::installed();
    const auto started = std::chrono::steady_clock::now();
    if (!force && data == this->built_data && key == this->built_key) {
        // Only what is installed changed (an install ended): the covers'
        // lines again, in place (one of them has the focus).
        if (installed != this->built_installed && data) {
            klog::debug("catalogue", "installed list changed: {} cover(s) updated in place", this->tiles.size());
            this->built_installed = installed;
            for (size_t i = 0; i < this->tiles.size(); i++)
                show_detail(this->tiles[i], data->titles[this->tile_titles[i]], data->fetch.catalog, *installed);
        }
        return;
    }
    this->built_data = data;
    this->built_key = key;
    this->built_installed = installed;

    if (inside(aurore::Application::getCurrentFocus(), grid)) aurore::Application::giveFocus(search_cell);
    grid->clearViews(true);
    this->tiles.clear();
    this->tile_titles.clear();
    // The icons of the covers gone are not wanted; one already on its way
    // finds its cover gone (the generation changed) and is dropped.
    library_icons::drop_pending();
    this->generation++;
    this->grid_row = nullptr;
    this->built = 0;
    // The covers centred in the tab's room; a shelf scrolls across it all.
    grid->setPaddingLeft(shelves() ? 0 : (GameTile::room() - (float)GameTile::columns() * GameTile::WIDTH) / 2);
    this->selection = this->select();
    this->ask_facts();
    if (shelves()) this->add_shelves();
    else this->add_page();
    this->show_status();
    klog::debug("catalogue", "grid built: {} of {} title(s) selected, {} cover(s) shown, {}, forced {}, {} ms",
                this->selection.size(), data ? data->titles.size() : 0, this->tiles.size(), shelves() ? "shelves" : "pages", force,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
}

std::vector<size_t> CatalogueTab::select() const
{
    const auto& data = this->shown_data;
    if (!data) return {};
    const bool sections = data->fetch.catalog.sections.size() > 1;
    return library::select_titles(data->titles, s_query, sort_of(), sections ? s_section : "",
                                  filter_sheet::selection(s_filter, data, this->built_installed));
}

void CatalogueTab::ask_facts()
{
    // The games not known yet, asked a page at a time while a filter or
    // the order needs their facts.
    const auto* data = this->shown_data.get();
    if (!data || !needs_facts()) return;
    std::vector<uint64_t> unknown;
    for (const library::Title& t : data->titles)
        if (t.id && nlib_flow::waiting(t.id) && unknown.size() < PAGE) unknown.push_back(t.id);
    klog::debug("catalogue", "asking Nlib facts for {} game(s) a filter or sort needs", unknown.size());
    nlib_flow::enrich(unknown);
}

void CatalogueTab::facts_came()
{
    if (!this->shown() || !this->shown_data) return;
    if (!needs_facts()) return;
    // The covers built again only when what they show changed (one may
    // have the focus); the next games asked either way.
    const bool changed = this->select() != this->selection;
    klog::debug("catalogue", "facts came: selection {}", changed ? "changed, grid rebuilt" : "unchanged");
    if (changed) this->build_grid(true);
    else this->ask_facts();
    this->show_status();
}

void CatalogueTab::add_page()
{
    const auto* data = this->shown_data.get();
    const size_t end = data ? std::min(this->selection.size(), this->built + PAGE) : 0;
    const int    per_row = GameTile::columns();
    std::vector<uint64_t> shown_ids;
    for (; this->built < end; this->built++) {
        if (!this->grid_row || (int)this->grid_row->getChildren().size() >= per_row) {
            this->grid_row = new aurore::Box(aurore::Axis::ROW);
            grid->addView(this->grid_row);
        }
        const size_t index = this->selection[this->built];
        if (data->titles[index].id) shown_ids.push_back(data->titles[index].id);
        this->grid_row->addView(this->make_tile(index));
    }
    ui::set_visible(more, data && this->built < this->selection.size());
    klog::debug("catalogue", "page added: {} of {} cover(s) built, {} per row", this->built, this->selection.size(), per_row);
    // What Nlib API knows of the games just shown, gathered meanwhile (the
    // ones a filter needs are asked instead: build_grid()).
    if (!needs_facts()) nlib_flow::enrich(shown_ids);
}

TypeToFind::Rows CatalogueTab::find_rows()
{
    if (s_homebrew) return this->homebrew_panel->find_rows();
    Rows rows;
    if (!this->shown_data) return rows;
    // The shelves are all built, a game on each of its genres'; the pages
    // are built up to the game found.
    const bool all_built = shelves();
    rows.count = (int)(all_built ? this->tile_titles.size() : this->selection.size());
    rows.text = [this, all_built](int i) {
        return this->shown_data->titles[all_built ? this->tile_titles[(size_t)i] : this->selection[(size_t)i]].name;
    };
    rows.view = [this](int i) -> aurore::View* {
        while ((size_t)i >= this->tiles.size() && this->built < this->selection.size() && !shelves()) this->add_page();
        return (size_t)i < this->tiles.size() ? this->tiles[(size_t)i] : nullptr;
    };
    rows.current = focused_in(this->tiles);
    return rows;
}

GameTile* CatalogueTab::make_tile(size_t index)
{
    const auto*           data = this->shown_data.get();
    const library::Title& t = data->titles[index];
    auto*                 tile = new GameTile();
    tile->set_name(t.name);
    show_detail(tile, t, data->fetch.catalog, *this->built_installed);
    tile->registerClickAction([this, index](aurore::View*) {
        this->open_title(index);
        return true;
    });
    this->tiles.push_back(tile);
    this->tile_titles.push_back(index);
    const size_t at = this->tiles.size() - 1;
    const int    gen = this->generation;
    auto shown = [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& p) {
        const ui::Alive held = weak.lock();
        if (p && held && *held && gen == this->generation && at < this->tiles.size())
            this->tiles[at]->set_icon(p->rgba.data(), p->width, p->height);
    };
    // The server's icon, else the title database's, else Nlib API's.
    library_icons::local(t.id, shown, GameTile::COVER_PX, GameTile::COVER_PX);
    return tile;
}

void CatalogueTab::add_shelves()
{
    ui::set_visible(more, false);
    const auto* data = this->shown_data.get();
    if (!data) return;
    // The games of each genre (a game on each of its genres' shelves), the
    // fullest shelf first; the games not known yet on the last one.
    std::map<std::string, std::vector<size_t>> by_genre;
    std::vector<size_t>                        unknown;
    for (size_t index : this->selection) {
        const library::Facts facts = nlib_flow::facts(data->titles[index].id);
        if (facts.categories.empty()) unknown.push_back(index);
        for (const std::string& g : facts.categories) by_genre[g].push_back(index);
    }
    std::vector<std::pair<std::string, std::vector<size_t>>> shelves(by_genre.begin(), by_genre.end());
    klog::debug("catalogue", "{} genre shelf(ves), {} game(s) of no known genre", by_genre.size(), unknown.size());
    std::stable_sort(shelves.begin(), shelves.end(), [](const auto& a, const auto& b) {
        // "Other" with the games not known, at the end.
        if ((a.first == "Other") != (b.first == "Other")) return b.first == "Other";
        return a.second.size() > b.second.size();
    });
    if (!unknown.empty()) shelves.emplace_back("", std::move(unknown));
    for (auto& [genre, games] : shelves) {
        // Its genre in the display face, how many games in a soft chip.
        auto* header = new aurore::Box(aurore::Axis::ROW);
        header->setAlignItems(aurore::AlignItems::CENTER);
        header->setMarginTop(this->tiles.empty() ? 12 : 28);
        header->setMarginBottom(4);
        header->setMarginLeft(8);
        header->addView(cadran::kit::display(
            genre.empty() ? "pulka/library/shelf_unknown"_i18n : nlib_flow::genre_name(genre), 24,
            genre.empty() ? "cadran/text2" : "cadran/text"));
        auto* count = new aurore::Box(aurore::Axis::ROW);
        count->setHeight(26);
        count->setAlignItems(aurore::AlignItems::CENTER);
        count->setPaddingLeft(10);
        count->setPaddingRight(10);
        count->setCornerRadius(13);
        count->setMarginLeft(12);
        count->setThemeColor("backgroundColor", genre.empty() ? "cadran/surf2" : "cadran/teal_soft");
        count->addView(cadran::kit::label(std::to_string(games.size()), 15, genre.empty() ? "cadran/text2" : "cadran/teal"));
        header->addView(count);
        grid->addView(header);
        auto* frame = new aurore::HScrollingFrame();
        frame->setWidth(GameTile::room());
        frame->setHeight(GameTile::WIDTH + 64);
        auto* row = new aurore::Box(aurore::Axis::ROW);
        frame->addView(row);
        grid->addView(frame);
        for (size_t i = 0; i < games.size() && i < SHELF_MAX; i++) row->addView(this->make_tile(games[i]));
        // The whole genre: the grid, filtered by it.
        if (games.size() > SHELF_MAX && !genre.empty()) {
            auto* all = new GameTile();
            all->set_name("pulka/library/shelf_all"_i18n);
            all->set_detail(aurore::getStr("pulka/library/shelf_games", games.size()));
            all->set_detail_color("cadran/teal");
            const std::string g = genre;
            // The grid built again once this click is over (it frees this cover).
            all->registerClickAction([this, g](aurore::View*) {
                klog::info("catalogue", "A: whole genre \"{}\" opened", g);
                aurore::sync(ui::guarded(this->alive, [this, g]() {
                    s_filter.genre = g;
                    s_order = 0;
                    this->refresh();
                }));
                return true;
            });
            row->addView(all);
        }
    }
}

void CatalogueTab::open_title(size_t index)
{
    klog::info("catalogue", "A: title {} opened", index);
    game_page::open(this->shown_data, index);
}

void CatalogueTab::server_sheet()
{
    using Choice = ui::Choice;
    std::vector<Choice> choices;
    auto saved = ui::guarded(this->alive, [this](const std::string& saved_id) { this->after_saved(saved_id); });
    for (const lantern_kit::Server& s : this->servers) {
        if (s.id == s_server_id) continue;
        const std::string other = s.id;
        choices.emplace_back(s.name, ui::guarded(this->alive, [this, other]() {
                                 klog::info("catalogue", "another server chosen");
                                 s_server_id = other;
                                 this->why_failed.clear();
                                 choose_section("");
                                 this->refresh();
                             }),
                             "server", "", "pulka/library/group_servers"_i18n);
    }
    if (const lantern_kit::Server* s = this->server()) {
        const lantern_kit::Server copy = *s;
        const std::string         group = "pulka/library/group_this"_i18n;
        // What it offers to the player first; what is set once or read now and then in a sheet of its own.
        std::vector<Choice> settings;
        bool                asks_again = false;   // one of them waits for a new sign-in
        settings.emplace_back("pulka/library/reload"_i18n, ui::guarded(this->alive, [this]() {
                                  klog::info("catalogue", "server menu: reload");
                                  this->load(true);
                              }), "refresh", "", group);
        settings.emplace_back("pulka/library/edit_server"_i18n, [copy, saved]() { library_flow::edit(copy, saved); }, "pencil", "", group);
        // Who runs it and the person's account there, once signed in.
        if (!copy.uid.empty()) {
            const auto changed = ui::guarded(this->alive, [this, id = copy.id](bool signed_in) { this->access_changed(id, signed_in); });
            if (server_messages_flow::shown(copy)) {
                const int unread = server_messages_flow::unread(copy);
                choices.emplace_back(kit_text::str("messages/title"), [copy, changed]() { account_flow::open_messages(copy, changed); }, "bell",
                                     unread > 0 ? kit_text::str("messages/unread", unread) : "", group);
            }
            if (this->shown_data && this->shown_data->fetch.account)
                choices.emplace_back(kit_text::str("account/title"), [copy, changed]() { account_flow::open(copy, changed); }, "user", "", group);
            if (server_backup_flow::offered_by(copy)) {
                const bool again = server_backup_flow::again(copy);
                asks_again |= again;
                settings.emplace_back("pulka/backup/title"_i18n, [copy, changed]() { server_backup_flow::open(copy, changed); }, "lock",
                                      again ? kit_text::str("account/again") : "", group);
            }
            if (server_sharing_flow::offered_by(copy)) {
                const bool again = server_sharing_flow::again(copy);
                asks_again |= again;
                settings.emplace_back(kit_text::str("sharing/title"), [copy]() { server_sharing_flow::open(copy); }, "eye",
                                      again ? kit_text::str("account/again") : "", group);
            }
            settings.emplace_back("pulka/library/about_server"_i18n, [copy, changed]() { account_flow::open_server(copy, changed); }, "info", "", group);
        }
        // The server's services, once its catalogue is read.
        if (const auto data = this->shown_data; data && services_flow::offered(*data)) {
            if (data->fetch.cheats)
                choices.emplace_back("pulka/services/cheats"_i18n, [data]() { services_flow::cheats(data); }, "code", "", group);
            if (data->fetch.saves)
                choices.emplace_back("pulka/services/saves"_i18n, [data]() { services_flow::saves(data); }, "save", "", group);
            if (data->fetch.requests)
                choices.emplace_back("pulka/services/requests"_i18n, [data]() { services_flow::requests(data); }, "plus", "", group);
        }
        // Two lines are not worth a sheet of their own
        if (settings.size() <= 2) choices.insert(choices.end(), settings.begin(), settings.end());
        else
            choices.emplace_back("pulka/library/server_settings"_i18n, [settings, name = copy.name]() {
                klog::info("catalogue", "server menu: its settings, {} line(s)", settings.size());
                ui::pick_actions("pulka/library/server_settings"_i18n, settings, name);
            }, "tools", asks_again ? kit_text::str("account/again") : "", group);
    }
    if (this->servers.size() < lantern_kit::MAX_SERVERS) {
        choices.emplace_back("pulka/library/add_server"_i18n, [saved]() { library_flow::add(saved); }, "plus", "",
                             "pulka/library/group_add"_i18n);
        choices.emplace_back("pulka/library/discover"_i18n, [saved]() { library_flow::discover(saved); }, "globe",
                             "", "pulka/library/group_add"_i18n);
    }
    const lantern_kit::Server* s = this->server();
    klog::debug("catalogue", "server menu: {} choice(s)", choices.size());
    ui::pick_actions("pulka/library/server"_i18n, choices, s ? s->name : "");
}

void CatalogueTab::pick_sort()
{
    if (s_homebrew) {
        std::vector<std::string> names;
        for (size_t i = 0; i < std::size(HORDERS); i++) names.push_back(homebrew_order_text(i));
        ui::pick("pulka/library/sort"_i18n, names, (int)s_horder, ui::guarded(this->alive, [this](int i) {
                     klog::info("catalogue", "homebrew order {} -> {}", s_horder, i);
                     s_horder = (size_t)i;
                     this->refresh();
                 }));
        return;
    }
    std::vector<std::string> labels;
    const size_t orders = s_section.empty() ? IN_SECTION : std::size(ORDERS);
    for (size_t i = 0; i < orders; i++) labels.push_back(order_text(i));
    ui::pick("pulka/library/sort"_i18n, labels, (int)s_order, ui::guarded(this->alive, [this](int i) {
                 klog::info("catalogue", "sort order {} -> {}", s_order, i);
                 s_order = (size_t)i;
                 this->refresh();
             }));
}

void CatalogueTab::pick_filter()
{
    const auto data = this->shown_data;
    std::vector<uint64_t> games;
    if (data)
        for (const library::Title& t : data->titles)
            if (t.id) games.push_back(t.id);
    klog::debug("catalogue", "filter sheet over {} game(s)", games.size());
    filter_sheet::open(&s_filter, std::move(games), filter_sheet::States::Catalogue, {},
                       ui::guarded(this->alive, [this]() { this->refresh(); }));
}

void CatalogueTab::pick_section()
{
    const auto data = this->shown_data;
    if (!data) {
        klog::debug("catalogue", "section picker: no catalogue loaded");
        return;
    }
    std::vector<std::string> labels = { "pulka/library/section_all"_i18n };
    std::vector<std::string> ids = { "" };
    int                      selected = 0;
    for (const library::Section& sec : data->fetch.catalog.sections) {
        if (sec.id == s_section) selected = (int)ids.size();
        labels.push_back(charts_flow::section_text(sec));
        ids.push_back(sec.id);
    }
    ui::pick("pulka/library/section"_i18n, labels, selected, ui::guarded(this->alive, [this, ids](int i) {
                 klog::info("catalogue", "section {} chosen", i);
                 choose_section(ids[(size_t)i]);
                 this->refresh();
             }));
}

void CatalogueTab::pick_kind()
{
    homebrew_kind::pick(s_homebrew, ui::guarded(this->alive, [this](bool on) {
                            klog::info("catalogue", "kind chosen: {}", on ? "homebrew" : "games");
                            s_homebrew = on;
                            this->refresh();
                        }));
}

void CatalogueTab::search()
{
    ui::prompt_text("pulka/library/search"_i18n, s_query, 64, ui::guarded(this->alive, [this](const std::string& q) {
                        klog::info("catalogue", "search set: {} char(s)", q.size());
                        s_query = q;
                        this->refresh();
                    }));
}

void CatalogueTab::access_changed(const std::string& server_id, bool signed_in)
{
    if (server_id != s_server_id) return;
    klog::info("catalogue", "the server's access changed: {}", signed_in ? "signed in again" : "signed out");
    // Signed out on purpose: said in place, rather than asked to sign in.
    this->why_failed = signed_in ? "" : "pulka/pairing/not_paired"_i18n;
    this->refresh();
}

void CatalogueTab::after_saved(const std::string& saved_id)
{
    // Saved: shown (and read again, its catalogue forgotten); deleted: the
    // first one left.
    klog::info("catalogue", "server saved or removed: {}", saved_id.empty() ? "removed" : "saved");
    s_server_id = saved_id;
    this->why_failed.clear();
    choose_section("");
    this->refresh();
}

aurore::View* CatalogueTab::create()
{
    return new CatalogueTab();
}
