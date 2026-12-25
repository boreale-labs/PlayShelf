// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_lantern_second.hpp"

#include <atomic>
#include <algorithm>
#include <array>
#include <string_view>

#include <aurore/extern/nlohmann/json.hpp>

#include "core/sim_env.h"

namespace sim_lantern::second
{
namespace
{
enum class Who { Both, First, Second };

// The packages of tools/web_demo_games.json's games that one server alone has, by their id in /apps.
bool is(std::string_view id, std::initializer_list<std::string_view> of) { return std::ranges::find(of, id) != of.end(); }

Who who_has(const std::string& id)
{
    if (is(id, { "0100DE0000010800-131072", "0100DE0000011002-0",                      // Starlight Garden: its newest update, its second add-on
                 "0100DE0000051001-0", "0100DE0000051002-0",                           // Moss & Mortar: its add-ons
                 "0100DE0000070800-65536",                                             // Orbit Kitchen: its update
                 "0100DE0000080000-0" }))                                              // The Quiet Lighthouse
        return Who::Second;
    if (is(id, { "0100DE0000010000-0", "0100DE0000010800-65536", "0100DE0000060000-0" })) return Who::Both;   // Starlight Garden, Pixel Parade
    return Who::First;
}

std::string_view mode()
{
    const char* value = sim_env("PULKA_SIM_SERVERS");
    return value ? value : "";
}

std::string kept(const std::string& apps, Who other)
{
    auto doc = nlohmann::json::parse(apps, nullptr, false);
    if (!doc.is_object() || !doc.contains("items")) return apps;
    nlohmann::json items = nlohmann::json::array();
    for (const auto& item : doc["items"])
        if (who_has(item.value("id", std::string())) != other) items.push_back(item);
    doc["items"] = std::move(items);
    return doc.dump();
}
}   // namespace

bool there()
{
    return mode() == "2" || down() || slow() || first_slow();
}

bool down() { return mode() == "down"; }

bool slow() { return mode() == "slow"; }

bool first_slow() { return mode() == "late"; }

namespace
{
std::atomic<long long> s_given{ 0 };

long long cut_at() { return sim_env_int("PULKA_SIM_CUT", 0, 0, 1000000000); }
}   // namespace

bool first_gone() { return cut_at() > 0 && s_given >= cut_at(); }

bool first_gives(size_t count)
{
    if (!cut_at()) return true;
    if (first_gone()) return false;
    s_given += (long long)count;
    return true;
}

std::string first_apps(const std::string& apps) { return kept(apps, Who::Second); }

std::string apps(const std::string& apps) { return kept(apps, Who::First); }

std::string handshake(const std::string& first)
{
    auto doc = nlohmann::json::parse(first, nullptr, false);
    if (!doc.is_object()) return first;
    doc["uid"] = UID;
    doc["name"] = "Friends' shelf";
    for (const char* key : { "motd", "about" }) doc.erase(key);
    doc["account"] = { { "name", "Noor" }, { "state", "active" }, { "scopes", { "library" } } };
    for (auto& [name, version] : doc["features"].items()) version = name == "library" || name == "titles" || name == "homebrew" ? 1 : 0;
    return doc.dump();
}

}   // namespace sim_lantern::second
