// PreferencesTab — Pulka itself: boreale-kit's "App" lines (language,
// theme, palette and text size as tiles, visual effects, the look shared with
// the other homebrews), the start tab, the intro, the seasonal decor and the
// monthly "Support Pulka" reminder; the other homebrews' notices and the
// Boréale agent; how downloads run; the title database
// (action/titledb_flow: fetched, its sources in their order; the icons it
// lacks asked of Nlib API or not); Home's suggestions put away
// (action/not_interested), to show again; the logs (boreale-kit's pickers).
// Every setting is here; the updates and Help & diagnostics are in About.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore/cadran/ui/cadran_list.hpp>

#include "tab/tab_base.hpp"
#include "view/prefs_rows.hpp"

class PreferencesTab : public TabBase
{
  public:
    PreferencesTab();
    ~PreferencesTab() override;
    static aurore::View* create();

  protected:
    void refresh() override;

  private:
    void titledb_sheet();
    void sources_sheet();
    void source_sheet(size_t index);
    void show_titledb();
    void show_share();
    void show_peers();                        // the consoles pinned, on a sheet
    void peer_sheet(const std::string& uid);  // one of them: what it is known by, and Forget
    void show_agent();
    void show_agent_ntp();
    void show_account();     // the servers signed in to, on the account's row; no row without one
    void show_sharing();     // what the console shares with a server; no row when none asks for it
    void show_backups();     // the last of Pulka's own backups, on their row; no row on a server without them
    void show_link_conf();   // the broker's settings on their row   // the Boréale agent's state on its row

    cadran::List list;
    prefs_rows::Rows look;   // boreale-kit's lines: the app's look, the intro, the decor, the reminder
    int          titledb_listener = 0;
    int          atlas_listener = 0;
    int          component_listener = 0;
    void         show_atlas();
    AURORE_BIND(aurore::Box,         look_box,      "pf_look_box");
    AURORE_BIND(aurore::Box,         reminders_box, "pf_reminders_box");
    AURORE_BIND(aurore::Box,         notices_box, "pf_notices_box");
    AURORE_BIND(aurore::DetailCell,  start_tab,     "pf_start_tab");
    AURORE_BIND(aurore::BooleanCell, tab_library,    "pf_tab_library");
    AURORE_BIND(aurore::BooleanCell, tab_catalogue,  "pf_tab_catalogue");
    AURORE_BIND(aurore::BooleanCell, tab_downloads,  "pf_tab_downloads");
    AURORE_BIND(aurore::BooleanCell, tab_about,      "pf_tab_about");
    AURORE_BIND(aurore::Label,       tabs_note,      "pf_tabs_note");
    AURORE_BIND(aurore::BooleanCell, saves_before_update, "pf_saves_before_update");
    AURORE_BIND(aurore::BooleanCell, sd_launcher,    "pf_sd_launcher");
    AURORE_BIND(aurore::DetailCell,  deposit,        "pf_deposit");
    AURORE_BIND(aurore::DetailCell,  nup_split,      "pf_nup_split");
    AURORE_BIND(aurore::BooleanCell, compression,    "pf_compression");
    AURORE_BIND(aurore::BooleanCell, link_publish,   "pf_link_publish");
    AURORE_BIND(aurore::DetailCell,  agent,          "pf_agent");
    AURORE_BIND(aurore::DetailCell,  agent_ntp,      "pf_agent_ntp");
    AURORE_BIND(aurore::DetailCell,  link_conf,      "pf_link_conf");
    AURORE_BIND(aurore::DetailCell,  account,        "pf_account");
    AURORE_BIND(aurore::DetailCell,  backups,        "pf_backups");
    AURORE_BIND(aurore::Label,       backups_note,   "pf_backups_note");
    AURORE_BIND(aurore::DetailCell,  sharing,        "pf_sharing");
    AURORE_BIND(aurore::BooleanCell, share_files,    "pf_share_files");
    AURORE_BIND(aurore::DetailCell,  comm,           "pf_comm");
    AURORE_BIND(aurore::DetailCell,  peer_key,       "pf_peer_key");
    AURORE_BIND(aurore::DetailCell,  peers,          "pf_peers");
    AURORE_BIND(aurore::DetailCell,  connections,    "pf_connections");
    AURORE_BIND(aurore::DetailCell,  prefetch,       "pf_prefetch");
    AURORE_BIND(aurore::DetailCell,  screen_off,     "pf_screen_off");
    AURORE_BIND(aurore::DetailCell,  titledb,        "pf_titledb");
    AURORE_BIND(aurore::DetailCell,  title_sources,  "pf_title_sources");
    AURORE_BIND(aurore::BooleanCell, nlib_api,       "pf_nlib_api");
    AURORE_BIND(aurore::BooleanCell, popular_online, "pf_popular_online");
    AURORE_BIND(aurore::BooleanCell, atlas_pictures, "pf_atlas_pictures");
    AURORE_BIND(aurore::DetailCell,  atlas_data, "pf_atlas_data");
    AURORE_BIND(aurore::DetailCell,  not_interested, "pf_not_interested");
    AURORE_BIND(aurore::DetailCell,  log_open,       "pf_log_open");
    AURORE_BIND(aurore::DetailCell,  log_level,      "pf_log_level");
    AURORE_BIND(aurore::DetailCell,  log_max_kb,     "pf_log_max_kb");
    AURORE_BIND(aurore::DetailCell,  log_keep_files, "pf_log_keep_files");
    AURORE_BIND(aurore::DetailCell,  logs_keep,      "pf_logs_keep");
    AURORE_BIND(aurore::DetailCell,  logs_keep_days, "pf_logs_keep_days");
    AURORE_BIND(aurore::DetailCell,  logs_keep_mb,   "pf_logs_keep_mb");
    AURORE_BIND(aurore::Label,       logs_note,      "pf_logs_note");
};
