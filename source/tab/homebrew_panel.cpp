// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/homebrew_panel.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <utility>

#include <aurore/cadran/view/tool_chip.hpp>

#include "action/library_flow.hpp"
#include "action/library_icons.hpp"
#include "action/maintenance_flow.hpp"
#include "action/safe_sheet.hpp"
#include "library/server_reason.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/game_tile.hpp"

using namespace aurore::literals;

namespace homebrew_kind {

void show(ToolChip* chip, bool homebrew)
{
    chip->set_value(homebrew ? "pulka/tabs/homebrew"_i18n : "pulka/library/kind_games"_i18n);
    chip->set_active(homebrew);
}

void pick(bool homebrew, std::function<void(bool)> then)
{
    const std::vector<std::string> labels = { "pulka/library/kind_games"_i18n, "pulka/tabs/homebrew"_i18n };
    ui::pick("pulka/library/kind"_i18n, labels, homebrew ? 1 : 0, [then](int i) {
        klog::info("homebrew", "kind chosen: {}", i == 1 ? "homebrew" : "games");
        then(i == 1);
    });
}

} // namespace homebrew_kind

namespace
{
bool holds(const std::string& name, const std::string& query)
{
    if (query.empty()) return true;
    auto it = std::search(name.begin(), name.end(), query.begin(), query.end(),
                          [](char a, char b) { return std::tolower((unsigned char)a) == std::tolower((unsigned char)b); });
    return it != name.end();
}

bool lower_before(const std::string& a, const std::string& b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](char x, char y) { return std::tolower((unsigned char)x) < std::tolower((unsigned char)y); });
}

// `a` before `b`: by name always in the end; the ones with an update first
// (then the ones not on the console yet), or the largest first.
bool before(const lantern_app::HomebrewItem& a, const lantern_app::HomebrewItem& b, HomebrewPanel::Order order)
{
    if (order == HomebrewPanel::Order::Updates) {
        const int ra = homebrew_flow::standing(a) == homebrew_flow::Standing::Update ? 0 : 1;
        const int rb = homebrew_flow::standing(b) == homebrew_flow::Standing::Update ? 0 : 1;
        if (ra != rb) return ra < rb;
    } else if (order == HomebrewPanel::Order::Largest && a.size != b.size) {
        return a.size > b.size;
    }
    return lower_before(a.name, b.name);
}
}   // namespace

HomebrewPanel::HomebrewPanel(aurore::Box* tiles_box, aurore::Label* status_label)
    : host(tiles_box), status(status_label)
{
    klog::debug("homebrew", "homebrew panel built");
    this->status->setSingleLine(false);   // a long reason wraps instead of running under the rail
}

HomebrewPanel::~HomebrewPanel()
{
    klog::debug("homebrew", "homebrew panel deleted");
    *this->alive = false;
}

void HomebrewPanel::show(const std::vector<lantern_kit::Server>& of, const std::string& q, bool only_installed, Order by)
{
    if (!std::ranges::equal(of, this->servers, {}, &lantern_kit::Server::id, &lantern_kit::Server::id)) {
        klog::debug("homebrew", "panel: other servers shown ({}), state dropped", of.size());
        this->unread.clear();
        this->built_key.clear();
    }
    this->servers = of;
    // Out of maintenance: read now
    for (const lantern_kit::Server& s : of)
        if (this->closed.contains(s.id) && !maintenance_flow::closed(s)) {
            klog::debug("homebrew", "panel: a maintenance is over, its server read again");
            this->closed.erase(s.id);
            this->unread.erase(s.id);
        }
    this->query = q;
    this->installed_only = only_installed;
    this->order = by;
    this->take();
    if (this->load_next() && !this->data) return;
    this->rebuild();
}

void HomebrewPanel::take()
{
    const Data now = homebrew_flow::loaded(this->servers);
    if (now == this->data) return;
    klog::debug("homebrew", "panel: {} item(s) read", now ? now->list.items.size() : 0);
    this->data = now;
    this->built_key.clear();   // the tiles know their entries by their place
}

void HomebrewPanel::open(const std::string& id)
{
    this->wanted = id;
    if (this->data || !this->waiting) this->open_asked();
}

void HomebrewPanel::open_asked()
{
    if (this->wanted.empty()) return;
    if (this->data) {
        const auto& items = this->data->list.items;
        const auto  it = std::ranges::find_if(items, [this](const auto& item) { return this->wanted == std::string_view(item.entry.id); });
        if (it != items.end()) {
            this->wanted.clear();
            // Once the tab has the focus.
            aurore::sync(ui::guarded(this->alive, [this, index = (size_t)(it - items.begin())]() { this->open_item(index); }));
            return;
        }
    }
    if (this->waiting) return;   // another server may have it
    this->wanted.clear();
    if (!this->data) return;   // the status line says why
    klog::info("homebrew", "the homebrew asked is in no list");
    ui::info("pulka/notices/message_no_homebrew"_i18n);
}

void HomebrewPanel::reload()
{
    klog::info("homebrew", "reload of the homebrew list asked, waiting {}", this->waiting);
    if (this->waiting) return;
    homebrew_flow::forget(this->servers);
    this->unread.clear();
    this->take();
    this->load_next();
}

bool HomebrewPanel::load_next()
{
    if (this->waiting) return true;
    const auto next = std::ranges::find_if(this->servers, [this](const lantern_kit::Server& s) {
        return !this->unread.contains(s.id) && !homebrew_flow::loaded({ s });
    });
    if (next == this->servers.end()) return false;
    this->waiting = true;
    klog::debug("homebrew", "reading a homebrew list");
    if (!this->data) ui::set_text(this->status, "pulka/homebrew/reading"_i18n);
    homebrew_flow::load(*next, ui::guarded(this->alive, [this, id = next->id](const Data& read, const std::string& reason) {
        this->waiting = false;
        if (!read) {
            if (library::in_maintenance(reason)) {
                klog::info("homebrew", "homebrew list not read: its server is in maintenance");
                this->closed.insert(id);
            } else klog::warn("homebrew", "homebrew list not read: {}", reason);
            this->unread[id] = library_flow::reason_text(reason);
        }
        this->take();
        const bool more = this->load_next();
        if (this->data || !more) this->rebuild();
        this->open_asked();
    }));
    return true;
}

void HomebrewPanel::rebuild()
{
    perf::Timed timed("Homebrew list");   // the diagnostic report's timings
    // Those that could not be read: one alone says why, one of several is named
    std::string failed;
    for (const lantern_kit::Server& s : this->servers)
        if (const auto it = this->unread.find(s.id); it != this->unread.end())
            failed += (failed.empty() ? "" : "\n") + (this->servers.size() > 1 ? s.name + " · " : "") + aurore::getStr("pulka/homebrew/failed", it->second);
    if (!this->data) {
        klog::debug("homebrew", "rebuild: no data, {} failed", this->unread.size());
        this->shown_count = 0;
        if (!this->waiting && !failed.empty()) ui::set_text(this->status, failed);
        return;
    }
    const auto& items = this->data->list.items;
    const auto  started = std::chrono::steady_clock::now();
    std::vector<size_t> keep;
    for (size_t i = 0; i < items.size(); i++) {
        const auto standing = homebrew_flow::standing(items[i]);
        if (this->installed_only && standing == homebrew_flow::Standing::New) continue;
        if (!holds(items[i].name, this->query)) continue;
        keep.push_back(i);
    }
    std::stable_sort(keep.begin(), keep.end(), [&](size_t a, size_t b) { return before(items[a], items[b], this->order); });
    std::string key = this->query + (this->installed_only ? "\n1\n" : "\n0\n") + std::to_string((int)this->order) + "\n";
    for (size_t i : keep) key += std::string(items[i].entry.id) + "|" + std::to_string((int)homebrew_flow::standing(items[i])) + "\n";
    this->shown_count = keep.size();
    std::string from;
    for (const lantern_kit::Server& s : this->servers)
        if (homebrew_flow::loaded({ s })) from += (from.empty() ? "" : ", ") + s.name;
    const bool  many = this->servers.size() > 1;
    std::string line = items.empty()    ? (many ? "pulka/homebrew/none_many"_i18n : "pulka/homebrew/none"_i18n)
                       : keep.empty()   ? (!this->installed_only || !this->query.empty() ? " "
                                           : many                                        ? "pulka/homebrew/none_installed_many"_i18n
                                                                                         : "pulka/homebrew/none_installed"_i18n)
                       : keep.size() == 1 ? aurore::getStr("pulka/homebrew/count_one", from)
                                          : aurore::getStr("pulka/homebrew/count", keep.size(), from);
    if (!failed.empty()) line += "\n" + failed;
    ui::set_text(this->status, line);
    if (key == this->built_key) {
        klog::verbose("homebrew", "rebuild skipped: {} item(s) unchanged", keep.size());
        return;
    }
    this->built_key = key;

    // New tiles in a new box, the focus moved, then the old one removed.
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setAlignItems(aurore::AlignItems::FLEX_START);
    box->setPaddingLeft((GameTile::room() - (float)GameTile::columns() * GameTile::WIDTH) / 2);
    this->tiles.clear();
    this->entries = keep;
    ++this->generation;
    aurore::Box*  row = nullptr;
    aurore::View* first = nullptr;
    size_t        updates = 0;
    for (size_t i : keep) updates += homebrew_flow::standing(items[i]) == homebrew_flow::Standing::Update;
    if (updates > 0) {
        // One pill to bring every update, above the tiles.
        auto* all = new ToolChip("download", "pulka/homebrew/update_all"_i18n);
        all->set_value(std::to_string(updates));
        all->set_active(true);
        all->setMarginBottom(12);
        all->registerClickAction([this](aurore::View*) {
            klog::info("homebrew", "A: update all ({} update(s))", this->entries.size());
            this->update_all();
            return true;
        });
        box->addView(all);
        first = all;
    }
    for (size_t at = 0; at < keep.size(); at++) {
        if (!row || (int)row->getChildren().size() >= GameTile::columns()) {
            row = new aurore::Box(aurore::Axis::ROW);
            if (this->covers_first) row->setMarginLeft(-GameTile::COVER_LEFT);
            box->addView(row);
        }
        GameTile* tile = this->make_tile(keep[at]);
        row->addView(tile);
        if (!first) first = tile;
    }
    aurore::View* old = this->host->getChildren().empty() ? nullptr : this->host->getChildren()[0];
    this->host->addView(box);
    if (old) {
        bool inside = false;
        for (aurore::View* v = aurore::Application::getCurrentFocus(); v; v = v->hasParent() ? v->getParent() : nullptr)
            inside |= v == old;
        if (inside && first) aurore::Application::giveFocus(first);
        this->host->removeView(old);
    }
    klog::debug("homebrew", "rebuilt: {} of {} item(s) shown, {} update(s), order {}, {} query char(s), {} ms", keep.size(), items.size(),
                updates, (int)this->order, this->query.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
}

GameTile* HomebrewPanel::make_tile(size_t index)
{
    const auto& item = this->data->list.items[index];
    auto*       tile = new GameTile();
    tile->set_name(item.name);
    switch (homebrew_flow::standing(item)) {
    case homebrew_flow::Standing::Update:
        tile->set_detail("pulka/homebrew/update_available"_i18n);
        tile->set_detail_color("cadran/amber");
        tile->set_badge("download", "cadran/amber");
        break;
    case homebrew_flow::Standing::Installed:
        tile->set_detail("pulka/homebrew/installed"_i18n);
        tile->set_detail_color("cadran/teal");
        tile->set_badge("check", "cadran/teal");
        break;
    default:
        tile->set_detail(item.version);
        tile->set_detail_color("cadran/text3");
        break;
    }
    tile->registerClickAction([this, index](aurore::View*) {
        klog::info("homebrew", "A: item {} opened", index);
        this->open_item(index);
        return true;
    });
    this->tiles.push_back(tile);
    if (!item.icon.empty()) {
        const size_t at = this->tiles.size() - 1;
        const int    gen = this->generation;
        library_icons::picture(item.icon, 256, 256,
                               [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& p) {
                                   const ui::Alive held = weak.lock();
                                   if (p && held && *held && gen == this->generation && at < this->tiles.size())
                                       this->tiles[at]->set_icon(p->rgba.data(), p->width, p->height);
                               });
    }
    return tile;
}

// The sheet of an entry: what it is, then what can be done with it.
TypeToFind::Rows HomebrewPanel::find_rows()
{
    TypeToFind::Rows rows;
    if (!this->data) return rows;
    rows.count = (int)std::min(this->tiles.size(), this->entries.size());
    rows.text = [this](int i) { return std::string(this->data->list.items[this->entries[(size_t)i]].name); };
    rows.view = [this](int i) -> aurore::View* { return this->tiles[(size_t)i]; };
    rows.current = focused_in(this->tiles);
    return rows;
}

void HomebrewPanel::open_item(size_t index)
{
    if (!this->data || index >= this->data->list.items.size()) {
        klog::debug("homebrew", "item {} not opened: out of range", index);
        return;
    }
    const auto& item = this->data->list.items[index];
    const auto  st = homebrew_flow::standing(item);
    const std::string item_id(item.entry.id);
    klog::debug("homebrew", "item {} sheet: standing {}, size {}, port {}", item_id, (int)st, item.size, item.entry.port.has_value());

    std::string about = item.version;
    if (!item.author.empty()) about += (about.empty() ? "" : " · ") + item.author;
    if (item.size) about += (about.empty() ? "" : " · ") + library_flow::size_text(item.size);
    const std::string& text = item.summary.empty() ? item.description : item.summary;
    if (this->data->servers.size() > 1) about += (about.empty() ? "" : " · ") + homebrew_flow::server_of(*this->data, index).name;
    if (!text.empty()) about += (about.empty() ? "" : "\n") + text;

    using Choice = ui::Choice;
    std::vector<Choice> lines;
    lines.emplace_back(st == homebrew_flow::Standing::New      ? "pulka/homebrew/install"_i18n
                       : st == homebrew_flow::Standing::Update ? "pulka/homebrew/update"_i18n
                                                               : "pulka/homebrew/reinstall"_i18n,
                       ui::guarded(this->alive, [this, from = this->data, index]() { this->install(from, index); }), "download");
    // A port needs the user's own game data (SPEC.md 8.6): one more line
    // looks for it on the SD card.
    if (item.entry.port)
        lines.emplace_back("pulka/homebrew/check_data"_i18n, ui::guarded(this->alive, [this, from = this->data, index]() { this->check_data(from, index); }),
                           "eye");
    if (st != homebrew_flow::Standing::New)
        lines.emplace_back("pulka/homebrew/remove"_i18n, ui::guarded(this->alive, [this, item_id]() { this->remove(item_id); }),
                           "trash", "", "", Choice::Tone::DANGER);
    safe_sheet::open(item.name, lines, about);
}

void HomebrewPanel::install(const Data& from, size_t index)
{
    if (ui::refuse_read_only() || !from || index >= from->list.items.size()) {
        klog::warn("homebrew", "install refused: read-only mode or no such item");
        return;
    }
    if (homebrew_flow::busy()) {
        klog::warn("homebrew", "install refused: another operation is running");
        ui::info("pulka/homebrew/busy"_i18n);
        return;
    }
    const std::string name = from->list.items[index].name;
    klog::info("homebrew", "install asked: item {}", std::string(from->list.items[index].entry.id));
    aurore::Dialog*   dialog = ui::dialog(aurore::getStr("pulka/homebrew/installing", name));
    dialog->open();
    homebrew_flow::install(from, index, ui::guarded(this->alive, [this, dialog, name](std::string why) {
        dialog->close();
        if (why == homebrew_flow::DECLINED) {
            klog::info("homebrew", "install declined");
            return;   // nothing changed: the focus stays on its tile
        }
        if (!why.empty()) klog::warn("homebrew", "install failed: {}", why);
        else klog::info("homebrew", "install done");
        if (!why.empty()) ui::error(aurore::getStr("pulka/homebrew/install_failed", name), why);
        else {
            std::string line = aurore::getStr("pulka/homebrew/installed_ok", name);
            if (!homebrew_flow::origin().empty()) line += "\n" + homebrew_flow::origin();
            if (const std::string note = homebrew_flow::exchange_note(); !note.empty()) line += "\n\n" + note;
            ui::info(line);
        }
        this->built_key.clear();
        this->rebuild();
    }));
}

void HomebrewPanel::update_all()
{
    if (ui::refuse_read_only() || !this->data) {
        klog::warn("homebrew", "update all refused: read-only mode or no data");
        return;
    }
    if (homebrew_flow::busy()) {
        klog::warn("homebrew", "update all refused: another operation is running");
        ui::info("pulka/homebrew/busy"_i18n);
        return;
    }
    auto todo = std::make_shared<std::vector<size_t>>();
    for (size_t i = 0; i < this->data->list.items.size(); i++)
        if (homebrew_flow::standing(this->data->list.items[i]) == homebrew_flow::Standing::Update) todo->push_back(i);
    klog::info("homebrew", "update all: {} item(s) to update", todo->size());
    if (!todo->empty()) this->update_step(this->data, todo, 0, 0);
}

// The `at`th of `todo`; on to the next when it is done or its paths were
// refused, stopped with the reason when it fails. `done` counts the ones
// installed.
void HomebrewPanel::update_step(const Data& from, const std::shared_ptr<std::vector<size_t>>& todo, size_t at, size_t done)
{
    if (at >= todo->size()) {
        klog::info("homebrew", "update all finished: {} of {} installed", done, todo->size());
        this->built_key.clear();
        this->rebuild();
        if (done > 0) {
            std::string line = aurore::getStr("pulka/homebrew/updated_all", done);
            if (const std::string note = homebrew_flow::exchange_note(); !note.empty()) line += "\n\n" + note;
            ui::info(line);
        }
        return;
    }
    const std::string name = from->list.items[(*todo)[at]].name;
    klog::debug("homebrew", "update step {}/{}", at + 1, todo->size());
    aurore::Dialog*   dialog = ui::dialog(aurore::getStr("pulka/homebrew/updating", name, at + 1, todo->size()));
    dialog->open();
    homebrew_flow::install(from, (*todo)[at], ui::guarded(this->alive, [this, from, dialog, name, todo, at, done](std::string why) {
        dialog->close();
        this->built_key.clear();
        if (!why.empty() && why != homebrew_flow::DECLINED) {
            klog::warn("homebrew", "update step {} failed: {}", at + 1, why);
            ui::error(aurore::getStr("pulka/homebrew/install_failed", name), why);
            this->rebuild();
            return;
        }
        this->update_step(from, todo, at + 1, done + (why.empty() ? 1 : 0));
    }));
}

void HomebrewPanel::remove(const std::string& id)
{
    if (ui::refuse_read_only()) {
        klog::warn("homebrew", "removal refused: read-only mode");
        return;
    }
    const std::string why = homebrew_flow::remove(id);
    klog::info("homebrew", "removal of {}: {}", id, why.empty() ? "done" : why);
    if (!why.empty()) ui::error("pulka/homebrew/remove_failed"_i18n, why);
    this->built_key.clear();
    this->rebuild();
}

void HomebrewPanel::check_data(const Data& from, size_t index)
{
    if (!from || index >= from->list.items.size()) return;
    const std::string name = from->list.items[index].name;
    klog::info("homebrew", "check of the game data asked: item {}", std::string(from->list.items[index].entry.id));
    aurore::Dialog*   dialog = ui::dialog("pulka/homebrew/checking_data"_i18n);
    dialog->open();
    homebrew_flow::check_data(from->list.items[index], ui::guarded(this->alive, [dialog, name](lantern_app::PortData got) {
        dialog->close();
        klog::debug("homebrew", "data check: error \"{}\", ready {}, unverified {}, {} missing", got.error, got.ready, got.unverified,
                    got.missing.size());
        if (!got.error.empty()) {
            ui::error(aurore::getStr("pulka/homebrew/data_failed", name), got.error);
        } else if (got.ready) {
            ui::info(aurore::getStr(got.unverified ? "pulka/homebrew/data_unverified" : "pulka/homebrew/data_ready", name));
        } else {
            std::string lines;
            for (const std::string& m : got.missing) lines += (lines.empty() ? "" : "\n") + m;
            ui::info(aurore::getStr("pulka/homebrew/data_missing", name, lines));
        }
    }));
}
