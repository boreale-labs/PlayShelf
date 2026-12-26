// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/play_flow.hpp"

#include <aurore.hpp>

#include "action/download_flow.hpp"
#include "core/games.h"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace play_flow
{

static void start(uint64_t game_id, const std::string& name)
{
    klog::info("game", "start of {:016X} asked", game_id);
    const Result rc = core_game_launch(game_id);
    if (R_FAILED(rc)) {
        klog::error("game", "{:016X} could not be started: 0x{:08X}", game_id, (unsigned)rc);
        ui::notify(aurore::getStr("pulka/play/failed", name), ui::Toast::Refused);
        return;
    }
    ui::notify(aurore::getStr("pulka/play/starting", name));
}

void play(uint64_t game_id, const std::string& name)
{
    if (download_flow::live().id.empty()) return start(game_id, name);
    klog::debug("game", "a download is under way: asked before {:016X} starts", game_id);
    ui::confirm("pulka/play/while_downloading"_i18n, "pulka/play/play"_i18n, [game_id, name]() { start(game_id, name); });
}

}   // namespace play_flow
