// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_homebrew.hpp"

#include <algorithm>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "action/homebrew_flow.hpp"
#include "action/library_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/source_install.hpp"
#include "activity/homebrew_activity.hpp"
#include "activity/shore_parts.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/care_line.hpp"
#include "view/game_parts.hpp"
#include "view/grade_mark.hpp"
#include "view/web_picture.hpp"

using namespace aurore::literals;
using open_source::Row;
using open_source::Sheet;
using source_flow::Data;
using source_flow::Standing;
using source_words::Word;
namespace scene_ = horizon_scene;
namespace kit = cadran::kit;

namespace
{
constexpr float WORDS_TOP = 104, BUTTONS_TOP = 398, PANE_TOP = 104, FACTS_TOP = 536;
constexpr float PANE_W = 420, PANE_H = 372, WORDS_W = 680, ICON = 104, MARK = 38;
constexpr int   LONG_NAME = 16;   // letters from which a name is written smaller

int letters(const std::string& text)
{
    return (int)std::ranges::count_if(text, [](char c) { return ((unsigned char)c & 0xC0) != 0x80; });
}

// Words on `lines` lines at most, cut with an ellipsis past them.
aurore::Label* lines_of(const std::string& text, float size, const char* ink, int lines)
{
    aurore::Label* label = scene_::words(text, size, ink);
    label->setShrinkToFit(false);
    label->setSingleLine(false);
    label->setLineHeight(1.25f);
    label->setMaxHeight(aurore::dp(size * 1.25f * (float)lines + 2));
    return label;
}
}   // namespace

ShoreHomebrew::~ShoreHomebrew()
{
    source_flow::unlisten(this->listener);
    *this->alive = false;
}

aurore::View* ShoreHomebrew::createContentView()
{
    this->screen = new scene_::Screen();
    return this->screen;
}

void ShoreHomebrew::onContentAvailable()
{
    perf::Timed timed("Homebrew screen open");   // the diagnostic report's timings
    // For the smoke test
    klog::info("sources", "shore page shown: {}", this->row.id);
    scene_::Canvas& canvas = this->screen->canvas();

    auto* words = new aurore::Box(aurore::Axis::COLUMN);
    words->setAlignItems(aurore::AlignItems::FLEX_START);
    words->setJustifyContent(aurore::JustifyContent::FLEX_END);
    words->setHeight(aurore::dp(BUTTONS_TOP - 26 - WORDS_TOP));
    auto* head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::CENTER);
    auto* icon = new WebPicture(aurore::dp(ICON), aurore::dp(ICON), aurore::dp(22), aurore::dp(46), source_flow::picture(this->from, this->row.icon));
    icon->setMarginRight(aurore::dp(22));
    head->addView(icon);
    const bool     two = letters(this->row.name) > LONG_NAME;
    aurore::Label* name = scene_::words(this->row.name, two ? 44 : 58, "cadran/text", true);
    name->setMaxWidth(aurore::dp(WORDS_W - ICON - 22));
    if (two) {
        name->setShrinkToFit(false);
        name->setSingleLine(false);
        name->setLineHeight(1.05f);
    }
    head->addView(name);
    words->addView(head);
    this->about = lines_of(this->row.summary, 22, "cadran/text", 3);
    this->about->setMaxWidth(aurore::dp(WORDS_W));
    this->about->setMarginTop(aurore::dp(16));
    words->addView(this->about);
    canvas.put(words, WORDS_TOP);

    this->buttons = new horizon_parts::Actions();
    canvas.put(this->buttons, BUTTONS_TOP);
    this->buttons->setPositionRight(aurore::dp(scene_::SIDES + PANE_W + 24));
    this->facts = canvas.row(FACTS_TOP);
    this->facts->setGap(aurore::dp(48));
    this->facts->setAlignItems(aurore::AlignItems::FLEX_START);
    this->lay();

    aurore::View* content = this->getContentView();
    content->registerAction("hints/back"_i18n, aurore::BUTTON_B, [](aurore::View*) {
        aurore::Application::popActivity(aurore::TransitionAnimation::FADE);
        return true;
    }, false, false, aurore::SOUND_BACK);
    content->registerAction("pulka/sources/whole"_i18n, aurore::BUTTON_RB, [this](aurore::View*) {
        klog::info("sources", "R: the whole page of {}", this->row.id);
        HomebrewActivity::open_whole(this->from, this->row);
        return true;
    });
    this->listener = source_flow::listen(ui::guarded(this->alive, [this]() { this->again(); }));
    this->ask();
}

void ShoreHomebrew::ask()
{
    source_flow::sheet(this->from, this->row.id, ui::guarded(this->alive, [this](std::optional<Sheet> read, const std::string& reason) {
        this->sheet = std::move(read);
        this->why = this->sheet ? "" : library_flow::reason_text(reason);
        this->needs = {};
        this->lay();
        if (!this->sheet) return;
        if (!this->sheet->summary.empty()) ui::set_text(this->about, this->sheet->summary);
        if (!this->sheet->shots.empty()) {
            this->getContentView()->registerAction("pulka/game/screenshots"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
                if (!this->sheet || this->sheet->shots.empty()) return true;
                klog::info("sources", "X: {} picture(s)", this->sheet->shots.size());
                std::vector<std::string> whole;
                for (const open_source::Shot& shot : this->sheet->shots) whole.push_back(source_flow::picture(this->from, shot.file));
                aurore::Application::pushActivity(new game_parts::ShotActivity(std::move(whole), 1), aurore::TransitionAnimation::FADE);
                return true;
            });
            aurore::Application::getGlobalHintsUpdateEvent()->fire();
        }
        if (this->sheet->needed.empty()) return;
        source_flow::needs(this->from, *this->sheet, ui::guarded(this->alive, [this](const source_flow::Needs& found) {
            this->needs = found;
            this->lay();
        }));
    }));
}

void ShoreHomebrew::again()
{
    if (const Data now = source_flow::read_of(this->from->address); now && now != this->from) {
        const auto it = std::ranges::find(now->rows, this->row.id, &Row::id);
        if (it != now->rows.end()) {
            const bool other = it->rev != this->row.rev;
            this->row = *it;
            this->from = now;
            if (other) return this->ask();
        }
    }
    this->lay();
}

void ShoreHomebrew::lay()
{
    const bool focused = this->screen->isChildFocused();
    this->add_pane();
    this->add_buttons();
    this->show_facts();
    this->screen->canvas().setLastFocusedView(this->buttons);
    if (focused) aurore::Application::giveFocus(this->buttons);
}

// A mark in its tint, a few words in its ink, then what they mean.
void ShoreHomebrew::point(const Word& word, const std::string& text, int lines)
{
    auto* line = new aurore::Box(aurore::Axis::ROW);
    line->setAlignItems(text.empty() ? aurore::AlignItems::CENTER : aurore::AlignItems::FLEX_START);
    line->setMarginTop(aurore::dp(14));
    auto* mark = new aurore::Box(aurore::Axis::ROW);
    mark->setWidth(aurore::dp(MARK));
    mark->setHeight(aurore::dp(MARK));
    mark->setShrink(0);
    mark->setCornerRadius(aurore::dp(MARK / 2));
    mark->setThemeColor("backgroundColor", word.tint);
    mark->setAlignItems(aurore::AlignItems::CENTER);
    mark->setJustifyContent(aurore::JustifyContent::CENTER);
    mark->setMarginRight(aurore::dp(14));
    mark->addView(kit::icon(word.icon, 20, word.ink));
    line->addView(mark);
    auto* said = new aurore::Box(aurore::Axis::COLUMN);
    said->setGrow(1);
    said->setWidth(0);
    said->addView(scene_::words(word.text, 19, word.ink, true));
    if (!text.empty()) {
        aurore::Label* more = lines_of(text, 16, "cadran/text2", lines);
        more->setMarginTop(aurore::dp(3));
        said->addView(more);
    }
    line->addView(said);
    this->pane->addView(line);
}

void ShoreHomebrew::add_pane()
{
    scene_::Canvas& canvas = this->screen->canvas();
    if (this->pane) canvas.removeView(this->pane);
    this->care_row = nullptr;
    this->pane = new horizon_parts::Glass(aurore::Axis::COLUMN);
    this->pane->setAlignItems(aurore::AlignItems::STRETCH);
    this->pane->setPadding(aurore::dp(22), aurore::dp(26), aurore::dp(22), aurore::dp(26));
    this->pane->setMaxHeight(aurore::dp(PANE_H));
    canvas.put(this->pane, PANE_TOP);
    this->pane->setPositionLeft(aurore::View::AUTO);
    this->pane->setWidth(aurore::dp(PANE_W));
    this->pane->addView(scene_::words("pulka/sources/before"_i18n, 25, "cadran/text", true));
    if (!this->sheet) {
        this->pane->addView(lines_of(this->why.empty() ? "pulka/sources/reading_sheet"_i18n : aurore::getStr("pulka/sources/sheet_failed", this->why), 18,
                                     this->why.empty() ? "cadran/text2" : "cadran/amber", 4));
        return;
    }
    const open_source::File* file = this->sheet->file_of(source_flow::console());
    const std::string        system = file ? source_words::firmware(file->firmware_min, file->firmware_max) : "";
    const std::vector<source_words::Care> care = source_words::care(*this->sheet);
    if (care.empty()) {
        const source_words::Care none = source_words::no_care(*this->sheet);
        this->point({ none.text }, none.more, 3);
    } else {
        // One line, whatever there is to know: it opens on the whole
        this->care_row = care_line::row(this->row.name, care, system.empty() && this->sheet->needed.empty() ? 4 : 3);
        this->care_row->setMarginTop(aurore::dp(16));
        this->pane->addView(this->care_row);
    }
    if (!system.empty()) this->point({ "pulka/sources/firmware"_i18n, "alert", "cadran/amber", "cadran/amber_surf" }, system, 2);
    if (this->needs.get.empty() && this->needs.by_hand.empty()) return;
    std::string names;
    for (const source_flow::Needed& one : this->needs.get) names += (names.empty() ? "" : ", ") + one.row.name;
    if (!names.empty() && this->needs.by_hand.empty()) return this->point({ "pulka/sources/comes_with"_i18n, "download", "cadran/text", "cadran/surf2" }, names, 2);
    for (const open_source::Link& one : this->needs.by_hand) names += (names.empty() ? "" : ", ") + one.name;
    this->point({ "pulka/sources/needs"_i18n, "alert", "cadran/amber", "cadran/amber_surf" }, names, 2);
}

void ShoreHomebrew::add_buttons()
{
    this->buttons->reset();
    const Standing           standing = source_flow::standing(this->from, this->row);
    const homebrew::ByHand*  there = source_flow::by_hand(this->from, this->row.id);
    const open_source::File* file = this->sheet ? this->sheet->file_of(source_flow::console()) : nullptr;
    std::vector<aurore::View*> icons;
    aurore::Box*               first = nullptr;
    const auto add = [&](const std::string& id, const std::string& icon, const std::string& text, const std::function<void()>& run) {
        aurore::Box* button = first ? scene_::button(id, icon, text, run) : shore_parts::filled(id, icon, text, run);
        if (!first) first = button;
        else {
            button->setShrink(1);
            for (aurore::View* part : button->getChildren())
                if (auto* label = dynamic_cast<aurore::Label*>(part)) {
                    label->setShrink(1);
                    label->setShrinkToFit(true);
                    label->setShrinkToFitMin(11);
                }
        }
        this->buttons->add(button);
        icons.push_back(button->getChildren().front());
    };
    // Nobody keeps it up: what replaces it before itself
    if (this->row.ended() && standing != Standing::Installed) {
        std::vector<size_t> instead;
        if (this->sheet) instead = open_source::rows_of(this->from->rows, this->sheet->replacements, true);
        if (instead.empty() && !this->row.replaced_by.empty()) instead = open_source::rows_of(this->from->rows, { { this->row.replaced_by, "", "", "" } }, true);
        if (!instead.empty()) {
            const Row& best = this->from->rows[instead.front()];
            add("instead", "restore", aurore::getStr("pulka/sources/see_instead", best.name), [from = this->from, id = best.id]() { HomebrewActivity::open(from, id); });
        }
    }
    if (standing == Standing::ByHand && there && there->same)
        add("adopt", "check", source_install::verb(standing, there), ui::guarded(this->alive, [this]() { source_flow::adopt(this->from, this->row); }));
    else if (standing != Standing::Installed && file && file->installs())
        add("install", "download", source_install::verb(standing, there) + " · " + library_flow::size_text(file->size), ui::guarded(this->alive, [this]() {
            source_install::get(this->from, this->row, *this->sheet, this->needs, [](bool) {});
        }));
    // Not one Pulka can install: where its author gives it
    if (!first && standing == Standing::New && file && !file->page.empty())
        add("page", "globe", "pulka/sources/page_release"_i18n, [name = this->row.name, url = file->page]() { ui::qr_dialog(name + "\n" + "pulka/sources/page_release"_i18n, url); });
    if (!first)
        add("whole", "info", "pulka/sources/whole"_i18n, ui::guarded(this->alive, [this]() { HomebrewActivity::open_whole(this->from, this->row); }));
    aurore::Box* more = scene_::button("more", "", "…", ui::guarded(this->alive, [this]() { this->open_more(); }));
    for (aurore::View* part : more->getChildren()) part->setShrink(0);   // its dots, whatever the others say
    this->buttons->add(more);
    this->buttons->may_go(icons);
    this->buttons->setLastFocusedView(first);
    if (!this->care_row) return;
    // The pane is over the buttons, at their right
    for (aurore::View* button : this->buttons->getChildren()) button->setCustomNavigationRoute(aurore::FocusDirection::UP, this->care_row);
    more->setCustomNavigationRoute(aurore::FocusDirection::RIGHT, this->care_row);
    this->care_row->setCustomNavigationRoute(aurore::FocusDirection::DOWN, first);
    this->care_row->setCustomNavigationRoute(aurore::FocusDirection::LEFT, first);
}

void ShoreHomebrew::open_more()
{
    std::vector<ui::Choice>  choices;
    const Standing           standing = source_flow::standing(this->from, this->row);
    const open_source::File* file = this->sheet ? this->sheet->file_of(source_flow::console()) : nullptr;
    if (standing == Standing::Installed && file && file->installs())
        choices.emplace_back("pulka/homebrew/reinstall"_i18n, ui::guarded(this->alive, [this]() {
            source_install::get(this->from, this->row, *this->sheet, this->needs, [](bool) {});
        }), "restore");
    if (this->sheet)
        for (ui::Choice& page : source_install::pages(*this->sheet)) choices.push_back(std::move(page));
    const std::string key = homebrew::key_of(this->from->address, this->row.id);
    if (homebrew_flow::book().find(key))
        choices.emplace_back("pulka/homebrew/remove"_i18n, [key, name = this->row.name]() { source_install::remove(key, name, []() {}); }, "trash", "", "",
                             ui::Choice::Tone::DANGER);
    choices.emplace_back("pulka/sources/whole"_i18n, ui::guarded(this->alive, [this]() { HomebrewActivity::open_whole(this->from, this->row); }), "info");
    safe_sheet::open(this->row.name, choices, this->from->source.name + " · " + open_source::host_of(this->from->address));
}

// Its grade: the word, then the crests and how many of five.
aurore::Box* ShoreHomebrew::grade_fact()
{
    auto* fact = new aurore::Box(aurore::Axis::COLUMN);
    fact->setAlignItems(aurore::AlignItems::FLEX_START);
    fact->setShrink(0);
    const int grade = this->row.grade;
    fact->addView(scene_::words(source_words::grade(grade), 25, "cadran/text", true));
    auto* under = new aurore::Box(aurore::Axis::ROW);
    under->setAlignItems(aurore::AlignItems::CENTER);
    under->setMarginTop(aurore::dp(5));
    under->addView(new GradeMark(grade, 17));
    if (grade) {
        aurore::Label* of = scene_::words(aurore::getStr("pulka/sources/grade_of", grade), 17, "cadran/text2");
        of->setMarginLeft(aurore::dp(10));
        under->addView(of);
    }
    fact->addView(under);
    return fact;
}

// Under the shore: its grade, how its file stands, whose it is, when.
void ShoreHomebrew::show_facts()
{
    this->facts->clearViews();
    const auto add = [this](const Word& what, const std::string& of) {
        if (what.text.empty()) return;
        auto* fact = new aurore::Box(aurore::Axis::COLUMN);
        fact->setShrink(1);
        for (aurore::Label* label : { scene_::words(what.text, 25, what.ink, true), scene_::words(of, 17, "cadran/text2") }) {
            label->setMaxHeight(aurore::View::AUTO);
            label->setMaxWidth(aurore::dp(270));
            if (fact->getChildren().size()) label->setMarginTop(aurore::dp(5));
            fact->addView(label);
        }
        this->facts->addView(fact);
    };
    const Standing           standing = source_flow::standing(this->from, this->row);
    const open_source::File* file = this->sheet ? this->sheet->file_of(source_flow::console()) : nullptr;
    this->facts->addView(this->grade_fact());
    if (standing != Standing::New) add(source_words::standing(standing), "pulka/sources/on_console"_i18n);
    else add(source_words::status(file ? file->status : this->row.status), "pulka/sources/read_not_tried"_i18n);
    if (this->row.ended()) add(source_words::upkeep(this->row.upkeep), "pulka/sources/upkeep_of"_i18n);
    add({ this->row.author, "", "cadran/text" }, source_words::category(this->row.category));
    const std::string version = file && !file->version.empty() ? file->version : this->row.version;
    add({ version, "", "cadran/text" }, source_words::day(this->row.date));
    // Not Bivouac's: said on every page of it
    if (this->from->address != open_source::BIVOUAC) add({ this->from->source.name, "", "cadran/text" }, "pulka/sources/not_bivouac"_i18n);
}
