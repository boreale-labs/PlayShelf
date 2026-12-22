// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/journal_exports.hpp"

#include <filesystem>
#include <format>
#include <system_error>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace journal_exports
{

size_t move(const std::string& from, const std::string& to)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::is_directory(from, ec)) {
        klog::verbose("export", "no {}: no journal to move", from);
        return 0;
    }
    size_t moved = 0;
    for (const std::string& name : paths::list_files(from, ".txt")) {
        if (!name.starts_with("journal-")) continue;
        if (!paths::ensure_dir(to)) {
            klog::error("export", "{} not created: the journals stay in {}", to, from);
            return moved;
        }
        const std::string stem = name.substr(0, name.size() - 4);
        fs::path          target = fs::path(to) / name;
        for (int n = 1; fs::exists(target, ec); n++) target = fs::path(to) / std::format("{}.{}.txt", stem, n);
        fs::rename(fs::path(from) / name, target, ec);
        if (ec) {
            klog::warn("export", "{} not moved to {}: {}", name, to, ec.message());
            continue;
        }
        klog::debug("export", "{} moved to {}", name, target.string());
        moved++;
    }
    // Only an empty folder goes.
    const bool gone = fs::remove(from, ec);
    klog::info("export", "{} exported journal(s) moved to {}, {} {}", moved, to, from, gone ? "removed" : "kept: not empty");
    return moved;
}

}   // namespace journal_exports
