// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/settings_rules.hpp"

#include <algorithm>

namespace settings_rules
{

bool applies(Setting s, const Facts& f)
{
    switch (s) {
        // Fetched ahead of an install: a console that only places files has none.
        case Setting::Prefetch: return f.installer;
        // Without an installer, a launcher is taken as there: nothing to say.
        case Setting::Launcher: return f.installer;
        case Setting::NupPlace: return f.launcher || !f.installer;
        case Setting::Compression: return f.installer && f.compression;

        case Setting::SharingPaused: return f.paused;
        case Setting::OwnKey: return f.sharing && f.own_key;

        case Setting::TitleDatabase: return f.sources;
        case Setting::AtlasPictures:
        case Setting::AtlasData: return f.atlas;

        case Setting::Publish:
        case Setting::AgentClock: return f.agent;
        case Setting::InstallAgent: return !f.agent;
    }
    return true;
}

std::vector<std::string> start_choices(const std::vector<std::string>& all, const std::vector<std::string>& hidden)
{
    std::vector<std::string> out;
    for (const std::string& tab : all)
        if (!std::ranges::contains(hidden, tab)) out.push_back(tab);
    return out;
}

std::string start_tab(const std::string& now, const std::vector<std::string>& choices)
{
    return choices.empty() || std::ranges::contains(choices, now) ? now : choices.front();
}

}   // namespace settings_rules
