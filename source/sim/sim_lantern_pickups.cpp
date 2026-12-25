// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_lantern_pickups.hpp"

#include <mutex>
#include <vector>

#include <aurore/extern/nlohmann/json.hpp>
#include <lantern/pickups.hpp>

#include "core/sim_env.h"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace sim_lantern::pickups
{

namespace
{
using nlohmann::json;

std::string mode()
{
    const char* m = sim_env("PULKA_SIM_SENT");
    return m ? m : "";
}

struct Sent
{
    const char* id;
    const char* title_id;   // tools/web_demo_games.json's
    const char* name;
    const char* by;         // "": from the server's page
    int         minutes;    // ago
    std::string state = "waiting", reason = "";
};

struct Shelf
{
    std::mutex        lock;
    std::string       accept;   // "" until the console said it
    std::vector<Sent> sent = {
        { "pk_3", "0100DE00001E0000", "Frostline Tales", "Noor's phone", 12 },
        { "pk_2", "0100DE0000150000", "Starhop Voyage", "", 130 },
        { "pk_1", "0100DE0000080000", "The Quiet Lighthouse", "Noor's tablet", 26 * 60 },
    };
};
Shelf& shelf()
{
    static Shelf s;
    return s;
}

std::string utc(std::time_t t)
{
    char out[32];
    std::strftime(out, sizeof out, "%Y-%m-%dT%H:%M:00Z", std::gmtime(&t));
    return out;
}

json doc_of(const Sent& s, std::time_t now)
{
    const std::time_t at = now - s.minutes * 60;
    json j{ { "id", s.id }, { "platform", "switch" }, { "title_id", s.title_id }, { "name", s.name }, { "console", "d_1" }, { "state", s.state },
            { "created", utc(at) }, { "updated", utc(at) }, { "expires", utc(at + 30 * 24 * 3600) } };
    if (*s.by) j["by"] = s.by;
    if (!s.reason.empty()) j["reason"] = s.reason;
    return j;
}

void keep(const Shelf& s)
{
    json doc{ { "accept", s.accept }, { "states", json::object() } };
    for (const Sent& one : s.sent) doc["states"][one.name] = one.state + (one.reason.empty() ? "" : " " + one.reason);
    const std::string dir = paths::data_dir() + "/sim_lantern";
    std::string       why;
    if (!paths::ensure_dir(dir) || !paths::atomic_write(dir + "/pickups.json", doc.dump(2) + "\n", &why)) klog::warn("sim", "pickups.json not written: {}", why);
}

Answer problem(int status, const char* code) { return { status, json{ { "status", status }, { "code", code } }.dump() }; }
}   // namespace

bool offered() { return !mode().empty(); }
bool old() { return mode() == "old"; }
bool capped() { return mode() == "child"; }

std::string handshake(const std::string& text, bool may)
{
    auto doc = json::parse(text, nullptr, false);
    if (!doc.is_object() || !offered() || !may) return text;
    doc["features"]["pickups"] = 1;
    doc["account"]["scopes"].push_back("pickups");
    if (capped()) doc["account"]["rating_cap"] = { { "age", 12 } };
    doc["limits"].update({ { "pickup_days", 30 }, { "pickups_per_console", 50 }, { "pickups_per_account", 200 } });
    return doc.dump();
}

Answer handle(std::string_view method, const std::string& rest, const std::string& body, std::time_t now)
{
    Shelf&                s = shelf();
    const std::lock_guard hold(s.lock);
    const auto            asked = json::parse(body, nullptr, false);
    if (method == "PUT" && rest == "/consoles/current") {
        const std::string accept = asked.is_object() ? asked.value("accept", std::string()) : "";
        if (capped() && accept == "auto") return problem(403, "forbidden");
        s.accept = accept;
        if (accept == "none")
            for (Sent& one : s.sent)
                if (one.state == "waiting" || one.state == "seen") one.state = "declined";
        keep(s);
        return { 200, json{ { "schema", 1 }, { "id", "d_1" }, { "device", "Living room Switch" }, { "platform", "switch" }, { "accept", accept },
                            { "current", true }, { "last_used", utc(now) } }.dump() };
    }
    if (method == "PUT" && rest.ends_with("/state")) {
        for (Sent& one : s.sent) {
            if (rest != "/" + std::string(one.id) + "/state" || !asked.is_object()) continue;
            const std::string state = asked.value("state", std::string()), reason = asked.value("reason", std::string());
            switch (lantern::pickup_step(one.state, state, reason)) {
            case lantern::PickupStep::bad:      return problem(400, "invalid");
            case lantern::PickupStep::conflict: return problem(409, "conflict");
            case lantern::PickupStep::change:   one.state = state, one.reason = reason; keep(s); break;
            case lantern::PickupStep::same:     break;
            }
            json said = doc_of(one, now);
            said["schema"] = 1;
            return { 200, said.dump() };
        }
        return problem(404, "not_found");
    }
    if (method != "GET" || !rest.empty()) return problem(404, "not_found");
    json items = json::array();
    if (!s.accept.empty() && s.accept != "none")
        for (const Sent& one : s.sent)
            if (one.state == "waiting" || one.state == "seen" || one.state == "queued") items.push_back(doc_of(one, now));
    return { 200, json{ { "schema", 1 }, { "total", items.size() }, { "next", nullptr }, { "items", items } }.dump() };
}

}   // namespace sim_lantern::pickups
