// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/bivouac_moved.hpp"

#include <algorithm>
#include <filesystem>
#include <system_error>

#include "homebrew/install.hpp"
#include "homebrew/sources.hpp"
#include "util/http_cache.hpp"
#include "util/klog.hpp"
#include "util/shared_json.hpp"

namespace bivouac_moved
{

namespace
{
namespace fs = std::filesystem;

size_t carry_line(const std::string& path)
{
    shared_json::File file = shared_json::read(path, homebrew::Sources::SCHEMA);
    const auto        list = file.root.find("sources");
    if (list == file.root.end() || !list->is_array()) return 0;
    const auto at = [](const char* address) {
        return [address](const nlohmann::json& one) { return one.is_object() && json_util::string_at(one, "address") == address; };
    };
    const auto former = std::ranges::find_if(*list, at(FORMER));
    if (former == list->end()) return 0;
    if (const auto now = std::ranges::find_if(*list, at(open_source::BIVOUAC)); now == list->end()) {
        (*former)["address"] = open_source::BIVOUAC;
    } else {
        // Both: an earlier build ran in between. Turned off in either, it was by the user.
        if (former->contains("on") && !json_util::flag_at(*former, "on")) (*now)["on"] = false;
        list->erase(former);
    }
    std::string why;
    if (shared_json::write(path, file, homebrew::Sources::SCHEMA, &why)) return 1;
    klog::warn("sources", "Bivouac's new address not written to sources.json: {}", why);
    return 0;
}

size_t carry_records(const std::string& path)
{
    homebrew::Book book;
    if (!book.load(path) || book.newer) return 0;
    const auto theirs = (size_t)std::ranges::count_if(book.all(), [](const auto& one) { return one.second.source == FORMER; });
    if (!theirs) return 0;
    book.source_moved(FORMER, open_source::BIVOUAC);
    return book.save(path) ? theirs : 0;
}

size_t carry_copies(const std::string& cache_dir)
{
    std::error_code ec;
    fs::remove(cache_dir + "/http/" + http_cache::file_name(FORMER, false), ec);
    const std::string from = homebrew::copies_dir(cache_dir, FORMER), to = homebrew::copies_dir(cache_dir, open_source::BIVOUAC);
    if (!fs::is_directory(from, ec)) return 0;
    if (!fs::exists(to, ec)) {
        fs::rename(from, to, ec);
        if (!ec) return 1;
        klog::warn("sources", "Bivouac's last copy not moved, it is read again: {}", ec.message());
    }
    fs::remove_all(from, ec);
    return 0;
}
}   // namespace

size_t carry(const std::string& data_dir, const std::string& cache_dir)
{
    const size_t lines = carry_line(data_dir + "/sources.json"), records = carry_records(data_dir + "/homebrew.json"), copies = carry_copies(cache_dir);
    klog::info("sources", "Bivouac's new address: {} source, {} installed homebrew and {} copy followed", lines, records, copies);
    return lines + records + copies;
}

}   // namespace bivouac_moved
