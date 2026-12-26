// A package read from two servers at once. One reads it, as ever; when what the install waits for is that server, another
// one that has the very same file is tried beside it, and kept only when the whole comes faster by it.
//
// Every piece is one of the file's chunks, checked before it is given, whoever sends it: that is what allows two servers in
// one content, and what says which of them sent a wrong one. Without a list of chunks there is one server at a time.
//
// No more connections than with one server, and no more memory: smaller pieces, more of them. A connection that is free takes
// the next piece from the server that would have it first, by what each gave until then, so that the faster one gives more
// and both are done with theirs at about the same time. A piece that is late and holds up what follows is asked of the other
// one. A server several times slower than the other gives nothing any more, for a while: it is there in case.
//
// The other one's failure is never the read's: its pieces go to the first. The first one's is, as it ever was
// (install/relay_source goes on from another).
//
// Plain C++ (std::thread) for the host tests (tests/two_sources).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "install/package.hpp"
#include "install/split_stream.hpp"

namespace install
{

// One server's reading, that can be shared piece by piece.
class LaneSource : public Source
{
  public:
    // The length of the pieces that are checked one by one, 0 when it cannot be shared now.
    virtual uint64_t border() const = 0;
    // One of them, or a part of one, into `out`: told of the bytes that are checked. On several threads at once.
    virtual Done piece(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop) = 0;
    // stream(), its pieces brought by `fill`, a border's length each and `held` at most: what it counts and measures is the same.
    virtual Done stream_by(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink, const RangeFill& fill,
                           const SplitMore& more) = 0;
    // How many connections it may open, and the bytes that may be held.
    virtual int      connections() const = 0;
    virtual uint64_t room() const = 0;
    // Where the streams' time went so far: waiting for bytes, and in the installer.
    struct Spent
    {
        double network = 0, install = 0;
    };
    virtual Spent spent() const = 0;
};

class TwoSources final : public Source
{
  public:
    struct Second
    {
        std::string                 id;
        std::unique_ptr<LaneSource> source;
    };
    enum class Said { Kept, NoFaster, Failed };
    struct Options
    {
        // Whether there may be another one, asked as a content begins; then the next one to try, null when there is none.
        // open() is called on a thread of its own, and one that takes time holds nothing up.
        std::function<bool()>                  may = nullptr;
        std::function<std::optional<Second>()> open = nullptr;
        // What became of the one tried: kept, the whole comes faster by it; given back; or failed, `why` being
        // Source::WRONG_BYTES when it sent other bytes than the file's. On any thread, once for each, and Failed after Kept.
        std::function<void(const std::string& id, Said, const std::string& why)> told = nullptr;
        const std::atomic<bool>*               stop = nullptr;
        uint64_t                               least_file = 100'000'000;   // a smaller file is had before it would matter
        uint64_t                               least_left = 64u << 20;     // of the content, for another one to be worth asking
        double                                 settle = 8;                 // seconds, and ...
        int                                    pieces = 12;                // ... pieces, for a pace to be believed
        double                                 gain = 1.2;                 // what a second one must bring to be kept
        double                                 slower = 4;                 // times slower than the other: in case only
        double                                 rest = 60;                  // seconds before that one is tried again, twice more each time
        double                                 grace = 0.5;                // seconds a piece may be late on top of what it takes
    };

    TwoSources(std::string id, std::unique_ptr<LaneSource> first, Options options);
    ~TwoSources() override;

    uint64_t size() const override { return main.source->size(); }
    Done     read(uint64_t offset, uint8_t* out, size_t n) override { return main.source->read(offset, out, n); }
    Done     stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override;
    void     alone(bool on) override { by_one = on; }

    // Who gave what the sink is being handed. On the thread that streams.
    const std::string& giver() const { return giving; }

  private:
    using Clock = std::chrono::steady_clock;
    // A server, and what is known of its pace.
    struct Lane
    {
        std::string                 id;
        std::unique_ptr<LaneSource> source;
        int                         busy = 0;     // pieces asked of it
        int                         came = 0;     // those it gave whole
        double                      rate = 0;     // bytes a second, all its connections together
        double                      rests = 0;    // seconds, the next time it is set aside
        std::optional<Clock::time_point> back;    // set aside until then
        bool                        gone = false; // asked nothing more
    };
    // A piece being brought.
    struct Asked
    {
        Lane*             lane = nullptr;
        Clock::time_point since;
        int               beside = 0;      // that lane's pieces then, itself included
        bool              taken = false;   // from the other lane, late: not again
        std::atomic<bool> quit{ false };
    };

    bool   worth(uint64_t length);
    Done   bring(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop);
    void   late(uint64_t at);
    // All under `lock`.
    Lane&  next_lane();
    Lane*  other_than(const Lane& lane);
    void   measured(Lane& lane, const Asked& piece, bool whole);
    void   judge();
    void   look_for_one();
    void   drop(Said how, const std::string& why);
    void   say(const std::string& id, Said how, const std::string& why = "");
    double streamed() const;
    bool   live() const { return second && !second->gone; }

    const Options       options;
    uint64_t            border = 0;
    bool                by_one = false;
    std::string         giving;

    mutable std::mutex  lock;
    Lane                main;
    std::unique_ptr<Lane> second;             // tried, or kept; or gone, until the next one
    bool                kept = false;
    bool                looking = false;      // open() runs
    bool                none = false;         // nobody else to try
    std::thread         looker;
    std::map<uint64_t, std::shared_ptr<Asked>> asked;    // by where each begins
    std::map<uint64_t, std::string>            gave;     // who gave the pieces not handed on yet
    // The pace of the whole, over the last pieces: when each came, on a clock that runs only while a content does.
    struct Mark
    {
        double   at;
        uint64_t bytes;     // in all
        LaneSource::Spent spent;
    };
    std::deque<Mark>    marks;
    uint64_t            bytes = 0;
    double              ran = 0;              // of the contents before
    std::optional<Clock::time_point> begun;
    uint64_t            content_end = 0;
    std::optional<double>            pace;    // of the first one alone
    std::vector<std::function<void()>> to_say;   // told once `lock` is let go
};

}   // namespace install
