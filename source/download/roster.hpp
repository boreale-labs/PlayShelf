// roster — where a download may go on from when the server it reads fails: the servers that have its very file, those
// that failed left alone (a refusal for good, a cut for a minute), and what to say of it when none is left. Also what
// each server served of a package, and the change to another package of the same version, when no server gives the
// first one any more. A run of a job has its own roster.
//
// Plain C++ for the host tests (tests/download_roster).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "download/queue.hpp"
#include "download/recovery.hpp"

namespace download
{

// Where the very file of a job is: a server's address for it.
struct Place
{
    std::string server_id, server, url;   // its name
    std::optional<library::ChunkList> chunks = std::nullopt;   // that server's list of the file's chunks
    bool operator==(const Place&) const = default;
};

class Roster
{
  public:
    static constexpr double AGAIN = 60;   // seconds before one that failed for now is asked again

    // `wrong`: what it gave did not match.
    void         failed(const std::string& server_id, const std::string& why, double now, bool wrong = false);
    // As if it never had: what it failed by was not its fault.
    void         forgive(const std::string& server_id);
    bool         allows(const std::string& server_id, double now) const;
    // The first of `places` that may be asked now; null for none.
    const Place* next(const std::vector<Place>& places, double now) const;
    // Of every failure, the one to say: a wait for its turn, else a maintenance, else one that may pass by itself, else the first. "" for none.
    std::string  why() const;

  private:
    struct Failure
    {
        std::string server_id, why;
        Cause       cause;
        double      at;
        bool        wrong;
    };
    std::vector<Failure> failures;   // the last of each server, the order they failed first
};

// `more` added to `all`, server by server; one that gave nothing is not kept, unless it is wrong.
void add_served(std::vector<Served>& all, const std::vector<Served>& more);
// Whether all that is known to be served came from this server itself, none from its mirrors.
bool served_by_one(const std::vector<Served>& all, const std::string& server_id);

// `job` done with another package of the same version: what is installed is kept (the contents of a version are the
// same, by their hashes), the content being written begins again.
void take_package(Job& job, const Place& from, const std::string& sha256, uint64_t size);
// Whether a job that failed so goes on with another package now: at once when its own is not to be had, after one more
// try of its own when it may come back.
bool other_package_now(Cause c, int attempts);

}   // namespace download
