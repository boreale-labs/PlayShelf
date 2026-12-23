// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/preferences_tab.hpp"

#include <algorithm>
#include <ctime>
#include <format>
#include <vector>

#include <aurore/cadran/ui/cadran_frame.hpp>

#include "action/account_flow.hpp"
#include "action/changes_flow.hpp"
#include "action/component_flow.hpp"
#include "activity/link_conf_activity.hpp"
#include "activity/log_activity.hpp"
#include "action/download_flow.hpp"
#include "action/log_prefs_flow.hpp"
#include "action/log_prune_flow.hpp"
#include "action/not_interested.hpp"
#include "action/ntp_pick_flow.hpp"
#include "action/registry.hpp"
#include "action/server_backup_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/sidebar_logic.hpp"
#include "activity/main_activity.hpp"
#include "activity/tabs.hpp"
#include "action/titledb_flow.hpp"
#include "titledb/manifest.hpp"
#include "action/peer_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/screen_flow.hpp"
#include "install/split_stream.hpp"
#include "ui/festive_overlay.hpp"
#include "ui/ui.hpp"
#include "kit_text.hpp"
#include "util/klog.hpp"
#include "core/capabilities.h"
#include "lantern_app/nup_place.hpp"
#include "lantern_app/sd_fs.hpp"
#include "lantern_kit/servers.hpp"
#include "util/config.hpp"
#include "util/date.hpp"
#include "util/free_comm.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"
#include "util/splice.hpp"
#include "view/server_card.hpp"

using namespace aurore::literals;

namespace
{
template <size_t N>
int index_of(const char* const (&list)[N], const std::string& value)
{
    for (size_t i = 0; i < N; i++)
        if (value == list[i]) return (int)i;
    return 0;
}

// Why the parental controls refuse the exchange with other consoles, on the
// screen; false, and nothing shown, when they allow it.
bool explain_comm()
{
    const free_comm::State state = free_comm::now();
    if (free_comm::allows(state)) return false;
    ui::info(state == free_comm::State::unreadable ? "pulka/peers/comm_unreadable"_i18n : "pulka/peers/comm_restricted"_i18n);
    return true;
}

// A choice of the split setting as the list and the row name it; "auto" says what the card turned out to be
// once a package has asked (lantern_app/sd_fs), and nothing before.
std::string nup_split_label(const std::string& mode)
{
    if (mode == "always") return "pulka/downloads/nup_split_always"_i18n;
    if (mode == "never") return "pulka/downloads/nup_split_never"_i18n;
    switch (lantern_app::sd_fs_known()) {
    case lantern_app::SdFs::Fat32: return "pulka/downloads/nup_split_auto_fat32"_i18n;
    case lantern_app::SdFs::Exfat: return "pulka/downloads/nup_split_auto_exfat"_i18n;
    default:                       return "pulka/downloads/nup_split_auto"_i18n;
    }
}

std::string prefetch_text(int n)
{
    return n <= 0 ? "pulka/downloads/prefetch_off"_i18n
         : n == 1 ? "pulka/downloads/prefetch_one"_i18n
                  : aurore::getStr("pulka/downloads/prefetch_many", n);
}

std::string screen_off_text(int n)
{
    return n <= 0 ? "pulka/downloads/screen_off_never"_i18n : aurore::getStr("pulka/downloads/screen_off_minutes", n);
}

constexpr int SCREEN_OFF_MINUTES[] = { 0, 2, 5, 10, 15, 30 };

// The limits of the reports and crash files kept (config logs_keep*).
std::string logs_keep_text(int n)
{
    return n == 0 ? "pulka/tools/logs_keep_all"_i18n : aurore::getStr("pulka/tools/logs_keep_n", n);
}
std::string logs_days_text(int n)
{
    return n == 0 ? "pulka/tools/logs_days_never"_i18n : aurore::getStr("pulka/tools/logs_days_n", n);
}
std::string logs_mb_text(int n)
{
    return n == 0 ? "pulka/common/no_limit"_i18n : kit_text::str("dev/size_mb", n);
}

// A picker over `values` for one of the limits of the reports kept: the limit
// applies at once, and the files past it are removed.
template <size_t N>
void pick_limit(const std::string& title, const int (&values)[N], int& field, std::string (*text)(int),
                std::function<void()> done)
{
    std::vector<std::string> labels;
    int selected = 0;
    for (size_t i = 0; i < N; i++) {
        labels.push_back(text(values[i]));
        if (values[i] == field) selected = (int)i;
    }
    ui::pick(title, labels, selected, [&values, &field, done](int i) {
        klog::info("logs", "reports kept {} -> {}", field, values[i]);
        field = values[i];
        ui::save_config();
        log_prune_flow::run();
        done();
    });
}

std::string tab_name(const std::string& tab)
{
    return aurore::getStr("pulka/tabs/" + tab);
}

// A source as the list names it: CyberFoil-DB, else its host and path.
std::string source_name(const std::string& url)
{
    if (url == config::CYBERFOIL_TITLE_SOURCE) return "pulka/titledb/cyberfoil"_i18n;
    if (url == config::NXMETA_TITLE_SOURCE) return "pulka/titledb/nxmeta"_i18n;
    if (url == config::GHOSTLAND_TITLE_SOURCE) return "pulka/titledb/ghostland"_i18n;
    std::string s = url.substr(url.find("://") + 3);
    const size_t last = s.rfind('/');
    if (last != std::string::npos && last > 0) s = s.substr(0, last);
    return s;
}

// "63,880 titles · 20261013" for the sources open, in the config's order.
std::string state_line(const titledb::State& st)
{
    // A title list has no version of its own, and no SHA-256 to check.
    if (st.list) return aurore::getStr("pulka/titledb/source_line_list", source_name(st.url), st.count);
    std::string line = aurore::getStr("pulka/titledb/source_line", source_name(st.url), st.version, st.count);
    // A version that is a date, long past: the source has stopped (blawar/titledb's last commit is of 2026-10-16).
    const int age = titledb::version_age_days(st.version, (int64_t)std::time(nullptr));
    if (age > titledb::STALE_DAYS) line += " · " + aurore::getStr("pulka/titledb/source_stale", age);
    return line;
}

size_t titles_known()
{
    size_t n = 0;
    for (const titledb::State& st : titledb_flow::status().sources) n = std::max(n, st.count);
    return n;
}

void save_sources()
{
    ui::save_config();
    titledb_flow::sources_changed();
}

// A sidebar tab's switch (config hidden_tabs): on, the tab is shown; the change shows at once.
// The tabs keep their data, and the bell still counts what they hold.
void init_tab_toggle(aurore::BooleanCell* cell, const char* tab)
{
    const std::string name = tab;
    cell->init(tab_name(name), !sidebar_logic::is_hidden(config::get().hidden_tabs, name), [name](bool shown) {
        klog::info("prefs", "sidebar tab '{}' {}", name, shown ? "shown" : "hidden");
        config::get().hidden_tabs = sidebar_logic::set_hidden(tabs::SIDEBAR, config::get().hidden_tabs, name, !shown);
        klog::debug("prefs", "{} tab(s) hidden", config::get().hidden_tabs.size());
        ui::save_config();
        MainActivity::apply_hidden_tabs();
    });
}
}   // namespace

PreferencesTab::PreferencesTab()
    : TabBase("xml/tab/preferences.xml", false), list(this), look(prefs_rows::Hooks{
          []() { return config::get().intro; },
          [](bool on) {
              klog::info("prefs", "intro: {} -> {}", config::get().intro, on);
              config::get().intro = on;
              ui::save_config();
          },
          []() { return config::get().look_shared; },
          [](bool on) {
              klog::info("prefs", "look_shared: {} -> {}", config::get().look_shared, on);
              config::get().look_shared = on;
              ui::save_prefs();
          } })
{
    // The "App" lines and the intro, decor and support switches: boreale-kit's.
    look.set_on_change(this->refresher());
    look.add_look(look_box);
    look.add_reminders(reminders_box);
    look.add_notices(notices_box);   // the reminder of the ignored ones, the other homebrews'
    // The rows go where their boxes stand: cadran::List dresses the column's own lines.
    splice::into_parent(look_box);
    splice::into_parent(reminders_box);
    splice::into_parent(notices_box);

    start_tab->registerClickAction([this](aurore::View*) {
        std::vector<std::string> labels;
        for (const char* t : config::START_TABS) labels.push_back(tab_name(t));
        // Each tab's icon, as the sidebar draws it (ui/cadran_frame.cpp).
        const std::vector<std::string> icons = { "home", "shelf", "server", "settings", "info" };
        static_assert(sizeof(config::START_TABS) / sizeof(config::START_TABS[0]) == 5, "an icon for each tab");
        ui::pick_grid("pulka/tools/start_tab"_i18n, labels, icons, index_of(config::START_TABS, config::get().start_tab), [this](int i) {
            klog::info("prefs", "start_tab: {} -> {}", config::get().start_tab, config::START_TABS[i]);
            config::get().start_tab = config::START_TABS[i];
            ui::save_config();
            this->refresh();
        });
        return true;
    });

    // The sidebar's tabs, each shown or hidden (Home and Preferences stay).
    static_assert(sizeof(config::HIDEABLE_TABS) / sizeof(config::HIDEABLE_TABS[0]) == 4, "a switch for each tab that can be hidden");
    init_tab_toggle(tab_library, "library");
    init_tab_toggle(tab_catalogue, "catalogue");
    init_tab_toggle(tab_downloads, "downloads");
    init_tab_toggle(tab_about, "about");
    tabs_note->setSingleLine(false);
    tabs_note->setText("pulka/prefs/tabs_note"_i18n);

    // Pulka's state through the Boréale agent (action/link_flow) and the
    // registry file that says so (action/registry).
    link_publish->init("pulka/prefs/link_publish"_i18n, config::get().link_publish, [](bool on) {
        klog::info("prefs", "link_publish: {} -> {}", config::get().link_publish, on);
        config::get().link_publish = on;
        ui::save_config();
        registry::write();
    });
    // The Boréale agent: boreale-kit's Components screen (its versions, which ones go with this Pulka).
    agent->registerClickAction([](aurore::View*) {
        component_flow::open();
        return true;
    });
    // The time server the agent measures the clock against: the region, then
    // the server (boreale-kit); the agent's agent.conf follows the choice.
    agent_ntp->registerClickAction([this](aurore::View*) {
        klog::debug("prefs", "agent time server: picker opened (now {})", ntp_pick::current_server());
        ntp_pick::pick_server(ui::guarded(this->alive, [this]() { this->show_agent_ntp(); }));
        return true;
    });
    // The broker's settings every Boréale homebrew shares (link.conf): boreale-kit's screen.
    link_conf->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new LinkConfActivity());
        return true;
    });
    // The account on each server signed in to, the Catalogue's "My account" too.
    account->registerClickAction([](aurore::View*) {
        account_flow::choose();
        return true;
    });
    // Pulka's own encrypted backups on a Lantern server.
    backups->registerClickAction([](aurore::View*) {
        server_backup_flow::choose();
        return true;
    });
    sharing->registerClickAction([](aurore::View*) {
        klog::info("prefs", "A: shared with a server");
        server_sharing_flow::choose();
        return true;
    });
    // How downloads run: the connections of one,
    // the packages fetched ahead, the screen turned off.
    // On: an update's saves are copied to the SD card first (action/download_flow).
    saves_before_update->init("pulka/downloads/saves_before_update"_i18n, config::get().saves_before_update, [](bool on) {
        klog::info("prefs", "saves_before_update: {} -> {}", config::get().saves_before_update, on);
        config::get().saves_before_update = on;
        ui::save_config();
    });
    // Off until turned on: the Catalogue then offers a `nup` as "Download to Games" (action/library_flow).
    sd_launcher->init("pulka/downloads/sd_launcher"_i18n, config::get().sd_launcher, [](bool on) {
        klog::info("prefs", "sd_launcher: {} -> {}", config::get().sd_launcher, on);
        config::get().sd_launcher = on;
        ui::save_config();
    });
    // The folder of the card a `nup` is placed in: /Games/, or the one a launcher reads (lantern_app/nup_place).
    deposit->registerClickAction([this](aurore::View*) {
        std::vector<std::string> values = lantern_app::deposit_choices(sys_capable(SysCap_Installer));
        const std::string        now = lantern_app::resolve_deposit(config::get().deposit_dir, sys_capable(SysCap_Installer));
        // A folder set by hand in config.json stays in the list, as the third choice.
        if (std::ranges::find(values, now) == values.end()) values.push_back(now);
        const int at = (int)(std::ranges::find(values, now) - values.begin());
        ui::pick("pulka/downloads/deposit"_i18n, values, at, ui::guarded(this->alive, [this, values, now](int i) {
            klog::info("prefs", "deposit_dir: {} -> {}", now, values[(size_t)i]);
            config::get().deposit_dir = values[(size_t)i];
            lantern_app::set_deposit(values[(size_t)i]);
            ui::save_config();
            this->refresh();
        }));
        return true;
    });
    // A `nup` over 4 GiB - 1 is written in parts when the card is FAT32 (auto: the card is asked, lantern_app/sd_fs),
    // always, or never.
    nup_split->registerClickAction([this](aurore::View*) {
        const std::vector<std::string> values = { nup_split_label("auto"), nup_split_label("always"), nup_split_label("never") };
        const std::string              now    = config::get().nup_split;
        ui::pick("pulka/downloads/nup_split"_i18n, values, index_of(lantern_app::NUP_SPLITS, now), ui::guarded(this->alive, [this, now](int i) {
            klog::info("prefs", "nup_split: {} -> {}", now, lantern_app::NUP_SPLITS[i]);
            config::get().nup_split = lantern_app::NUP_SPLITS[i];
            ui::save_config();
            this->refresh();
        }));
        return true;
    });
    // Off until turned on: this console then gives the homebrew files it
    // holds to the other consoles of the network (SPEC.md 19.4).
    share_files->init("pulka/downloads/share_files"_i18n, config::get().share_files, [this](bool on) {
        klog::info("prefs", "share_files: {} -> {}", config::get().share_files, on);
        config::get().share_files = on;
        ui::save_config();
        peer_flow::apply();
        this->show_share();
        // On, and yet nothing is shared: said once, with the reason.
        if (on) explain_comm();
    });
    comm->registerClickAction([this](aurore::View*) {
        // Lifted meanwhile (the PIN, from the HOME menu): the line goes.
        if (!explain_comm()) this->show_share();
        return true;
    });
    // What the other consoles show when they ask about this one, to compare.
    peer_key->registerClickAction([](aurore::View*) {
        ui::info(aurore::getStr("pulka/peers/own_key_info", peer_flow::identity()));
        return true;
    });
    peers->registerClickAction([this](aurore::View*) {
        this->show_peers();
        return true;
    });
    // Off until turned on: the storage screen's game menu then offers to
    // compress a game (action/compress_flow).
    compression->init("pulka/compress/pref"_i18n, config::get().compression, [](bool on) {
        klog::info("prefs", "compression: {} -> {}", config::get().compression, on);
        config::get().compression = on;
        ui::save_config();
    });
    connections->registerClickAction([this](aurore::View*) {
        std::vector<std::string> values, details;
        for (int n = 1; n <= install::MAX_CONNECTIONS; n++) {
            values.push_back(std::to_string(n));
            details.push_back(n == 1   ? "pulka/downloads/connections_one"_i18n
                              : n == 4 ? "pulka/downloads/connections_default"_i18n
                              : n == install::MAX_CONNECTIONS ? "pulka/downloads/connections_most"_i18n
                                                              : "");
        }
        ui::pick("pulka/downloads/connections"_i18n, values, config::get().connections - 1,
                 ui::guarded(this->alive, [this](int i) {
                     klog::info("prefs", "connections: {} -> {}", config::get().connections, i + 1);
                     config::get().connections = i + 1;
                     ui::save_config();
                     this->refresh();
                 }),
                 true, details);
        return true;
    });
    prefetch->registerClickAction([this](aurore::View*) {
        const std::vector<std::string> values = { prefetch_text(0), prefetch_text(1), prefetch_text(2) };
        ui::pick("pulka/downloads/prefetch"_i18n, values, config::get().prefetch,
                 ui::guarded(this->alive, [this](int i) {
                     klog::info("prefs", "prefetch: {} -> {}", config::get().prefetch, i);
                     config::get().prefetch = i;
                     ui::save_config();
                     download_flow::prefetch_changed();
                     this->refresh();
                 }));
        return true;
    });
    screen_off->registerClickAction([this](aurore::View*) {
        std::vector<std::string> values;
        int selected = 2;
        for (size_t k = 0; k < std::size(SCREEN_OFF_MINUTES); k++) {
            values.push_back(screen_off_text(SCREEN_OFF_MINUTES[k]));
            if (SCREEN_OFF_MINUTES[k] == config::get().screen_off_minutes) selected = (int)k;
        }
        ui::pick("pulka/downloads/screen_off"_i18n, values, selected,
                 ui::guarded(this->alive, [this](int i) {
                     klog::info("prefs", "screen_off_minutes: {} -> {}", config::get().screen_off_minutes, SCREEN_OFF_MINUTES[i]);
                     config::get().screen_off_minutes = SCREEN_OFF_MINUTES[i];
                     ui::save_config();
                     screen_flow::changed();
                     this->refresh();
                 }));
        return true;
    });

    // The title database: fetched, its sources.
    titledb->registerClickAction([this](aurore::View*) {
        this->titledb_sheet();
        return true;
    });
    title_sources->registerClickAction([this](aurore::View*) {
        this->sources_sheet();
        return true;
    });
    // The icons none of them has and the games' pages, from Nlib API.
    nlib_api->init("pulka/titledb/nlib_api"_i18n, config::get().nlib_api, [](bool on) {
        klog::info("prefs", "nlib_api: {} -> {}", config::get().nlib_api, on);
        config::get().nlib_api = on;
        ui::save_config();
    });
    // Home's popular games, from Wikipedia's readers (action/popular_flow).
    popular_online->init("pulka/titledb/popular_online"_i18n, config::get().popular_online, [](bool on) {
        klog::info("prefs", "popular_online: {} -> {}", config::get().popular_online, on);
        config::get().popular_online = on;
        ui::save_config();
        if (on) popular_flow::refresh();
        changes_flow::start();
    });
    // A game's wide picture from IGDB, asked of wsrv.nl (action: game page); needs the Atlas data too.
    atlas_pictures->init("pulka/titledb/atlas_pictures"_i18n, config::get().atlas_pictures, [](bool on) {
        klog::info("prefs", "atlas_pictures: {} -> {}", config::get().atlas_pictures, on);
        config::get().atlas_pictures = on;
        ui::save_config();
    });
    // The day of Atlas' files, and each one's, with a new read (action/popular_flow).
    atlas_data->registerClickAction([this](aurore::View*) {
        std::string about = "pulka/titledb/atlas_about"_i18n + "\n";
        for (const auto& [file, day] : popular_flow::status()) about += "\n" + file + ": " + (day.empty() ? "pulka/titledb/atlas_unread"_i18n : day);
        std::vector<ui::Choice> lines;
        if (config::get().popular_online && !popular_flow::fetching())
            lines.emplace_back("pulka/titledb/atlas_refresh"_i18n, ui::guarded(this->alive, [this]() {
                popular_flow::refresh();
                this->show_atlas();
            }), "refresh");
        ui::pick_actions("pulka/titledb/atlas_status"_i18n, lines, about);
        return true;
    });
    // The day's check of the agent's releases, a change made from its screen.
    this->component_listener = component_flow::changes().listen(ui::guarded(this->alive, [this]() { this->show_agent(); }));
    this->atlas_listener = popular_flow::listen(ui::guarded(this->alive, [this]() { this->show_atlas(); }));
    // Home's suggestions put away (X on one): all of them suggested again.
    not_interested->registerClickAction([this](aurore::View*) {
        const size_t n = not_interested::games().size();
        std::vector<ui::Choice> lines;
        if (n) lines.emplace_back("pulka/not_interested/clear"_i18n, ui::guarded(this->alive, [this]() {
            not_interested::clear();
            this->refresh();
        }), "refresh");
        ui::pick_actions("pulka/not_interested/row"_i18n, lines, "pulka/not_interested/about"_i18n);
        return true;
    });
    this->titledb_listener = titledb_flow::listen(ui::guarded(this->alive, [this]() { this->show_titledb(); }));

    // Preferences › Logs: what the journal records and how its files rotate (boreale-kit's
    // action/log_prefs_flow), what is kept of the reports, and the journal of this run.
    log_level->registerClickAction([this](aurore::View*) {
        log_prefs_flow::pick_level(this->refresher());
        return true;
    });
    log_max_kb->registerClickAction([this](aurore::View*) {
        log_prefs_flow::pick_max_kb(this->refresher());
        return true;
    });
    log_keep_files->registerClickAction([this](aurore::View*) {
        log_prefs_flow::pick_keep_files(this->refresher());
        return true;
    });
    logs_keep->registerClickAction([this](aurore::View*) {
        pick_limit("pulka/tools/logs_keep"_i18n, config::LOGS_KEEP, config::get().logs_keep, logs_keep_text,
                   this->refresher());
        return true;
    });
    logs_keep_days->registerClickAction([this](aurore::View*) {
        pick_limit("pulka/tools/logs_keep_days"_i18n, config::LOGS_KEEP_DAYS, config::get().logs_keep_days,
                   logs_days_text, this->refresher());
        return true;
    });
    logs_keep_mb->registerClickAction([this](aurore::View*) {
        pick_limit("pulka/tools/logs_keep_mb"_i18n, config::LOGS_KEEP_MB, config::get().logs_keep_mb, logs_mb_text,
                   this->refresher());
        return true;
    });
    log_open->registerClickAction([](aurore::View*) {
        aurore::Application::pushActivity(new LogActivity(LogActivity::Source::App));
        return true;
    });
    logs_note->setSingleLine(false);
    logs_note->setText(kit_text::str("log/note") + "\n\n" + aurore::getStr("pulka/tools/logs_note", paths::logs_dir()));

    std::vector<std::pair<const char*, const char*>> tiles, lines = { { "pf_start_tab", "home" } };
    for (const auto& t : prefs_rows::TILES) tiles.emplace_back(t.id, t.icon);
    for (const auto& i : prefs_rows::ICONS) lines.emplace_back(i.id, i.icon);
    this->list.tiles(tiles, false);
    lines.insert(lines.end(), {
        { "pf_tab_library", "shelf" }, { "pf_tab_catalogue", "server" }, { "pf_tab_downloads", "download" }, { "pf_tab_about", "info" },
        { "pf_link_publish", "upload" }, { "pf_agent", "server" }, { "pf_agent_ntp", "globe" }, { "pf_link_conf", "globe" }, { "pf_account", "user" }, { "pf_sharing", "eye" }, { "pf_backups", "lock" },
        { "pf_saves_before_update", "save" }, { "pf_sd_launcher", "folder" }, { "pf_deposit", "folder" }, { "pf_nup_split", "list" }, { "pf_share_files", "upload" }, { "pf_comm", "lock" }, { "pf_peer_key", "key" }, { "pf_peers", "list" }, { "pf_compression", "save" }, { "pf_connections", "server" },
        { "pf_prefetch", "folder" }, { "pf_screen_off", "eye" },
        { "pf_titledb", "shelf" }, { "pf_title_sources", "list" }, { "pf_nlib_api", "globe" },
        { "pf_popular_online", "bolt" }, { "pf_atlas_pictures", "globe" }, { "pf_atlas_data", "calendar" }, { "pf_not_interested", "eye" },
        { "pf_log_open", "file" }, { "pf_log_level", "activity" }, { "pf_log_max_kb", "save" }, { "pf_log_keep_files", "folder" },
        { "pf_logs_keep", "folder" }, { "pf_logs_keep_days", "calendar" }, { "pf_logs_keep_mb", "save" } });
    this->list.apply(lines);
}

PreferencesTab::~PreferencesTab()
{
    component_flow::changes().unlisten(this->component_listener);
    titledb_flow::unlisten(this->titledb_listener);
    popular_flow::unlisten(this->atlas_listener);
}

// The day Atlas' newest popular.json was made, or that a fetch is going on.
void PreferencesTab::show_atlas()
{
    const auto status = popular_flow::status();
    atlas_data->setDetailText(popular_flow::fetching() ? "pulka/titledb/atlas_updating"_i18n
                              : status.front().second.empty() ? "pulka/titledb/atlas_unread"_i18n : status.front().second);
}

void PreferencesTab::show_titledb()
{
    const titledb_flow::Status& st = titledb_flow::status();
    std::string                 line;
    if (st.running)
        line = st.total ? aurore::getStr("pulka/titledb/fetching", (int)(100 * st.done / st.total)) : "pulka/titledb/checking"_i18n;
    else if (!st.open) line = "pulka/titledb/reading"_i18n;
    else if (st.sources.empty()) line = "pulka/titledb/none"_i18n;
    else line = aurore::getStr("pulka/titledb/count", titles_known());
    titledb->setDetailText(line);
    const auto& sources = config::get().title_sources;
    title_sources->setDetailText(sources.empty()       ? "pulka/titledb/no_sources"_i18n
                                 : sources.size() == 1 ? source_name(sources.front())
                                                       : aurore::getStr("pulka/titledb/sources_count", sources.size()));
}

void PreferencesTab::titledb_sheet()
{
    using Choice = ui::Choice;
    const titledb_flow::Status& st = titledb_flow::status();
    std::vector<Choice>         lines;
    if (st.running)
        lines.emplace_back("pulka/titledb/stop"_i18n, []() { titledb_flow::stop(); }, "stop");
    else if (!config::get().title_sources.empty())
        lines.emplace_back(st.sources.empty() ? "pulka/titledb/download"_i18n : "pulka/titledb/update"_i18n, []() {
            if (ui::refuse_read_only()) return;
            titledb_flow::update();
        }, "download");
    lines.emplace_back("pulka/titledb/sources"_i18n, ui::guarded(this->alive, [this]() { this->sources_sheet(); }), "list");
    std::string text = "pulka/titledb/info"_i18n;
    for (const titledb::State& s : st.sources) text += "\n" + state_line(s);
    if (!st.error.empty()) text += "\n" + aurore::getStr("pulka/titledb/failed", st.error);
    ui::pick_actions("pulka/titledb/row"_i18n, lines, text);
}

void PreferencesTab::sources_sheet()
{
    using Choice = ui::Choice;
    const auto&         sources = config::get().title_sources;
    std::vector<Choice> lines;
    for (size_t i = 0; i < sources.size(); i++)
        lines.emplace_back(source_name(sources[i]), ui::guarded(this->alive, [this, i]() { this->source_sheet(i); }), "server",
                           std::format("{}", i + 1));
    if (sources.size() < config::MAX_TITLE_SOURCES)
        lines.emplace_back("pulka/titledb/add"_i18n, ui::guarded(this->alive, [this]() {
            if (ui::refuse_read_only()) return;
            ui::prompt_text("pulka/titledb/add_header"_i18n, "https://", 512, ui::guarded(this->alive, [this](const std::string& url) {
                auto& urls = config::get().title_sources;
                if (!url.starts_with("https://") || url.size() <= 8) return ui::refuse("pulka/titledb/not_https"_i18n);
                if (std::ranges::contains(urls, url)) return ui::refuse("pulka/titledb/duplicate"_i18n);
                if (urls.size() >= config::MAX_TITLE_SOURCES) return;
                urls.push_back(url);
                save_sources();
                this->show_titledb();
                ui::notify("pulka/titledb/added"_i18n, ui::Toast::Done);
            }));
        }), "plus");
    // A default source removed: offered back.
    for (const char* d : config::DEFAULT_TITLE_SOURCES)
        if (!std::ranges::contains(sources, d) && sources.size() < config::MAX_TITLE_SOURCES)
            lines.emplace_back(aurore::getStr("pulka/titledb/restore", source_name(d)), ui::guarded(this->alive, [this, d]() {
                if (ui::refuse_read_only()) return;
                auto& urls = config::get().title_sources;
                if (std::ranges::contains(urls, d) || urls.size() >= config::MAX_TITLE_SOURCES) return;
                urls.emplace_back(d);
                save_sources();
                this->show_titledb();
            }), "restore");
    ui::pick_actions("pulka/titledb/sources"_i18n, lines, "pulka/titledb/sources_info"_i18n);
}

void PreferencesTab::source_sheet(size_t index)
{
    using Choice = ui::Choice;
    const auto& sources = config::get().title_sources;
    if (index >= sources.size()) return;
    const std::string   url = sources[index];
    // After a change: the list again, as it now stands.
    auto moved = [this](std::vector<std::string> next) {
        klog::info("prefs", "title sources: {} -> {} address(es)", config::get().title_sources.size(), next.size());
        config::get().title_sources = std::move(next);
        save_sources();
        this->show_titledb();
    };
    std::vector<Choice> lines;
    if (index > 0)
        lines.emplace_back("pulka/titledb/up"_i18n, ui::guarded(this->alive, [url, moved]() {
            if (ui::refuse_read_only()) return;
            auto       urls = config::get().title_sources;
            const auto it = std::find(urls.begin(), urls.end(), url);
            if (it == urls.end() || it == urls.begin()) return;
            std::iter_swap(it, it - 1);
            moved(urls);
        }), "caret-up");
    if (index + 1 < sources.size())
        lines.emplace_back("pulka/titledb/down"_i18n, ui::guarded(this->alive, [url, moved]() {
            if (ui::refuse_read_only()) return;
            auto       urls = config::get().title_sources;
            const auto it = std::find(urls.begin(), urls.end(), url);
            if (it == urls.end() || it + 1 == urls.end()) return;
            std::iter_swap(it, it + 1);
            moved(urls);
        }), "caret-down");
    // Asked first: its packs go from the SD card.
    lines.emplace_back("pulka/titledb/remove"_i18n, ui::guarded(this->alive, [this, url, moved]() {
        if (ui::refuse_read_only()) return;
        ui::confirm_danger(aurore::getStr("pulka/titledb/remove_body", source_name(url)), "pulka/titledb/remove"_i18n,
                           ui::guarded(this->alive, [url, moved]() {
                               auto urls = config::get().title_sources;
                               std::erase(urls, url);
                               moved(urls);
                           }));
    }), "trash", "", "", Choice::Tone::DANGER);
    std::string text = url;
    for (const titledb::State& s : titledb_flow::status().sources)
        if (s.url == url) text += "\n" + state_line(s);
    ui::pick_actions(source_name(url), lines, text);
}

// What the sharing line says: what this console holds for the others, while
// it shares.
void PreferencesTab::show_agent()
{
    const char* color = "cadran/text2";
    if (const auto* e = component_flow::find("agent")) agent->setDetailText(component_flow::summary(*e, &color));
    agent->detail->setThemeColor("textColor", color);
}

void PreferencesTab::show_agent_ntp()
{
    const std::string host = ntp_pick::current_server();
    klog::verbose("prefs", "agent time server shown: {}", host);
    agent_ntp->setDetailText(host);
}

void PreferencesTab::show_link_conf()
{
    const char* color = "cadran/text2";
    link_conf->setDetailText(LinkConfActivity::summary(&color));
    link_conf->detail->setThemeColor("textColor", color);
}

void PreferencesTab::show_account()
{
    std::string names;
    for (const lantern_kit::Server& s : lantern_kit::load_servers())
        if (!s.uid.empty()) names += (names.empty() ? "" : ", ") + s.name;
    klog::verbose("prefs", "account row: {}", names.empty() ? "no server signed in to" : "shown");
    account->setDetailText(names);
    account->setVisibility(names.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
}

void PreferencesTab::show_backups()
{
    const std::vector<lantern_kit::Server> servers = server_backup_flow::offering();
    const bool    again = std::ranges::any_of(servers, server_backup_flow::again);
    const int64_t last  = server_backup_flow::last();
    const auto    shown = servers.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE;
    klog::verbose("prefs", "backups row: {} server(s), to sign in again {}, last {}", servers.size(), again, last);
    backups->setDetailText(again ? kit_text::str("account/again") : last ? server_card::ago(last) : "");
    backups->detail->setThemeColor("textColor", again ? "cadran/amber" : "cadran/text2");
    backups->setVisibility(shown);
    backups_note->setVisibility(shown);
}

void PreferencesTab::show_sharing()
{
    const std::vector<lantern_kit::Server> servers = server_sharing_flow::offering();
    const bool again = std::ranges::any_of(servers, server_sharing_flow::again);
    sharing->setDetailText(again ? kit_text::str("account/again") : "");
    sharing->detail->setThemeColor("textColor", again ? "cadran/amber" : "cadran/text2");
    sharing->setVisibility(servers.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
}

void PreferencesTab::show_share()
{
    const std::string key    = peer_flow::identity();
    const size_t      pinned = peer_flow::pinned().size();
    peer_key->setDetailText(key);
    peer_key->setVisibility(key.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    peers->setDetailText(pinned ? std::to_string(pinned) : "pulka/peers/none"_i18n);
    // The line that says why nothing goes from one console to another, there only while the parental controls refuse it.
    const free_comm::State state = free_comm::now();
    const bool             open  = free_comm::allows(state);
    comm->setVisibility(open ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    if (!open)
        comm->setDetailText(state == free_comm::State::unreadable ? "pulka/peers/paused_unreadable"_i18n : "pulka/peers/paused_restricted"_i18n);
    if (!config::get().share_files) {
        share_files->setDetailText("");
        return;
    }
    if (!open) return;
    if (!peer_flow::sharing()) {
        share_files->setDetailText("pulka/downloads/share_failed"_i18n);
        return;
    }
    const size_t held = peer_flow::held_count();
    const std::string text = held == 0 ? "pulka/downloads/share_none"_i18n : aurore::getStr("pulka/downloads/share_held", held);
    share_files->setDetailText(text);
    // Who answers on the network: added when somebody does.
    peer_flow::count_nearby(ui::guarded(this->alive, [this, text](size_t n) {
        if (n > 0 && config::get().share_files)
            share_files->setDetailText(text + " · " + aurore::getStr("pulka/downloads/share_peers", n));
    }));
}

void PreferencesTab::show_peers()
{
    std::vector<ui::Choice> lines;
    for (const auto& [uid, peer] : peer_flow::pinned())
        lines.emplace_back(peer.name.empty() ? uid.substr(0, 8) : peer.name, ui::guarded(this->alive, [this, uid]() { this->peer_sheet(uid); }), "server",
                           peer.pin.spki ? peer_flow::fingerprint(*peer.pin.spki) : "pulka/peers/plain"_i18n);
    klog::debug("prefs", "trusted consoles: {} listed", lines.size());
    if (lines.empty()) {
        ui::info("pulka/peers/none_info"_i18n);
        return;
    }
    ui::pick_actions("pulka/peers/row"_i18n, lines, "pulka/peers/info"_i18n);
}

void PreferencesTab::peer_sheet(const std::string& uid)
{
    const auto all = peer_flow::pinned();
    const auto it  = all.find(uid);
    if (it == all.end()) return;
    const lantern_app::PinnedPeer& peer = it->second;
    const std::string              name = peer.name.empty() ? uid.substr(0, 8) : peer.name;
    std::string text = peer.pin.spki ? peer_flow::fingerprint(*peer.pin.spki) : "pulka/peers/plain"_i18n;
    if (peer.since > 0) text += "\n" + aurore::getStr("pulka/peers/since", date::local_time((std::time_t)peer.since, "%Y-%m-%d"));
    std::vector<ui::Choice> lines;
    lines.emplace_back("pulka/peers/forget"_i18n, ui::guarded(this->alive, [this, uid, name]() {
        if (ui::refuse_read_only()) return;
        ui::confirm_danger(aurore::getStr("pulka/peers/forget_body", name), "pulka/peers/forget"_i18n, ui::guarded(this->alive, [this, uid]() {
            klog::info("prefs", "a trusted console is forgotten");
            if (!peer_flow::forget(uid)) ui::error("pulka/peers/forget_failed"_i18n);
            this->show_share();
        }));
    }), "trash", "", "", ui::Choice::Tone::DANGER);
    ui::pick_actions(name, lines, text);
}

void PreferencesTab::refresh()
{
    perf::Timed timed("Preferences refresh");   // the diagnostic report's timings
    const auto& cfg = config::get();
    look.refresh();
    start_tab->setDetailText(tab_name(config::START_TABS[index_of(config::START_TABS, cfg.start_tab)]));
    for (auto [cell, tab] : { std::pair{ tab_library, "library" }, { tab_catalogue, "catalogue" }, { tab_downloads, "downloads" }, { tab_about, "about" } })
        cell->setOn(!sidebar_logic::is_hidden(cfg.hidden_tabs, tab), false);
    link_publish->setOn(cfg.link_publish, false);
    this->show_agent();
    this->show_agent_ntp();
    this->show_link_conf();
    this->show_account();
    this->show_backups();
    this->show_sharing();
    saves_before_update->setOn(cfg.saves_before_update, false);
    sd_launcher->setOn(cfg.sd_launcher, false);
    deposit->setDetailText(lantern_app::resolve_deposit(cfg.deposit_dir, sys_capable(SysCap_Installer)));
    nup_split->setDetailText(nup_split_label(cfg.nup_split));
    // A platform that cannot install (kit core/capabilities) places files for a launcher whatever the
    // setting says, and has no compression: those two rows would only mislead.
    sd_launcher->setVisibility(sys_capable(SysCap_Installer) ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    compression->setVisibility(sys_capable(SysCap_Installer) && sys_capable(SysCap_Compression) ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    share_files->setOn(cfg.share_files, false);
    compression->setOn(cfg.compression, false);
    this->show_share();
    connections->setDetailText(std::to_string(cfg.connections));
    prefetch->setDetailText(prefetch_text(cfg.prefetch));
    screen_off->setDetailText(screen_off_text(cfg.screen_off_minutes));
    log_level->setDetailText(log_prefs_flow::level_label(log_prefs_flow::level_index()));
    log_max_kb->setDetailText(log_prefs_flow::size_text(cfg.log_max_kb));
    log_keep_files->setDetailText(std::to_string(cfg.log_keep_files));
    logs_keep->setDetailText(logs_keep_text(cfg.logs_keep));
    logs_keep_days->setDetailText(logs_days_text(cfg.logs_keep_days));
    logs_keep_mb->setDetailText(logs_mb_text(cfg.logs_keep_mb));
    nlib_api->setOn(cfg.nlib_api, false);
    popular_online->setOn(cfg.popular_online, false);
    atlas_pictures->setOn(cfg.atlas_pictures, false);
    const size_t put_away = not_interested::games().size();
    not_interested->setDetailText(!put_away      ? "pulka/not_interested/none"_i18n
                                  : put_away == 1 ? "pulka/installed/count_one"_i18n
                                                  : aurore::getStr("pulka/installed/count", put_away));
    this->show_titledb();
    this->show_atlas();
    this->list.sync();
    download_flow::show_pill();
}

aurore::View* PreferencesTab::create()
{
    return new PreferencesTab();
}
