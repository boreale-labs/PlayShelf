// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_lantern_wishes.hpp"

#include <cstdlib>
#include <mutex>

#include <aurore/extern/nlohmann/json.hpp>
#include <lantern/sync.hpp>

#include "core/sim_env.h"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace sim_lantern::wishes
{

namespace
{
using nlohmann::json;

constexpr int64_t SKEW = 300;   // seconds a device's clock may be ahead

std::string mode()
{
    const char* m = sim_env("PULKA_SIM_WISHES");
    return m ? m : "";
}

std::string folder() { return paths::data_dir() + "/sim_lantern"; }

std::string utc(int64_t milliseconds)
{
    lantern::String out;
    lantern::format_sync_time(milliseconds, out);
    return std::string(std::string_view(out));
}

json wish(const char* title_id, const char* name, int64_t at, int rev)
{
    return { { "key", std::string("switch/") + title_id }, { "value", { { "platform", "switch" }, { "title_id", title_id }, { "name", name } } },
             { "updated", utc(at) }, { "rev", rev } };
}

// The list as another device of the account left it: a game of the server, one
// this console wishes for too, one that no server has.
json first_list(std::time_t now)
{
    const int64_t day = 24 * 3600 * 1000, at = (int64_t)now * 1000;
    return { { "generation", "g_1" }, { "rev", 3 },
             { "items", { wish("0100DE00001B0000", "Moonlit Meadows", at - 9 * day, 1), wish("0100DE0000150000", "Starhop Voyage", at - 2 * day, 2),
                          wish("0100DE0100010000", "Salt and Starlight", at - day, 3) } } };
}

json read(std::time_t now)
{
    std::string text;
    json        list = paths::read_file(folder() + "/wishes.json", text) ? json::parse(text, nullptr, false) : json();
    return list.is_object() && list.contains("items") ? list : first_list(now);
}

void keep(const json& list)
{
    std::string why;
    if (!paths::ensure_dir(folder()) || !paths::atomic_write(folder() + "/wishes.json", list.dump(2) + "\n", &why)) klog::warn("sim", "wishes.json not written: {}", why);
}

Answer problem(int status, const char* code) { return { status, json{ { "status", status }, { "code", code } }.dump() }; }

lantern::SyncItem item_of(const json& j)
{
    lantern::SyncItem item;
    item.key.assign(j.value("key", std::string()));
    item.updated.assign(j.value("updated", std::string()));
    if (j.value("deleted", false)) item.deleted = true;
    else item.value.assign(j.value("value", json::object()).dump());
    return item;
}

json answer_of(const json& list, const json& items)
{
    return { { "schema", 1 }, { "collection", "wishes" }, { "generation", list["generation"] }, { "rev", list["rev"] }, { "next", nullptr }, { "items", items } };
}

// By the protocol's rule, item by item (§ 20.4).
Answer merge(json list, const json& asked, std::time_t now)
{
    if (!asked.is_object() || !asked.contains("items")) return problem(400, "invalid");
    if (asked.value("generation", std::string()) != list.value("generation", std::string())) return problem(409, "conflict");
    json kept = json::array();
    for (json sent : asked["items"]) {
        json* have = nullptr;
        for (json& one : list["items"])
            if (one.value("key", std::string()) == sent.value("key", std::string())) have = &one;
        const lantern::SyncItem now_there = have ? item_of(*have) : lantern::SyncItem(), wanted = item_of(sent);
        const auto merged = lantern::sync_merge(have ? &now_there : nullptr, wanted, (int64_t)now * 1000, SKEW);
        if (!merged) return problem(400, "invalid");
        if (merged->replaced) {
            const int rev = list.value("rev", 0) + 1;
            list["rev"]     = rev;
            sent["rev"]     = rev;
            sent["updated"] = utc(merged->updated);
            if (have) *have = sent;
            else list["items"].push_back(sent);
            kept.push_back(sent);
        } else {
            kept.push_back(*have);
        }
    }
    keep(list);
    return { 200, answer_of(list, kept).dump() };
}
}   // namespace

bool offered() { return !mode().empty(); }
bool old() { return mode() == "old"; }

std::string handshake(const std::string& text, bool may)
{
    auto doc = json::parse(text, nullptr, false);
    if (!doc.is_object() || !offered() || !may) return text;
    doc["features"]["sync"] = 1;
    doc["account"]["scopes"].push_back("sync.read");
    doc["account"]["scopes"].push_back("sync.write");
    doc["limits"]["sync_items"] = 1000;
    return doc.dump();
}

Answer handle(std::string_view method, const std::string& rest, const std::string& query, const std::string& body, std::time_t now)
{
    static std::mutex     lock;
    const std::lock_guard hold(lock);
    json                  list = read(now);
    klog::debug("sim", "{} /v1/sync{} {}", method, rest, query);
    if (rest != "/wishes") return problem(404, "not_found");
    if (method == "PATCH") return merge(list, json::parse(body, nullptr, false), now);
    if (method == "DELETE") {
        list["generation"] = list.value("generation", std::string()) + "1";
        list["rev"]        = 0;
        list["items"]      = json::array();
        keep(list);
        return { 204, "" };
    }
    if (method != "GET") return problem(404, "not_found");
    const auto since = query.starts_with("since=") ? std::atoll(query.c_str() + 6) : -1;
    json       items = json::array();
    for (const json& one : list["items"])
        if (since < 0 ? !one.value("deleted", false) : one.value("rev", 0) > since) items.push_back(one);
    keep(list);
    return { 200, answer_of(list, items).dump() };
}

}   // namespace sim_lantern::wishes
