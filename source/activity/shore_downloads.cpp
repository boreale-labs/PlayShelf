// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_downloads.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/download_actions.hpp"
#include "action/download_flow.hpp"
#include "action/library_flow.hpp"
#include "activity/shore_home.hpp"
#include "core/led.h"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/horizon_parts.hpp"

using namespace aurore::literals;
namespace scene_ = horizon_scene;
using download::State;

namespace
{
constexpr float KEYS_TOP = 112, CARDS_TOP = 524;
constexpr float CARD_W = 276, CARD_H = 100, CARD_COVER = 68;
constexpr float HOUSE_ROOM = 190;       // at the end of the line, for the house

bool any(State state)
{
    return std::ranges::any_of(download_flow::jobs(), [state](const download::Job& j) { return j.state == state; });
}

bool active()
{
    return any(State::Waiting) || any(State::Running);
}

void toggle_all()
{
    const bool stop = active();
    klog::info("downloads", "shore: {}", stop ? "pause all" : "resume all");
    if (stop) download_flow::pause_all();
    else download_flow::resume_all();
}

// What comes first: the one running, else the first not finished. -1: none.
long subject_of(const std::vector<download::Group>& groups)
{
    const auto& jobs = download_flow::jobs();
    long        first = -1;
    for (size_t i = 0; i < groups.size(); i++) {
        const State state = download::group_state(groups[i], jobs);
        if (state == State::Running) return (long)i;
        if (state != State::Done && first < 0) first = (long)i;
    }
    return first;
}

uint64_t size_of(const download::Group& group)
{
    uint64_t size = 0;
    for (size_t i : group.jobs) size += download_flow::jobs()[i].size;
    return size;
}

std::string packages(size_t count)
{
    return count == 1 ? "pulka/downloads/packages_one"_i18n : aurore::getStr("pulka/downloads/packages", count);
}
}   // namespace

ShoreDownloads::ShoreDownloads(shore_parts::Home screen, horizon_scene::Canvas& laid, horizon_scene::Scene&)
    : home(std::move(screen)), canvas(laid)
{
    this->listener = download_flow::listen(ui::guarded(this->alive, [this]() { this->refresh(); }));
    led_ack();
    this->refresh();
}

ShoreDownloads::~ShoreDownloads()
{
    download_flow::unlisten(this->listener);
    *this->alive = false;
}

void ShoreDownloads::refresh()
{
    perf::Timed timed("Downloads list");   // the diagnostic report's timings
    const auto& jobs = download_flow::jobs();
    const auto  groups = download::groups(jobs);
    const long  subject = subject_of(groups);
    std::string now = std::format("{}.{}|", subject, any(State::Done));   // one to clear: a key more
    for (const download::Group& g : groups) {
        for (size_t i : g.jobs) now += jobs[i].id + ",";
        now += "|";
    }
    if (now != this->key || !this->head) {
        klog::debug("downloads", "shore: laid out for {} game(s), {} first", groups.size(), subject);
        this->key = std::move(now);
        this->build(groups, subject);
    }
    if (subject >= 0) this->show_subject(groups[(size_t)subject]);
    else this->show_nothing();
    for (const Card& card : this->cards)
        for (const download::Group& g : groups) {
            if (jobs[g.jobs.front()].id != card.ids.front()) continue;
            const State state = download::group_state(g, jobs);
            const char* ink = state == State::Done ? "cadran/teal" : state == State::Failed ? "cadran/coral" : state == State::Paused ? "cadran/amber" : "cadran/text2";
            std::string text = state == State::Done     ? "pulka/downloads/state_done"_i18n
                               : state == State::Paused ? "pulka/downloads/state_paused"_i18n
                               : state == State::Failed ? "pulka/shore/failed"_i18n
                                                        : packages(g.jobs.size());
            if (const uint64_t size = size_of(g); size && state != State::Done) text += " · " + library_flow::size_text(size);
            ui::set_text(card.state, text);
            card.state->setThemeColor("textColor", ink);
        }
    this->set_keys();
}

void ShoreDownloads::build(const std::vector<download::Group>& groups, long subject)
{
    // The focus, by its place: a card's, or the buttons'
    aurore::View* focus = aurore::Application::getCurrentFocus();
    const bool    focused = this->canvas.isChildFocused();
    long          card = -1;
    for (size_t i = 0; focused && i < this->cards.size(); i++)
        for (aurore::View* v = this->cards[i].state; v; v = v->getParent())
            if (v == focus) card = (long)i;
    this->canvas.clearViews();
    this->cards.clear();
    this->pause = nullptr;
    this->line = nullptr;

    const bool some = subject >= 0;
    this->head = this->canvas.headline(some ? scene_::Headline::Kind::FIGURE : scene_::Headline::Kind::NAME);
    if (!some) this->head->set_room(860);
    this->canvas.house();
    this->sled = new Sled();
    this->canvas.put(this->sled, scene_::SHORE);
    this->sled->setPositionTop(cadran::mosaic::Landscape::down(scene_::SHORE) - aurore::dp(scene_::BAR + Sled::TALL - 6));
    this->sled->setPositionRight(aurore::dp(HOUSE_ROOM));

    aurore::Box* buttons = this->canvas.row(KEYS_TOP);
    buttons->addView(scene_::spacer());
    this->rows = { buttons };
    if (some) {
        this->line = this->canvas.shore_line();
        this->line->set_range(0, 1);
        this->line->set_ends(groups.size() > 1 ? "pulka/shore/next"_i18n : "", "pulka/shore/on_console"_i18n);
        std::vector<std::string> ids;
        for (size_t i : groups[(size_t)subject].jobs) ids.push_back(download_flow::jobs()[i].id);
        buttons->addView(scene_::button("packages", "file", "pulka/shore/packages"_i18n, [ids]() { download_actions::open_game(ids); }));
        aurore::Box* all = shore_parts::filled("pause", "", "pulka/downloads/pause_all"_i18n, toggle_all);
        for (aurore::View* part : all->getChildren())
            if (auto* label = dynamic_cast<aurore::Label*>(part)) this->pause = label;
        buttons->addView(all);
        buttons->setLastFocusedView(all);
        library_icons::Done shown = ui::guarded(this->alive, [this, now = this->key](const library_icons::Picture& p) {
            if (this->key == now) this->sled->set_picture(p);
        });
        const uint64_t game = download_flow::jobs()[groups[(size_t)subject].jobs.front()].game_id;
        library_icons::cached(groups[(size_t)subject].icon_url, [shown, game](const library_icons::Picture& p) {
            if (p || !game) shown(p);
            else library_icons::local(game, shown, 128, 128);
        }, 128, 128);
    } else {
        buttons->addView(shore_parts::filled("games", "server", "pulka/shore/see"_i18n, [this]() {
            aurore::sync(ui::guarded(this->alive, [this]() {
                if (*this->home) (*this->home)->show_place(shore_home::GAMES);
            }));
        }));
    }

    if (groups.size() > (some ? 1u : 0u)) {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setGap(aurore::dp(16));
        row->setPadding(aurore::dp(8), aurore::dp(scene_::SIDES), aurore::dp(8), aurore::dp(scene_::SIDES));
        for (size_t i = 0; i < groups.size(); i++)
            if ((long)i != subject) this->add_card(row, groups[i]);
        auto* scroll = new aurore::HScrollingFrame();
        scroll->setHeight(aurore::dp(CARD_H + 16));
        scroll->setScrollingIndicatorVisible(false);
        scroll->setContentView(row);
        this->canvas.put(scroll, CARDS_TOP - 8);
        this->rows.push_back(scroll);
        scroll->setPositionLeft(0);
        scroll->setPositionRight(0);
    }
    // Without one, Y stays the bell's
    if (any(State::Done))
        for (aurore::View* row : this->rows)
            row->registerAction("pulka/downloads/clear"_i18n, aurore::BUTTON_Y, [](aurore::View*) {
                klog::info("downloads", "Y: clear finished downloads");
                download_flow::clear_finished();
                return true;
            });
    this->canvas.setLastFocusedView(buttons);
    if (!focused) return;
    if (card >= 0 && !this->cards.empty())
        aurore::Application::giveFocus(this->cards[std::min((size_t)card, this->cards.size() - 1)].state->getParent()->getParent());
    else aurore::Application::giveFocus(buttons);
}

void ShoreDownloads::add_card(aurore::Box* row, const download::Group& group)
{
    const auto& jobs = download_flow::jobs();
    Card        card;
    for (size_t i : group.jobs) card.ids.push_back(jobs[i].id);
    auto* box = new horizon_parts::Glass(aurore::Axis::ROW);
    box->setWidth(aurore::dp(CARD_W));
    box->setHeight(aurore::dp(CARD_H));
    box->setShrink(0);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setPadding(aurore::dp(16));
    box->setFocusable(true);
    box->setHighlightCornerRadius(aurore::dp(20));
    auto* cover = new shore_parts::Cover(CARD_COVER, 10);
    cover->show_cached(group.icon_url, jobs[group.jobs.front()].game_id);
    cover->setMarginRight(aurore::dp(14));
    box->addView(cover);
    auto* text = new aurore::Box(aurore::Axis::COLUMN);
    text->setGrow(1);
    text->setWidth(0);
    aurore::Label* name = cadran::kit::label(group.game, 19);
    name->setSingleLine(true);
    text->addView(name);
    card.state = cadran::kit::label(" ", 16, "cadran/text2");
    card.state->setSingleLine(true);
    card.state->setShrinkToFit(true);
    card.state->setMarginTop(aurore::dp(5));
    text->addView(card.state);
    box->addView(text);
    box->registerClickAction([ids = card.ids](aurore::View*) {
        klog::info("downloads", "A: download of {} package(s) chosen", ids.size());
        download_actions::open_game(ids);
        return true;
    });
    box->addGestureRecognizer(new aurore::TapGestureRecognizer(box));
    row->addView(box);
    this->cards.push_back(std::move(card));
}

void ShoreDownloads::show_subject(const download::Group& group)
{
    const auto&               jobs = download_flow::jobs();
    const download_flow::Live live = download_flow::live();
    const State               state = download::group_state(group, jobs);
    double                    done = 0;
    for (const download::Segment& s : download::timeline(group, jobs, live.id, live.done, live.total)) done += s.weight * s.filled;
    const float far = (float)std::clamp(done, 0.0, 1.0);

    std::string note;
    const auto  add = [&note](const std::string& text) { note += (note.empty() ? "" : " · ") + text; };
    switch (state) {
        case State::Running:
            if (!live.total) add("pulka/downloads/state_starting"_i18n);
            else {
                if (live.quiet >= download::QUIET_SHOWN) add(aurore::getStr("pulka/downloads/state_quiet", download_actions::short_duration(live.quiet)));
                else if (live.eta) add(aurore::getStr("pulka/downloads/eta", ui::fmt_duration((uint64_t)*live.eta)));
                add(aurore::getStr("pulka/shore/amount", library_flow::size_text(live.done), library_flow::size_text(live.total)));
                if (live.speed > 0) add(aurore::getStr("pulka/downloads/speed", library_flow::size_text((uint64_t)live.speed)));
            }
            break;
        case State::Failed:
            for (size_t i : group.jobs)
                if (jobs[i].state == State::Failed && note.empty()) add(download_actions::cause_text(jobs[i]));
            break;
        default:
            add(state == State::Paused ? "pulka/downloads/state_paused"_i18n : "pulka/downloads/state_waiting"_i18n);
            add(packages(group.jobs.size()));
            if (const uint64_t size = size_of(group)) add(library_flow::size_text(size));
            break;
    }
    this->head->set(std::format("{} %", (int)std::floor(far * 100)), group.game, note);
    const bool stopped = state == State::Paused || state == State::Failed;
    this->line->set_parts({ { 0, far, stopped ? cadran::horizon::Tone::WARN : cadran::horizon::Tone::ACCENT } });
    this->sled->set(state == State::Running ? Sled::How::PULLED : Sled::How::RESTING, far);
}

void ShoreDownloads::show_nothing()
{
    const bool some = !download_flow::jobs().empty();   // all of them installed
    this->head->set(some ? "pulka/shore/all_installed"_i18n : "pulka/downloads/empty_title"_i18n,
                    some ? "" : "pulka/shore/no_download"_i18n);
    this->sled->set(Sled::How::EMPTY, 1);
}

void ShoreDownloads::set_keys()
{
    const bool        stop = active(), paused = any(State::Paused);
    const std::string all = stop ? "pulka/downloads/pause_all"_i18n : paused ? "pulka/downloads/resume_all"_i18n : "";
    if (this->pause) {
        ui::set_text(this->pause, all.empty() ? "pulka/downloads/resume_all"_i18n : all);
        ui::set_visible(this->pause->getParent(), !all.empty());
    }
    for (aurore::View* row : this->rows)
        row->registerAction(all, aurore::BUTTON_X, [](aurore::View*) {
            if (active() || any(State::Paused)) toggle_all();
            return true;
        }, all.empty());
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
}
