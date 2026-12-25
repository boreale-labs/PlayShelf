// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/export_logic.hpp"

#include <utility>

#include "util/title_id.hpp"

namespace export_logic
{

namespace
{
constexpr uint64_t MB = 1024 * 1024;   // as the app shows sizes (library_flow::size_text)

table_export::Table table(const Words& words, const std::vector<std::pair<const char*, bool>>& columns)
{
    table_export::Table t;
    t.title    = words.title;
    t.subtitle = words.subtitle;
    t.sheet    = words.sheet;
    for (const auto& [key, numeric] : columns) t.columns.push_back({ key, words.column(key), numeric });
    return t;
}

// Whole MB, rounded up: a small game is not 0.
std::string megabytes(uint64_t bytes)
{
    return bytes ? std::to_string(bytes / MB + (bytes % MB ? 1 : 0)) : "";
}

// Whole minutes, rounded as PlayGuard's Activity export does.
std::string minutes(const std::optional<uint64_t>& seconds)
{
    return seconds ? std::to_string((*seconds + 30) / 60) : "";
}
}   // namespace

Words words_for(table_export::Format format, Words words)
{
    if (format != table_export::Format::Json) return words;
    words.yes    = "yes";
    words.no     = "no";
    words.update = "update";
    words.dlc    = "dlc";
    return words;
}

table_export::Table library_table(const std::vector<Game>& games, const Words& words)
{
    table_export::Table t = table(words, { { "name", false }, { "title_id", false }, { "version", false }, { "update_available", false },
                                           { "dlcs", true }, { "dlcs_missing", true }, { "size_mb", true }, { "play_min", true },
                                           { "last_played", false } });
    for (const Game& g : games)
        t.rows.push_back({ g.name, title_id::text(g.id), g.version, !g.listed ? "" : g.update_available ? words.yes : words.no,
                           std::to_string(g.dlcs), g.listed ? std::to_string(g.dlcs_missing) : "", megabytes(g.size), minutes(g.play_s),
                           g.last_played });
    return t;
}

void add_to_get(std::vector<ToGet>& rows, const std::string& name, const library::Title& title, const library::Catalog& catalog,
                const library::TitleState& state)
{
    if (state.update_available && !title.updates.empty()) {
        const library::Item& newest = catalog.items[title.updates.front()];   // newest first
        rows.push_back({ .name = name, .id = title.id,
                         .version = newest.version_name.empty() ? std::to_string(newest.version) : newest.version_name,
                         .dlc = false, .count = 0, .on_server = true });
    }
    if (state.dlcs_missing)
        rows.push_back({ .name = name, .id = title.id, .version = "", .dlc = true, .count = state.dlcs_missing, .on_server = true });
}

table_export::Table to_get_table(const std::vector<ToGet>& rows, const Words& words)
{
    table_export::Table t = table(words, { { "name", false }, { "title_id", false }, { "kind", false }, { "version", false },
                                           { "count", true }, { "on_server", false } });
    for (const ToGet& r : rows)
        t.rows.push_back({ r.name, title_id::text(r.id), r.dlc ? words.dlc : words.update, r.version,
                           r.dlc ? std::to_string(r.count) : "", r.on_server ? words.yes : words.no });
    return t;
}

table_export::Table wishlist_table(const std::vector<Wish>& wishes, const Words& words)
{
    table_export::Table t = table(words, { { "name", false }, { "title_id", false }, { "installed", false }, { "on_server", false } });
    for (const Wish& w : wishes)
        t.rows.push_back({ w.name, title_id::text(w.id), w.installed ? words.yes : words.no, w.on_server ? words.yes : words.no });
    return t;
}

std::vector<Homebrew> homebrew_rows(const std::map<std::string, homebrew::Record>& installed, const lantern_app::HomebrewList* list,
                                    const std::map<std::string, std::string>& of_sources)
{
    std::map<std::string, const lantern_app::HomebrewItem*> known;
    if (list)
        for (const lantern_app::HomebrewItem& item : list->items) known.emplace(std::string(item.entry.id), &item);
    std::vector<Homebrew> rows;
    for (const auto& [key, record] : installed) {
        Homebrew h{ .name = record.name.empty() ? record.id : record.name, .id = record.id, .version = record.pending ? "" : record.version, .available = "" };
        if (!record.source.empty()) {
            if (const auto it = of_sources.find(key); it != of_sources.end()) h.available = it->second;
        } else if (const auto it = known.find(record.id); it != known.end()) {
            if (!it->second->name.empty()) h.name = it->second->name;
            h.available = it->second->version;
        }
        rows.push_back(std::move(h));
    }
    library::sort_folded(rows, [](const Homebrew& h) { return h.name; });
    return rows;
}

table_export::Table homebrew_table(const std::vector<Homebrew>& rows, const Words& words)
{
    table_export::Table t = table(words, { { "name", false }, { "id", false }, { "version", false }, { "available_version", false } });
    for (const Homebrew& h : rows) t.rows.push_back({ h.name, h.id, h.version, h.available });
    return t;
}

}   // namespace export_logic
