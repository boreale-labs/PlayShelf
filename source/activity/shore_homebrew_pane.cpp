// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_homebrew_pane.hpp"

#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/guarded.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "action/library_flow.hpp"
#include "action/library_icons.hpp"
#include "activity/shore_pane.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "view/game_parts.hpp"

using namespace aurore::literals;
using source_words::Word;
namespace scene_ = horizon_scene;

namespace
{
constexpr float WIDTH = GamePane::WIDTH, PICTURE_H = 172, ICON = 116, TEXT_W = WIDTH - 48, MARK = 26;
constexpr float LARGE_TEXT = 1.2f;   // over it, the text is at its largest size
}   // namespace

HomebrewPane::HomebrewPane(std::function<void()> on_take, std::function<void()> on_open) : horizon_parts::Glass(aurore::Axis::COLUMN)
{
    this->setAlignItems(aurore::AlignItems::STRETCH);
    this->setWidth(aurore::dp(WIDTH));
    this->setHeight(aurore::dp(GamePane::HEIGHT));
    this->well = new aurore::Box(aurore::Axis::ROW);
    this->well->setHeight(aurore::dp(PICTURE_H));
    this->well->setCornerRadius(aurore::dp(18));
    this->well->setAlignItems(aurore::AlignItems::CENTER);
    this->well->setJustifyContent(aurore::JustifyContent::CENTER);
    this->icon = new aurore::Image();
    this->icon->setWidth(aurore::dp(ICON));
    this->icon->setHeight(aurore::dp(ICON));
    this->icon->setCornerRadius(aurore::dp(26));
    this->icon->setScalingType(aurore::ImageScalingType::FIT);
    this->shot = new aurore::Image();
    this->shot->setWidth(aurore::dp(WIDTH));
    this->shot->setHeight(aurore::dp(PICTURE_H));
    this->shot->setCornerRadius(aurore::dp(18));
    this->shot->setScalingType(aurore::ImageScalingType::FILL);
    this->well->addView(this->icon);
    this->well->addView(this->shot);
    this->addView(this->well);

    auto* text = new aurore::Box(aurore::Axis::COLUMN);
    text->setPadding(aurore::dp(18), aurore::dp(24), aurore::dp(20), aurore::dp(24));
    text->setAlignItems(aurore::AlignItems::FLEX_START);
    text->setGrow(1);
    this->name = scene_::words("", 27, "cadran/text", true);
    this->about = scene_::words("", 17, "cadran/text2");
    this->intro = scene_::words("", 18, "cadran/text");
    this->about->setMarginTop(aurore::dp(6));
    this->intro->setMarginTop(aurore::dp(12));
    this->intro->setShrinkToFit(false);
    this->intro->setSingleLine(false);
    for (aurore::Label* label : { this->name, this->about, this->intro }) {
        label->setMaxWidth(aurore::dp(TEXT_W));
        text->addView(label);
    }
    this->points = new aurore::Box(aurore::Axis::COLUMN);
    this->points->setWidth(aurore::dp(TEXT_W));
    this->points->setMarginTop(aurore::dp(4));
    text->addView(this->points);
    text->addView(scene_::spacer());
    auto* keys = new aurore::Box(aurore::Axis::ROW);
    keys->setWidth(aurore::dp(TEXT_W));
    keys->setGap(aurore::dp(10));
    this->take = new shore_parts::KeyPill(aurore::BUTTON_X, std::move(on_take));
    this->page = new shore_parts::KeyPill(aurore::BUTTON_A, std::move(on_open));
    for (shore_parts::KeyPill* pill : { this->take, this->page }) {
        pill->fit();
        keys->addView(pill);
    }
    text->addView(keys);
    this->addView(text);
}

HomebrewPane::~HomebrewPane()
{
    *this->alive = false;
}

void HomebrewPane::point(const Word& word, const std::string& text, int lines)
{
    if (word.text.empty()) return;
    auto* line = new aurore::Box(aurore::Axis::ROW);
    line->setAlignItems(aurore::AlignItems::CENTER);
    line->setMarginTop(aurore::dp(10));
    auto* mark = new aurore::Box(aurore::Axis::ROW);
    mark->setWidth(aurore::dp(MARK));
    mark->setHeight(aurore::dp(MARK));
    mark->setShrink(0);
    mark->setCornerRadius(aurore::dp(MARK / 2));
    mark->setThemeColor("backgroundColor", word.tint);
    mark->setAlignItems(aurore::AlignItems::CENTER);
    mark->setJustifyContent(aurore::JustifyContent::CENTER);
    mark->setMarginRight(aurore::dp(10));
    mark->addView(cadran::kit::icon(word.icon, 15, word.ink));
    line->addView(mark);
    aurore::Label* said = scene_::words(word.text, 18, word.ink, true);
    said->setMaxWidth(aurore::dp(TEXT_W - MARK - 10));
    line->addView(said);
    this->points->addView(line);
    if (text.empty()) return;
    aurore::Label* more = scene_::words("", 16, "cadran/text2");
    more->setShrinkToFit(false);
    more->setSingleLine(false);
    more->setMaxWidth(aurore::dp(TEXT_W));
    more->setMarginTop(aurore::dp(5));
    game_parts::set_lines(more, text, aurore::dp(TEXT_W), lines);
    this->points->addView(more);
}

void HomebrewPane::say(const HomebrewPanel::Item& item, const open_source::Sheet* sheet)
{
    const bool large = aurore::Label::getFontScale() > LARGE_TEXT;
    this->points->clearViews();
    if (!item.place.empty()) this->point({ item.place, "globe" }, "", 0);
    if (item.from == HomebrewPanel::Item::From::Gone) return this->point({ "pulka/sources/gone"_i18n, "alert", "cadran/amber", "cadran/amber_surf" }, large ? "" : "pulka/sources/gone_text"_i18n, 4);
    // What stands on the console, then what could go wrong, then how it is rated
    if (item.state == 1) this->point({ "pulka/homebrew/installed"_i18n, "check", "cadran/teal", "cadran/teal_soft" }, "", 0);
    if (item.state == 2) this->point({ "pulka/homebrew/update_available"_i18n, "download", "cadran/amber", "cadran/amber_surf" }, "", 0);
    if (item.state == 3) this->point({ "pulka/sources/by_hand"_i18n, "info" }, "", 0);
    if (!item.row) return;
    const bool said_state = item.state != 0;
    const bool risky = item.row->risk <= open_source::Risk::Other;
    if (risky) {
        const open_source::RiskNote* worst = sheet && sheet->risks && !sheet->risks->empty() ? &sheet->risks->front() : nullptr;
        this->point(source_words::risk(item.row->risk), worst && !large ? worst->what : "", said_state ? 1 : 2);
    } else if (item.row->ended()) {
        this->point(source_words::upkeep(item.row->upkeep), "", 0);
    } else if (sheet && !said_state) {
        this->point(source_words::risk(sheet->gravest()), "", 0);   // a list does not tell none known from nobody looked
    }
    if (!(large && risky)) this->point(source_words::level(item.row->level), "", 0);
}

void HomebrewPane::show_item(const HomebrewPanel::Item& item)
{
    const bool other = this->shown != item.key;
    this->shown = item.key;
    ui::set_text(this->name, item.name);
    std::string said = item.row ? item.row->author : item.author;
    if (!item.version.empty()) said += (said.empty() ? "" : " · ") + item.version;
    if (item.size) said += (said.empty() ? "" : " · ") + library_flow::size_text(item.size);
    ui::set_text(this->about, said);
    ui::set_visible(this->about, !said.empty());
    const std::string& text = item.row ? item.row->summary : item.summary;
    ui::set_visible(this->intro, !text.empty());
    game_parts::set_lines(this->intro, text, aurore::dp(TEXT_W), 2);
    this->say(item, nullptr);

    std::string words;
    if (item.offers()) words = item.state == 2 ? "pulka/homebrew/update"_i18n : "pulka/homebrew/install"_i18n;
    this->take->set(words);
    this->page->set("pulka/shore/page"_i18n);

    // The same one said again: its pictures are there, or on their way
    if (other) {
        this->asked++;
        ui::set_visible(this->shot, false);
        ui::set_visible(this->icon, false);
        ui::set_visible(this->well, !item.icon.empty() || item.row);
        this->show_picture(item.icon, false);
    }
    if (!item.row) return this->rest.cancel();
    const int now = this->asked;
    // Its sheet once the focus rests on it: what the risk is, and a picture
    this->rest.run([this, now, item]() {
        source_flow::sheet(item.source, item.row->id, ui::guarded(this->alive, [this, now, item](std::optional<open_source::Sheet> sheet, const std::string& why) {
            if (now != this->asked) return;
            if (!sheet) return klog::debug("sources", "pane: no sheet of {} ({})", item.row->id, why);
            this->say(item, &*sheet);
            if (this->shot->getVisibility() != aurore::Visibility::VISIBLE && !sheet->shots.empty()) this->show_picture(source_flow::picture(item.source, sheet->shots.front().small), true);
        }));
    });
}

void HomebrewPane::show_picture(const std::string& url, bool of_it)
{
    if (url.empty()) return;
    const int side = (int)(ICON * 1.5f);
    library_icons::picture(url, of_it ? (int)(WIDTH * 1.5f) : side, of_it ? (int)(PICTURE_H * 1.5f) : side,
                           ui::guarded(this->alive, [this, now = this->asked, of_it](const library_icons::Picture& p) {
                               if (now != this->asked || !p) return;
                               ui::set_visible(of_it ? this->shot : this->icon, library_icons::show(of_it ? this->shot : this->icon, p));
                               if (of_it) ui::set_visible(this->icon, false);
                           }));
}
