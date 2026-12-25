// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/export_lists.hpp"

#include <functional>
#include <map>
#include <string>
#include <utility>

#include <aurore.hpp>

#include "action/export_flow.hpp"
#include "action/homebrew_flow.hpp"
#include "action/source_flow.hpp"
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
    { "name", "pulka/library/name" },
    { "title_id", "pulka/game/title_id" },
    { "id", "pulka/export/columns/id" },
    { "version", "pulka/export/columns/version" },
    { "available_version", "pulka/export/columns/available_version" },
    { "update_available", "pulka/export/columns/update_available" },
    { "dlcs", "pulka/game/size_dlcs" },
    { "dlcs_missing", "pulka/export/columns/dlcs_missing" },
    { "size_mb", "pulka/export/columns/size_mb" },
    { "play_min", "pulka/export/columns/play_min" },
    { "last_played", "pulka/game/last_played" },
    { "kind", "pulka/export/columns/kind" },
    { "count", "pulka/export/columns/count" },
    { "installed", "pulka/library/installed" },
    { "on_server", "pulka/export/columns/on_server" },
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
    words.title    = "Pulka — " + list.label;
    words.subtitle = aurore::getStr("pulka/export/subtitle", ui::now_stamp());
    words.sheet    = list.label;
    words.yes      = "pulka/game/yes"_i18n;
    words.no       = "pulka/export/no"_i18n;
    words.update   = "pulka/export/update"_i18n;
    words.dlc      = "pulka/game/size_dlcs"_i18n;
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

export_logic::Game row_of(const installed_flow::Game& g, const std::string& name, const library::TitleState& state, bool listed)
{
    export_logic::Game row;
    row.name             = name;
    row.id               = g.game.id;
    row.version          = g.version.empty() ? std::to_string(library::running_version(g.game)) : g.version;
    row.listed           = listed;
    row.update_available = state.update_available;
    row.dlcs_missing     = state.dlcs_missing;
    row.dlcs             = g.game.dlcs.size();
    row.size             = g.size;
    if (g.play_known) row.play_s = g.play_s;
    if (g.last_played) row.last_played = ui::time_text(g.last_played);
    return row;
}

void choose(std::vector<export_logic::Game> shown)
{
    std::vector<List> lists;
    const size_t      games = shown.size();
    if (!shown.empty())
        lists.push_back({ "pulka/tabs/library"_i18n, "export library", "library",
                          [shown = std::move(shown)](const Words& w) { return export_logic::library_table(shown, w); } });
    size_t missing = 0, wished = 0;
    if (const auto s = insights::now()) {
        std::vector<export_logic::ToGet> rows = to_get(*s);
        missing = rows.size();
        if (!rows.empty())
            lists.push_back({ "pulka/export/to_get"_i18n, "export to get", "to_get",
                              [rows = std::move(rows)](const Words& w) { return export_logic::to_get_table(rows, w); } });
        std::vector<export_logic::Wish> wishes;
        for (const insights::Wished& w : s->wished)
            wishes.push_back({ .name = w.name, .id = w.id, .installed = w.installed, .on_server = w.found.data != nullptr });
        wished = wishes.size();
        if (!wishes.empty())
            lists.push_back({ "pulka/home/wishlist"_i18n, "export wishlist", "wishlist",
                              [wishes = std::move(wishes)](const Words& w) { return export_logic::wishlist_table(wishes, w); } });
    }
    klog::info("export", "lists offered: {} game(s) shown, {} line(s) to get, {} wished", games, missing, wished);
    if (lists.empty()) {
        ui::notify("pulka/export/nothing"_i18n);
        return;
    }
    std::vector<std::string> labels;
    for (const List& l : lists) labels.push_back(l.label);
    ui::pick("pulka/export/what"_i18n, labels, 0, [lists = std::move(lists)](int index) {
        klog::info("export", "{} chosen", lists[(size_t)index].what);
        save(lists[(size_t)index]);
    });
}

void homebrew()
{
    const auto read = homebrew_flow::loaded(homebrew_flow::paired());
    std::map<std::string, std::string> of_sources;
    for (const source_flow::Data& from : source_flow::read())
        for (const open_source::Row& row : from->rows) of_sources[homebrew::key_of(from->address, row.id)] = row.version;
    std::vector<export_logic::Homebrew> rows = export_logic::homebrew_rows(homebrew_flow::book().all(), read ? &read->list : nullptr, of_sources);
    klog::info("export", "homebrew: {} installed, a catalogue read {}", rows.size(), read != nullptr);
    if (rows.empty()) {
        ui::notify("pulka/export/nothing"_i18n);
        return;
    }
    save({ "pulka/export/homebrew"_i18n, "export homebrew", "homebrew",
           [rows = std::move(rows)](const Words& w) { return export_logic::homebrew_table(rows, w); } });
}

}   // namespace export_lists
