// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/source_install.hpp"

#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>

#include <aurore/cadran/ui/cadran_modal.hpp>

#include "action/homebrew_flow.hpp"
#include "action/library_flow.hpp"
#include "action/progress_dialog.hpp"
#include "util/klog.hpp"
#include "view/source_words.hpp"
#include "view/waiting.hpp"

using namespace aurore::literals;
using open_source::Row;
using open_source::Sheet;
using source_flow::Data;

namespace source_install
{

namespace
{
constexpr size_t NOTES = 3;   // things to know said whole in the dialog, the others are on the page

// One to install, and where its page's words are.
struct Job
{
    Row   row;
    Sheet sheet;
    std::string replaces;
    Data        from;   // of the updates of several sources
    bool        needed = false;   // by another one: not asked for itself
};

struct Run
{
    std::vector<Job>                   jobs;
    size_t                             at = 0, installed = 0, before = 0;   // `before`: a server's, to count with them
    bool                               restart = false;
    std::string                        last;     // the name of the one asked for
    std::shared_ptr<std::atomic<bool>> cancel = std::make_shared<std::atomic<bool>>(false);
    Done                               done;
};

const open_source::File* file_of(const Sheet& sheet) { return sheet.file_of(source_flow::console()); }

void finish(const std::shared_ptr<Run>& run, const std::string& failed)
{
    klog::info("sources", "{} of {} installed{}", run->installed, run->jobs.size(), run->restart ? ", a restart is needed" : "");
    if (!failed.empty()) ui::error(aurore::getStr("pulka/homebrew/install_failed", run->jobs[run->at].row.name), failed);
    else if (run->installed) {
        const size_t all = run->installed + run->before;
        std::string  text = all == 1 ? aurore::getStr("pulka/homebrew/installed_ok", run->last) : aurore::getStr("pulka/sources/installed_all", all);
        if (run->restart) text += "\n\n" + "pulka/sources/restart"_i18n;
        ui::info(text);
    }
    run->done(run->installed > 0);
}

void step(const std::shared_ptr<Run>& run);

// One is over: on to the next, or what stopped them.
void went(const std::shared_ptr<Run>& run, const source_flow::Outcome& out)
{
    if (out.ok) {
        run->installed++;
        run->restart |= out.restart;
        run->at++;
        return step(run);
    }
    if (out.declined) {
        klog::info("sources", "stopped at {} of {}", run->at + 1, run->jobs.size());
        run->done(run->installed > 0);
        return;
    }
    std::string why = library_flow::reason_text(out.why);
    if (out.changed) why = "pulka/sources/changed_meanwhile"_i18n;
    else if (out.why == homebrew::NOT_ANNOUNCED) why = "pulka/sources/not_the_file"_i18n;
    finish(run, why);
}

void step(const std::shared_ptr<Run>& run)
{
    if (run->at >= run->jobs.size()) return finish(run, "");
    const Job& job = run->jobs[run->at];
    // Closed by the player, it is gone: `progress` then says nothing more
    auto dialog = std::make_shared<progress_dialog::Progress>(
        run->jobs.size() == 1 ? "pulka/sources/downloading"_i18n : aurore::getStr("pulka/sources/downloading_of", run->at + 1, run->jobs.size()), job.row.name, run->cancel.get());
    source_flow::install(
        job.from, job.sheet, job.replaces, run->cancel,
        [dialog](uint64_t have, uint64_t all) { dialog->show(have < all ? "pulka/sources/downloading"_i18n : "pulka/sources/placing"_i18n, have, all); },
        [run, dialog](const source_flow::Outcome& out) { dialog->close([run, out]() { went(run, out); }); });
}

std::shared_ptr<Run> run_of(std::vector<Job> jobs, size_t before, const Done& done)
{
    auto run = std::make_shared<Run>();
    run->last = jobs.back().row.name;
    run->jobs = std::move(jobs);
    run->before = before;
    run->done = done;
    return run;
}

// What is said before `job` is written, what may block the console first. The name before each when several come.
void say(std::vector<ui::CheckLine>& lines, const Job& job, bool named, bool update)
{
    const std::string who = named ? job.row.name + " · " : "";
    size_t            said = 0, left = 0;
    for (const source_words::Care& one : source_words::care(job.sheet)) {
        // The rest was said when it was installed
        if (update && !one.holds) continue;
        if (said == NOTES) {
            left++;
            continue;
        }
        said++;
        lines.push_back({ one.holds ? ui::Check::Warn : ui::Check::Info, who + one.text + (one.more.empty() ? "" : "\n" + one.more) });
    }
    if (left) lines.push_back({ ui::Check::Info, who + aurore::getStr("pulka/sources/more_risks", left) });
    const open_source::File* file = file_of(job.sheet);
    if (!file) return;
    if (const std::string system = source_words::firmware(file->firmware_min, file->firmware_max); !system.empty()) lines.push_back({ ui::Check::Warn, who + system });
}

// What a dialog asks before `jobs` are installed.
struct Asked
{
    std::string                    title;
    std::vector<open_source::Link> by_hand;   // needed, and not to be had from the source
    std::vector<std::string>       left_out;  // a line each: chosen, and not installed with the others
    bool                           update = false;
    size_t                         before = 0;
};

// The dialog, its last button `go`; `less`: the one that goes without what comes with it, "" none.
void ask(aurore::Box* body, const std::string& yes, const std::string& less, const std::function<void()>& go, const std::function<void()>& go_less)
{
    aurore::Dialog* dialog = ui::box_dialog(body);
    dialog->addButton("hints/cancel"_i18n, []() { klog::info("sources", "not installed: Cancel"); });
    if (!less.empty()) dialog->addButton(less, go_less);
    dialog->addButton(yes, go);
    cadran::style_dialog(dialog, cadran::Emphasis::PRIMARY);
    dialog->open();
}

bool with_others(const std::vector<Job>& jobs, const Asked& asked)
{
    return !asked.by_hand.empty() || std::ranges::any_of(jobs, &Job::needed);
}

void say_others(std::vector<ui::CheckLine>& lines, const std::vector<Job>& jobs, const Asked& asked)
{
    if (!with_others(jobs, asked)) return;
    lines.push_back({ ui::Check::Header, "pulka/sources/comes_with"_i18n });
    for (const Job& job : jobs)
        if (job.needed) lines.push_back({ ui::Check::Ok, job.row.name + " · " + library_flow::size_text(file_of(job.sheet)->size) });
    for (const open_source::Link& link : asked.by_hand) lines.push_back({ ui::Check::Warn, aurore::getStr("pulka/sources/need_by_hand", link.name.empty() ? link.id : link.name) });
}

// All there is to know of `jobs`, once: by a press, or by holding the button when one of them may block
// the console. `others`: what comes with them is asked here too, and may be left.
void confirm(const std::vector<Job>& jobs, const Asked& asked, bool others, const Done& done)
{
    std::vector<ui::CheckLine> lines;
    for (auto job = jobs.rbegin(); job != jobs.rend(); ++job) say(lines, *job, jobs.size() > 1, asked.update);
    std::ranges::stable_sort(lines, {}, [](const ui::CheckLine& line) { return line.state == ui::Check::Warn ? 0 : 1; });
    const bool holds = std::ranges::any_of(jobs, [](const Job& job) { return job.sheet.holds(); });
    if (!lines.empty()) lines.insert(lines.begin(), { ui::Check::Header, "pulka/sources/before"_i18n });
    if (others) say_others(lines, jobs, asked);
    for (const std::string& line : asked.left_out) lines.push_back({ ui::Check::Warn, line });
    std::vector<std::string> strangers;
    for (const Job& job : jobs)
        if (job.from->address != open_source::BIVOUAC && !std::ranges::contains(strangers, job.from->source.name)) strangers.push_back(job.from->source.name);
    for (const std::string& name : strangers) {
        if (name == strangers.front()) lines.push_back({ ui::Check::Header, "pulka/sources/where_from"_i18n });
        lines.push_back({ ui::Check::Warn, aurore::getStr("pulka/sources/not_checked_name", name) });
    }
    const auto go = [done, before = asked.before](const std::vector<Job>& all) { step(run_of(all, before, done)); };
    if (lines.empty()) return go(jobs);
    klog::info("sources", "{} to install: {} line(s) said first{}", jobs.size(), lines.size(), holds ? ", asked by holding" : "");
    const std::string yes = asked.update ? "pulka/homebrew/update"_i18n : "pulka/homebrew/install"_i18n;
    // With larger text the end of it may be out of sight, and how to say yes with it: said first too
    const bool   tall = holds && aurore::Label::getFontScale() > 1;
    aurore::Box* body = ui::checklist_body(asked.title, lines, "", tall ? aurore::getStr("cadran/common/hold_hint", yes) : "");
    if (holds) return ui::hold_confirm(body, yes, [go, jobs]() { go(jobs); }, []() { klog::info("sources", "not installed: not held"); });
    std::vector<Job> alone = jobs;
    std::erase_if(alone, [](const Job& job) { return job.needed; });
    const bool more = others && alone.size() < jobs.size();
    ask(body, more ? "pulka/sources/with_them"_i18n : yes, more ? "pulka/sources/without_them"_i18n : "", [go, jobs]() { go(jobs); }, [go, alone]() { go(alone); });
}

void explain(const std::vector<Job>& jobs, const Asked& asked, const Done& done)
{
    std::vector<Job> alone = jobs;
    std::erase_if(alone, [](const Job& job) { return job.needed; });
    if (alone.size() == jobs.size() || std::ranges::none_of(jobs, [](const Job& job) { return job.sheet.holds(); })) return confirm(jobs, asked, true, done);
    // A button held leaves no room for the choice of what comes with them: that one first, and nothing of the rest
    std::vector<ui::CheckLine> lines;
    say_others(lines, jobs, asked);
    ask(ui::checklist_body(asked.title, lines), "pulka/sources/with_them"_i18n, "pulka/sources/without_them"_i18n, [=]() { confirm(jobs, asked, false, done); },
        [=]() { confirm(alone, asked, false, done); });
}

bool may()
{
    if (ui::refuse_read_only()) return false;
    if (!homebrew_flow::busy()) return true;
    ui::info("pulka/homebrew/busy"_i18n);
    return false;
}
}   // namespace

void get(const Data& from, const Row& row, const Sheet& sheet, const source_flow::Needs& needs, const Done& done)
{
    if (!may() || !file_of(sheet)) return;
    std::vector<Job> jobs;
    for (const source_flow::Needed& one : needs.get) jobs.push_back({ one.row, one.sheet, "", from, true });
    jobs.push_back({ row, sheet, "", from });
    const source_flow::Standing standing = source_flow::standing(from, row);
    const bool                  update = standing == source_flow::Standing::Update || standing == source_flow::Standing::Installed;
    const auto                  go = [jobs, needs, done, update, title = aurore::getStr(update ? "pulka/sources/ask_update" : "pulka/sources/ask_install", row.name)](const std::string& replaces) {
        auto all = jobs;
        all.back().replaces = replaces;
        explain(all, { .title = title, .by_hand = needs.by_hand, .left_out = {}, .update = update }, done);
    };
    const homebrew::ByHand* there = standing == source_flow::Standing::ByHand ? source_flow::by_hand(from, row.id) : nullptr;
    if (!there) return go("");
    // One put there by hand that looks the same: never touched without asking
    klog::debug("sources", "{} may be on the SD card already", row.id);
    aurore::Dialog* dialog = ui::dialog(aurore::getStr("pulka/sources/by_hand_ask", row.name, there->path, there->version));
    dialog->addButton("pulka/sources/keep_both"_i18n, [go]() { go(""); });
    dialog->addButton("pulka/sources/replace"_i18n, [go, path = there->path]() { go(path); });
    cadran::style_dialog(dialog, cadran::Emphasis::PRIMARY);
    dialog->open();
}

void get(const Data& from, const Row& row, const Done& done)
{
    if (!may()) return;
    const auto wait = Waiting::soon("pulka/sources/reading_sheet"_i18n);
    source_flow::sheet(from, row.id, [from, row, done, wait](const std::optional<Sheet>& sheet, const std::string& why) {
        if (!sheet) return wait->close([why]() { ui::error(aurore::getStr("pulka/sources/sheet_failed", library_flow::reason_text(why))); });
        source_flow::needs(from, *sheet, [from, row, done, wait, sheet = *sheet](const source_flow::Needs& needs) {
            wait->close([from, row, done, sheet, needs]() { get(from, row, sheet, needs, done); });
        });
    });
}

void get_all(const Data& from, const std::vector<Row>& rows, const Done& done)
{
    if (!may() || rows.empty()) return;
    if (rows.size() == 1) return get(from, rows.front(), done);
    klog::info("sources", "{} chosen together", rows.size());
    struct Gathered
    {
        std::vector<Job> jobs;
        Asked            asked;
    };
    // The sheet of each, then what it needs, one after the other
    const auto wait = Waiting::soon("pulka/sources/reading_sheets"_i18n);
    auto       all = std::make_shared<Gathered>();
    const auto next = std::make_shared<std::function<void(size_t)>>();
    *next = [from, rows, all, done, wait, weak = std::weak_ptr(next)](size_t i) {
        if (i == rows.size()) {
            wait->close([all, done]() {
                if (all->jobs.empty()) return ui::error("pulka/sources/sheets_unread"_i18n);
                const auto asked_for = (size_t)std::ranges::count(all->jobs, false, &Job::needed);
                all->asked.title = asked_for == 1 ? aurore::getStr("pulka/sources/ask_install", std::ranges::find(all->jobs, false, &Job::needed)->row.name)
                                                  : aurore::getStr("pulka/sources/ask_several", asked_for);
                explain(all->jobs, all->asked, done);
            });
            return;
        }
        source_flow::sheet(from, rows[i].id, [from, row = rows[i], all, i, self = weak.lock()](const std::optional<Sheet>& sheet, const std::string& why) {
            const open_source::File* file = sheet ? file_of(*sheet) : nullptr;
            if (!file || !file->installs()) {
                klog::warn("sources", "{} left out: {}", row.id, sheet ? "no file to install" : why);
                all->asked.left_out.push_back(row.name + " · " + (sheet ? "pulka/sources/by_its_page"_i18n : aurore::getStr("pulka/sources/sheet_failed", library_flow::reason_text(why))));
                return (*self)(i + 1);
            }
            source_flow::needs(from, *sheet, [from, row, all, i, self, sheet = *sheet](const source_flow::Needs& needs) {
                const auto of = [&all](const std::string& id) { return std::ranges::find(all->jobs, id, [](const Job& job) { return job.row.id; }); };
                for (const source_flow::Needed& one : needs.get)
                    if (of(one.row.id) == all->jobs.end()) all->jobs.push_back({ one.row, one.sheet, "", from, true });
                for (const open_source::Link& link : needs.by_hand)
                    if (!std::ranges::any_of(all->asked.by_hand, [&](const open_source::Link& l) { return l.id == link.id && l.name == link.name; })) all->asked.by_hand.push_back(link);
                // Another one needed it: it keeps its place before that one
                if (const auto there = of(row.id); there != all->jobs.end()) there->needed = false;
                else all->jobs.push_back({ row, sheet, "", from });
                (*self)(i + 1);
            });
        });
    };
    (*next)(0);
}

void update_all(const std::vector<source_flow::Pending>& pending, size_t before, const Done& done)
{
    if (!may() || pending.empty()) return;
    klog::info("sources", "every update: {}", pending.size());
    // Their sheets first, one after the other
    const auto wait = Waiting::soon("pulka/sources/reading_sheets"_i18n);
    auto       jobs = std::make_shared<std::vector<Job>>();
    const auto next = std::make_shared<std::function<void(size_t)>>();
    *next = [pending, jobs, before, done, wait, weak = std::weak_ptr(next)](size_t i) {
        if (i == pending.size()) {
            wait->close([jobs, before, done]() {
                if (jobs->empty()) return ui::error("pulka/sources/sheets_unread"_i18n);
                explain(*jobs, { .title = jobs->size() == 1 ? aurore::getStr("pulka/sources/ask_update", jobs->front().row.name) : aurore::getStr("pulka/sources/ask_updates", jobs->size()),
                                 .by_hand = {}, .left_out = {}, .update = true, .before = before }, done);
            });
            return;
        }
        source_flow::sheet(pending[i].from, pending[i].row.id, [pending, jobs, i, self = weak.lock()](const std::optional<Sheet>& sheet, const std::string&) {
            const open_source::File* file = sheet ? file_of(*sheet) : nullptr;
            if (file && file->installs()) jobs->push_back({ pending[i].row, *sheet, "", pending[i].from });
            (*self)(i + 1);
        });
    };
    (*next)(0);
}

void remove(const std::string& key, const std::string& name, const std::function<void()>& done)
{
    if (!may()) return;
    ui::confirm_danger(aurore::getStr("pulka/sources/remove_ask", name), "pulka/homebrew/remove"_i18n, [key, done]() {
        const homebrew::Record* record = homebrew_flow::book().find(key);
        const bool              restart = record && std::ranges::any_of(record->files, open_source::wants_restart);
        const std::string       why = source_flow::uninstall(key);
        if (!why.empty()) ui::error("pulka/homebrew/remove_failed"_i18n, why);
        else if (restart) ui::info("pulka/sources/restart_removed"_i18n);
        done();
    });
}

std::string verb(source_flow::Standing standing, const homebrew::ByHand* by_hand)
{
    switch (standing) {
    case source_flow::Standing::Update: return "pulka/homebrew/update"_i18n;
    case source_flow::Standing::Installed: return "pulka/homebrew/reinstall"_i18n;
    case source_flow::Standing::ByHand:
        if (by_hand && by_hand->same) return "pulka/sources/follow"_i18n;
        [[fallthrough]];
    default: return "pulka/homebrew/install"_i18n;
    }
}

std::vector<ui::Choice> pages(const Sheet& sheet)
{
    std::vector<ui::Choice> out;
    const auto              page = [&](const std::string& label, const char* icon, const std::string& url) {
        if (!url.empty()) out.emplace_back(label, [label, name = sheet.name, url]() { ui::qr_dialog(name + "\n" + label, url); }, icon);
    };
    const open_source::File* file = file_of(sheet);
    page("pulka/sources/page_release"_i18n, "globe", file ? file->page : "");
    page("pulka/sources/page_docs"_i18n, "info", sheet.docs);
    page("pulka/sources/page_code"_i18n, "list", sheet.repository_url);
    return out;
}

}   // namespace source_install
