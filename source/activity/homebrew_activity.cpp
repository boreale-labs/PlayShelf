// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/homebrew_activity.hpp"

#include <algorithm>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/horizon.hpp>

#include "action/homebrew_flow.hpp"
#include "action/library_flow.hpp"
#include "action/library_icons.hpp"
#include "action/source_install.hpp"
#include "activity/shore_homebrew.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/care_line.hpp"
#include "view/game_parts.hpp"
#include "view/grade_mark.hpp"
#include "view/game_tile.hpp"
#include "view/sight.hpp"
#include "view/source_words.hpp"
#include "view/web_picture.hpp"

using namespace aurore::literals;
using open_source::Row;
using open_source::Sheet;
using source_flow::Data;
using source_flow::Standing;
using source_words::Word;
namespace kit = cadran::kit;

namespace
{
constexpr float  ICON = 112;
constexpr int    SHOTS_PER_ROW = 3;
constexpr size_t OTHERS = 12;

std::string joined(const std::vector<std::string>& parts)
{
    std::string out;
    for (const std::string& part : parts)
        if (!part.empty()) out += (out.empty() ? "" : " · ") + part;
    return out;
}
}   // namespace

void HomebrewActivity::open(const Data& from, const std::string& id)
{
    const auto row = std::ranges::find(from->rows, id, &Row::id);
    if (row == from->rows.end()) return;
    klog::info("sources", "page of {}", id);
    if (cadran::horizon::wanted()) aurore::Application::pushActivity(new ShoreHomebrew(from, *row));
    else open_whole(from, *row);
}

void HomebrewActivity::open_whole(const Data& from, const Row& row)
{
    aurore::Application::pushActivity(new HomebrewActivity(from, row));
}

HomebrewActivity::~HomebrewActivity()
{
    source_flow::unlisten(this->listener);
    if (this->views) *this->views = false;
    *this->alive = false;
}

void HomebrewActivity::onContentAvailable()
{
    klog::debug("sources", "whole page of {}", this->row.id);
    if (auto* applet = dynamic_cast<aurore::AppletFrame*>(this->getContentView())) applet->setTitle(this->row.name);
    this->fill();
    this->ask();
    this->listener = source_flow::listen(ui::guarded(this->alive, [this]() {
        // Read again meanwhile: the line of this one may say another version
        if (const Data now = source_flow::read_of(this->from->address); now && now != this->from) {
            const auto it = std::ranges::find(now->rows, this->row.id, &Row::id);
            if (it != now->rows.end()) {
                this->from = now;
                const bool other = it->rev != this->row.rev;
                this->row = *it;
                if (other) return this->ask();
            }
        }
        this->fill();
    }));
}

void HomebrewActivity::ask()
{
    source_flow::sheet(this->from, this->row.id, ui::guarded(this->alive, [this](std::optional<Sheet> read, const std::string& reason) {
        this->sheet = std::move(read);
        this->why = this->sheet ? "" : library_flow::reason_text(reason);
        this->needs = {};
        this->fill();
        if (!this->sheet || this->sheet->needed.empty()) return;
        source_flow::needs(this->from, *this->sheet, ui::guarded(this->alive, [this](const source_flow::Needs& found) {
            this->needs = found;
            this->fill();
        }));
    }));
}

void HomebrewActivity::fill()
{
    perf::Timed timed("Homebrew page");   // the diagnostic report's timings
    const bool  focused = this->column->isChildFocused() || !this->first;
    this->first = nullptr;
    if (this->views) *this->views = false;   // the pictures on their way to the old ones
    this->views = ui::make_alive();
    const Sight sight(this->column);
    // New views first, the old ones gone once the focus left them
    const std::vector<aurore::View*> old = this->column->getChildren();
    ui::batch_layout(this->column, [this]() {
        this->add_head();
        if (this->sheet) {
            this->add_ended();
            this->add_care();
            this->add_actions();
            this->add_needs();
            this->add_shots();
            this->add_words();
            this->add_links();
            this->add_file();
        } else {
            this->add_actions();
            this->text(this->why.empty() ? "pulka/sources/reading_sheet"_i18n : aurore::getStr("pulka/sources/sheet_failed", this->why), this->why.empty() ? "cadran/text3" : "cadran/amber");
        }
    });
    if (focused && this->first) aurore::Application::giveFocus(this->first);
    for (aurore::View* view : old) this->column->removeView(view);
    if (!old.empty()) sight.restore(this->views, focused ? this->first : nullptr);
}

void HomebrewActivity::header(const std::string& title)
{
    auto* head = new aurore::Header();
    head->setTitle(title);
    head->setMarginTop(24);
    head->setMarginBottom(8);
    this->column->addView(head);
    cadran::List::section(head);
}

void HomebrewActivity::text(const std::string& words, const char* ink)
{
    if (words.empty()) return;
    aurore::Label* label = kit::label(words, 18, ink);
    if (!this->column->getChildren().empty()) label->setMarginTop(8);
    label->setMarginBottom(8);
    this->column->addView(label);
}

aurore::Box* HomebrewActivity::list()
{
    auto* holder = new aurore::Box(aurore::Axis::COLUMN);
    holder->setAlignItems(aurore::AlignItems::STRETCH);
    this->column->addView(holder);
    return cadran::List::rows_in(holder);
}

void HomebrewActivity::add_head()
{
    auto* head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::CENTER);
    head->setMarginBottom(18);
    auto* icon = new WebPicture(ICON, ICON, 16, 48, source_flow::picture(this->from, this->row.icon));
    icon->setMarginRight(24);
    head->addView(icon);

    auto* words = new aurore::Box(aurore::Axis::COLUMN);
    words->setGrow(1);
    words->setShrink(1);
    words->addView(kit::display(this->row.name, 32));
    aurore::Label* about = kit::label(this->sheet && !this->sheet->summary.empty() ? this->sheet->summary : this->row.summary, 19, "cadran/text2");
    about->setMarginTop(4);
    words->addView(about);
    const open_source::File* file = this->sheet ? this->sheet->file_of(source_flow::console()) : nullptr;
    aurore::Label* facts = kit::label(joined({ this->row.author, file && !file->version.empty() ? file->version : this->row.version, source_words::day(this->row.date),
                                               this->row.size ? library_flow::size_text(this->row.size) : "" }),
                                      16, "cadran/text3");
    facts->setMarginTop(6);
    words->addView(facts);
    auto*      chips = new aurore::Box(aurore::Axis::ROW);
    const auto chip = [&](const Word& word) {
        if (!word.text.empty()) chips->addView(game_parts::chip(word.text, word.icon, word.ink, word.tint));
    };
    chips->setMarginTop(10);
    chip(source_words::standing(source_flow::standing(this->from, this->row)));
    if (!this->row.category.empty()) chip({ source_words::category(this->row.category), "tag" });
    chip(source_words::upkeep(this->sheet ? this->sheet->upkeep : this->row.upkeep));
    if (this->from->address != open_source::BIVOUAC) chip({ this->from->source.name, "globe" });
    kit::wrap(chips);
    aurore::Box* grade = GradeMark::with_words(this->row.grade, 18);
    grade->setMarginTop(10);
    words->addView(grade);
    words->addView(chips);
    head->addView(words);
    this->column->addView(head);
}

// Nobody keeps it up any more: said before all, with what to take in its place.
void HomebrewActivity::add_ended()
{
    const open_source::Upkeep upkeep = this->sheet->upkeep;
    if (upkeep != open_source::Upkeep::Unmaintained && upkeep != open_source::Upkeep::Archived) return;
    std::vector<size_t> instead = open_source::rows_of(this->from->rows, this->sheet->replacements, true);
    if (instead.empty() && !this->row.replaced_by.empty()) instead = open_source::rows_of(this->from->rows, { { this->row.replaced_by, "", "", "" } }, true);
    const Word word = source_words::upkeep(upkeep);
    this->column->addView(game_parts::status_card(word.text, instead.empty() ? "pulka/sources/ended"_i18n : "pulka/sources/ended_instead"_i18n, word.icon, word.ink, word.tint));
    this->covers("", instead);
}

// What to know, a line each that opens on the rest; that somebody looked and found nothing, or that nobody has.
void HomebrewActivity::add_care()
{
    const std::vector<source_words::Care> care = source_words::care(*this->sheet);
    this->header("pulka/sources/before"_i18n);
    if (care.empty()) {
        const source_words::Care none = source_words::no_care(*this->sheet);
        this->text(none.text + " · " + none.more);
    } else {
        aurore::Box* card = this->list();
        for (const source_words::Care& one : care) {
            auto* cell = new aurore::DetailCell();
            cell->setText(one.text);
            card->addView(cell);
            cadran::List::row(cell, "info");
            cell->setOpens(true);
            cell->registerClickAction([name = this->row.name, one](aurore::View*) {
                care_line::open(name, { one });
                return true;
            });
        }
    }
    const open_source::File* file = this->sheet->file_of(source_flow::console());
    if (!file) return;
    if (const std::string system = source_words::firmware(file->firmware_min, file->firmware_max); !system.empty())
        this->column->addView(game_parts::status_card("pulka/sources/firmware"_i18n, system, "alert", "cadran/amber", "cadran/amber_surf"));
}

void HomebrewActivity::add_actions()
{
    aurore::Box* card = nullptr;
    const auto   line = [&](const std::string& label, const std::string& detail, const char* icon, const std::function<void()>& run, bool danger = false) {
        if (!card) card = this->list();
        auto* cell = new aurore::DetailCell();
        cell->setText(label);
        cell->setDetailText(detail);
        card->addView(cell);
        cadran::List::row(cell, icon);
        cell->detail->setVisibility(detail.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
        if (danger) {
            cell->title->setThemeColor("textColor", "cadran/coral");
            cadran::List::recolor_icon(cell, nullptr, "cadran/coral", "cadran/coral_soft");
        }
        cell->registerClickAction([label, run](aurore::View*) {
            klog::info("sources", "A: \"{}\"", label);
            aurore::sync(run);   // the page may be laid out again by it
            return true;
        });
        if (!this->first) this->first = cell;
    };
    const std::string        key = homebrew::key_of(this->from->address, this->row.id);
    const Standing           standing = source_flow::standing(this->from, this->row);
    const homebrew::ByHand*  there = source_flow::by_hand(this->from, this->row.id);
    const open_source::File* file = this->sheet ? this->sheet->file_of(source_flow::console()) : nullptr;
    if (standing == Standing::ByHand && there && there->same)
        line(source_install::verb(standing, there), there->path, "check", ui::guarded(this->alive, [this]() { source_flow::adopt(this->from, this->row); }));
    else if (file && file->installs())
        line(source_install::verb(standing, there), library_flow::size_text(file->size), "download", ui::guarded(this->alive, [this]() {
            source_install::get(this->from, this->row, *this->sheet, this->needs, [](bool) {});
        }));
    if (this->sheet) {
        // Without a file Pulka may take, its author's page first
        for (const ui::Choice& page : source_install::pages(*this->sheet)) line(page.label, "", page.icon, page.run);
        if (!file || !file->installs()) this->text("pulka/sources/by_its_page"_i18n, "cadran/text3");
    }
    if (homebrew_flow::book().find(key))
        line("pulka/homebrew/remove"_i18n, "", "trash", [key, name = this->row.name]() { source_install::remove(key, name, []() {}); }, true);
}

void HomebrewActivity::add_needs()
{
    if (this->sheet->needed.empty()) return;
    this->header("pulka/sources/needs"_i18n);
    aurore::Box* card = this->list();
    for (const open_source::Need& need : this->sheet->needed) {
        std::string names, state = "pulka/sources/need_missing"_i18n;
        std::string open;
        bool        there = false;
        for (const open_source::Link& link : need.any) {
            const auto it = std::ranges::find(this->from->rows, link.id, &Row::id);
            const bool known = !link.id.empty() && it != this->from->rows.end();
            names += (names.empty() ? "" : " / ") + (known ? it->name : link.name.empty() ? link.id : link.name);
            if (!known) continue;
            if (open.empty()) open = link.id;
            there |= source_flow::standing(this->from, *it) != Standing::New;
        }
        const bool comes = std::ranges::any_of(this->needs.get, [&](const source_flow::Needed& one) {
            return std::ranges::any_of(need.any, [&](const open_source::Link& link) { return link.id == one.row.id; });
        });
        auto* cell = new aurore::DetailCell();
        cell->setText(names);
        cell->setDetailText(there ? "pulka/homebrew/installed"_i18n : comes ? "pulka/sources/need_comes"_i18n : state);
        card->addView(cell);
        cadran::List::row(cell, there ? "check" : comes ? "download" : "alert");
        cell->detail->setThemeColor("textColor", there ? "cadran/teal" : comes ? "cadran/text2" : "cadran/amber");
        if (!open.empty())
            cell->registerClickAction([from = this->from, open](aurore::View*) {
                HomebrewActivity::open(from, open);
                return true;
            });
    }
}

void HomebrewActivity::add_shots()
{
    if (this->sheet->shots.empty()) return;
    this->header("pulka/game/screenshots"_i18n);
    std::vector<std::string> whole;
    for (const open_source::Shot& shot : this->sheet->shots) whole.push_back(source_flow::picture(this->from, shot.file));
    aurore::Box* line = nullptr;
    for (size_t i = 0; i < whole.size(); i++) {
        if (i % SHOTS_PER_ROW == 0) {
            line = new aurore::Box(aurore::Axis::ROW);
            line->setMarginBottom(16);
            this->column->addView(line);
        }
        auto* tile = new WebPicture(game_parts::SHOT_W, game_parts::SHOT_H, 10, 0, source_flow::picture(this->from, this->sheet->shots[i].small));
        tile->setMarginRight(16);
        tile->setHighlightCornerRadius(12);
        tile->setFocusable(true);
        tile->registerClickAction([whole, i](aurore::View*) {
            klog::info("sources", "A: picture {}/{}", i + 1, whole.size());
            aurore::Application::pushActivity(new game_parts::ShotActivity(whole, (int)i + 1), aurore::TransitionAnimation::FADE);
            return true;
        });
        tile->addGestureRecognizer(new aurore::TapGestureRecognizer(tile));
        line->addView(tile);
    }
}

// What it does, what to know of it, its keys.
void HomebrewActivity::add_words()
{
    if (!this->sheet->features.empty()) {
        this->header("pulka/sources/does"_i18n);
        for (const std::string& one : this->sheet->features) this->text("•  " + one);
    }
    if (!this->sheet->needs.empty() || !this->sheet->know.empty()) {
        this->header("pulka/sources/know"_i18n);
        this->text(this->sheet->needs);
        this->text(this->sheet->know);
    }
    if (!this->sheet->controls.empty()) {
        this->header("pulka/sources/controls"_i18n);
        aurore::Box* card = this->list();
        for (const auto& [press, does] : this->sheet->controls) game_parts::fact(card, press, does);
    }
}

void HomebrewActivity::covers(const std::string& title, const std::vector<size_t>& rows)
{
    if (rows.empty()) return;
    if (!title.empty()) this->header(title);
    auto* frame = new aurore::HScrollingFrame();
    frame->setHeight(GameTile::HEIGHT);
    auto* line = new aurore::Box(aurore::Axis::ROW);
    frame->addView(line);
    this->column->addView(frame);
    for (size_t n = 0; n < rows.size() && n < OTHERS; n++) {
        const Row& other = this->from->rows[rows[n]];
        auto*      tile = new GameTile();
        if (!this->first) this->first = tile;   // what replaces it, above the rest: the page opens at its top
        tile->set_name(other.name);
        const Word standing = source_words::standing(source_flow::standing(this->from, other));
        tile->set_detail(standing.text.empty() ? source_words::grade_short(other.grade) : standing.text);
        tile->set_detail_color(standing.text.empty() ? "cadran/text2" : standing.ink);
        if (other.deep) tile->set_badge(source_words::deep().icon, "cadran/text3");
        tile->registerClickAction([from = this->from, id = other.id](aurore::View*) {
            HomebrewActivity::open(from, id);
            return true;
        });
        if (!other.icon.empty())
            library_icons::picture(source_flow::picture(this->from, other.icon), GameTile::COVER_PX, GameTile::COVER_PX,
                                   [weak = ui::Weak(this->views), tile](const library_icons::Picture& p) {
                                       const ui::Alive held = weak.lock();
                                       if (held && *held && p) tile->set_icon(p->rgba.data(), p->width, p->height);
                                   });
        line->addView(tile);
    }
}

void HomebrewActivity::add_links()
{
    std::vector<size_t> like = open_source::rows_of(this->from->rows, this->sheet->similar, true);
    if (like.empty()) like = open_source::alike(this->from->rows, this->row.id, OTHERS);
    this->covers("pulka/sources/similar"_i18n, like);
    this->covers("pulka/sources/works_with"_i18n, open_source::rows_of(this->from->rows, this->sheet->works_with, false));
    if (const std::vector<size_t> apart = open_source::rows_of(this->from->rows, this->sheet->conflicts, false); !apart.empty()) {
        std::string names;
        for (const size_t i : apart) names += (names.empty() ? "" : ", ") + this->from->rows[i].name;
        this->header("pulka/sources/conflicts"_i18n);
        this->text(aurore::getStr("pulka/sources/conflicts_text", names), "cadran/amber");
    }
    this->covers("pulka/sources/versions"_i18n, open_source::rows_of(this->from->rows, this->sheet->versions, false));
    this->covers(aurore::getStr("pulka/sources/more_author", this->row.author), open_source::of_author(this->from->rows, this->row.id));
}

void HomebrewActivity::add_file()
{
    const open_source::File* file = this->sheet->file_of(source_flow::console());
    this->header("pulka/sources/file"_i18n);
    aurore::Box* card = this->list();
    if (file) {
        game_parts::fact(card, "pulka/sources/file_name"_i18n, file->name);
        game_parts::fact(card, "pulka/sources/file_says"_i18n, source_words::status(file->status).text);
        game_parts::fact(card, "SHA-256", file->sha256.empty() ? "" : file->sha256.substr(0, 16) + "…");
        game_parts::fact(card, "pulka/sources/firmware"_i18n,
                         file->firmware_min.empty() && file->firmware_max.empty() ? "" : file->firmware_min + " – " + (file->firmware_max.empty() ? "…" : file->firmware_max));
    }
    game_parts::fact(card, "pulka/sources/code"_i18n, this->sheet->closed ? "pulka/sources/code_closed"_i18n : this->sheet->repository_name);
    game_parts::fact(card, "pulka/sources/source"_i18n, this->from->source.name + " · " + open_source::host_of(this->from->address));
    aurore::Label* note = kit::label("pulka/sources/read_not_tried"_i18n, 15, "cadran/text3");
    note->setMarginTop(12);
    this->column->addView(note);
}
