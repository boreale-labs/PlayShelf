// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_line.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <mutex>

#include <aurore/extern/nlohmann/json.hpp>

#include "core/sim_env.h"

namespace sim_lantern::line
{
namespace
{
using Clock = std::chrono::steady_clock;

struct Place
{
    bool              waits = false;   // or has its turn
    bool              priority = false;
    Clock::time_point turn{};
    int               passes = 1;
};
std::mutex           s_lock;
std::array<Place, 2> s_places;

std::string mode()
{
    const char* m = sim_env("PULKA_SIM_LINE");
    return m ? m : "";
}

bool brief() { return mode() == "short"; }
int  whole() { return brief() ? 30 : 6 * 60; }   // seconds, from the end of the line
constexpr int AHEAD = 3;                           // consoles before this one then

// Under s_lock.
nlohmann::json said(const Place& p)
{
    nlohmann::json out{ { "schema", 1 }, { "passes", p.passes } };
    if (!p.waits) {
        out.update({ { "state", "full" }, { "position", AHEAD + 1 }, { "wait", whole() } });
        return out;
    }
    const auto left = std::chrono::ceil<std::chrono::seconds>(p.turn - Clock::now()).count();
    if (left <= 0) {
        out["state"] = "turn";
        return out;
    }
    const int each = whole() / AHEAD;
    out.update({ { "state", "waiting" }, { "position", p.priority ? 1 : (int)std::min<long long>(AHEAD + 1, 1 + (left + each - 1) / each) },
                 { "wait", left }, { "retry", retry() }, { "keep", 900 }, { "priority", p.priority } });
    return out;
}
}   // namespace

bool there(Which server)
{
    const std::string m = mode();
    return !m.empty() && (server == Which::First || m == "both");
}

int retry() { return brief() ? 3 : 15; }

std::string handshake(Which server, const std::string& body)
{
    if (!there(server)) return body;
    auto doc = nlohmann::json::parse(body, nullptr, false);
    if (!doc.is_object()) return body;
    doc["features"]["queue"] = 1;
    return doc.dump();
}

Answer handle(Which server, const std::string& method, const std::string& rest)
{
    const std::lock_guard hold(s_lock);
    Place&                p = s_places[(size_t)server];
    if (rest.empty() && method == "GET") return { 200, said(p).dump() };
    if (rest.empty() && method == "DELETE") {
        p = { .passes = p.passes };
        return { 204, "" };
    }
    if (rest == "/pass" && method == "PUT") {
        if (!p.waits || (!p.priority && !p.passes)) return { 409, R"({"schema": 1, "title": "No pass left", "status": 409, "code": "conflict"})" };
        if (!p.priority) {
            p.priority = true;
            p.passes--;
            p.turn = std::min(p.turn, Clock::now() + std::chrono::seconds(whole() / 6));
        }
        return { 200, said(p).dump() };
    }
    return { 404, R"({"status": 404})" };
}

bool may_have(Which server)
{
    if (!there(server)) return true;
    const std::lock_guard hold(s_lock);
    Place&                p = s_places[(size_t)server];
    if (!p.waits) p = { .waits = true, .turn = Clock::now() + std::chrono::seconds(whole()), .passes = p.passes };
    return Clock::now() >= p.turn;
}

std::string problem(Which server)
{
    const std::lock_guard hold(s_lock);
    nlohmann::json        place = said(s_places[(size_t)server]);
    place.erase("schema");
    return nlohmann::json{ { "schema", 1 }, { "title", "Too many downloads at once" }, { "status", 503 }, { "code", "queued" }, { "queue", place } }.dump();
}

}   // namespace sim_lantern::line
