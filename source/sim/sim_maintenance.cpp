// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_maintenance.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <ctime>

#include <aurore/cadran/ui/live_prefs.hpp>
#include <aurore/extern/nlohmann/json.hpp>

#include "core/sim_env.h"
#include "sim/sim_demo_text.hpp"

namespace sim_lantern::maintenance
{
namespace
{
constexpr int64_t AHEAD = 10 * 60, LONG = 90 * 60, SHORT = 45;
constexpr int64_t AFTER = 3;   // seconds from the catalogue read: its pictures and a first download are asked meanwhile

std::array<std::atomic<int64_t>, 2> s_read{};

int64_t now() { return (int64_t)std::time(nullptr); }

std::string mode()
{
    const char* mode = sim_env("PULKA_SIM_MAINTENANCE");
    return mode ? mode : "";
}

// 0: none.
int64_t begins(Which server)
{
    static const int64_t started = now();
    const std::string    m       = mode();
    if (m.empty() || (m == "second") != (server == Which::Second)) return 0;
    if (m == "planned") return started + AHEAD;
    if (m == "start") return started;
    const int64_t read = s_read[(size_t)server];
    return read ? read + AFTER : 0;
}

int64_t lasts() { return mode() == "short" ? SHORT : LONG; }

// By the host's clock, as the client holds it (a PULKA_SIM_NOW freezes the screens' alone).
std::string iso(int64_t t)
{
    const std::time_t at = (std::time_t)t;
    std::tm           utc{};
    char              text[32];
    gmtime_r(&at, &utc);
    std::strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%SZ", &utc);
    return text;
}

nlohmann::json told(Which server)
{
    nlohmann::json said{ { "active", closed(server) }, { "start", iso(begins(server)) }, { "end", iso(begins(server) + lasts()) },
                         { "text", sim_demo_text::maintenance(live_prefs::locale()) } };
    if (closed(server)) said["retry"] = retry();
    return said;
}
}   // namespace

void read(Which server)
{
    int64_t none = 0;
    s_read[(size_t)server].compare_exchange_strong(none, now());
}

bool closed(Which server)
{
    const int64_t start = begins(server), t = now();
    return start && t >= start && t < start + lasts();
}

std::string handshake(Which server, const std::string& body, bool signed_in)
{
    const int64_t start = begins(server);
    if (!start || now() >= start + lasts()) return body;
    const bool active = closed(server);
    // Why and until when is for its accounts (L-4.4-6), a planned one too.
    if (!active && !signed_in) return body;
    auto doc = nlohmann::json::parse(body, nullptr, false);
    if (!doc.is_object()) return body;
    doc["maintenance"] = signed_in ? told(server) : nlohmann::json{ { "active", true }, { "retry", retry() } };
    return doc.dump();
}

std::string problem(Which server)
{
    return nlohmann::json{ { "schema", 1 }, { "title", "In maintenance" }, { "status", 503 }, { "code", "maintenance" }, { "maintenance", told(server) } }.dump();
}

int retry() { return mode() == "short" ? 5 : 300; }

}   // namespace sim_lantern::maintenance
