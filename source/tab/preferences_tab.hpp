// PreferencesTab — how Pulka itself looks and behaves, as a menu of short screens
// (boreale-kit's activity/prefs_screens): Appearance, Language, Text size, At
// start-up, Controllers and sleep, Notifications, the tabs (in the sidebar, or
// the sections of a look without one), then Downloads (activity/download_screens).
// Servers, Home Assistant and the game information are in Connections; the logs,
// in Help and about.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore/cadran/ui/cadran_list.hpp>

#include "tab/tab_base.hpp"
#include "view/settings_rows.hpp"

class PreferencesTab : public TabBase
{
  public:
    PreferencesTab();
    static aurore::View* create();

  protected:
    void refresh() override;

  private:
    cadran::List        list;
    settings_rows::Rows rows;
};
