// download_sources — the servers a download reads, one at a time (install::RelaySource): its own first, then another one
// that has the very same file when it fails (download/roster). Each one is read with its own access, over its own
// connections: nothing of one server is ever told to another. Who else has the file is worked out on the UI thread from
// the catalogues read (library_flow::places) and may change while the download runs; that a server may take over from
// another (Connections, "Also download elsewhere") and is not in maintenance is looked at again at each change.
//
// A file whose chunks a server lists is checked by them, whoever sends it, and one list serves for all of them
// (lantern_app/file_chunks). A server's mirrors are not places: they give its files, by its grant, and the Lantern client
// sees to them inside the reading of that server (lantern_app/range_source).
//
// What comes later plugs in here: a console nearby is one more Place, tried in its turn; several at once is a source of
// its own over the same supplies.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <chrono>
#include <expected>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "download/roster.hpp"
#include "install/relay_source.hpp"
#include "lantern_app/file_chunks.hpp"
#include "lantern_app/package.hpp"
#include "lantern_app/range_source.hpp"

namespace download_sources
{

// Who else has the file: set on the UI thread, read on any.
class Others
{
  public:
    void                         set(std::vector<download::Place> places);
    std::vector<download::Place> get() const;

  private:
    mutable std::mutex           lock;
    std::vector<download::Place> all;
};

// The download goes on from another server: from which one, and why it was left. On the thread that reads.
struct Move
{
    download::Place to;
    std::string     from_id, from, why;   // `from`: its name
    bool            wrong = false;        // what it gave did not match
};

struct Options
{
    lantern_app::PackageRequest request;   // its address and its chunks are each server's own (Place)
    download::Place             own;
    const Others*               others = nullptr;
    const std::atomic<bool>*    stop = nullptr;
    int                         connections = 1;
    uint64_t                    piece = lantern_app::RangeSource::PIECE;
    lantern_app::Waits          waits;     // `stay` asked only when nobody else has the file
    std::function<void(const Move&)> moved;
};

// Which server comes next, for one run of a job; every place that fetches for it asks the same one.
class Chooser
{
  public:
    Chooser(download::Place own, const Others* others);
    // The place to read from after `failed` (its why, whether it was wrong), the first one without; why not when none is left.
    std::expected<download::Place, std::string> next(const install::RelaySource::Failure* failed);
    // Whether another one than that read now could be asked. Any thread.
    bool        other() const;
    std::string name_of(const std::string& server_id) const;
    // Where `server_id` has the file, asked or not.
    std::optional<download::Place> place_of(const std::string& server_id) const;

  private:
    std::vector<download::Place> open_to(const std::string& from) const;   // those that may be asked after it

    const download::Place own;
    const Others* const   others;
    mutable std::mutex    lock;
    download::Roster      roster;
    std::string           now;   // the server read
};

// The bytes of a package from its servers, for a RelaySource. Must outlive it.
class Supplies
{
  public:
    explicit Supplies(Options options);
    std::expected<install::Supply, std::string> next(const install::RelaySource::Failure* failed);
    // How the reading went, all servers together. Any thread.
    lantern_app::RangeStats       stats() const;
    // What each one gave, as the relay counted it.
    std::vector<download::Served> served(const install::RelaySource& relay) const;

  private:
    class ServerSource;
    // Whether to leave a server's line for `place`: only when it sends the file now.
    bool                             sends_now(const download::Place& place) const;
    std::expected<install::Supply, std::string> open(const download::Place& place);

    const Options                   options;
    Chooser                         chooser;
    lantern_app::SharedIndex        index;     // the file's, whoever it is read from
    mutable std::mutex              lock;
    std::vector<std::pair<std::string, lantern_app::RangeStats>> before;   // of the servers left, by their id
    std::vector<std::pair<std::string, const lantern_app::RangeSource*>> reading;   // two while their bytes are compared
};

// `fetch` from the job's server, then from the others that have the file, until one brings it whole: for what is written
// to a file taken up where it stands and checked as one. `drop`: the file is deleted, before one server is asked for all
// of it when what several gave does not match. "" or why not.
struct Fetched
{
    bool        ok = false, stopped = false;
    std::string why = {};
};
Fetched fetch_from_any(Chooser& chooser, const std::function<Fetched(const download::Place&)>& fetch, const std::function<void()>& drop,
                       bool begun, const std::function<void(const Move&)>& moved);

}   // namespace download_sources
