// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_games.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <map>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/guarded.hpp>
#include <aurore/cadran/ui/mosaic.hpp>

#include "action/download_flow.hpp"
#include "action/game_page.hpp"
#include "action/library_flow.hpp"
#include "action/nlib_flow.hpp"
#include "activity/search_activity.hpp"
#include "activity/tab_screen_activity.hpp"
#include "activity/tabs.hpp"
#include "lantern_kit/servers.hpp"
#include "library/titles.hpp"
#include "tab/filter_sheet.hpp"
#include "tab/library_tab.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/game_parts.hpp"

using namespace aurore::literals;
namespace scene_ = horizon_scene;
namespace kit = cadran::kit;

namespace
{
// In the downloads, not installed yet.
bool queued(uint64_t id)
{
    return std::ranges::any_of(download_flow::jobs(), [game = library::base_of(id)](const download::Job& j) {
        return j.game_id && library::base_of(j.game_id) == game && j.state != download::State::Done;
    });
}

constexpr float  CHIPS_TOP = 104, CHIP = 50, GRID_TOP = 166, GRID_BOTTOM = 645;
constexpr float  COVER = 138, STEP_X = 156, STEP_Y = 222, RING = 10;   // RING: room for the focus around a cover
constexpr float  PANE_W = 354, PANE_H = 526, BANNER_H = 199;
constexpr size_t COLUMNS = 5, PAGE = 30;

enum class Chip : uint8_t { All, Console, ToGet };
constexpr library::Sort SORTS[] = { library::Sort::Name, library::Sort::Newest, library::Sort::Largest, library::Sort::Publisher,
                                    library::Sort::BestKnown, library::Sort::BestReviewed, library::Sort::BestRated };
constexpr const char* SORT_WORDS[] = { "name", "newest", "largest", "publisher", "best_known", "best_reviewed", "best_rated" };

// They stay for this run.
Chip            s_chip = Chip::All;
size_t          s_sort = 0;
library::Filter s_filter;
uint64_t        s_game = 0;   // the one last under the focus

bool scored(library::Sort sort)
{
    return sort == library::Sort::BestKnown || sort == library::Sort::BestReviewed || sort == library::Sort::BestRated;
}
}   // namespace

ShoreGames::ShoreGames(shore_parts::Home screen, horizon_scene::Canvas& laid, horizon_scene::Scene&)
    : home(std::move(screen)), canvas(laid)
{
    this->chips = this->canvas.row(CHIPS_TOP);
    this->chips->setGap(aurore::dp(12));
    this->chips->setHeight(aurore::dp(CHIP));
    this->chips->setPositionRight(aurore::dp(scene_::SIDES + PANE_W + 20));

    this->grid = new aurore::Box(aurore::Axis::COLUMN);
    this->grid->setAlignItems(aurore::AlignItems::FLEX_START);
    this->grid->setPadding(aurore::dp(RING), 0, aurore::dp(RING), aurore::dp(scene_::SIDES - RING));
    this->scroll = new aurore::ScrollingFrame();
    this->scroll->setContentView(this->grid);
    this->scroll->setScrollingIndicatorVisible(false);
    this->scroll->setScrollingBehavior(aurore::ScrollingBehavior::CENTERED);   // a row at a time, then the chips
    this->canvas.put(this->scroll, GRID_TOP);
    this->scroll->setPositionLeft(0);
    this->scroll->setPositionRight(aurore::View::AUTO);
    this->scroll->setWidth(aurore::dp(scene_::SIDES + STEP_X * COLUMNS + RING));
    this->scroll->setHeight(cadran::mosaic::Landscape::down(GRID_BOTTOM) - cadran::mosaic::Landscape::down(GRID_TOP));

    this->none = scene_::words("", 21, "cadran/text2");
    this->none->setSingleLine(false);
    this->none->setShrinkToFit(false);
    this->canvas.put(this->none, GRID_TOP + 40);
    this->none->setPositionRight(aurore::dp(scene_::SIDES + PANE_W + 40));
    this->start = this->canvas.row(GRID_TOP + 120);
    this->start->addView(shore_parts::filled("add_server", "server", "pulka/library/add_server"_i18n, [this]() {
        library_flow::add(ui::guarded(this->alive, [this](const std::string&) {
            insights::refresh();
            this->show();
        }));
    }));

    auto* glass = new horizon_parts::Glass(aurore::Axis::COLUMN);
    this->pane = glass;
    glass->setAlignItems(aurore::AlignItems::STRETCH);
    glass->setHeight(aurore::dp(PANE_H));
    this->canvas.put(glass, CHIPS_TOP + 6);
    glass->setPositionLeft(aurore::View::AUTO);
    glass->setWidth(aurore::dp(PANE_W));
    this->banner = new aurore::Image();
    this->banner->setHeight(aurore::dp(BANNER_H));
    this->banner->setWidth(aurore::dp(PANE_W));
    this->banner->setCornerRadius(aurore::dp(18));
    this->banner->setScalingType(aurore::ImageScalingType::FILL);
    glass->addView(this->banner);
    auto* text = new aurore::Box(aurore::Axis::COLUMN);
    text->setPadding(aurore::dp(18), aurore::dp(24), aurore::dp(20), aurore::dp(24));
    text->setAlignItems(aurore::AlignItems::FLEX_START);
    text->setGrow(1);
    const auto add = [text](float size, const char* ink, bool strong, float gap, bool lines) {
        aurore::Label* label = scene_::words("", size, ink, strong);
        label->setMaxWidth(aurore::dp(PANE_W - 48));
        label->setMarginTop(aurore::dp(gap));
        if (lines) {
            label->setShrinkToFit(false);
            label->setSingleLine(false);
        }
        text->addView(label);
        return label;
    };
    this->name = add(27, "cadran/text", true, 0, false);
    this->about = add(17, "cadran/text2", false, 6, false);
    this->intro = add(18, "cadran/text", false, 12, true);
    this->where = add(17, "cadran/text2", false, 10, true);
    this->offer = add(18, "cadran/amber", true, 10, false);
    text->addView(scene_::spacer());
    this->pane_keys = new aurore::Box(aurore::Axis::ROW);
    this->pane_keys->setWidth(aurore::dp(PANE_W - 48));
    this->pane_keys->setGap(aurore::dp(10));
    this->take = new shore_parts::KeyPill(aurore::BUTTON_X, [this]() { this->get(); });
    this->page = new shore_parts::KeyPill(aurore::BUTTON_A, [this]() { this->open_page(); });
    for (shore_parts::KeyPill* pill : { this->take, this->page }) {
        pill->fit();
        this->pane_keys->addView(pill);
    }
    text->addView(this->pane_keys);
    glass->addView(text);

    this->scroll->registerAction("pulka/shore/install_short"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        this->get();
        return true;
    }, true);
    for (aurore::View* view : { (aurore::View*)this->scroll, (aurore::View*)this->chips }) {
        view->registerAction("pulka/home/search"_i18n, aurore::BUTTON_Y, [](aurore::View*) {
            klog::info("home", "Y: search");
            aurore::sync([]() { SearchActivity::ask(); });
            return true;
        });
        const auto sort = [this](aurore::View*) {
            this->sort_and_filter();
            return true;
        };
        view->registerAction("pulka/shore/sort"_i18n, aurore::BUTTON_BACK, sort);
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
        view->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_MINUS), sort);
#endif
    }
    this->listener = download_flow::listen(ui::guarded(this->alive, [this]() {
        if (this->at < this->shown.size() && queued(this->all[this->shown[this->at]].id) != this->waiting) this->show_pane();
    }));
    this->refresh();
}

ShoreGames::~ShoreGames()
{
    download_flow::unlisten(this->listener);
    *this->alive = false;
}

void ShoreGames::refresh()
{
    const auto  snap = insights::now();
    const auto  installed = installed_flow::games();
    std::string now = std::format("{} {} {} {} {}|", snap->server_games, snap->console_games, snap->updates, snap->dlcs, snap->loading);
    for (const uint64_t id : snap->owned) now += std::format("{:x},", id);
    if (now == this->key && installed == this->games) return;
    this->key = std::move(now);
    this->read();
    this->show();
}

void ShoreGames::read()
{
    perf::Timed timed("Games list");   // the diagnostic report's timings
    const auto snap = insights::now();
    this->games = installed_flow::games();
    this->all.clear();
    std::map<uint64_t, const installed_flow::Game*> own;
    if (this->games)
        for (const installed_flow::Game& g : *this->games) own[g.game.id] = &g;
    const auto add = [&](const insights::Pick& found, const installed_flow::Game* here) {
        Entry e;
        e.found = found;
        e.own = here;
        e.id = here ? here->game.id : found.title().id;
        e.name = here ? insights::name_of(e.id, here->name) : found.title().name;
        if (found.data) e.state = library::state_of(found.title(), found.data->fetch.catalog, *library_flow::installed());
        e.size = here && here->size ? here->size : found.data ? found.title().size : 0;
        this->all.push_back(std::move(e));
    };
    for (const insights::Pick& pick : snap->games) {
        const auto it = own.find(pick.title().id);
        add(pick, it == own.end() ? nullptr : it->second);
        if (it != own.end()) own.erase(it);
    }
    for (const auto& [id, game] : own) add(insights::found_of(id), game);
    klog::debug("home", "shore: {} game(s), {} on the console only", this->all.size(), own.size());
}

void ShoreGames::show_chips()
{
    const bool focused = this->chips->isChildFocused();
    size_t     focus_at = 0;
    for (size_t i = 0; focused && i < this->chips->getChildren().size(); i++)
        if (this->chips->getChildren()[i] == aurore::Application::getCurrentFocus()) focus_at = i;
    const auto here = std::ranges::count_if(this->all, [](const Entry& e) { return e.own != nullptr; });
    const auto lacking = std::ranges::count_if(this->all, &Entry::to_get);
    this->chips->clearViews();
    const auto add = [this](const std::string& id, const std::string& text, bool on, std::function<void()> run) {
        // The one that stands as the pill of the place shown, at the top
        aurore::Box* chip = on ? shore_parts::filled("chip_" + id, "", text, std::move(run), CHIP)
                               : scene_::button("chip_" + id, "", text, std::move(run));
        chip->setHeight(aurore::dp(CHIP));
        chip->setPaddingLeft(aurore::dp(20));
        chip->setPaddingRight(aurore::dp(20));
        chip->setShrink(1);
        for (aurore::View* part : chip->getChildren())
            if (auto* label = dynamic_cast<aurore::Label*>(part)) {
                label->setShrink(1);
                label->setShrinkToFit(true);
            }
        this->chips->addView(chip);
    };
    const auto pick = [this](Chip chip) {
        return [this, chip]() {
            klog::info("home", "shore: games kept {}", std::to_underlying(chip));
            s_chip = chip;
            aurore::sync(ui::guarded(this->alive, [this]() { this->show(); }));   // the chips are made again
        };
    };
    add("all", aurore::getStr("pulka/shore/chip_all", this->all.size()), s_chip == Chip::All, pick(Chip::All));
    if (here) add("console", aurore::getStr("pulka/shore/chip_console", here), s_chip == Chip::Console, pick(Chip::Console));
    if (lacking || s_chip == Chip::ToGet) add("to_get", aurore::getStr("pulka/shore/chip_to_get", lacking), s_chip == Chip::ToGet, pick(Chip::ToGet));
    add("homebrew", "pulka/tabs/homebrew"_i18n, false, []() {
        LibraryTab::preset_homebrew();
        TabScreenActivity::open(tabs::library);
    });
    if (focused) aurore::Application::giveFocus(this->chips->getChildren()[std::min(focus_at, this->chips->getChildren().size() - 1)]);
}

void ShoreGames::show()
{
    perf::Timed timed("Games grid");   // the diagnostic report's timings
    this->show_chips();
    // The facts and Atlas' scores, whichever the server
    const library::Selection keep = filter_sheet::selection(s_filter, nullptr, library_flow::installed());
    const library::Sort      sort = SORTS[s_sort];
    const bool               asks_traits = !s_filter.series.empty() || !s_filter.studio.empty() || !s_filter.mode.empty() || !s_filter.theme.empty();
    const auto kept = [&](const Entry& e) {
        if (s_chip == Chip::Console && !e.own) return false;
        if (s_chip == Chip::ToGet && !e.to_get()) return false;
        using State = library::Filter::State;
        switch (s_filter.state) {
            case State::Missing: if (e.own) return false; break;
            case State::Installed: if (!e.own) return false; break;
            case State::ToUpdate: if (!e.own || !e.state.update_available) return false; break;
            case State::DlcsMissing: if (!e.own || !e.state.dlcs_missing) return false; break;
            case State::NeverPlayed: if (!e.own || !e.own->play_known || e.own->play_s) return false; break;
            case State::Any: break;
        }
        return (!s_filter.active() || library::matches(s_filter, keep.facts(e.id))) && (!asks_traits || keep.traits(e.id, s_filter));
    };
    struct Key
    {
        size_t      index;
        std::string name, by;
        uint64_t    figure = 0;
    };
    std::vector<Key> keys;
    for (size_t i = 0; i < this->all.size(); i++) {
        const Entry& e = this->all[i];
        if (!kept(e)) continue;
        Key k{ i, library::fold(e.name), "" };
        if (sort == library::Sort::Newest) k.figure = keep.facts(e.id).release_date;
        else if (sort == library::Sort::Largest) k.figure = e.size;
        else if (sort == library::Sort::Publisher) k.by = library::fold(keep.facts(e.id).publisher);
        else if (scored(sort)) k.figure = (uint64_t)std::max(0, keep.score(e.id, sort));
        keys.push_back(std::move(k));
    }
    std::ranges::stable_sort(keys, [](const Key& a, const Key& b) {
        if (a.figure != b.figure) return a.figure > b.figure;
        if (a.by != b.by) return b.by.empty() || (!a.by.empty() && a.by < b.by);
        return a.name < b.name;
    });
    this->shown.clear();
    for (const Key& k : keys) this->shown.push_back(k.index);

    const bool focused = this->scroll->isChildFocused();
    if (focused) aurore::Application::giveFocus(this->chips);
    library_icons::drop_pending();
    this->tiles.clear();
    this->grid->clearViews();
    const auto same = std::ranges::find(this->shown, s_game, [this](size_t i) { return this->all[i].id; });
    this->at = same == this->shown.end() ? 0 : (size_t)(same - this->shown.begin());
    this->add_page();
    while (this->tiles.size() <= this->at && this->tiles.size() < this->shown.size()) this->add_page();
    klog::debug("home", "shore: {} of {} game(s) shown, sort {}", this->shown.size(), this->all.size(), SORT_WORDS[s_sort]);

    const bool empty = this->shown.empty();
    ui::set_visible(this->none, empty);
    ui::set_visible(this->pane, !empty);
    // Nothing on the console and no server: the way to one, and nothing to filter
    const bool serverless = this->all.empty() && lantern_kit::load_servers().empty();
    ui::set_visible(this->start, serverless);
    ui::set_visible(this->chips, !serverless);
    if (serverless) {
        ui::set_text(this->none, "pulka/shore/no_server"_i18n);
        this->canvas.setLastFocusedView(this->start);
        if (focused || this->chips->isChildFocused()) aurore::Application::giveFocus(this->start);
        return;
    }
    if (empty) {
        ui::set_text(this->none, insights::now()->loading ? "pulka/library/loading"_i18n
                                 : this->all.empty()      ? "pulka/installed/empty_text"_i18n
                                                          : "pulka/shore/none_kept"_i18n);
        this->canvas.setLastFocusedView(this->chips);
        return;
    }
    this->canvas.setLastFocusedView(this->scroll);
    auto* there = this->tiles[this->at]->getParent();
    there->setLastFocusedView(this->tiles[this->at]);
    there->getParent()->setLastFocusedView(there);
    this->grid->setLastFocusedView(there->getParent());
    if (focused) aurore::Application::giveFocus(this->tiles[this->at]);
    this->show_pane();
}

void ShoreGames::add_page()
{
    const size_t until = std::min(this->shown.size(), this->tiles.size() + PAGE);
    while (this->tiles.size() < until) {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setHeight(aurore::dp(STEP_Y));
        for (size_t c = 0; c < COLUMNS && this->tiles.size() < until; c++) row->addView(this->tile(this->tiles.size()));
        this->grid->addView(row);
    }
}

std::string ShoreGames::line_of(const Entry& e, const char** ink) const
{
    *ink = "cadran/amber";
    if (e.own && e.state.update_available) return "pulka/library/update_available"_i18n;
    if (e.own && e.state.dlcs_missing)
        return e.state.dlcs_missing == 1 ? "pulka/installed/dlcs_missing_one"_i18n : aurore::getStr("pulka/installed/dlcs_missing", e.state.dlcs_missing);
    *ink = e.own ? "cadran/teal" : "cadran/text2";
    if (e.own) return "pulka/library/installed"_i18n;
    return e.size ? library_flow::size_text(e.size) : "";
}

aurore::Box* ShoreGames::tile(size_t i)
{
    const Entry& e = this->all[this->shown[i]];
    auto* column = new aurore::Box(aurore::Axis::COLUMN);
    column->setWidth(aurore::dp(STEP_X));
    column->setHeight(aurore::dp(STEP_Y));
    column->setPaddingTop(aurore::dp(RING));
    column->setPaddingLeft(aurore::dp(RING));
    auto* cover = new shore_parts::Cover(COVER, 14);
    cover->setHighlightCornerRadius(aurore::dp(16));
    cover->setFocusable(true);
    cover->show_game(e.id, e.own ? e.own->icon : nullptr);
    cover->registerClickAction([this, i](aurore::View*) {
        this->point(i);
        this->open_page();
        return true;
    });
    cover->addGestureRecognizer(new aurore::TapGestureRecognizer(cover));
    cover->getFocusEvent()->subscribe([this, i](aurore::View*) { this->point(i); });
    column->addView(cover);
    const char*       ink = nullptr;
    const std::string line = this->line_of(e, &ink);
    aurore::Label*    title = kit::label(e.name, 17);
    aurore::Label*    under = kit::label(line, 15, ink);
    title->setMarginTop(aurore::dp(9));
    under->setMarginTop(aurore::dp(3));
    for (aurore::Label* label : { title, under }) {
        label->setSingleLine(true);
        label->setMaxWidth(aurore::dp(COVER));
        label->setShrinkToFit(label == under);
        column->addView(label);
    }
    this->tiles.push_back(cover);
    return column;
}

void ShoreGames::point(size_t i)
{
    if (i >= this->shown.size()) return;
    const bool moved = this->at != i;
    this->at = i;
    // Up and Down keep the column
    for (const size_t row : { i / COLUMNS - 1, i / COLUMNS + 1 })
        if (row < (this->tiles.size() + COLUMNS - 1) / COLUMNS) {
            aurore::View* tile = this->tiles[std::min(row * COLUMNS + i % COLUMNS, this->tiles.size() - 1)];
            tile->getParent()->getParent()->setLastFocusedView(tile->getParent());
            tile->getParent()->setLastFocusedView(tile);
        }
    s_game = this->all[this->shown[i]].id;
    if (moved) this->show_pane();
    // Two rows from the end: the next ones, once this frame is over
    if (this->tiles.size() < this->shown.size() && i + COLUMNS * 2 >= this->tiles.size())
        aurore::sync(ui::guarded(this->alive, [this, i]() {
            if (this->tiles.size() < this->shown.size() && i + COLUMNS * 2 >= this->tiles.size()) this->add_page();
        }));
}

void ShoreGames::show_pane()
{
    if (this->at >= this->shown.size()) return;
    const Entry&         e = this->all[this->shown[this->at]];
    const library::Facts f = nlib_flow::facts(e.id);
    ui::set_text(this->name, e.name);
    std::string said = f.publisher;
    if (f.release_date) said += (said.empty() ? "" : " · ") + std::to_string(f.release_date / 10000);
    ui::set_text(this->about, said);
    ui::set_visible(this->about, !said.empty());
    ui::set_visible(this->intro, false);
    std::string here = e.own ? "pulka/installed/summary"_i18n : "";
    if (e.own && e.own->play_s) here += " · " + installed_flow::play_text(e.own->play_s);
    if (const int score = game_parts::score_of(e.id))
        here += (here.empty() ? "" : "\n") + aurore::getStr("pulka/game/critics_score", score) +
                 (f.categories.empty() || f.categories.front() == "Other" ? "" : " · " + nlib_flow::genre_name(f.categories.front()));
    ui::set_text(this->where, here);

    const std::vector<size_t> items = e.found.data ? library_flow::missing_of(*e.found.data, e.found.index) : std::vector<size_t>{};
    const std::string         size = items.empty() ? "" : library_flow::size_text(library_flow::size_of(*e.found.data, items));
    const char*               ink = nullptr;
    const std::string         line = this->line_of(e, &ink);
    this->waiting = queued(e.id);
    ui::set_text(this->offer, this->waiting ? "pulka/shore/in_downloads"_i18n : items.empty() ? "" : e.own ? line + " · " + size : aurore::getStr("pulka/shore/to_download", size));
    this->offer->setThemeColor("textColor", this->waiting ? "cadran/teal" : e.own ? "cadran/amber" : "cadran/text2");
    this->take->set(items.empty() || this->waiting ? "" : "pulka/shore/install_short"_i18n);
    this->page->set("pulka/shore/page"_i18n);

    // Its banner and what it is about, once the focus rests on it
    const int now = ++this->asked;
    this->rest.run([this, now, id = e.id, title = e.name]() {
        game_parts::banner_of(library::base_of(id), "", ui::guarded(this->alive, [this, now, id](const library_icons::Picture& p) {
            if (now != this->asked) return;
            if (p) return this->show_banner(p, aurore::ImageScalingType::FILL);
            // Without one, its cover, whole
            shore_parts::cover_of(id, nullptr, ui::guarded(this->alive, [this, now](const library_icons::Picture& cover) {
                if (now == this->asked) this->show_banner(cover, aurore::ImageScalingType::FIT);
            }));
        }));
        nlib_flow::details(id, ui::guarded(this->alive, [this, now](const std::shared_ptr<const titledb::Details>& d) {
            if (now != this->asked || !d || d->intro.empty()) return;
            // Three lines; of the largest text two, or one over what the console has of it
            const int lines = aurore::Label::getFontScale() <= 1.2f ? 3 : this->where->getFullText().empty() ? 2 : 1;
            shore_parts::set_lines(this->intro, d->intro, aurore::dp(PANE_W - 48), lines);
            ui::set_visible(this->intro, true);
        }));
    });
}

void ShoreGames::show_banner(const library_icons::Picture& picture, aurore::ImageScalingType scaling)
{
    this->banner->setScalingType(scaling);
    ui::set_visible(this->banner, library_icons::show(this->banner, picture));
}

void ShoreGames::open_page()
{
    if (this->at >= this->shown.size()) return;
    const Entry& e = this->all[this->shown[this->at]];
    klog::info("home", "A: page of {:016X}", e.id);
    if (e.own) game_page::open_console(e.id);
    else game_page::open(e.found.data, e.found.index);
}

void ShoreGames::get()
{
    if (this->at >= this->shown.size()) return;
    const Entry& e = this->all[this->shown[this->at]];
    if (!e.found.data) return;
    const std::vector<size_t> items = library_flow::missing_of(*e.found.data, e.found.index);
    klog::info("home", "X: {} thing(s) to get of {:016X}", items.size(), e.id);
    if (!items.empty() && !queued(e.id)) library_flow::take(*e.found.data, items);
}

void ShoreGames::sort_and_filter()
{
    std::vector<uint64_t> ids;
    for (const Entry& e : this->all) ids.push_back(e.id);
    filter_sheet::Order order;
    for (const char* word : SORT_WORDS) order.labels.push_back(aurore::getStr(std::string("pulka/library/sort_values/") + word));
    order.chosen = (int)s_sort;
    const auto again = ui::guarded(this->alive, [this]() { this->show(); });
    order.pick = [again](int i) {
        if (i < 0 || i >= (int)std::size(SORTS)) return;
        klog::info("home", "shore: sorted by {}", SORT_WORDS[i]);
        s_sort = (size_t)i;
        again();
    };
    filter_sheet::open(&s_filter, std::move(ids), filter_sheet::States::Library, std::move(order), again);
}
