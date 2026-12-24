// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/cover_row.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/mosaic.hpp>
#include <aurore/cadran/ui/motion.hpp>

#include "util/klog.hpp"

namespace
{
constexpr float STEP = 158;                 // from a small cover to the next
constexpr float ROUND = 16;                 // a cover's corners
constexpr int   SLIDE_MS = 220;
constexpr float FADE_US = 200000;
constexpr float SWIPE = 110;                // of a finger, for the next one

float mix(float a, float b, float t)
{
    return a + (b - a) * t;
}
}   // namespace

CoverRow::CoverRow() : aurore::Box(aurore::Axis::ROW)
{
    this->setHeight(aurore::dp(LARGE));
    this->setAlignItems(aurore::AlignItems::FLEX_START);
    this->lead = new aurore::Box();
    this->lead->setId("covers/chosen");
    this->lead->setWidth(aurore::dp(LARGE));
    this->lead->setHeight(aurore::dp(LARGE));
    this->lead->setShrink(0);
    this->lead->setCornerRadius(aurore::dp(ROUND));
    this->lead->setHighlightCornerRadius(aurore::dp(ROUND + 2));
    this->lead->setFocusable(true);
    this->lead->registerClickAction([this](aurore::View*) {
        if (this->on_open) this->on_open();
        return true;
    });
    const auto stepping = [this](int by) { return [this, by](aurore::View*) { return this->step(by); }; };
    this->lead->registerAction("", aurore::BUTTON_NAV_LEFT, stepping(-1), true, true);
    this->lead->registerAction("", aurore::BUTTON_NAV_RIGHT, stepping(1), true, true);
    this->addView(this->lead);

    this->more = new aurore::Box(aurore::Axis::COLUMN);
    this->more->setPositionType(aurore::PositionType::ABSOLUTE);
    this->more->setPositionTop(0);
    this->more->setPositionLeft(0);
    this->more->setPadding(aurore::dp(16));
    this->more->setJustifyContent(aurore::JustifyContent::CENTER);
    this->more->setCornerRadius(aurore::dp(ROUND));
    this->more->setThemeColor("backgroundColor", "cadran/surf");
    this->more->setThemeColor("borderColor", "cadran/line");
    this->more->setBorderThickness(1);
    this->more_count = cadran::kit::label("", 26);
    this->more_count->setSingleLine(true);
    cadran::mosaic::make_strong(this->more_count);
    this->more->addView(this->more_count);
    this->more_words = cadran::kit::label("", 16, "cadran/text2");
    this->more_words->setMarginTop(aurore::dp(4));
    this->more_words->setLineHeight(1.2f);
    this->more->addView(this->more_words);
    this->more->setVisibility(aurore::Visibility::GONE);
    this->addView(this->more);

    this->addGestureRecognizer(new aurore::TapGestureRecognizer([this](aurore::TapGestureStatus status, aurore::Sound* sound) {
        if (status.state != aurore::GestureState::END) return;
        if (sound) *sound = aurore::SOUND_FOCUS_CHANGE;
        this->touch(status.position.x);
    }));
    this->addGestureRecognizer(new aurore::PanGestureRecognizer([this](aurore::PanGestureStatus status, aurore::Sound*) {
        if (status.state == aurore::GestureState::START) this->swiped = 0;
        this->swiped += status.delta.x;
        while (std::abs(this->swiped) >= aurore::dp(SWIPE)) {
            const int by = this->swiped > 0 ? 1 : -1;   // the finger's way, turned round by delta
            this->step(by);
            this->swiped -= (float)by * aurore::dp(SWIPE);
        }
    }, aurore::PanAxis::HORIZONTAL));
}

CoverRow::~CoverRow()
{
    this->free_pictures();
}

void CoverRow::free_pictures()
{
    ++*this->generation;
    for (Tile& tile : this->tiles)
        if (tile.texture) nvgDeleteImage(aurore::Application::getNVGContext(), tile.texture);
    this->tiles.clear();
}

void CoverRow::set(std::vector<Cover> covers, size_t which, const std::string& number, const std::string& text)
{
    // A picture already there stays: the covers are the same ones most of the time
    std::vector<Tile> before = std::exchange(this->tiles, {});
    ++*this->generation;
    this->tiles.resize(covers.size());
    this->has_more = !number.empty();
    this->more_count->setText(number);
    this->more_words->setText(text);
    this->more->setVisibility(this->has_more ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    this->at = this->count() ? std::min(which, this->count() - 1) : 0;
    this->where.reset((float)this->at);
    this->place_more((float)this->at);
    for (size_t i = 0; i < covers.size(); i++) {
        const auto same = std::ranges::find_if(before, [&](const Tile& t) { return t.texture && t.id && t.id == covers[i].id; });
        if (same != before.end()) this->tiles[i] = std::exchange(*same, {});
        this->tiles[i].id = covers[i].id;
        this->tiles[i].dot = covers[i].dot;
        if (this->tiles[i].texture || !covers[i].picture) continue;
        covers[i].picture([this, i, now = *this->generation, held = std::weak_ptr<int>(this->generation)](const library_icons::Picture& p) {
            const auto current = held.lock();
            if (!current || *current != now || !p || p->width <= 0 || p->height <= 0) return;
            Tile& tile = this->tiles[i];
            NVGcontext* vg = aurore::Application::getNVGContext();
            if (tile.texture) nvgDeleteImage(vg, tile.texture);
            tile.texture = nvgCreateImageRGBA(vg, p->width, p->height, 0, p->rgba.data());
            tile.wide = p->width;
            tile.high = p->height;
            tile.since = effects::motion() ? motion::now() : 0;
        });
    }
    for (Tile& tile : before)
        if (tile.texture) nvgDeleteImage(aurore::Application::getNVGContext(), tile.texture);
}

CoverRow::Spot CoverRow::spot(float d)
{
    if (d <= 0) return { d * STEP, LARGE, std::clamp(1 + d, 0.0f, 1.0f) };
    if (d < 1) return { mix(0, NEXT, d), mix(LARGE, SMALL, d), 1 };
    return { NEXT + STEP * (d - 1), SMALL, 1 };
}

bool CoverRow::step(int by)
{
    if (by < 0 ? this->at == 0 : this->at + 1 >= this->count()) return false;
    this->choose((size_t)((long)this->at + by));
    return true;
}

void CoverRow::choose(size_t which)
{
    if (which == this->at || which >= this->count()) return;
    klog::verbose("home", "covers: {} of {} chosen", which, this->count());
    this->at = which;
    if (effects::motion()) {
        this->where.reset();
        this->where.addStep((float)which, SLIDE_MS, aurore::EasingFunction::quadraticOut);
        this->where.start();
    } else {
        this->where.reset((float)which);
    }
    if (this->on_choose) this->on_choose();
}

void CoverRow::touch(float x)
{
    aurore::Application::giveFocus(this->lead);
    const float local = x - this->getX();
    for (size_t i = this->at; i < this->count(); i++) {
        const Spot s = spot((float)i - (float)this->at);
        if (local < aurore::dp(s.x) || local > aurore::dp(s.x + s.side)) continue;
        if (i != this->at) this->choose(i);
        else if (this->on_open) this->on_open();
        return;
    }
}

void CoverRow::place_more(float from)
{
    if (!this->has_more) return;
    const Spot  s = spot((float)this->tiles.size() - from);
    const float side = this->on_more() ? LARGE : SMALL;   // at once: its words keep their lines
    this->more->setWidth(aurore::dp(side));
    this->more->setHeight(aurore::dp(side));
    this->more->setTranslationX(aurore::dp(s.x));
    this->more->setTranslationY(aurore::dp(LARGE - side));
}

void CoverRow::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    const float from = this->where.getValue();
    this->place_more(from);
    const NVGcolor well = this->a(ctx->theme["cadran/well"]), light = this->a(ctx->theme["cadran/amber"]);
    const float    round = aurore::dp(ROUND);
    for (size_t i = 0; i < this->tiles.size(); i++) {
        Tile&       tile = this->tiles[i];
        const Spot  s = spot((float)i - from);
        const float side = aurore::dp(s.side), left = x + aurore::dp(s.x), top = y + aurore::dp(LARGE) - side;
        if (s.alpha <= 0 || left > (float)aurore::Application::contentWidth) continue;
        nvgSave(vg);
        nvgGlobalAlpha(vg, s.alpha);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, left, top, side, side, round);
        nvgFillColor(vg, well);
        nvgFill(vg);
        if (tile.texture) {
            const float shown = tile.since ? motion::ease_out(motion::progress(tile.since, FADE_US)) : 1;
            if (shown >= 1) tile.since = 0;
            const float scale = std::max(side / (float)tile.wide, side / (float)tile.high);
            const float w = (float)tile.wide * scale, h = (float)tile.high * scale;
            nvgFillPaint(vg, nvgImagePattern(vg, left + (side - w) / 2, top + (side - h) / 2, w, h, 0, tile.texture, shown * this->getAlpha()));
            nvgFill(vg);
        }
        if (tile.dot) {
            nvgBeginPath(vg);
            nvgCircle(vg, left + side - aurore::dp(14), top + aurore::dp(14), aurore::dp(7));
            nvgFillColor(vg, light);
            nvgFill(vg);
            nvgStrokeColor(vg, nvgRGBA(5, 10, 20, 200));
            nvgStrokeWidth(vg, aurore::dp(2.5f));
            nvgStroke(vg);
        }
        nvgRestore(vg);
    }
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
}
