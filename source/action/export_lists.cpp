// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/export_lists.hpp"

#include <functional>
#include <map>
#include <string>
#include <utility>

#include <aurore.hpp>

#include "action/export_flow.hpp"
#include "action/homebrew_flow.hpp"
#include "action/insights.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace export_lists
{

namespace
{
using export_logic::Words;
using Make = std::function<table_export::Table(const Words&)>;

// Each column's header, by its key (export_logic): those the app says elsewhere are not said again.
const std::pair<const char*, const char*> HEADERS[] = {
    { "name", "playshelf/library/name" },
    { "title_id", "playshelf/game/title_id" },
    { "id", "playshelf/export/columns/id" },
    { "version", "playshelf/export/columns/version" },
    { "available_version", "playshelf/export/columns/available_version" },
    { "update_available", "playshelf/export/columns/update_available" },
    { "dlcs", "playshelf/game/size_dlcs" },
    { "dlcs_missing", "playshelf/export/columns/dlcs_missing" },
    { "size_mb", "playshelf/export/columns/size_mb" },
    { "play_min", "playshelf/export/columns/play_min" },
    { "last_played", "playshelf/game/last_played" },
    { "kind", "playshelf/export/columns/kind" },
    { "count", "playshelf/export/columns/count" },
    { "installed", "playshelf/library/installed" },
    { "on_server", "playshelf/export/columns/on_server" },
};

// A list the user may export.
struct List
{
    std::string label;
    const char* what;   // for the log
    const char* stem;   // the file's name, before its date
    Make        make;
};

// The format asked, then the file. The words are read now, on the UI thread: the table is made off it.
void save(const List& list)
{
    Words words;
    words.title    = "PlayShelf — " + list.label;
    words.subtitle = aurore::getStr("playshelf/export/subtitle", ui::now_stamp());
    words.sheet    = list.label;
    words.yes      = "playshelf/game/yes"_i18n;
    words.no       = "playshelf/export/no"_i18n;
    words.update   = "playshelf/export/update"_i18n;
    words.dlc      = "playshelf/game/size_dlcs"_i18n;
    std::map<std::string, std::string> headers;
    for (const auto& [key, text] : HEADERS) headers[key] = aurore::getStr(text);
    words.column = [headers = std::move(headers)](const std::string& key) { return headers.at(key); };
    export_flow::choose_made(list.what, list.stem, [words = std::move(words), make = list.make](table_export::Format format) {
        const table_export::Table t = make(export_logic::words_for(format, words));
        klog::debug("export", "table made: {} row(s), {} column(s)", t.rows.size(), t.columns.size());
        return export_flow::Made{ .content = table_export::render(t, format), .nothing = {}, .error = {} };
    });
}

// What the console's games lack: what the servers have first, then the updates none has yet.
std::vector<export_logic::ToGet> to_get(const insights::Snapshot& s)
{
    std::vector<export_logic::ToGet> rows;
    if (const auto installed = library_flow::installed())
        for (const insights::Pick& p : s.to_get)
            export_logic::add_to_get(rows, insights::name_of(p.title().id), p.title(), p.data->fetch.catalog,
                                     library::state_of(p.title(), p.data->fetch.catalog, *installed));
    for (const insights::Missing& m : s.missing)
        rows.push_back({ .name = m.name, .id = m.id, .version = std::to_string(m.newest), .dlc = false, .count = 0, .on_server = false });
    return rows;
}
}   // namespace

void choose(std::vector<export_logic::Game> shown)
{
    std::vector<List> lists;
    const size_t      games = shown.size();
    if (!shown.empty())
        lists.push_back({ "playshelf/tabs/library"_i18n, "export library", "library",
                          [shown = std::move(shown)](const Words& w) { return export_logic::library_table(shown, w); } });
    size_t missing = 0, wished = 0;
    if (const auto s = insights::now()) {
        std::vector<export_logic::ToGet> rows = to_get(*s);
        missing = rows.size();
        if (!rows.empty())
            lists.push_back({ "playshelf/export/to_get"_i18n, "export to get", "to_get",
                              [rows = std::move(rows)](const Words& w) { return export_logic::to_get_table(rows, w); } });
        std::vector<export_logic::Wish> wishes;
        for (const insights::Wished& w : s->wished)
            wishes.push_back({ .name = w.name, .id = w.id, .installed = w.installed, .on_server = w.found.data != nullptr });
        wished = wishes.size();
        if (!wishes.empty())
            lists.push_back({ "playshelf/home/wishlist"_i18n, "export wishlist", "wishlist",
                              [wishes = std::move(wishes)](const Words& w) { return export_logic::wishlist_table(wishes, w); } });
    }
    klog::info("export", "lists offered: {} game(s) shown, {} line(s) to get, {} wished", games, missing, wished);
    if (lists.empty()) {
        ui::notify("playshelf/export/nothing"_i18n);
        return;
    }
    std::vector<std::string> labels;
    for (const List& l : lists) labels.push_back(l.label);
    ui::pick("playshelf/export/what"_i18n, labels, 0, [lists = std::move(lists)](int index) {
        klog::info("export", "{} chosen", lists[(size_t)index].what);
        save(lists[(size_t)index]);
    });
}

void homebrew()
{
    const auto read = homebrew_flow::loaded();
    std::vector<export_logic::Homebrew> rows = export_logic::homebrew_rows(homebrew_flow::book().all(), read ? &read->list : nullptr);
    klog::info("export", "homebrew: {} installed, a catalogue read {}", rows.size(), read != nullptr);
    if (rows.empty()) {
        ui::notify("playshelf/export/nothing"_i18n);
        return;
    }
    save({ "playshelf/export/homebrew"_i18n, "export homebrew", "homebrew",
           [rows = std::move(rows)](const Words& w) { return export_logic::homebrew_table(rows, w); } });
}

}   // namespace export_lists
