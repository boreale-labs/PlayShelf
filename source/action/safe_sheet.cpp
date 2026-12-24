// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/safe_sheet.hpp"

#include <algorithm>
#include <string_view>

#include "util/klog.hpp"

using namespace aurore::literals;

namespace safe_sheet
{

bool deletes(const ui::Choice& choice)
{
    return choice.icon && std::string_view(choice.icon) == "trash";
}

std::vector<ui::Choice> ordered(std::vector<ui::Choice> choices)
{
    std::ranges::stable_partition(choices, [](const ui::Choice& c) { return !deletes(c); });
    return choices;
}

void open(const std::string& title, std::vector<ui::Choice> choices, const std::string& subtitle)
{
    choices = ordered(std::move(choices));
    if (!choices.empty() && deletes(choices.front())) {
        klog::debug("ui", "sheet: only lines that delete, one that closes before them");
        choices.insert(choices.begin(), ui::Choice("hints/cancel"_i18n, nullptr, "chevron-left", "", choices.front().group));
    }
    ui::pick_actions(title, choices, subtitle);
}

}   // namespace safe_sheet
