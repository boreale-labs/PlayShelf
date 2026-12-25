// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/without_server_screen.hpp"

#include <ctime>
#include <memory>
#include <utility>
#include <vector>

#include "action/library_flow.hpp"
#include "action/safe_sheet.hpp"
#include "activity/prefs_screens.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_app/without_server.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/date.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;
using settings_lines::Line;
using settings_lines::Lines;

namespace without_server_screen
{

namespace
{
using After = std::function<void()>;

std::string day_of(const lantern::KeptPermit& permit)
{
    return ui::day_text(date::local_time((std::time_t)permit.claims.exp, "%Y-%m-%d"));
}

// The servers this console is signed in to: only they know it, and may let it go on without them.
std::vector<lantern_kit::Server> signed_in()
{
    auto all = lantern_kit::load_servers();
    std::erase_if(all, [](const lantern_kit::Server& s) { return s.uid.empty(); });
    return all;
}

// What a server's line says: whatever the setting, so that it can be judged before it is turned on.
std::string state_of(const lantern_kit::Server& server)
{
    const auto permit = lantern_app::known_permit(server.id);
    if (!permit || permit->mirrors.empty()) return "pulka/without/not_offered"_i18n;
    if (!permit->good(std::time(nullptr))) return "pulka/without/over"_i18n;
    return aurore::getStr("pulka/without/until", day_of(*permit), permit->mirrors.size());
}

void explain(const lantern_kit::Server& server)
{
    const auto permit = lantern_app::known_permit(server.id);
    klog::debug("prefs", "without a server: {} looked at, permit {}", server.id, permit != nullptr);
    if (lantern_app::opens_some(permit, std::time(nullptr))) ui::info(aurore::getStr("pulka/without/offered", server.name, day_of(*permit)));
    else ui::info(aurore::getStr("pulka/without/not_offered_info", server.name));
}

Lines lines()
{
    Line on = settings_lines::toggle("ws_on", "download", "pulka/without/toggle"_i18n, []() { return config::get().without_server; }, [](bool now) {
        klog::info("prefs", "without_server: {} -> {}", config::get().without_server, now);
        config::get().without_server = now;
        ui::save_config();
    });
    on.help = "pulka/help/without_server";
    Lines out{ on };
    for (const lantern_kit::Server& s : signed_in())
        out.push_back(settings_lines::value("ws_" + s.id, "server", s.name, [s]() { return state_of(s); }, [s](After) { explain(s); }));
    return out;
}

// Those it works for.
std::string ready()
{
    std::vector<std::string> names;
    for (const lantern_kit::Server& s : signed_in())
        if (library_flow::without_server(s)) names.push_back(s.name);
    return settings_lines::summary(names);
}
}   // namespace

Line line()
{
    Line line = prefs_screens::section({ .id = "cn_without", .icon = "refresh", .title = "pulka/without/title"_i18n, .lines = lines, .says = ready });
    line.applies = []() { return !signed_in().empty(); };
    return line;
}

std::string short_text(const lantern_kit::Server& server)
{
    return library_flow::without_server(server) ? "pulka/without/short"_i18n : "";
}

std::string full_text(const lantern_kit::Server& server)
{
    const auto permit = library_flow::without_server(server);
    return permit ? aurore::getStr("pulka/without/shown", day_of(*permit)) : "";
}

void open(const lantern_kit::Server& server, std::function<void()> again)
{
    klog::info("catalogue", "A: a server that does not answer looked at");
    const std::vector<ui::Choice> lines{ ui::Choice("pulka/downloads/retry"_i18n, std::move(again), "refresh") };
    safe_sheet::open(server.name, lines, full_text(server));
}

}   // namespace without_server_screen
