// settings_facts — what action/settings_rules is asked with, as the console, the
// SD card and config.json say it now.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>

#include "action/settings_rules.hpp"

namespace settings_facts
{

settings_rules::Facts downloads();   // the installer, the compression, the launcher
settings_rules::Facts sharing();     // the exchange with other consoles
settings_rules::Facts games();       // the title database, Atlas
settings_rules::Facts agent();       // reads the SD card

// settings_lines::Line::applies for `s`: asked again each time the lines are read.
std::function<bool()> applies(settings_rules::Setting s, settings_rules::Facts (*read)());

}   // namespace settings_facts
