// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_home.hpp"

#include <utility>
#include <vector>

#include "action/notices.hpp"
#include "action/sidebar_logic.hpp"
#include "activity/shore_downloads.hpp"
#include "activity/shore_games.hpp"
#include "activity/shore_play.hpp"
#include "activity/tab_screen_activity.hpp"
#include "activity/tabs.hpp"
#include "tab/tab_base.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "view/horizon_parts.hpp"

using namespace aurore::literals;

namespace shore_home
{

namespace
{
namespace scene = horizon_scene;

bool shown(int position)
{
    return !sidebar_logic::is_hidden(config::get().hidden_tabs, tabs::name_of(position));
}

// A place made of a Kind, which goes once another one is shown: its timers, what it asked.
template <typename Kind>
horizon_home::Place place(const char* id, const std::string& name, const std::shared_ptr<std::unique_ptr<shore_parts::Place>>& held,
                          const shore_parts::Home& home, const std::function<void(bool)>& on_place)
{
    return { id, name,
             [held, home, on_place, first = std::string(id) == PLAY](scene::Canvas& canvas, scene::Scene& over) {
                 held->reset();
                 *held = std::make_unique<Kind>(home, canvas, over);
                 if (*home) on_place(first);
             },
             [held]() {
                 if (*held) (*held)->refresh();
             } };
}
}   // namespace

std::string place_of(int position, const std::string& row)
{
    if (!row.empty()) return "";
    switch (position) {
        case tabs::home: return PLAY;
        case tabs::downloads: return DOWNLOADS;
        default: return "";   // the Library and the Catalogue say more than Games does
    }
}

horizon_home::HorizonHome* make(std::function<void(bool first)> on_place)
{
    // Known by the places once it is there: the first one is made in its constructor
    const shore_parts::Home home = std::make_shared<horizon_home::HorizonHome*>(nullptr);
    const auto              held = std::make_shared<std::unique_ptr<shore_parts::Place>>();
    horizon_home::Setup setup;
    setup.places.push_back(place<ShorePlay>(PLAY, "pulka/tabs/home"_i18n, held, home, on_place));
    setup.places.push_back(place<ShoreGames>(GAMES, "pulka/library/kind_games"_i18n, held, home, on_place));
    setup.places.push_back(place<ShoreDownloads>(DOWNLOADS, "pulka/tabs/downloads"_i18n, held, home, on_place));
    auto* made = new horizon_home::HorizonHome(std::move(setup));
    *home = made;
    // A server's message over the landscape, in place of the bar until it is dealt with
    made->addView(new horizon_parts::MessagePlace(*made, scene::SIDES, scene::BAR), 1);
    made->registerAction("pulka/shore/all"_i18n, aurore::BUTTON_START, [](aurore::View*) {
        open_all();
        return true;
    });
    return made;
}

void open_all()
{
    static constexpr std::pair<int, const char*> TABS[] = {
        { tabs::home, "eye" },          { tabs::library, "shelf" },        { tabs::catalogue, "server" },
        { tabs::downloads, "download" }, { tabs::preferences, "settings" }, { tabs::about, "info" },
    };
    std::vector<horizon_parts::Tab> entries;
    entries.push_back({ "pulka/shore/notices"_i18n, "bell", notices::bell_count(), []() { notices::open(); } });
    for (const auto& [position, icon] : TABS)
        if (shown(position))
            entries.push_back({ TabScreenActivity::name_of(position), icon, notices::tab_count(tabs::name_of(position)), [position]() {
                                   // The downloads have their place here; the others say more than theirs
                                   if (position == tabs::downloads) ui::open_tab(position);
                                   else TabScreenActivity::open(position);
                               } });
    entries.push_back({ "pulka/quick/hint"_i18n, "palette", 0, []() { ui::quick_settings(TabBase::refresh_shown); } });
    klog::info("home", "everything: {} entries in the sheet", entries.size());
    horizon_parts::open_all_tabs("pulka/shore/all"_i18n, std::move(entries));
}

}   // namespace shore_home
