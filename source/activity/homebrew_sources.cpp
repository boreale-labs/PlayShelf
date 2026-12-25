// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/homebrew_sources.hpp"

#include <utility>
#include <vector>

#include "action/library_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/source_flow.hpp"
#include "activity/settings_activity.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "view/source_words.hpp"
#include "view/waiting.hpp"

using namespace aurore::literals;
using settings_lines::Line;
using settings_lines::Lines;

namespace homebrew_sources
{

namespace
{
constexpr int ADDRESS_MOST = 300;

int s_shown = 0;   // the screens of the list there are: made again when a source comes or goes

Lines lines();

// The list, its lines read again as each source answers.
class Screen : public SettingsActivity
{
  public:
    explicit Screen(const std::string& focus)
        : SettingsActivity({ .id = "homebrew_sources", .title = "pulka/sources/title"_i18n, .lines = lines(), .focus = focus }),
          heard(source_flow::listen([this]() { this->onResume(); }))
    {
        s_shown++;
    }
    ~Screen() override
    {
        source_flow::unlisten(this->heard);
        s_shown--;
    }

  private:
    int heard;
};

std::string name_of(const homebrew::Source& source) { return source.name.empty() ? open_source::host_of(source.address) : source.name; }

bool to_look_at(const std::string& address)
{
    const source_flow::Data read = source_flow::read_of(address);
    return !source_flow::failure(address).empty() || (read && (read->kept || !read->source.moved.empty()));
}

std::string state_of(const std::string& address)
{
    const homebrew::Source* source = source_flow::sources().find(address);
    if (!source || !source->on) return "pulka/sources/off"_i18n;
    if (const source_flow::Data read = source_flow::read_of(address)) {
        if (!read->source.moved.empty()) return "pulka/sources/moved"_i18n;
        if (read->kept) return "pulka/sources/kept_short"_i18n;
        return aurore::getStr("pulka/sources/homebrew_count", read->rows.size());
    }
    if (!source_flow::failure(address).empty()) return "pulka/sources/unread"_i18n;
    return source_flow::loading() ? "pulka/sources/being_read"_i18n : "";
}

// `address`: the one the focus goes to, "" the first.
void show_again(const std::string& address)
{
    if (!s_shown) return;
    klog::debug("sources", "the list of sources made again");
    ui::replace_screen(new Screen(address.empty() ? "" : "hs_" + address));
}

// One of them: who publishes it, where, and what can be done.
void sheet(const std::string& address, const std::function<void()>& after)
{
    const homebrew::Source* source = source_flow::sources().find(address);
    if (!source) return;
    const source_flow::Data read = source_flow::read_of(address);
    const std::string       name = name_of(*source);
    std::string             about = open_source::host_of(address);
    if (read) {
        if (!read->source.about.empty()) about = read->source.about + "\n" + about;
        if (!read->source.updated.empty()) about += " · " + aurore::getStr("pulka/sources/updated", source_words::day(read->source.updated.substr(0, 10)));
        if (read->kept) about += "\n" + "pulka/sources/kept"_i18n + " (" + library_flow::reason_text(read->why) + ")";
    } else if (const std::string why = source_flow::failure(address); !why.empty()) {
        about += "\n" + aurore::getStr("pulka/homebrew/failed", library_flow::reason_text(why));
    }
    if (!source->ours()) about += "\n" + "pulka/sources/not_checked"_i18n;
    std::vector<ui::Choice> choices;
    if (read && !read->source.moved.empty())
        choices.emplace_back("pulka/sources/follow_move"_i18n, [address, name, to = read->source.moved]() {
            ui::confirm(aurore::getStr("pulka/sources/moved_ask", name, open_source::host_of(to)), "pulka/sources/follow_move"_i18n, [address]() {
                source_flow::follow(address);
                show_again("");
            });
        }, "restore", "", "", ui::Choice::Tone::WARN);
    choices.emplace_back(source->on ? "pulka/sources/turn_off"_i18n : "pulka/sources/turn_on"_i18n, [address, after, on = !source->on]() {
        source_flow::turn(address, on);
        after();
    }, source->on ? "eye" : "check");
    if (source->on)
        choices.emplace_back("pulka/sources/read_again"_i18n, [after]() {
            source_flow::load(true, after);
            after();
        }, "refresh");
    if (read && read->source.home.starts_with("https://"))
        choices.emplace_back("pulka/sources/its_site"_i18n, [name, home = read->source.home]() { ui::qr_dialog(name, home); }, "globe");
    if (!source->ours())
        choices.emplace_back("pulka/sources/remove"_i18n, [address, name]() {
            ui::confirm_danger(aurore::getStr("pulka/sources/remove_source_ask", name), "pulka/sources/remove"_i18n, [address]() {
                source_flow::remove(address);
                show_again("");
            });
        }, "trash", "", "", ui::Choice::Tone::DANGER);
    safe_sheet::open(name, std::move(choices), about);
}

Lines lines()
{
    Lines out;
    for (const homebrew::Source& source : source_flow::sources().all()) {
        const std::string address = source.address;
        Line line = settings_lines::value("hs_" + address, "globe", name_of(source), [address]() { return state_of(address); },
                                          [address](const std::function<void()>& after) { sheet(address, after); });
        line.todo = [address]() { return to_look_at(address); };
        if (source.ours()) line.help = "pulka/help/bivouac";
        out.push_back(std::move(line));
    }
    Line more = settings_lines::opens("hs_add", "plus", "pulka/sources/add"_i18n, nullptr, []() { add(); });
    more.help = "pulka/help/homebrew_sources";
    out.push_back(std::move(more));
    return out;
}

// Who it is, and that Bivouac does not check it: then only is it added.
void ask(const std::string& address, const open_source::Source& source)
{
    std::string body = aurore::getStr("pulka/sources/add_ask", source.name, open_source::host_of(address));
    if (!source.about.empty()) body += "\n" + source.about;
    if (!source.list_of(source_flow::console())) body += "\n\n" + "pulka/sources/nothing_for_this"_i18n;
    ui::confirm(body + "\n\n" + "pulka/sources/not_checked"_i18n, "pulka/sources/add_yes"_i18n, [address, source]() {
        source_flow::add(address, source);
        show_again(address);
    });
}

std::string names()
{
    std::vector<std::string> on;
    for (const homebrew::Source& source : source_flow::sources().all())
        if (source.on) on.push_back(name_of(source));
    return on.empty() ? "pulka/sources/off"_i18n : settings_lines::summary(on);
}
}   // namespace

Line line()
{
    Line line = settings_lines::opens("cn_sources", "gamepad", "pulka/sources/title"_i18n, names, []() { open(); });
    line.todo = []() {
        for (const homebrew::Source& source : source_flow::sources().all())
            if (source.on && to_look_at(source.address)) return true;
        return false;
    };
    return line;
}

void open()
{
    klog::info("sources", "the list of sources opened");
    source_flow::load(false, nullptr);   // how many each has
    aurore::Application::pushActivity(new Screen(""));
}

void add()
{
    ui::prompt_text("pulka/sources/address"_i18n, "https://", ADDRESS_MOST, [](const std::string& typed) {
        const auto wait = Waiting::soon("pulka/sources/looking"_i18n);
        source_flow::look(typed, [wait](const std::string& address, const std::optional<open_source::Source>& source, const std::string& why) {
            wait->close([address, source, why]() {
                if (!source) return ui::error("pulka/sources/not_added"_i18n, why);
                ask(address, *source);
            });
        });
    });
}

}   // namespace homebrew_sources
