// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/maintenance_sheet.hpp"

#include <algorithm>

#include "action/download_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/safe_sheet.hpp"
#include "activity/tabs.hpp"
#include "kit_text.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace maintenance_sheet
{

void open(const lantern_kit::Server& server)
{
    std::string text = maintenance_flow::sentence_and_words(server);
    if (text.empty()) {
        klog::debug("lantern", "maintenance sheet: over meanwhile, nothing to say");
        return;
    }
    const bool closed = maintenance_flow::closed(server);
    std::vector<ui::Choice> choices;
    if (closed) {
        text += "\n\n" + "pulka/downloads/held_help"_i18n;
        choices.emplace_back("pulka/downloads/retry"_i18n, [server]() {
            klog::info("lantern", "maintenance sheet: asked again");
            maintenance_flow::check(server);
        }, "refresh");
    }
    const auto waiting = std::ranges::count_if(download_flow::jobs(), [](const download::Job& j) { return download_flow::held_by(j).has_value(); });
    if (waiting) choices.emplace_back("pulka/tabs/downloads"_i18n, []() { ui::open_tab(tabs::downloads); }, "download",
                                      aurore::getStr("pulka/downloads/summary_waiting", waiting));
    if (choices.empty()) return ui::info(server.name + "\n\n" + text);
    safe_sheet::open(server.name, choices, text);
}

void open(const std::vector<lantern_kit::Server>& servers)
{
    if (servers.empty()) return;
    if (servers.size() == 1) return open(servers.front());
    std::vector<ui::Choice> choices;
    for (const lantern_kit::Server& s : servers)
        choices.emplace_back(s.name, [s]() { open(s); }, "server", maintenance_flow::sentence(s));
    safe_sheet::open(kit_text::str("maintenance/now"), choices);
}

}   // namespace maintenance_sheet
