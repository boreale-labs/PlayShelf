// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/homebrew_console.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

#include <aurore.hpp>

#include "core/sys_platform.h"
#include "lantern_app/package.hpp"
#include "lantern_app/platform.hpp"
#include "lantern_app/session.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;
using homebrew::Built;
using homebrew::Console;
using homebrew::Fit;

namespace homebrew_console
{

namespace
{
// The program's first bytes, asked for by range; Unknown when the package is
// not a single program, or they could not be read.
Built read_built(lantern::Client& client, const lantern_app::HomebrewItem& item)
{
    const auto package = lantern::pick_package(item.entry, "");
    if (!package || item.size == 0 || !homebrew::is_program(std::string_view((*package)->path))) {
        klog::debug("homebrew", "console check: {} is not a single program", std::string(item.entry.id));
        return Built::Unknown;
    }
    std::vector<uint8_t> head((size_t)std::min<uint64_t>(item.size, homebrew::PROGRAM_HEAD));
    const lantern::DownloadTarget target{ item.url, item.size, {} };
    const auto got = client.read_range(target, lantern::ByteRange{ 0, head.size() - 1 }, std::as_writable_bytes(std::span(head)));
    if (!got) {
        klog::warn("homebrew", "console check: {} not read: {}", std::string(item.entry.id), lantern_app::describe(got.error()));
        return Built::Unknown;
    }
    const Built built = homebrew::built_for(head);
    klog::debug("homebrew", "console check: {} is built for {}", std::string(item.entry.id), homebrew::name(built));
    return built;
}

std::string question(const std::string& name, Built built, Console console, const std::string& other)
{
    const char* key = "playshelf/homebrew/console/unknown";
    if (built == Built::Switch2)
        key = console == Console::Switch1 ? "playshelf/homebrew/console/refused" : "playshelf/homebrew/console/this_unknown";
    else if (built == Built::Switch1) key = "playshelf/homebrew/console/switch1";
    else if (built == Built::Unmarked) key = "playshelf/homebrew/console/unmarked";
    std::string text = aurore::getStr(key, name);
    if (!other.empty()) text += "\n\n" + aurore::getStr("playshelf/homebrew/console/other", other);
    return text;
}

// On the UI thread. `answer` is written once, by the button chosen.
void show(const std::string& text, bool refused, bool other, const std::shared_ptr<std::atomic<int>>& answer)
{
    const auto say = [answer](Answer a) { return [answer, a]() { *answer = (int)a; }; };
    aurore::Dialog* dialog = ui::dialog(text);
    // The first has the focus: a press too many installs nothing unsuited.
    if (other) dialog->addButton("playshelf/homebrew/console/install_other"_i18n, say(Answer::Other));
    dialog->addButton(refused && !other ? "hints/ok"_i18n : "hints/cancel"_i18n, say(Answer::No));
    if (!refused) dialog->addButton("playshelf/homebrew/consent_yes"_i18n, say(Answer::Anyway));
    ui::on_cancel(dialog, say(Answer::No));
    dialog->open();
}
}   // namespace

Console here()
{
    SysPlatformFacts facts;
    sys_platform_facts(&facts);
    Console console = Console::Unknown;
    if (sys_platform_is_switch2(&facts)) console = Console::Switch2;
    else if (sys_platform_classify(&facts) == SysPlatform_Atmosphere || sys_model_classify(facts.product_model) == SysModel_Switch1)
        console = Console::Switch1;
    klog::debug("homebrew", "console check: this console is {}", homebrew::name(console));
    return console;
}

Checked check(const library::Server& server, const lantern_app::HomebrewList& list, size_t index, Console console)
{
    Checked out;
    lantern_app::Platform platform;
    std::string           why;
    const auto            client = lantern_app::open_client(platform, server, list.items[index].url, &why);
    if (!client) {
        klog::warn("homebrew", "console check: no link: {}", why);
        return out;
    }
    out.built = read_built(*client, list.items[index]);
    const Fit fit = homebrew::fit(out.built, console);
    if (out.built == Built::Unknown || fit == Fit::Ok) return out;
    for (const size_t i : lantern_app::same_app(list, index)) {
        const Built built = read_built(*client, list.items[i]);
        if (homebrew::fit(built, console) != Fit::Ok) continue;
        klog::info("homebrew", "console check: {} is the one for this console", std::string(list.items[i].entry.id));
        out.other = i;
        break;
    }
    return out;
}

Answer ask(const std::string& name, Built built, Console console, const std::string& other)
{
    const bool refused = homebrew::fit(built, console) == Fit::Refuse;
    klog::info("homebrew", "console check: built for {}, this console is {}: {}, another version {}", homebrew::name(built),
               homebrew::name(console), refused ? "refused" : "to confirm", other.empty() ? "none" : "offered");
    auto answer = std::make_shared<std::atomic<int>>(-1);
    aurore::sync([text = question(name, built, console, other), refused, has = !other.empty(), answer]() { show(text, refused, has, answer); });
    while (*answer < 0 && !ui::quitting()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const Answer got = *answer < 0 ? Answer::No : (Answer)answer->load();
    klog::info("homebrew", "console check: answer {}", got == Answer::No ? "no" : got == Answer::Other ? "the other version" : "anyway");
    return got;
}

}   // namespace homebrew_console
