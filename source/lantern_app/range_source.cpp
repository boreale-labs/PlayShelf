// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/range_source.hpp"

#include <algorithm>

#include "install/split_stream.hpp"
#include "lantern_kit/maintenance.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
constexpr int                       TRIES = 4;            // of a request that brings nothing
constexpr int                       TRIES_ELSEWHERE = 2;  // ... when somebody else has the file
constexpr int                       GROW_AFTER_MOST = 128;
// Left to the install itself: the window of a compressed content (128 MiB at
// most, zstd's own limit), and 64 MiB for the screens and a fetch ahead.
constexpr uint64_t                  INSTALL_NEEDS = 192ull << 20;
constexpr std::chrono::milliseconds LOOK{100};              // how often a wait looks at the stop

// Longer than any connection stays silent before it is given up: the console slept.
constexpr double                    ASLEEP = 120;

using Clock = std::chrono::steady_clock;

double seconds_since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

bool is_set(const std::atomic<bool>* stop) { return stop && stop->load(); }

// The network or a server busy for now: not a refusal, nor an answer that is wrong. Nor a maintenance: it has
// its own end, waited for apart (Options::stay).
bool passing(const lantern::Error& e)
{
    if (lantern_kit::maintenance::in_maintenance(e)) return false;
    return e.category() == lantern::Category::transport || e.status() == 408 || e.status() == 429 || e.status() >= 500;
}

// describe(), with the status a busy server gave when its words leave it out:
// download/recovery reads there whether the job is worth trying again.
std::string reason(const lantern::Error& e)
{
    std::string why = describe(e);
    if (e.status() != 0 && !why.contains("HTTP ")) why += " (HTTP " + std::to_string(e.status()) + ")";
    return why;
}

class TapHandler final : public lantern::ResponseHandler
{
  public:
    TapHandler(lantern::ResponseHandler& h, const std::function<bool(size_t)>& told_, const std::atomic<bool>* stop_,
               std::optional<lantern::Pace>& said_)
        : inner(h), told(told_), stop(stop_), said(said_)
    {
    }
    bool on_status(std::uint16_t s) override
    {
        partial = s == 206;
        said.reset();   // of an earlier answer
        return !is_set(stop) && inner.on_status(s);
    }
    bool on_header(std::string_view name, std::string_view value) override
    {
        const auto same = [](char a, char b) { return a == (b >= 'A' && b <= 'Z' ? b - 'A' + 'a' : b); };
        if (std::ranges::equal(std::string_view("lantern-pace"), name, same)) said = lantern::read_pace(value);
        return inner.on_header(name, value);
    }
    bool on_body(std::span<const std::byte> chunk) override
    {
        if (is_set(stop) || !inner.on_body(chunk)) return false;
        return !partial || !told || told(chunk.size());
    }

  private:
    lantern::ResponseHandler&          inner;
    const std::function<bool(size_t)>& told;
    const std::atomic<bool>*           stop;
    std::optional<lantern::Pace>&      said;
    bool                               partial = false;
};
}   // namespace

uint64_t piece_for(uint64_t used, uint64_t total, int connections)
{
    const uint64_t free = total > used ? total - used : 0;
    const uint64_t room = free > INSTALL_NEEDS ? (free - INSTALL_NEEDS) / 4 : 0;
    const uint64_t each = room / (uint64_t)std::clamp(connections, 1, install::MAX_CONNECTIONS);
    return std::clamp(each >> 20 << 20, RangeSource::LEAST_PIECE, RangeSource::PIECE);   // whole MiB
}

uint64_t paced_piece(double pace, int connections, uint64_t most)
{
    const double each = pace * RangeSource::HOLD_SECONDS / std::clamp(connections, 1, install::MAX_CONNECTIONS);
    if (each >= (double)most) return most;
    return std::min(most, std::max(RangeSource::LEAST_PIECE, (uint64_t)each >> 20 << 20));
}

RangeStats& RangeStats::operator+=(const RangeStats& next)
{
    bytes += next.bytes;
    network_seconds += next.network_seconds;
    answer_seconds += next.answer_seconds;
    for (size_t i = 0; i < said_seconds.size(); i++) said_seconds[i] += next.said_seconds[i];
    said = next.said;
    said_at = next.said_at;
    held_seconds += next.held_seconds;
    write_seconds += next.write_seconds;
    connections = std::max(connections, next.connections);
    fewest = std::min(fewest, next.fewest);
    retries += next.retries;
    requests += next.requests;
    largest = std::max(largest, next.largest);
    return *this;
}

bool Pace::went(uint64_t bytes, double seconds)
{
    pending += bytes;
    const double took = seconds - since;
    if (took < 1) return false;
    const double now = (double)pending / took;
    pace = pace > 0 ? (pace + now) / 2 : now;
    since = seconds;
    pending = 0;
    return true;
}

lantern::Result<void> RangeTap::send(const lantern::Request& request, lantern::ResponseHandler& handler)
{
    TapHandler tapped(handler, told, stopped, said);
    return inner.send(request, tapped);
}

void RangeTap::watch(std::function<bool(size_t)> arrived, const std::atomic<bool>* stop)
{
    told = std::move(arrived);
    stopped = stop;
}

RangeSource::RangeSource(std::unique_ptr<RangeLink> first, PackageRequest r, Options o)
    : request(std::move(r)), options(std::move(o))
{
    idle.push_back(first.get());
    links.push_back(std::move(first));
    allowed = options.open ? std::clamp(options.connections, 1, install::MAX_CONNECTIONS) : 1;
    counts.fewest = allowed;
}

// A link for the piece at `offset`, opened when there are fewer than allowed;
// none when `stop` is set first.
RangeSource::Lease RangeSource::take(uint64_t offset, const std::atomic<bool>* stop)
{
    std::unique_lock<std::mutex> l(lock);
    for (;;) {
        waiting.insert(offset);
        while (!is_set(stop) && (busy >= allowed || *waiting.begin() != offset)) moved.wait_for(l, LOOK);
        waiting.erase(offset);
        moved.notify_all();
        if (is_set(stop)) return {};
        busy++;
        if (!idle.empty()) {
            RangeLink* link = idle.back();
            idle.pop_back();
            return { link, epoch };
        }
        // Fewer links than allowed: one more, while the others go on.
        l.unlock();
        std::string                why;
        std::unique_ptr<RangeLink> made;
        {
            const std::lock_guard<std::mutex> one(opening);
            if (!is_set(stop)) made = options.open(&why);
        }
        l.lock();
        if (made) {
            links.push_back(std::move(made));
            counts.connections = std::max(counts.connections, (int)links.size());
            klog::debug("install", "range source: connection {} opened", links.size());
            return { links.back().get(), epoch };
        }
        busy--;
        if (is_set(stop)) return {};
        // The server takes no more of them: with those there are.
        allowed = std::max(1, std::min(allowed, (int)links.size()));
        counts.fewest = std::min(counts.fewest, allowed);
        clean = 0;
        grow_later();
        klog::warn("install", "range source: no connection more than {}: {}", links.size(), why);
    }
}

void RangeSource::give_back(RangeLink* link)
{
    link->tap->unwatch();
    {
        const std::lock_guard<std::mutex> g(lock);
        idle.push_back(link);
        busy--;
    }
    moved.notify_all();
}

// A piece came whole: one connection more from time to time, up to what was
// asked for. Counted by its bytes: larger pieces do not make it later.
void RangeSource::passed(size_t bytes)
{
    const std::lock_guard<std::mutex> g(lock);
    const int most = options.open ? std::clamp(options.connections, 1, install::MAX_CONNECTIONS) : 1;
    if (allowed >= most) return;
    clean += std::max(1, (int)(bytes / LEAST_PIECE));
    if (clean < grow_after) return;
    clean = 0;
    allowed++;
    grown = true;
    klog::debug("install", "range source: {} connections allowed again", allowed);
}

// One more is tried less and less often. Under `lock`.
void RangeSource::grow_later()
{
    grow_after = std::min(grow_after * 2, GROW_AFTER_MOST);
    grown = false;
}

// A request failed: half the connections, once for all those a same cut took.
// Those that a cut of the network took come back soon; not those that the
// server turned away (`refused`), nor when it is one more that broke it.
void RangeSource::failed(int seen, bool refused, const std::string& why)
{
    const std::lock_guard<std::mutex> g(lock);
    counts.retries++;
    if (seen != epoch) return;
    epoch++;
    clean = 0;
    if (refused || grown) grow_later();
    allowed = std::max(1, allowed / 2);
    counts.fewest = std::min(counts.fewest, allowed);
    klog::info("install", "range source: {} connection(s) from now on after: {}", allowed, why);
}

void RangeSource::note(uint64_t piece, Moment from, bool held)
{
    const Moment                      now = Clock::now();
    const std::lock_guard<std::mutex> g(lock);
    spans[piece].push_back({from, now, held});
}

// The installer waited from `from` to `to` for the byte at `at`: counted by what its piece was doing then.
// Under `lock`; the pieces before that one are done with.
void RangeSource::waited(uint64_t at, Moment from, Moment to)
{
    double answer = 0, held = 0;
    auto   piece = spans.upper_bound(at);
    if (piece != spans.begin()) {
        --piece;
        for (const Span& s : piece->second) {
            const double both = std::chrono::duration<double>(std::min(s.to, to) - std::max(s.from, from)).count();
            if (both > 0) (s.held ? held : answer) += both;
        }
        spans.erase(spans.begin(), piece);
    }
    const double all = std::chrono::duration<double>(to - from).count();
    if (all > ASLEEP) {
        klog::debug("install", "range source: {:.0f} s without a byte left out, the console slept", all);
        counts.held_seconds += all;
        return;
    }
    counts.held_seconds += held;
    counts.answer_seconds += answer;
    const double network = std::max(0.0, all - held);
    counts.network_seconds += network;
    if (counts.said) counts.said_seconds[(size_t)counts.said->word] += network;
}

// What an answer says of its bytes' pace, nothing too: the time waited from then on goes by it.
void RangeSource::heard(const std::optional<lantern::Pace>& now)
{
    const std::lock_guard<std::mutex> g(lock);
    if (now && (!counts.said || counts.said->word != now->word))
        klog::info("install", "range source: the server says its bytes are {}{}",
                   now->word == lantern::PaceWord::limited ? "limited" : now->word == lantern::PaceWord::busy ? "slowed by others" : "fetched from a slower place",
                   now->ends_in ? ", for " + std::to_string(*now->ends_in) + " s" : "");
    counts.said = now;
    counts.said_at = std::chrono::system_clock::now();
}

bool RangeSource::wait(std::chrono::milliseconds time, const std::atomic<bool>* stop)
{
    const auto                   until = Clock::now() + time;
    std::unique_lock<std::mutex> l(lock);
    while (!is_set(stop) && Clock::now() < until) moved.wait_until(l, std::min(until, Clock::now() + LOOK));
    return !is_set(stop);
}

// One more piece waits for the end of a maintenance, or one less.
void RangeSource::hold(bool on)
{
    const std::lock_guard<std::mutex> order(telling);
    bool told = false;
    {
        const std::lock_guard<std::mutex> g(lock);
        told = on ? holds++ == 0 : --holds == 0;
    }
    if (!told) return;
    klog::info("install", "range source: {}", on ? "the server is in maintenance, waiting for its end" : "the maintenance is over, or no longer waited for");
    if (options.held) options.held(on);
}

// `out` from `offset`, tried again from the byte reached while failures pass.
install::Done RangeSource::fill(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told,
                                const std::atomic<bool>* stop)
{
    const lantern::DownloadTarget target{request.url, request.size, {}};
    size_t                        at = 0;
    int                           tries = 0;
    bool                          refused = false;   // by `told`: not a cut, not asked again
    auto                          pause = options.pause;
    std::chrono::seconds          later{0};          // waited for the server since its last byte
    struct Holding
    {
        RangeSource& source;
        bool         on = false;
        void         set(bool to)
        {
            if (to != on) source.hold(on = to);
        }
        ~Holding() { set(false); }
    } holding{ *this };
    for (;;) {
        const Lease lease = take(offset + at, stop);
        if (!lease.link) return install::fail("cancelled");
        const size_t from = at;
        {
            const std::lock_guard<std::mutex> g(lock);
            counts.requests++;
            counts.largest = std::max<uint64_t>(counts.largest, out.size() - from);
        }
        const Moment asked = Clock::now();
        bool         answered = false;
        lease.link->tap->watch(
            [&](size_t n) {
                if (!answered) {
                    note(offset, asked, false);
                    heard(lease.link->tap->pace());
                    holding.set(false);
                }
                answered = true;
                at += n;
                refused = !told(at);
                return !refused;
            },
            stop);
        const auto got = lease.link->client->read_range(
            target, lantern::ByteRange{offset + from, offset + out.size() - 1}, std::as_writable_bytes(out.subspan(from)),
            lease.link->watch ? lease.link->watch->ended() : nullptr);
        const auto said = lease.link->tap->pace();
        const bool queued = lease.link->watch && lease.link->watch->in_line();
        give_back(lease.link);
        if (!answered) note(offset, asked, false);
        if (got) {
            {
                const std::lock_guard<std::mutex> g(lock);
                counts.bytes += out.size() - from;
            }
            klog::verbose("install", "range read {}..{}", offset + from, offset + out.size() - 1);
            passed(out.size());
            return {};
        }
        if (is_set(stop)) return install::fail("cancelled");
        if (refused) return install::fail("stopped");
        if (queued) {
            const std::lock_guard<std::mutex> g(lock);
            counts.bytes += at - from;
            klog::info("install", "range read stops at {}: this console waits for its turn", offset + at);
            return install::fail(IN_LINE);
        }
        const std::string why = reason(got.error());
        {
            const std::lock_guard<std::mutex> g(lock);
            counts.bytes += at - from;
        }
        if (at > from) {   // it goes on: counted from here
            tries = 0;
            pause = options.pause;
            later = {};
        }
        if (lantern_kit::maintenance::in_maintenance(got.error()) && options.stay && options.stay()) {
            holding.set(true);
            const Moment paused = Clock::now();
            const bool   go_on = wait(options.look, stop);
            note(offset, paused, true);
            if (!go_on) return install::fail("cancelled");
            continue;
        }
        // Asked to come back later: not one of the tries, as long as it is not too long in all.
        const std::chrono::seconds asked_for(got.error().retry_after());
        const bool                 waits = asked_for.count() > 0 && passing(got.error());
        const bool                 other = options.other && options.other();
        if (!passing(got.error()) || (waits ? (later += asked_for) > (other ? LONG_WAIT : options.longest_wait) : ++tries >= (other ? TRIES_ELSEWHERE : TRIES))) {
            if (lantern_kit::maintenance::in_maintenance(got.error())) klog::info("install", "range read stops at {}: the server is in maintenance", offset + at);
            else klog::warn("install", "range read failed at {}: {}", offset + at, why);
            return install::fail(why);
        }
        klog::debug("install", "range read cut at {} (try {}): {}", offset + at, tries, why);
        failed(lease.epoch, got.error().status() != 0, why);
        if (options.cut && got.error().category() == lantern::Category::transport) options.cut();
        if (at == out.size()) return {};   // the cut came after its last byte
        const Moment paused = Clock::now();
        if (waits) {
            heard(said);
            klog::info("install", "range source: the server asks to come back in {} s", asked_for.count());
            if (options.later) options.later(asked_for);
        }
        const bool go_on = wait(std::max<std::chrono::milliseconds>(pause, asked_for), stop);
        note(offset, paused, true);
        if (!go_on) return install::fail("cancelled");
        if (!waits) pause *= 3;
    }
}

install::Done RangeSource::read(uint64_t offset, uint8_t* out, size_t n)
{
    if (offset > request.size || n > request.size - offset) {
        klog::warn("install", "range read past the end: offset {} + {} of {}", offset, n, request.size);
        return install::fail("a read past the end of the package");
    }
    for (size_t done = 0; done < n;) {
        const size_t len = (size_t)std::min<uint64_t>(n - done, options.piece);
        const auto   began = Clock::now();
        const auto   got = fill(offset + done, { out + done, len }, [](size_t) { return true; }, options.stop);
        {
            const std::lock_guard<std::mutex> g(lock);
            waited(offset + done, began, Clock::now());
            spans.clear();
        }
        if (!got) return got;
        done += len;
    }
    return {};
}

install::Done RangeSource::stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink)
{
    if (offset > request.size || length > request.size - offset) {
        klog::warn("install", "range stream past the end: offset {} + {} of {}", offset, length, request.size);
        return install::fail("a read past the end of the package");
    }
    // A content too small for a whole piece on each connection: smaller ones,
    // so that they all have some of it.
    const int      connections = options.open ? std::clamp(options.connections, 1, install::MAX_CONNECTIONS) : 1;
    const uint64_t share = (length + (uint64_t)connections - 1) / (uint64_t)connections;
    const uint64_t most = std::min(options.piece, std::max(share, LEAST_PIECE));
    const auto     next_size = [&]() {
        const std::lock_guard<std::mutex> g(lock);
        return paced_piece(pace.get(), allowed, most);
    };
    const auto   began = Clock::now();
    const double before = [&]() {
        const std::lock_guard<std::mutex> g(lock);
        return streamed;
    }();
    uint64_t   due = offset;      // the byte the installer waits for
    auto       since = began;     // and since when
    const auto done = install::split_fill(
        offset, length, connections,
        [this](uint64_t at, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop) {
            return fill(at, out, told, stop);
        },
        [&](const uint8_t* data, size_t n) {
            const auto t = Clock::now();
            const bool more = sink(data, n);
            const auto now = Clock::now();
            const std::lock_guard<std::mutex> g(lock);
            waited(due, since, t);
            counts.write_seconds += std::chrono::duration<double>(now - t).count();
            due += n;
            since = now;
            if (pace.went(n, before + seconds_since(began)))
                klog::verbose("install", "range stream: {:.1f} MB/s, pieces of {} KiB over {}", pace.get() / 1e6,
                              paced_piece(pace.get(), allowed, most) >> 10, allowed);
            return more;
        },
        options.stop, most, next_size);
    const std::lock_guard<std::mutex> g(lock);
    streamed = before + seconds_since(began);
    if (due < offset + length) waited(due, since, Clock::now());   // what never came
    spans.clear();
    return done;
}

RangeStats RangeSource::stats() const
{
    const std::lock_guard<std::mutex> g(lock);
    return counts;
}

}   // namespace lantern_app
