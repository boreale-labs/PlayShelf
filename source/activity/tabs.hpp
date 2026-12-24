// The main screen's tabs: their sidebar positions, in the order of
// resources/xml/activity/main.xml (separators count as positions), and the
// screen names their XML gives them ("tab/library").
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <iterator>
#include <string>

#include "action/sidebar_logic.hpp"
#include "util/config.hpp"

namespace tabs
{

constexpr int home        = 0;   // where the console and its servers stand
constexpr int library     = 1;   // the games on the console
constexpr int catalogue   = 2;   // a library server's catalogue
constexpr int downloads   = 3;   // the downloads' queue
constexpr int connections = 5;   // the servers' services, the other consoles, Home Assistant
constexpr int preferences = 6;   // how the app looks and behaves
constexpr int about       = 7;   // version, updates, help, logs, credits

// The n-th entry of config::START_TABS as a sidebar position.
constexpr int of(int n)
{
    constexpr int positions[] = { home, library, catalogue, connections, preferences, about };
    return n >= 0 && n < (int)std::size(positions) ? positions[n] : library;
}

// The n-th entry of config::HIDEABLE_TABS as a sidebar position.
constexpr int hideable(int n)
{
    constexpr int positions[] = { library, catalogue, downloads, connections, about };
    return n >= 0 && n < (int)std::size(positions) ? positions[n] : -1;
}

// The sidebar as the kit's sidebar_logic takes it: the tabs that may be hidden,
// and the one to start on when the chosen one is.
inline constexpr sidebar_logic::Tabs SIDEBAR{ config::HIDEABLE_TABS, "home" };

// The position of the tab named `screen` ("tab/about"), -1 for none.
inline int position_of(const std::string& screen)
{
    if (screen == "tab/home") return home;
    if (screen == "tab/library") return library;
    if (screen == "tab/catalogue") return catalogue;
    if (screen == "tab/downloads") return downloads;
    if (screen == "tab/connections") return connections;
    if (screen == "tab/preferences") return preferences;
    if (screen == "tab/about") return about;
    return -1;
}

// The tab at a position, by its name in pulka/tabs/ ("about").
constexpr const char* name_of(int position)
{
    switch (position) {
        case library: return "library";
        case catalogue: return "catalogue";
        case downloads: return "downloads";
        case connections: return "connections";
        case preferences: return "preferences";
        case about: return "about";
        default: return "home";
    }
}

}   // namespace tabs
