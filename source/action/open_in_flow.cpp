// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/open_in_flow.hpp"

#include <aurore.hpp>
#include <vector>

#include "lantern_app/launchers.hpp"
#include "lantern_app/nup_place.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/launcher.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace open_in_flow
{
namespace
{
using lantern_app::Launcher;
using lantern_app::LauncherId;

// Starts the launcher once PlayShelf is gone (hbloader runs it).
void start(const Launcher& l)
{
    if (launcher::can_launch() && launcher::launch_nro(l.nro)) {
        klog::info("open_in", "{} chosen, {} set as the next homebrew", l.key, l.nro);
        aurore::Logger::info("open in: {} ({})", l.name, l.nro);
        aurore::Application::quit();
        return;
    }
    klog::warn("open_in", "{} cannot be started from here: launch {}", l.key, launcher::can_launch());
    ui::info(aurore::getStr("playshelf/library/open_in_manual", l.name));
}

void seedswap_then_start(const Launcher& l, const std::string& folder)
{
    const std::string root = paths::sd_root();
    if (lantern_app::seedswap_config_path(root).empty()) {
        klog::info("open_in", "seedswap: no settings folder, asked to open it once");
        ui::info("playshelf/library/open_in_seedswap_no_config"_i18n);
        return;
    }
    if (lantern_app::seedswap_reads(root, folder)) {
        klog::debug("open_in", "seedswap already reads {}", folder);
        start(l);
        return;
    }
    ui::confirm(aurore::getStr("playshelf/library/open_in_seedswap_body", folder), "playshelf/library/open_in_seedswap_yes"_i18n,
                [l, folder]() {
                    const lantern_app::SeedSwapApplied done = lantern_app::seedswap_apply(paths::sd_root(), folder);
                    if (!done.written && done.edit != lantern_app::SeedSwapEdit::Covered) {
                        klog::warn("open_in", "seedswap settings not changed: {}", done.why);
                        ui::info(aurore::getStr("playshelf/library/open_in_seedswap_failed", done.why));
                        return;
                    }
                    start(l);
                });
}

void chosen(const Launcher& l)
{
    const std::string folder = lantern_app::deposit();
    klog::debug("open_in", "{} chosen, deposit folder {}", l.key, folder);
    if (l.id == LauncherId::SeedSwap) {
        seedswap_then_start(l, folder);
        return;
    }
    if (lantern_app::launcher_reads(l.id, folder)) {
        start(l);
        return;
    }
    // It keeps its game folder in a setting PlayShelf does not write: say which folder to choose.
    klog::info("open_in", "{} does not read {} by itself", l.key, folder);
    ui::confirm(aurore::getStr("playshelf/library/open_in_choose_body", l.name, folder), "playshelf/library/open_in_choose_yes"_i18n,
                [l]() { start(l); });
}
}   // namespace

void open(const std::string& name)
{
    const std::vector<Launcher> found = lantern_app::installed_launchers(paths::sd_root());
    klog::info("open_in", "\"{}\": {} launcher(s) found", name, found.size());
    if (found.empty()) {
        ui::info("playshelf/library/open_in_none"_i18n);
        return;
    }
    if (found.size() == 1) {
        chosen(found[0]);
        return;
    }
    std::vector<std::string> names;
    for (const Launcher& l : found) names.emplace_back(l.name);
    ui::pick(aurore::getStr("playshelf/library/open_in_title", name), names, 0, [found](int i) { chosen(found[(size_t)i]); });
}

}   // namespace open_in_flow
