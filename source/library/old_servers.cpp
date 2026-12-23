// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/old_servers.hpp"

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace library
{

std::string old_servers_carried(const std::string& text)
{
    using json = nlohmann::json;
    json root = json::parse(text, nullptr, false);
    if (!root.is_object()) return "";
    const auto servers = root.find("servers");
    if (servers == root.end() || !servers->is_array()) return "";
    // None at all in the oldest ones.
    if (const auto schema = root.find("schema"); schema != root.end() && *schema != 1) return "";
    for (json& s : *servers)
        if (s.is_object())
            for (const char* gone : { "format", "username", "password", "pin", "uid" }) s.erase(gone);
    root["schema"] = 2;
    return root.dump(2, ' ', false, json::error_handler_t::replace) + "\n";
}

bool carry_old_servers(const std::string& path)
{
    std::string text, why;
    if (!paths::read_file(path, text)) return false;
    const std::string carried = old_servers_carried(text);
    if (carried.empty()) return false;
    if (!paths::atomic_write(path, carried, &why)) {
        klog::warn("library", "servers.json: schema 1 file, not written again: {}", why);
        return false;
    }
    klog::info("library", "servers.json: schema 1 file, written again as schema 2");
    return true;
}

}   // namespace library
