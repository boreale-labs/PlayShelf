// safe_sheet — a sheet of actions (ui::pick_actions) that never opens on one that deletes:
// A pressed once too often does nothing that cannot be undone. The lines that delete
// (their icon "trash") go last, and one that only closes comes first when there is no other.
// Every sheet of Pulka's goes through it (tools/check_sources.py).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include "ui/ui.hpp"

namespace safe_sheet
{

bool deletes(const ui::Choice& choice);
// The same lines, those that delete last; the order kept otherwise.
std::vector<ui::Choice> ordered(std::vector<ui::Choice> choices);

void open(const std::string& title, std::vector<ui::Choice> choices, const std::string& subtitle = "");

}   // namespace safe_sheet
