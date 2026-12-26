// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_lantern_second.hpp"

#include <atomic>
#include <algorithm>
#include <array>
#include <fstream>
#include <string_view>

#include <aurore/extern/nlohmann/json.hpp>

#include "core/sim_env.h"
#include "sim/sim_demo.hpp"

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
    if (together()) {   // tools/web_demo.cpp: Pixel Parade, a bigger one
        const auto big = nlohmann::json::parse(std::ifstream(sim_demo::dir() + "/lantern/together.json"), nullptr, false);
        for (auto& item : doc["items"])
            if (big.is_object() && item.value("id", std::string()) == big.value("id", std::string("-"))) item.update(big);
    }
    nlohmann::json items = nlohmann::json::array();
    for (const auto& item : doc["items"])
        if (who_has(item.value("id", std::string())) != other) items.push_back(item);
    doc["items"] = std::move(items);
    return doc.dump();
}
}   // namespace

bool there()
{
    return mode() == "2" || together() || down() || slow() || first_slow() || companion();
}

bool together() { return mode() == "together"; }

bool down() { return mode() == "down"; }

bool slow() { return mode() == "slow"; }

bool first_slow() { return mode() == "late"; }

bool companion() { return mode() == "companion" || mode() == "other"; }

const char* origin() { return companion() ? sim_demo::HOLIDAY_ORIGIN : sim_demo::SECOND_ORIGIN; }

namespace
{
constexpr const char* INVITATION = "R7WK-3NXD-V9QH-5TMB";
std::atomic<bool>     s_joined{ false };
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

bool joined() { return s_joined; }

void set_joined(bool joined) { s_joined = joined; }

std::string companions(const std::string& path)
{
    if (!companion()) return "";
    if (path == "/api/lantern/v1/companions")
        return nlohmann::json{ { "schema", 1 }, { "items", { { { "uid", UID }, { "name", "Holiday house" }, { "urls", { origin() } } } } } }.dump();
    if (path == std::string("/api/lantern/v1/companions/") + UID + "/invitation")
        return nlohmann::json{ { "schema", 1 }, { "uid", UID }, { "code", INVITATION }, { "scopes", { "library" } }, { "expires", "2099-01-01T00:00:00Z" } }.dump();
    return "";
}

std::string naming(const std::string& handshake)
{
    auto doc = nlohmann::json::parse(handshake, nullptr, false);
    if (!companion() || !doc.is_object()) return handshake;
    doc["features"]["companions"] = 1;
    return doc.dump();
}

std::string pairing(const std::string& path, const std::string& body)
{
    if (!companion()) return "";
    const std::string page = std::string(origin()) + "/pair";
    if (path.empty())
        return !body.contains(INVITATION) ? ""
                                          : nlohmann::json{ { "schema", 1 }, { "code", "HD7K-4QXN" }, { "verify", page }, { "verify_complete", page + "?code=HD7K-4QXN" },
                                                            { "poll", "/api/lantern/v1/pairing/p_holiday" }, { "interval", 1 }, { "expires", 600 } }.dump();
    return nlohmann::json{ { "schema", 1 }, { "token", TOKEN }, { "scopes", { "library" } }, { "bound", true } }.dump();
}

std::string first_apps(const std::string& apps) { return kept(apps, Who::Second); }

std::string apps(const std::string& apps) { return kept(apps, Who::First); }

std::string handshake(const std::string& first)
{
    auto doc = nlohmann::json::parse(first, nullptr, false);
    if (!doc.is_object()) return first;
    doc["uid"] = mode() == "other" ? "d0e0d0e0-0000-4000-8000-00000000d0e3" : UID;
    doc["name"] = companion() ? "Holiday house" : "Friends' shelf";
    for (const char* key : { "motd", "about" }) doc.erase(key);
    doc["account"] = { { "name", "Noor" }, { "state", "active" }, { "scopes", { "library" } } };
    for (auto& [name, version] : doc["features"].items()) version = name == "library" || name == "titles" || name == "homebrew" ? 1 : 0;
    if (companion()) doc["features"]["pairing"] = doc["features"]["signatures"] = 1;
    return doc.dump();
}

}   // namespace sim_lantern::second
