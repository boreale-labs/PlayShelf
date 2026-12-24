// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/storage_activity.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/check_flow.hpp"
#include "action/compress_flow.hpp"
#include "action/game_page.hpp"
#include "action/installed_flow.hpp"
#include "action/library_flow.hpp"
#include "action/local_saves_flow.hpp"
#include "ui/ui.hpp"
#include "core/capabilities.h"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"

using namespace aurore::literals;
namespace kit = cadran::kit;

namespace
{
// When a game was last played, in words.
std::string played_text(const installed_flow::Game& g)
{
    if (!g.last_played && !g.launches) return "pulka/storage/never"_i18n;
    if (!g.last_played) return "";
    const uint64_t now = (uint64_t)std::time(nullptr);
    const uint64_t days = now > g.last_played ? (now - g.last_played) / 86400 : 0;
    if (days < 1) return "pulka/storage/today"_i18n;
    if (days < 2) return "pulka/home/added_yesterday"_i18n;
    if (days < 60) return aurore::getStr("pulka/storage/days", days);
    return aurore::getStr("pulka/storage/months", days / 30);
}

// The room taken and left, as a bar: the games' part, the rest, the free part.
aurore::Box* room_bar(const installed_flow::Space& space, uint64_t games)
{
    auto* bar = new aurore::Box(aurore::Axis::ROW);
    bar->setHeight(14);
    bar->setCornerRadius(7);
    bar->setThemeColor("backgroundColor", "cadran/surf2");
    bar->setMarginTop(14);
    const double total = (double)std::max<uint64_t>(space.total, 1);
    const double used = (double)(space.total - std::min(space.free, space.total));
    auto part = [bar](double share, const char* key) {
        if (share <= 0) return;
        auto* p = new aurore::Box();
        p->setHeight(14);
        p->setWidthPercentage((float)std::min(100.0, share * 100.0));
        p->setCornerRadius(7);
        p->setThemeColor("backgroundColor", key);
        bar->addView(p);
    };
    const double games_share = std::min((double)games, used) / total;
    part(games_share, "cadran/teal");
    part(used / total - games_share, "cadran/text3");
    return bar;
}
}   // namespace

StorageActivity::~StorageActivity()
{
    klog::debug("storage", "storage screen closed");
    *this->alive = false;
    insights::unlisten(this->listener);
}

void StorageActivity::open()
{
    klog::info("storage", "storage screen opened");
    aurore::Application::pushActivity(new StorageActivity());
}

void StorageActivity::onContentAvailable()
{
    root->setPadding(10, 72, 32, 72);
    this->rebuild();
    this->listener = insights::listen(ui::guarded(this->alive, [this]() {
        // Not under a dialog or a sheet: their cell would go.
        if (ui::has_focus(this)) this->rebuild();
        else klog::debug("storage", "insights changed under a dialog: no rebuild");
    }));
}

aurore::DetailCell* StorageActivity::game_cell(const insights::Played& p)
{
    auto* cell = new aurore::DetailCell();
    cell->setText(p.name);
    const std::string when = played_text(p.game);
    cell->setDetailText(library_flow::size_text(p.game.size) + (when.empty() ? "" : "  ·  " + when));
    cell->detail->setThemeColor("textColor", "cadran/text2");
    const uint64_t    id = p.game.game.id;
    const std::string name = p.name;
    const auto        found = p.found;
    cell->registerClickAction([id, name, found](aurore::View*) {
        klog::info("storage", "A: game {:016X} chosen, on a server {}", id, found.data != nullptr);
        std::vector<ui::Choice> lines;
        lines.emplace_back("pulka/storage/open_page"_i18n, [id]() {
            klog::info("storage", "action: open the page of {:016X}", id);
            game_page::open_console(id);
        }, "info");
        lines.emplace_back("pulka/saves_local/action"_i18n, [id, name]() {
            klog::info("storage", "action: back up saves of {:016X}", id);
            local_saves_flow::open(id, name);
        }, "save");
        lines.emplace_back("pulka/saves_local/restore_action"_i18n, [id, name]() {
            klog::info("storage", "action: restore saves of {:016X}", id);
            local_saves_flow::open_restore(id, name);
        }, "restore");
        lines.emplace_back("pulka/check/action"_i18n, [id, name, found]() {
            klog::info("storage", "action: check {:016X}", id);
            check_flow::open(id, name, found.data, found.index);
        }, "check");
        if (config::get().compression && sys_capable(SysCap_Compression))
            lines.emplace_back("pulka/compress/action"_i18n, [id]() {
                klog::info("storage", "action: compress {:016X}", id);
                compress_flow::open_game(id);
            }, "save");
        lines.emplace_back(
            "pulka/installed/delete"_i18n,
            [id, name]() {
                klog::info("storage", "action: delete {:016X}", id);
                if (ui::refuse_read_only()) {
                    klog::warn("storage", "delete of {:016X} refused: read-only mode", id);
                    return;
                }
                ui::confirm_danger(aurore::getStr("pulka/installed/delete_body", name), "pulka/installed/delete"_i18n,
                                   [id, name]() {
                                       klog::info("storage", "delete of {:016X} confirmed", id);
                                       installed_flow::remove(id, name, [](const std::shared_ptr<const std::vector<installed_flow::Game>>&) {
                                           insights::refresh();
                                       });
                                   });
            },
            "trash", "", "", ui::Choice::Tone::DANGER);
        ui::pick_actions(name, lines);
        return true;
    });
    return cell;
}

void StorageActivity::rebuild()
{
    perf::Timed timed("Storage list");   // the diagnostic report's timings
    const auto snap = insights::now();
    const auto games = installed_flow::games();
    const auto started = std::chrono::steady_clock::now();

    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setAlignItems(aurore::AlignItems::STRETCH);

    // The card's room: what is free, of how much; the bar.
    std::vector<insights::Played> all;
    uint64_t                      taken = 0;
    if (games)
        for (const installed_flow::Game& g : *games) {
            taken += g.size;
            all.push_back({ g, insights::name_of(g.game.id, g.name), insights::found_of(g.game.id) });
        }
    std::stable_sort(all.begin(), all.end(), [](const insights::Played& a, const insights::Played& b) { return a.game.size > b.game.size; });
    const installed_flow::Space& space = snap->space;
    if (space.known) {
        const bool short_of_room = insights::nearly_full(space);
        if (short_of_room) klog::warn("storage", "SD card nearly full: {} free of {} byte(s)", space.free, space.total);
        box->addView(kit::display(aurore::getStr("pulka/storage/free_of", library_flow::size_text(space.free),
                                               library_flow::size_text(space.total)),
                                  30, short_of_room ? "cadran/amber" : "cadran/text"));
        box->addView(room_bar(space, taken));
    }
    aurore::Label* line = kit::label(all.size() == 1 ? aurore::getStr("pulka/storage/games_line_one", library_flow::size_text(taken))
                                                   : aurore::getStr("pulka/storage/games_line", all.size(), library_flow::size_text(taken)),
                                   17, "cadran/text2");
    line->setMarginTop(10);
    box->addView(line);

    // The line the focus was on: the same one again, or the one that took its place (a game deleted)
    const aurore::View*            focus = aurore::Application::getCurrentFocus();
    const auto                     was = std::ranges::find(this->ids, focus ? focus->getId() : "");
    const size_t                   place = was == this->ids.end() ? 0 : (size_t)(was - this->ids.begin());
    const std::string              was_id = was == this->ids.end() ? "" : *was;
    std::vector<aurore::View*>     cells;
    std::vector<std::string>       lines;
    auto header = [box](const std::string& title, const std::string& under) {
        auto* h = new aurore::Header();
        h->setTitle(title);
        h->setMarginTop(28);
        h->setMarginBottom(under.empty() ? 8 : 2);
        box->addView(h);
        if (!under.empty()) {
            aurore::Label* l = kit::label(under, 16, "cadran/text3");
            l->setMarginBottom(10);
            box->addView(l);
        }
    };
    auto add = [&](const insights::Played& p, const char* prefix) {
        aurore::DetailCell* cell = this->game_cell(p);
        lines.push_back(std::format("{}{:016x}", prefix, p.game.game.id));
        cell->setId(lines.back());
        box->addView(cell);
        cells.push_back(cell);
    };
    if (!snap->idle.empty()) {
        header("pulka/storage/idle"_i18n, "pulka/storage/idle_line"_i18n);
        for (const insights::Played& p : snap->idle) add(p, "st_idle_");
    }
    if (!all.empty()) {
        header("pulka/storage/all"_i18n, "");
        for (const insights::Played& p : all) add(p, "st_game_");
    }
    klog::debug("storage", "rebuilt: {} game(s), {} byte(s) taken, {} idle, space known {} (free {} of {}), {} ms", all.size(),
                taken, snap->idle.size(), space.known, space.free, space.total,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    std::vector<std::pair<const char*, const char*>> icons;
    for (const std::string& id : lines) icons.push_back({ id.c_str(), id.starts_with("st_idle_") ? "history" : "gamepad" });
    cadran::List(box, box).apply(icons);

    root->addView(box);
    const auto   same = std::ranges::find(lines, was_id);
    const size_t at = same != lines.end() ? (size_t)(same - lines.begin()) : cells.empty() ? 0 : std::min(place, cells.size() - 1);
    aurore::Application::giveFocus(cells.empty() ? (aurore::View*)this->getContentView() : cells[at]);
    this->ids = std::move(lines);
    if (this->content) root->removeView(this->content);
    this->content = box;
}
