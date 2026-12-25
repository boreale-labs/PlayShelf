// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/camp_activity.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/live_prefs.hpp>

#include "action/library_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/source_install.hpp"
#include "activity/homebrew_activity.hpp"
#include "activity/shore_parts.hpp"
#include "core/net_link.h"
#include "core/sim_env.h"
#include "lantern_kit/system.hpp"
#include "library/titles.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/game_parts.hpp"
#include "view/server_card.hpp"
#include "view/sight.hpp"
#include "view/source_words.hpp"
#include "view/waiting.hpp"
#include "view/web_picture.hpp"

using namespace aurore::literals;
using open_source::Risk;
using open_source::Row;
using source_flow::Data;
using source_flow::Standing;
namespace kit = cadran::kit;

namespace
{
constexpr float  LONG_CODE = 440, SHORT_CODE = 330;   // the QR codes' sides: many small squares, few large ones
constexpr float  LARGEST_WORDS = 1.15f;               // the steps still fit beside the code: nothing there scrolls
constexpr float  ICON = 72, BUTTON = 46;
constexpr long   TICK_MS = 1000;
constexpr size_t CODE = 24;                           // letters drawn at random

Data bivouac()
{
    return source_flow::read_of(open_source::BIVOUAC);
}

std::string site_language(const Data& from)
{
    return open_source::language_for(from->source, live_prefs::locale());
}

std::string counted(const char* one, const char* many, size_t count)
{
    return count == 1 ? aurore::getStr(one) : aurore::getStr(many, count);
}

aurore::Label* words(aurore::Box* box, const std::string& text, float size, const char* ink, float top)
{
    aurore::Label* label = kit::label(text, size, ink);
    label->setMarginTop(aurore::dp(top));
    box->addView(label);
    return label;
}

std::string new_code()
{
    std::array<std::uint8_t, CODE> random{};
    lantern_kit::SystemRandom      source;
    return source.fill(random) ? camp::code_of(random) : std::string();
}

// The desktop build's port and code, always the same, for a script to send a camp to: "49300/a-code".
void as_simulated(CampServer::Plan* plan)
{
    const char* const set = sim_env("PULKA_SIM_CAMP");
    const std::string said = set ? set : "";
    if (const size_t at = said.find('/'); at != std::string::npos) {
        plan->port = (uint16_t)std::atoi(said.c_str());
        plan->code = said.substr(at + 1);
    }
}
}   // namespace

std::optional<ui::Choice> CampActivity::choice()
{
    const homebrew::Source* source = source_flow::sources().find(open_source::BIVOUAC);
    if (!source || !source->on) return std::nullopt;
    return ui::Choice("pulka/camp/title"_i18n, []() {
        std::vector<ui::Choice> ways;
        ways.emplace_back("pulka/camp/send"_i18n, []() { open(Way::ToPhone); }, "phone", "pulka/camp/send_detail"_i18n);
        ways.emplace_back("pulka/camp/receive"_i18n, []() { open(Way::FromPhone); }, "download", "pulka/camp/receive_detail"_i18n);
        safe_sheet::open("pulka/camp/title"_i18n, std::move(ways), "pulka/camp/about"_i18n);
    }, "phone");
}

void CampActivity::open(Way way)
{
    klog::info("camp", "asked: {} a phone", way == Way::ToPhone ? "to" : "from");
    const auto wait = Waiting::soon("pulka/sources/looking"_i18n);
    const auto go = [wait, way]() {
        wait->close([way]() {
            if (!bivouac()) return ui::error("pulka/camp/unread"_i18n, library_flow::reason_text(source_flow::failure(open_source::BIVOUAC)));
            aurore::Application::pushActivity(new CampActivity(way));
        });
    };
    if (bivouac()) go();
    else source_flow::load(false, go);
}

CampActivity::~CampActivity()
{
    klog::debug("camp", "screen closed");
    source_flow::unlisten(this->listener);
    *this->alive = false;
    this->server.stop();
}

void CampActivity::onContentAvailable()
{
    root->setPadding(24, 72, 32, 72);
    if (this->way == Way::ToPhone) return this->show_link();
    this->listener = source_flow::listen(ui::guarded(this->alive, [this]() {
        if (!this->ids.empty() && ui::has_focus(this)) this->show_list();   // something was installed
    }));
    this->wait();
}

void CampActivity::onResume()
{
    if (!this->ids.empty()) this->show_list();
    ui::keep_focus(this);
}

const Row* CampActivity::row_of(const std::string& id) const
{
    const Data from = bivouac();
    if (!from) return nullptr;
    const auto it = std::ranges::find(from->rows, id, &Row::id);
    return it == from->rows.end() ? nullptr : &*it;
}

// ---- What the screen holds

aurore::Box* CampActivity::fresh()
{
    this->left = nullptr;
    this->go = nullptr;
    this->cards.clear();
    this->next = new aurore::Box(aurore::Axis::COLUMN);
    this->next->setAlignItems(aurore::AlignItems::STRETCH);
    return this->next;
}

// The new one first, the old one gone once the focus left it.
void CampActivity::put(aurore::Box* box, aurore::View* focus)
{
    root->addView(box);
    aurore::Application::giveFocus(focus ? focus : (aurore::View*)this->getContentView());
    if (this->content) root->removeView(this->content);
    this->content = box;
}

aurore::Box* CampActivity::beside_code(aurore::Box* box, const std::string& url, float side)
{
    aurore::Box* card = kit::top_card(false);
    card->setAxis(aurore::Axis::ROW);
    card->setAlignItems(aurore::AlignItems::CENTER);
    aurore::Box* code = kit::qr(url, side, "", "");
    code->setShrink(0);
    card->addView(code);
    auto* column = new aurore::Box(aurore::Axis::COLUMN);
    column->setAlignItems(aurore::AlignItems::STRETCH);
    column->setWidth(0);
    column->setGrow(1);
    column->setMarginLeft(aurore::dp(32));
    card->addView(column);
    box->addView(card);
    return column;
}

void CampActivity::stopped(const char* icon, const std::string& title, const std::string& text, const std::string& detail, const std::string& again)
{
    aurore::Box* box = this->fresh();
    box->addView(server_card::outcome({ icon, "cadran/amber", "cadran/amber_surf", title, text, detail }));
    aurore::Box* retry = server_card::action({ "refresh", again, "", [this]() { this->wait(); } }, this->alive);
    retry->setId("camp_again");
    retry->setMarginTop(aurore::dp(16));
    box->addView(retry);
    this->put(box, retry);
}

// ---- To the phone

void CampActivity::show_link()
{
    const Data              from = bivouac();
    std::vector<const Row*> here;
    if (from)
        for (const Row& row : from->rows)
            if (source_flow::standing(from, row) != Standing::New) here.push_back(&row);
    library::sort_folded(here, [](const Row* row) { return row->name; });
    aurore::Box* box = this->fresh();
    if (here.empty()) {
        klog::info("camp", "nothing installed that Bivouac lists");
        box->addView(server_card::outcome({ "gamepad", "cadran/text2", "cadran/surf2", "pulka/camp/none_here"_i18n, "pulka/camp/none_here_text"_i18n, "" }));
        return this->put(box, nullptr);
    }
    std::vector<std::string> names;
    for (const Row* row : here) names.push_back(row->id);
    const camp::Link link = camp::link_of(from->source.home, site_language(from), source_flow::console(), names);
    klog::info("camp", "{} homebrew installed, {} in the code", names.size(), link.carried);
    klog::verbose("camp", "the link has {} characters", link.url.size());

    aurore::Box*                column = this->beside_code(box, link.url, LONG_CODE);
    std::vector<aurore::Label*> said{
        words(column, "pulka/camp/send_step"_i18n, kit::TEXT_LEAD, "cadran/text", 0),
        words(column, counted("pulka/camp/send_count_one", "pulka/camp/send_count", names.size()), kit::TEXT_BODY, "cadran/text2", 18),
    };
    if (link.carried < names.size())
        said.push_back(words(column, aurore::getStr("pulka/camp/send_cut", link.carried, names.size()), kit::TEXT_BODY, "cadran/amber", 18));
    said.push_back(words(column, "pulka/camp/send_private"_i18n, kit::TEXT_NOTE, "cadran/text3", 18));
    for (aurore::Label* label : said) label->setFontScaleMax(LARGEST_WORDS);
    this->put(box, nullptr);
}

// ---- From the phone

void CampActivity::wait()
{
    const Data from = bivouac();
    char       address[16];
    if (!from) return;
    if (!core_net_link_address(address) || !camp::private_address(address)) {
        klog::warn("camp", "no address of a local network, nothing to show");
        return this->stopped("phone", "pulka/camp/no_network"_i18n, "pulka/camp/no_network_text"_i18n, "", "pulka/downloads/retry"_i18n);
    }
    CampServer::Plan plan;
    plan.code = new_code();
    plan.console = source_flow::console();
    plan.language = live_prefs::locale();
    plan.title = "pulka/camp/page_title"_i18n;
    plan.text = "pulka/camp/page_text"_i18n;
    plan.none = "pulka/camp/page_none"_i18n;
    as_simulated(&plan);
    this->until = std::chrono::steady_clock::now() + plan.lasts;
    std::string       why = "no random code";
    const std::string code = plan.code;
    const bool        listens = !code.empty() && this->server.start(std::move(plan), [weak = ui::Weak(this->alive), this](const std::optional<camp::Asked>& asked) {
        aurore::sync(ui::guarded(weak, [this, asked]() { this->came(asked); }));
    }, &why);
    const std::string url = listens ? camp::waiting_at(from->source.home, site_language(from), address, this->server.port(), code) : "";
    if (url.empty()) {
        this->server.stop();
        return this->stopped("alert", "pulka/camp/cannot_wait"_i18n, "", listens ? "" : why, "pulka/downloads/retry"_i18n);
    }
    this->awake.emplace("a camp from a phone");

    aurore::Box* box = this->fresh();
    aurore::Box* column = this->beside_code(box, url, SHORT_CODE);
    const auto   say = [column](const std::string& text, float size, const char* ink, float top) {
        aurore::Label* label = words(column, text, size, ink, top);
        label->setFontScaleMax(LARGEST_WORDS);
        return label;
    };
    say("pulka/camp/wait_open"_i18n, kit::TEXT_LEAD, "cadran/text", 0);
    say("pulka/camp/wait_send"_i18n, kit::TEXT_LEAD, "cadran/text", 14);
    say("pulka/camp/wait_network"_i18n, kit::TEXT_BODY, "cadran/text2", 18);
    say("pulka/camp/wait_safe"_i18n, kit::TEXT_BODY, "cadran/text2", 10);
    this->left = say("", kit::TEXT_NOTE, "cadran/text3", 18);
    this->put(box, nullptr);
    this->tick();
}

void CampActivity::tick()
{
    if (!this->left) return;
    const auto        still = std::chrono::duration_cast<std::chrono::minutes>(this->until - std::chrono::steady_clock::now()).count();
    const std::string text = still > 0 ? aurore::getStr("pulka/camp/wait_left", still + 1) : "pulka/camp/wait_last"_i18n;
    if (text != this->left->getFullText()) this->left->setText(text);
    aurore::delay(TICK_MS, ui::guarded(this->alive, [this]() { this->tick(); }));
}

void CampActivity::came(const std::optional<camp::Asked>& asked)
{
    this->awake.reset();
    if (!asked) return this->stopped("timer", "pulka/camp/expired"_i18n, "pulka/camp/expired_text"_i18n, "", "pulka/camp/new_code"_i18n);
    std::vector<const Row*> known;
    for (const std::string& id : asked->ids)
        if (const Row* row = this->row_of(id)) known.push_back(row);
        else klog::debug("camp", "{} is not in Bivouac's list for this console", id);
    this->unknown = asked->ids.size() - known.size() + asked->refused;
    klog::info("camp", "received: {} homebrew known here, {} not", known.size(), this->unknown);
    if (known.empty())
        return this->stopped("gamepad", "pulka/camp/nothing"_i18n, "pulka/camp/page_none"_i18n, "", "pulka/camp/new_code"_i18n);
    library::sort_folded(known, [](const Row* row) { return row->name; });
    this->ids.clear();
    this->chosen.clear();
    for (const Row* row : known) this->ids.push_back(row->id);
    this->to_read = this->ids;
    this->getContentView()->registerAction("pulka/camp/install_chosen"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        this->install();
        return true;
    });
    this->getContentView()->registerAction("pulka/camp/choose_all"_i18n, aurore::BUTTON_Y, [this](aurore::View*) {
        this->choose_all();
        return true;
    });
    this->show_list();
    this->read_next();
}

// ---- What came

void CampActivity::show_list()
{
    perf::Timed             timed("Camp received");   // the diagnostic report's timings
    const Data              from = bivouac();
    std::vector<const Row*> choices, there, by_page;
    if (!from) return;
    for (const std::string& id : this->ids) {
        const Row* row = this->row_of(id);
        if (!row) continue;
        const Standing standing = source_flow::standing(from, *row);
        if (standing == Standing::Installed || standing == Standing::ByHand) there.push_back(row);
        else (row->installs ? choices : by_page).push_back(row);
    }
    std::erase_if(this->chosen, [&](const std::string& id) { return !std::ranges::contains(choices, id, &Row::id); });
    klog::debug("camp", "list made: {} to choose, {} there, {} by their page, {} chosen", choices.size(), there.size(), by_page.size(), this->chosen.size());

    const aurore::View* focus = aurore::Application::getCurrentFocus();
    const std::string   was = focus && this->content ? focus->getId() : "";
    aurore::Box*        box = this->fresh();
    auto*               head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::CENTER);
    auto* says = new aurore::Box(aurore::Axis::COLUMN);
    says->setGrow(1);
    says->setWidth(0);
    says->setMarginRight(aurore::dp(24));
    says->addView(kit::display(counted("pulka/camp/received_one", "pulka/camp/received", this->ids.size()), 28));
    words(says, choices.empty() ? "pulka/camp/nothing_left"_i18n : "pulka/camp/received_text"_i18n, 17, "cadran/text2", 6);
    if (this->unknown) words(says, counted("pulka/camp/unknown_one", "pulka/camp/unknown", this->unknown), 17, "cadran/text3", 6);
    head->addView(says);
    if (!choices.empty()) {
        this->go = shore_parts::filled("camp_go", "download", "pulka/camp/install_chosen"_i18n, ui::guarded(this->alive, [this]() { this->install(); }), BUTTON);
        this->go->setHideHighlightBackground(true);
        this->go->setShrink(0);
        head->addView(this->go);
    }
    box->addView(head);
    head->setMarginBottom(aurore::dp(8));
    this->add_group("", "", choices, true);
    this->add_group("pulka/camp/there"_i18n, "", there, false);
    this->add_group("pulka/camp/by_page"_i18n, "pulka/camp/by_page_text"_i18n, by_page, false);
    this->say_count();
    aurore::View* back = was.empty() ? nullptr : box->getView(was);
    aurore::View* first = nullptr;
    for (const auto* rows : { &choices, &there, &by_page })
        if (!first && !rows->empty()) first = box->getView("camp_" + rows->front()->id);
    const Sight sight(root);
    this->put(box, back ? back : first);
    sight.restore(this->alive, back ? back : first);
    // Back on the first one: the top of the list with it
    if (first)
        first->getFocusEvent()->subscribe([this](aurore::View* view) {
            aurore::sync(ui::guarded(this->alive, [view]() { if (aurore::Application::getCurrentFocus() == view) Sight::top(view); }));
        });
}

void CampActivity::add_group(const std::string& title, const std::string& note, const std::vector<const Row*>& rows, bool to_choose)
{
    if (rows.empty()) return;
    if (!title.empty()) {
        auto* header = new aurore::Header();
        header->setTitle(title);
        header->setMarginTop(28);
        this->next->addView(header);
        if (!note.empty()) words(this->next, note, 17, "cadran/text2", 8);
    }
    for (const Row* row : rows) this->next->addView(this->card(*row, to_choose));
}

aurore::Box* CampActivity::card(const Row& row, bool to_choose)
{
    const Data   from = bivouac();
    aurore::Box* box = kit::card(true, false);
    box->setId("camp_" + row.id);
    box->setAxis(aurore::Axis::ROW);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setPadding(aurore::dp(16), aurore::dp(20), aurore::dp(14), aurore::dp(18));
    box->setMarginTop(aurore::dp(14));
    Card made;
    if (to_choose) {
        const bool on = this->chosen.contains(row.id);
        made.off = server_card::badge(new aurore::Box(), 30, 9, "cadran/well");
        made.on = server_card::badge(kit::icon("check", 20, "cadran/teal"), 30, 9, "cadran/teal_soft");
        for (aurore::View* mark : { made.off, made.on }) {
            mark->setMarginRight(aurore::dp(18));
            mark->setShrink(0);
            mark->setVisibility((mark == made.on) == on ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
            box->addView(mark);
        }
    }
    auto* icon = new WebPicture(ICON, ICON, 14, 36, source_flow::picture(from, row.icon));
    icon->setMarginRight(aurore::dp(20));
    icon->setShrink(0);
    box->addView(icon);

    auto* column = new aurore::Box(aurore::Axis::COLUMN);
    column->setAlignItems(aurore::AlignItems::STRETCH);
    column->setGrow(1);
    column->setWidth(0);
    aurore::Label* name = kit::display(row.name, 24);
    name->setSingleLine(true);
    column->addView(name);
    std::string facts = row.version;
    if (row.size) facts += (facts.empty() ? "" : " · ") + library_flow::size_text(row.size);
    if (!row.summary.empty()) facts += (facts.empty() ? "" : " · ") + row.summary;
    words(column, facts, 17, "cadran/text2", 4);
    auto*      chips = new aurore::Box(aurore::Axis::ROW);
    const auto chip = [chips](const source_words::Word& word) {
        if (!word.text.empty()) chips->addView(game_parts::chip(word.text, word.icon, word.ink, word.tint));
    };
    chips->setMarginTop(aurore::dp(10));
    chip(source_words::standing(source_flow::standing(from, row)));
    chip(source_words::level(row.level));
    if (row.ended()) chip(source_words::upkeep(row.upkeep));
    kit::wrap(chips);
    column->addView(chips);
    made.risks = new aurore::Box(aurore::Axis::COLUMN);
    made.risks->setAlignItems(aurore::AlignItems::STRETCH);
    column->addView(made.risks);
    box->addView(column);
    this->cards[row.id] = made;
    this->fill_risks(row);

    // What is pressed may lay the screen out again: a moment later
    box->registerClickAction([this, to_choose, id = row.id](aurore::View*) {
        aurore::sync(ui::guarded(this->alive, [this, to_choose, id]() {
            if (to_choose) return this->choose(id);
            if (const Data now = bivouac()) HomebrewActivity::open(now, id);
        }));
        return true;
    });
    box->addGestureRecognizer(new aurore::TapGestureRecognizer(box));
    if (to_choose)
        box->registerAction("pulka/sources/whole"_i18n, aurore::BUTTON_RB, [id = row.id](aurore::View*) {
            if (const Data now = bivouac()) HomebrewActivity::open(now, id);
            return true;
        });
    return box;
}

// Each risk its sheet has, the gravest first; what its line in the list says while the sheet comes.
void CampActivity::fill_risks(const Row& row)
{
    const auto at = this->cards.find(row.id);
    if (at == this->cards.end()) return;
    aurore::Box* box = at->second.risks;
    box->clearViews(true);
    const auto line = [box](Risk kind, const std::string& what) {
        const source_words::Word word = source_words::risk(kind);
        auto*                    one = new aurore::Box(aurore::Axis::ROW);
        one->setAlignItems(aurore::AlignItems::FLEX_START);
        one->setMarginTop(aurore::dp(6));
        CadranIcon* mark = kit::icon(word.icon, 19, word.ink);
        mark->setMarginRight(aurore::dp(10));
        mark->setMarginTop(aurore::dp(3));
        mark->setShrink(0);
        one->addView(mark);
        aurore::Label* said = kit::label(what.empty() ? word.text : word.text + " · " + what, 17, word.ink);
        said->setGrow(1);
        said->setWidth(0);
        one->addView(said);
        box->addView(one);
    };
    const auto sheet = this->sheets.find(row.id);
    if (sheet == this->sheets.end()) {
        if (row.risk != Risk::Unread) line(row.risk, "");
        return;
    }
    if (!sheet->second) return line(row.risk, "");   // not read: the line of the list is all there is
    if (!sheet->second->risks || sheet->second->risks->empty()) return line(sheet->second->gravest(), "");
    for (const open_source::RiskNote& risk : *sheet->second->risks) line(risk.kind, risk.what);
}

// Their sheets, one after the other: their risks in full, and what an install reads then.
void CampActivity::read_next()
{
    const Data from = bivouac();
    if (this->reading || this->to_read.empty() || !from) return;
    this->reading = true;
    const std::string id = this->to_read.front();
    this->to_read.erase(this->to_read.begin());
    source_flow::sheet(from, id, ui::guarded(this->alive, [this, id](std::optional<open_source::Sheet> sheet, const std::string& why) {
        this->reading = false;
        if (!sheet) klog::warn("camp", "{}: its sheet is not read: {}", id, why);
        this->sheets[id] = std::move(sheet);
        if (const Row* row = this->row_of(id)) this->fill_risks(*row);
        this->read_next();
    }));
}

void CampActivity::choose(const std::string& id)
{
    const auto at = this->cards.find(id);
    if (at == this->cards.end() || !at->second.on) return;
    if (!this->chosen.erase(id)) this->chosen.insert(id);
    const bool on = this->chosen.contains(id);
    klog::debug("camp", "{} {}", id, on ? "chosen" : "left out");
    at->second.on->setVisibility(on ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    at->second.off->setVisibility(on ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    this->say_count();
}

void CampActivity::choose_all()
{
    std::vector<std::string> others;
    size_t                   all = 0;
    for (const auto& [id, card] : this->cards) {
        if (!card.on) continue;
        all++;
        if (!this->chosen.contains(id)) others.push_back(id);
    }
    klog::info("camp", "Y: {} of {} chosen, {}", this->chosen.size(), all, others.empty() ? "none of them now" : "all of them now");
    if (others.empty()) others.assign(this->chosen.begin(), this->chosen.end());
    for (const std::string& id : others) this->choose(id);
}

void CampActivity::say_count()
{
    if (!this->go) return;
    const size_t count = this->chosen.size();
    if (auto* label = dynamic_cast<aurore::Label*>(this->go->getChildren().back()))
        label->setText(count ? aurore::getStr("pulka/camp/install_count", count) : "pulka/camp/install_chosen"_i18n);
    this->go->setAlpha(count ? 1.0f : 0.45f);
}

void CampActivity::install()
{
    const Data from = bivouac();
    if (!from) return;
    std::vector<Row> rows;
    for (const std::string& id : this->ids)
        if (const Row* row = this->chosen.contains(id) ? this->row_of(id) : nullptr) rows.push_back(*row);
    klog::info("camp", "X: {} to install", rows.size());
    if (rows.empty()) return ui::info("pulka/camp/none_chosen"_i18n);
    source_install::get_all(from, rows, [](bool) {});   // the screen hears of what is installed
}
