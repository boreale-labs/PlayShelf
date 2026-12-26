// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "download/roster.hpp"

#include <algorithm>

#include "util/klog.hpp"

namespace download
{
namespace
{
// It may answer again by itself.
bool passes(Cause c) { return no_answer(c) || c == Cause::Maintenance || c == Cause::Queued; }
}   // namespace

void Roster::failed(const std::string& server_id, const std::string& why, double now, bool wrong)
{
    const Failure f{ server_id, why, wrong ? Cause::Corrupt : cause_of(why), now, wrong };
    klog::debug("download", "roster: {} failed ({}{})", server_id, cause_name(f.cause), passes(f.cause) ? "" : ", not asked again");
    if (const auto it = std::ranges::find(failures, server_id, &Failure::server_id); it != failures.end()) *it = f;
    else failures.push_back(f);
}

void Roster::forgive(const std::string& server_id)
{
    std::erase_if(failures, [&](const Failure& f) { return f.server_id == server_id; });
}

bool Roster::allows(const std::string& server_id, double now) const
{
    const auto it = std::ranges::find(failures, server_id, &Failure::server_id);
    return it == failures.end() || (passes(it->cause) && now - it->at >= AGAIN);
}

const Place* Roster::next(const std::vector<Place>& places, double now) const
{
    const auto it = std::ranges::find_if(places, [&](const Place& p) { return this->allows(p.server_id, now); });
    return it == places.end() ? nullptr : &*it;
}

std::string Roster::why() const
{
    if (failures.empty()) return "";
    auto it = std::ranges::find(failures, Cause::Queued, &Failure::cause);   // the first that will serve it
    if (it == failures.end()) it = std::ranges::find(failures, Cause::Maintenance, &Failure::cause);
    if (it == failures.end()) it = std::ranges::find_if(failures, [](const Failure& f) { return passes(f.cause); });
    return it == failures.end() ? failures.front().why : it->why;
}

void add_served(std::vector<Served>& all, const std::vector<Served>& more)
{
    for (const Served& s : more) {
        if (!s.bytes && !s.wrong) continue;
        const auto it = std::ranges::find(all, s.server_id, &Served::server_id);
        if (it == all.end()) {
            all.push_back(s);
            continue;
        }
        it->server = s.server;
        it->bytes += s.bytes;
        it->wrong |= s.wrong;
        it->mirrors += s.mirrors;
    }
}

bool served_by_one(const std::vector<Served>& all, const std::string& server_id)
{
    return all.size() == 1 && all.front().server_id == server_id && !all.front().mirrors;
}

void take_package(Job& job, const Place& from, const std::string& sha256, uint64_t size)
{
    klog::info("download", "job {}: goes on with another package of the same version, {} -> {} bytes", job.id, job.size, size);
    job.packages.push_back(job.sha256);
    job.server_id = from.server_id;
    job.url = from.url;
    job.sha256 = sha256;
    job.chunks = from.chunks;
    job.size = size;
    if (!job.journal) return;
    job.journal->writing.reset();
    job.journal->at.reset();
}

bool other_package_now(Cause c, int attempts)
{
    switch (c) {
    case Cause::Gone:
    case Cause::Auth:
    case Cause::Certificate:
    case Cause::Maintenance:
    case Cause::Corrupt: return true;
    case Cause::Away:
    case Cause::Network:
    case Cause::Server: return attempts > 0;
    default: return false;
    }
}

}   // namespace download
