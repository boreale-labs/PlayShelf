// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/game_tile.hpp"

#include <algorithm>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/horizon.hpp>
#include <aurore/cadran/ui/motion.hpp>

#include "ui/ui.hpp"
#include "view/cover_placeholder.hpp"
#include "view/game_parts.hpp"

namespace
{
constexpr float MARGIN = 8;
constexpr float FADE_US = 180000.0f;   // a cover's arrival
constexpr float LARGE_TEXT = 1.2f;     // over it, the text is at its largest size
}   // namespace

float GameTile::room()
{
    // A tab has the whole width where it opens on its own screen (activity/tab_screen_activity)
    const float sidebar = cadran::horizon::wanted() ? 0 : aurore::Application::getStyle()["aurore/tab_frame/sidebar_width"];
    return aurore::Application::contentWidth - sidebar -
           2 * aurore::Application::getStyle()["aurore/tab_frame/content_padding_sides"];
}

int GameTile::columns()
{
    return std::max(1, (int)(room() / WIDTH));
}

GameTile::GameTile(float cover_side) : side(cover_side)
{
    const float padding = (this->side < COVER ? SMALL_LEFT : COVER_LEFT) - MARGIN;
    this->setAxis(aurore::Axis::COLUMN);
    this->setAlignItems(aurore::AlignItems::STRETCH);
    this->setWidth(this->side + 2 * padding);
    this->setMargins(MARGIN, MARGIN, MARGIN, MARGIN);
    this->setPadding(padding, padding, padding, padding);
    this->setCornerRadius(10);
    this->setHighlightCornerRadius(12);
    this->setFocusable(true);

    this->cover = new aurore::Box(aurore::Axis::ROW);
    this->cover->setWidth(this->side);
    this->cover->setHeight(this->side);
    this->cover->setCornerRadius(8);
    this->cover->setThemeColor("backgroundColor", "cadran/well");
    this->cover->setAlignItems(aurore::AlignItems::CENTER);
    this->cover->setJustifyContent(aurore::JustifyContent::CENTER);
    this->placeholder = new CoverPlaceholder(this->side, 56, 8);
    this->cover->addView(this->placeholder);
    this->icon = new aurore::Image();
    this->icon->setWidth(this->side);
    this->icon->setHeight(this->side);
    this->icon->setCornerRadius(8);
    this->icon->setScalingType(aurore::ImageScalingType::FIT);
    this->icon->setVisibility(aurore::Visibility::GONE);
    this->cover->addView(this->icon);
    this->addView(this->cover);

    this->name = new aurore::Label();
    // Two lines: the games of a series differ by the end of their names
    this->name->setSingleLine(false);
    this->name->setShrinkToFit(false);
    this->name->setLineHeight(1.2f);
    this->name->setMaxWidth(this->side);
    this->name->setMarginTop(8);
    this->addView(this->name);

    this->detail = new aurore::Label();
    this->detail->setFontSize(15);
    this->detail->setSingleLine(true);
    this->detail->setShrinkToFit(true);   // "Update available" whole at the largest text
    this->detail->setThemeColor("textColor", "cadran/text3");
    this->detail->setMarginTop(2);
    this->addView(this->detail);
    if (this->side == COVER) return;
    // The ring around the cover alone, as in the look's own grids: it has the focus for its tile
    this->setFocusable(false);
    this->cover->setFocusable(true);
    this->cover->setHighlightCornerRadius(12);
    this->cover->getFocusEvent()->subscribe([this](aurore::View*) { this->getFocusEvent()->fire(this); });
}

void GameTile::set_name(const std::string& text)
{
    const float size = aurore::Label::getFontScale() > LARGE_TEXT ? 14 : 17;
    this->name->setFontSize(size);
    game_parts::set_lines(this->name, text, this->side, 2, size - 3);
}

void GameTile::set_detail(const std::string& text)
{
    this->detail->setText(text);
}

void GameTile::wrap_detail()
{
    this->detail->setSingleLine(false);
    this->detail->setShrinkToFit(false);
    this->detail->setMaxWidth(this->side);
}

void GameTile::set_detail_color(const char* key)
{
    this->detail->setThemeColor("textColor", key);
}

void GameTile::set_badge(const char* icon_name, const char* ink)
{
    if (this->badge) {
        this->cover->removeView(this->badge, true);
        this->badge = nullptr;
    }
    if (!icon_name) return;
    constexpr float SIDE = 28;
    this->badge = new aurore::Box(aurore::Axis::ROW);
    this->badge->setPositionType(aurore::PositionType::ABSOLUTE);
    this->badge->setPositionTop(6);
    this->badge->setPositionRight(6);
    this->badge->setWidth(SIDE);
    this->badge->setHeight(SIDE);
    this->badge->setCornerRadius(SIDE / 2);
    this->badge->setThemeColor("backgroundColor", ink);
    this->badge->setThemeColor("borderColor", "aurore/background");
    this->badge->setBorderThickness(2);
    this->badge->setAlignItems(aurore::AlignItems::CENTER);
    this->badge->setJustifyContent(aurore::JustifyContent::CENTER);
    this->badge->addView(cadran::kit::icon(icon_name, 15, "aurore/background"));
    this->cover->addView(this->badge);
}

void GameTile::set_rank(size_t place)
{
    constexpr float CHIP_HEIGHT = 28;
    auto* chip = new aurore::Box(aurore::Axis::ROW);
    chip->setPositionType(aurore::PositionType::ABSOLUTE);
    chip->setPositionTop(6);
    chip->setPositionLeft(6);
    chip->setHeight(CHIP_HEIGHT);
    chip->setMinWidth(CHIP_HEIGHT);
    chip->setPaddingLeft(8);
    chip->setPaddingRight(8);
    chip->setCornerRadius(8);
    chip->setThemeColor("backgroundColor", "aurore/background");
    chip->setAlignItems(aurore::AlignItems::CENTER);
    chip->setJustifyContent(aurore::JustifyContent::CENTER);
    aurore::Label* number = cadran::kit::label(std::to_string(place), 16);
    number->setSingleLine(true);
    number->setFontScaled(false);   // the chip keeps its size on the cover
    chip->addView(number);
    this->cover->addView(chip);
}

void GameTile::set_icon(const uint8_t* rgba, int width, int height)
{
    this->icon->setImageFromRGBA(rgba, width, height);
    if (!this->icon->getTexture()) return;
    this->placeholder->setVisibility(aurore::Visibility::GONE);
    this->icon->setVisibility(aurore::Visibility::VISIBLE);
    // Arriving in place of the gamepad: the cover fades in.
    if (!this->iconed && effects::motion()) {
        this->icon_since = motion::now();
        this->icon->setAlpha(0.02f);
    }
    this->iconed = true;
    this->square = width == height;
    if (this->covered && !this->square) {
        this->covered = false;
        this->cover->setBackground(aurore::ViewBackground::SHAPE_COLOR);
    }
}

void GameTile::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
                    aurore::FrameContext* ctx)
{
    if (this->icon_since) {
        const float t = motion::progress(this->icon_since, FADE_US);
        this->icon->setAlpha(std::max(0.02f, motion::ease_out(t)));
        if (t >= 1.0f) this->icon_since = 0;
    }
    // A square cover, all there: the well under it is not seen, and not drawn
    if (this->iconed && !this->icon_since && !this->covered && this->square) {
        this->covered = true;
        this->cover->setBackground(aurore::ViewBackground::NONE);
    }
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
}
