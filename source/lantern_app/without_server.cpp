// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/without_server.hpp"

#include <map>
#include <mutex>

#include "util/klog.hpp"

namespace lantern_app
{
namespace
{
using Clock = std::chrono::steady_clock;

std::mutex                               s_lock;
std::map<std::string, Clock::time_point> s_away;   // by the server's uid: when it last did not answer
}   // namespace

const char* const SERVER_BACK = "the server answers again";
const char* const NOBODY = "away: the server does not answer, and nobody else gives this file";

bool opens_some(const Permit& permit, std::int64_t now) { return permit && permit->good(now) && !permit->mirrors.empty(); }

bool opens(const Permit& permit, const std::string& sha256, std::int64_t now)
{
    const auto digest = lantern::digest_from_hex(sha256);
    const bool may = digest && opens_some(permit, now) && permit->lists(*digest);
    klog::verbose("download", "without the server: {}", may ? "its permit opens the file" : !permit ? "no permit kept" : !permit->good(now) ? "the permit is over"
                                                        : permit->mirrors.empty() ? "no mirror takes the permit" : "the permit has not this file");
    return may;
}

void note_away(const std::string& uid, bool away)
{
    const std::lock_guard g(s_lock);
    if (away) s_away[uid] = Clock::now();
    else s_away.erase(uid);
}

bool lately_away(const std::string& uid)
{
    const std::lock_guard g(s_lock);
    const auto            it = s_away.find(uid);
    return it != s_away.end() && Clock::now() - it->second < AWAY_FOR;
}

}   // namespace lantern_app
