// source/lantern_app/range_source.cpp over a scripted network that serves a
// package by Range: a read in the middle, one across the pieces, a stream, a
// sink that stops it, a read past the end, a server that does not honour Range;
// then over several connections: in order and whole, a cut taken up where it
// stood, a server that takes fewer of them, one that stays down, a stop in the
// middle of a piece; a job taken up with pieces of another size; the size the
// memory allows, and the one the install's pace asks for.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <chrono>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "check.h"
#include "lantern_app/range_source.hpp"

using namespace lantern_app;

namespace
{
constexpr uint64_t SIZE = 1'300'000;
constexpr uint64_t PIECE = 128 << 10;   // about ten of them

struct Server final : lantern::Transport
{
    std::string          body;
    bool                 honour = true;
    std::vector<std::string> ranges;
    // What several connections need. `most_at_once`: a request past it gets a 503. `cut_once`: the requests
    // that cover those offsets lose their connection there, once. `down`: every request does, at once.
    int                      most_at_once = 1000, retry_after = 0;
    std::string              pace;   // Lantern-Pace, on every answer
    std::map<uint64_t, bool> cut_once;
    std::atomic<uint64_t>    close_at{0};   // begins its maintenance as it serves that byte
    std::atomic<bool>        down{false}, slow{false};
    std::atomic<bool>        closed{false};   // in maintenance, until the handshake after `handshakes_closed`
    std::atomic<int>         handshakes{0}, handshakes_closed{0};
    std::atomic<int>         queued_at{0};   // from this request on, this console waits for its turn (0: never)
    std::atomic<int>         late{0};   // ms before the first byte of an answer
    std::mutex               lock;
    int                      now = 0, most = 0, busy_answers = 0;
    uint64_t                 served = 0;

    Server()
    {
        body.resize(SIZE);
        for (size_t i = 0; i < body.size(); i++) body[i] = (char)((i * 131 + 17) >> 3);
    }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        if (std::string_view(r.url).ends_with("/.well-known/lantern")) return handshake(h);
        std::string range;
        for (const auto& hd : r.headers)
            if (hd.name == "Range") range = std::string(hd.value);
        bool refused = false, waits = false;
        for (const auto& hd : r.headers) waits |= hd.name == "Lantern-Queue" && hd.value == "?1";
        {
            const std::lock_guard<std::mutex> g(lock);
            ranges.push_back(range);
            most = std::max(most, ++now);
            refused = now > most_at_once;
            waits = waits && queued_at && (int)ranges.size() >= queued_at;
            if (refused) busy_answers++;
        }
        const auto answered = waits ? in_line(h) : refused ? busy(h) : answer(h, range);
        const std::lock_guard<std::mutex> g(lock);
        now--;
        return answered;
    }

    // Every one of `handshakes_closed` first says it is still in maintenance.
    lantern::Result<void> handshake(lantern::ResponseHandler& h)
    {
        const bool        still = ++handshakes <= handshakes_closed;
        const std::string text = std::string(R"({"schema":1,"uid":"u-1","name":"Shelf","base":"/api/lantern","versions":[1],"platforms":["switch"],"account":{"state":"active","scopes":["library"]},"features":{"library":1})") +
                                 (still ? R"(,"maintenance":{"active":true,"retry":1})" : "") + "}";
        if (!still) closed = false;
        if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
        return {};
    }

    lantern::Result<void> refuse(lantern::ResponseHandler& h)
    {
        const std::string_view text = R"({"schema":1,"status":503,"code":"maintenance","title":"In maintenance","detail":"A larger disk"})";
        if (h.on_status(503) && h.on_header("Content-Type", "application/problem+json") && h.on_header("Retry-After", "1")) (void)h.on_body(std::as_bytes(std::span(text)));
        return {};
    }

    // Too many downloads at once: a place in the line for a client that can wait.
    lantern::Result<void> in_line(lantern::ResponseHandler& h)
    {
        const std::string_view text = R"({"schema":1,"status":503,"code":"queued","title":"Full","queue":{"state":"waiting","position":4,"wait":360,"retry":15,"keep":900}})";
        if (h.on_status(503) && h.on_header("Content-Type", "application/problem+json") && h.on_header("Retry-After", "15")) (void)h.on_body(std::as_bytes(std::span(text)));
        return {};
    }

    lantern::Result<void> busy(lantern::ResponseHandler& h)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if (h.on_status(503) && (pace.empty() || h.on_header("lantern-pace", pace)) && (!retry_after || h.on_header("Retry-After", std::to_string(retry_after)))) {
            const std::string_view text = "{\"status\": 503, \"title\": \"too many\", \"detail\": \"too many downloads\"}";
            (void)h.on_body(std::as_bytes(std::span(text)));
        }
        return {};
    }

    lantern::Result<void> answer(lantern::ResponseHandler& h, const std::string& range)
    {
        if (closed) return refuse(h);
        if (down) return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
        std::this_thread::sleep_for(std::chrono::milliseconds(late));
        uint64_t first = 0, last = SIZE - 1;
        if (range.starts_with("bytes=") && honour) {
            char* dash = nullptr;
            first = std::strtoull(range.c_str() + 6, &dash, 10);
            last = std::strtoull(dash + 1, nullptr, 10);
            if (!h.on_status(206) || !h.on_header("Content-Range", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(SIZE))) return {};
        } else if (!h.on_status(200)) {
            return {};
        }
        if (!pace.empty() && !h.on_header("Lantern-Pace", pace)) return {};
        for (uint64_t at = first; at <= last;) {
            uint64_t n = std::min<uint64_t>(last - at + 1, 16 << 10);
            bool     cut = false;
            {
                const std::lock_guard<std::mutex> g(lock);
                for (auto& [where, done] : cut_once)
                    if (!done && at <= where && where < at + n) {
                        done = cut = true;
                        n = where - at;
                        break;
                    }
                served += n;
            }
            if (close_at && at >= close_at) {
                close_at = 0;
                closed = true;
                return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
            }
            if (n && !h.on_body({ reinterpret_cast<const std::byte*>(body.data()) + at, (size_t)n })) return {};
            if (cut) return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
            at += n;
            std::this_thread::sleep_for(slow ? std::chrono::milliseconds(20) : std::chrono::microseconds(100));
        }
        return {};
    }
};

struct Random final : lantern::RandomSource
{
    lantern::Result<void> fill(std::span<std::uint8_t> out) override
    {
        for (size_t i = 0; i < out.size(); i++) out[i] = (uint8_t)(i * 31 + 7);
        return {};
    }
};

struct Clock final : lantern::Clock
{
    std::int64_t unix_seconds() override { return 1'800'000'000; }
};

struct World
{
    Server     server;
    Random     random;
    Clock      clock;
    lantern::ServerTrust trust;
    lantern::ServerMaintenance maintenance;   // one for all the links, as in the app
    lantern::ServerLine        line;          // the same
    bool                       in_turn;
    std::atomic<bool> stop{false};
    std::atomic<int>  opened{0}, cuts{0}, later{0};   // later: seconds the server asked to wait, in all
    int               most_links = 100;
    std::atomic<bool> stay{false};
    std::mutex        told;
    std::vector<bool> held;
    std::atomic<bool>          other{false};   // somebody else has the file
    RangeSource source;

    explicit World(int connections = 1, uint64_t piece = PIECE, bool turn = false)
        : in_turn(turn), source(link(), {"https://shelf.example.org/files/a.nsp", SIZE, std::string(64, 'a'), {}},
                 { connections,
                   [this](std::string* why) {
                       if (opened + 1 >= most_links) {
                           *why = "refused";
                           return std::unique_ptr<RangeLink>();
                       }
                       opened++;
                       return link();
                   },
                   [this]() { cuts++; }, &stop, piece, std::chrono::milliseconds(2),
                   [this](std::chrono::seconds s) { later += (int)s.count(); },
                   std::chrono::seconds(600), [this]() { return stay.load(); },
                   [this](bool on) {
                       const std::lock_guard<std::mutex> g(told);
                       held.push_back(on);
                   },
                   std::chrono::milliseconds(20), [this]() { return other.load(); } })
    {
    }

    std::unique_ptr<RangeLink> link()
    {
        auto l = std::make_unique<RangeLink>();
        l->tap = std::make_unique<RangeTap>(server);
        if (in_turn) l->watch = std::make_unique<LineWatch>(&stop);
        l->client = make(*l->tap, random, clock, trust, maintenance, l->watch.get(), in_turn ? &line : nullptr);
        return l;
    }

    // The package from `from`, in order; the bytes it gave before `why`.
    std::string all(uint64_t from, std::string* why = nullptr)
    {
        std::string got;
        const auto  done = source.stream(from, SIZE - from, [&](const uint8_t* p, size_t n) {
            got.append(reinterpret_cast<const char*>(p), n);
            return true;
        });
        if (why) *why = done ? "" : done.error();
        else CHECK(done);
        return got;
    }

    static std::unique_ptr<lantern::Client> make(lantern::Transport& s, Random& r, Clock& c, lantern::ServerTrust& t,
                                                 lantern::ServerMaintenance& m, lantern::PaceWatch* watch = nullptr,
                                                 lantern::ServerLine* line = nullptr)
    {
        lantern::ClientConfig config;
        config.origin = "https://shelf.example.org";
        config.user_agent = "Pulka/test";
        config.platform = "switch";
        config.random = &r;
        config.clock = &c;
        config.trust = &t;
        config.maintenance = &m;
        config.pace = watch;
        config.line = line;
        auto client = lantern::Client::create(s, config);
        return std::make_unique<lantern::Client>(std::move(*client));
    }
};

void test_read()
{
    World w;
    CHECK(w.source.size() == SIZE);
    std::vector<uint8_t> out(1000);
    CHECK(w.source.read(123456, out.data(), out.size()));
    CHECK(std::memcmp(out.data(), w.server.body.data() + 123456, out.size()) == 0);
    CHECK(w.server.ranges.back() == "bytes=123456-124455");
    // The last bytes, and an empty read.
    CHECK(w.source.read(SIZE - 10, out.data(), 10));
    CHECK(std::memcmp(out.data(), w.server.body.data() + SIZE - 10, 10) == 0);
    const size_t asked = w.server.ranges.size();
    CHECK(w.source.read(5, out.data(), 0));
    CHECK(w.server.ranges.size() == asked);
    // Past the end: refused without asking.
    CHECK(!w.source.read(SIZE - 5, out.data(), 10));
    CHECK(w.server.ranges.size() == asked);
}

void test_stream()
{
    World w;
    std::string got;
    CHECK(w.source.stream(1000, SIZE - 2000, [&](const uint8_t* p, size_t n) {
        got.append(reinterpret_cast<const char*>(p), n);
        return true;
    }));
    CHECK(got == w.server.body.substr(1000, SIZE - 2000));
    CHECK(w.server.ranges.size() >= 3);   // pieces of at most PIECE

    size_t calls = 0;
    const auto stopped = w.source.stream(0, SIZE, [&](const uint8_t*, size_t) { return ++calls < 2; });
    CHECK(!stopped && stopped.error() == "stopped" && calls == 2);
}

void test_no_range()
{
    World w;
    w.server.honour = false;
    std::vector<uint8_t> out(100);
    // A whole file for a part of it is not taken.
    CHECK(!w.source.read(500, out.data(), out.size()));
}

void test_parallel()
{
    for (int connections : { 2, 4, 8 }) {
        World w(connections);
        CHECK(w.all(777) == w.server.body.substr(777));
        CHECK(w.server.most > 1 && w.server.most <= connections);
        CHECK(w.opened <= connections - 1);
        CHECK(w.server.served == SIZE - 777);   // nothing asked twice
        const RangeStats s = w.source.stats();
        CHECK(s.bytes == SIZE - 777 && s.retries == 0 && s.connections <= connections && s.fewest == connections);
    }
}

void test_cuts()
{
    // Three connections lost, one before its first byte: each piece goes on from the byte it reached.
    World w(4);
    w.server.cut_once = { { 0, false }, { 300'001, false }, { 900'000, false } };
    CHECK(w.all(0) == w.server.body);
    CHECK(w.server.served == SIZE);   // no byte twice
    const RangeStats s = w.source.stats();
    CHECK(s.retries == 3 && s.fewest < 4 && w.cuts == 3 && s.bytes == SIZE);
    // A single connection has it too.
    World one(1);
    one.server.cut_once = { { 500'000, false } };
    CHECK(one.all(0) == one.server.body && one.server.served == SIZE && one.opened == 0);
}

// Where the time went: the waits, for an answer or for the rest, apart from the installer's and from the pauses.
void test_time()
{
    for (int connections : { 1, 4 }) {
        World w(connections);
        w.server.late = 40;
        CHECK(w.all(0) == w.server.body);
        const RangeStats s = w.source.stats();
        CHECK(s.answer_seconds > 0.04 && s.answer_seconds <= s.network_seconds && s.answer_seconds > s.network_seconds / 2);
        CHECK(s.held_seconds == 0 && s.write_seconds < s.network_seconds);
    }
    // An installer slower than the server: hardly a wait.
    {
        World      w(4);
        const auto began = std::chrono::steady_clock::now();
        CHECK(w.source.stream(0, SIZE, [](const uint8_t*, size_t) {
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            return true;
        }));
        const RangeStats s = w.source.stats();
        const double     all = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        CHECK(s.write_seconds > s.network_seconds && s.network_seconds + s.write_seconds <= all);
    }
    // Asked to wait a second by the server: neither the network's time nor the installer's.
    {
        World w(1);
        w.server.most_at_once = 0;
        w.server.retry_after = 1;
        std::thread back([&]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            const std::lock_guard<std::mutex> g(w.server.lock);
            w.server.most_at_once = 1000;
        });
        CHECK(w.all(0) == w.server.body);
        back.join();
        const RangeStats s = w.source.stats();
        CHECK(s.held_seconds > 0.9 && s.network_seconds < 0.9);
        CHECK(w.later == 1);
    }
    // A read counts as well.
    World                w(1);
    std::vector<uint8_t> out(1000);
    w.server.late = 40;
    CHECK(w.source.read(5, out.data(), out.size()));
    CHECK(w.source.stats().answer_seconds >= 0.04 && w.source.stats().network_seconds >= w.source.stats().answer_seconds);
}

void test_fewer()
{
    // A server that answers 503 past two requests at a time.
    World w(8);
    w.server.most_at_once = 2;
    CHECK(w.all(0) == w.server.body);
    CHECK(w.server.busy_answers > 0 && w.source.stats().fewest < 8 && w.cuts == 0);
    // One that takes no other connection at all.
    World alone(4);
    alone.most_links = 1;
    CHECK(alone.all(0) == alone.server.body && alone.server.most == 1 && alone.source.stats().fewest == 1);
    // One that asks for too long a wait: given up at once, with the status the retry reads.
    World later(4);
    later.server.most_at_once = 0;
    later.server.retry_after = 601;
    std::string why;
    CHECK(later.all(0, &why).empty() && why.contains("HTTP 503"));
    CHECK(later.server.busy_answers <= 4 && later.later == 0);
    // A stop ends the wait at once.
    World stopped(1);
    stopped.server.most_at_once = 0;
    stopped.server.retry_after = 300;
    const auto  t = std::chrono::steady_clock::now();
    std::thread press([&]() {
        while (stopped.later == 0) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        stopped.stop = true;
    });
    CHECK(stopped.all(0, &why).empty() && why == "cancelled");
    press.join();
    CHECK(std::chrono::steady_clock::now() - t < std::chrono::seconds(5));
}

// What the server says of its bytes: the time waited for them counts for it, until it says something else.
void test_pace()
{
    for (int connections : { 1, 4 }) {
        World w(connections);
        w.server.late = 20;
        w.server.pace = "limited;on=account;for=3600";
        CHECK(w.all(SIZE / 2) == w.server.body.substr(SIZE / 2));
        RangeStats s = w.source.stats();
        CHECK(s.said && s.said->word == lantern::PaceWord::limited && s.said->on == lantern::PaceOn::account && s.said->ends_in == 3600u);
        CHECK(s.said_seconds[0] == s.network_seconds && s.network_seconds > 0 && s.said_seconds[1] == 0);
        // Said no more, or a word that is not known: forgotten.
        const double limited = s.said_seconds[0];
        w.server.pace = "asleep";
        CHECK(w.all(SIZE / 2) == w.server.body.substr(SIZE / 2));
        s = w.source.stats();
        CHECK(!s.said && s.said_seconds[0] == limited && s.network_seconds > limited);
    }
    // With the refusal that asks to wait, too.
    World w(1);
    w.server.most_at_once = 0;
    w.server.retry_after = 1;
    w.server.pace = "busy";
    std::thread back([&]() {
        while (w.later == 0) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        CHECK(w.source.stats().said && w.source.stats().said->word == lantern::PaceWord::busy);
        const std::lock_guard<std::mutex> g(w.server.lock);
        w.server.most_at_once = 1000;
    });
    CHECK(w.all(0) == w.server.body);
    back.join();
}

void test_down()
{
    World w(4);
    w.server.down = true;
    std::string why;
    CHECK(w.all(0, &why).empty() && why.contains("connection"));
    CHECK(w.server.ranges.size() <= 4 * 4);   // each piece tried a few times, no more
    // Back again: the same source goes on.
    w.server.down = false;
    CHECK(w.all(1000) == w.server.body.substr(1000));
}

void test_stop()
{
    World w(4);
    w.server.slow = true;   // a piece takes 160 ms
    std::string why;
    std::thread press([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        w.stop = true;
    });
    const auto        t = std::chrono::steady_clock::now();
    const std::string got = w.all(0, &why);
    press.join();
    CHECK(why == "cancelled" && w.server.now == 0);
    CHECK(got == w.server.body.substr(0, got.size()) && got.size() < SIZE);
    CHECK(std::chrono::steady_clock::now() - t < std::chrono::seconds(2));
}

// A job begun by a version that read smaller pieces: its journal has a byte of
// a content, not a multiple of any piece. Taken up there with other sizes.
void test_taken_up()
{
    for (const uint64_t piece : { PIECE / 2, PIECE * 3, RangeSource::PIECE })
        for (int connections : { 1, 4 }) {
            World       w(connections, piece);
            std::string got;
            const auto  paused = w.source.stream(0, SIZE, [&](const uint8_t* p, size_t n) {
                if (got.size() > 400'000) return false;
                got.append(reinterpret_cast<const char*>(p), n);
                return true;
            });
            CHECK(!paused && paused.error() == "stopped");
            World next(connections, piece == RangeSource::PIECE ? PIECE : RangeSource::PIECE);
            next.server.cut_once = { { 1'000'000, false } };   // and the network lost on the way
            const uint64_t from = got.size();
            got += next.all(from);
            CHECK(got == w.server.body && next.server.served == SIZE - from);
        }
}

// Over one connection the bytes are handed on as they come, not once the piece
// is whole; a pause there is not taken for a cut.
void test_one_as_it_comes()
{
    World  w(1, RangeSource::PIECE);
    size_t got = 0;
    const auto paused = w.source.stream(0, SIZE, [&](const uint8_t*, size_t n) {
        if (got) return false;
        got += n;
        return true;
    });
    CHECK(!paused && paused.error() == "stopped" && got > 0);
    CHECK(w.server.ranges.size() == 1 && w.server.served < SIZE && w.source.stats().retries == 0 && w.cuts == 0);
}

// The server goes into maintenance in the middle of it.
void test_maintenance()
{
    // Waited for where it stands, over several connections as over one: the package is whole, and what waits is told once.
    for (const int connections : { 1, 4 }) {
        World w(connections);
        w.stay = true;
        w.server.close_at = 500'000;
        w.server.handshakes_closed = 1;
        CHECK(w.all(0) == w.server.body);
        CHECK(w.server.handshakes == 2);   // read at the time it gave, by one for all
        REQUIRE(w.held.size() == 2);
        CHECK(w.held[0] && !w.held[1] && w.later == 0);
    }
    // Something else can go meanwhile: it stops at once, saying so, and is taken up from its byte.
    World       w(4);
    std::string why;
    w.server.close_at = 500'000;
    w.server.handshakes_closed = 100;
    const std::string before = w.all(0, &why);
    CHECK(why.starts_with("maintenance") && w.held.empty());
    CHECK(before.size() < SIZE && w.server.body.starts_with(before));
    // Called off while it waits.
    World paused(1);
    paused.stay = true;
    paused.server.close_at = 200'000;
    paused.server.handshakes_closed = 100;
    std::thread       off([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        paused.stop = true;
    });
    (void)paused.all(0, &why);
    off.join();
    CHECK(!why.empty() && !why.starts_with("maintenance"));
}

// Somebody else has the file: a failure is not tried as long, nor a long wait waited for.
void test_in_line()
{
    // A full server: the read ends at once and says so, the bytes had are kept, and the place with them.
    for (const int connections : { 1, 4 }) {
        World       w(connections, PIECE, true);
        std::string why;
        w.server.queued_at = 4;
        const std::string before = w.all(0, &why);
        CHECK(why == IN_LINE);
        CHECK(before.size() < SIZE && w.server.body.starts_with(before));
        CHECK(w.later == 0 && w.held.empty() && w.cuts == 0);   // no failure, nothing asked less
        const auto place = w.line.place();
        REQUIRE(place.has_value());
        CHECK(place->position == 4 && place->wait == 360);
        // Its turn: what is left, from its byte.
        World after(connections, PIECE, true);
        CHECK(before + after.all(before.size()) == after.server.body);
    }
    // A reader that cannot wait is not made to.
    World w;
    w.server.queued_at = 1;
    CHECK(w.all(0) == w.server.body);
}

void test_somebody_else()
{
    std::string why;
    World       alone;
    alone.server.down = true;
    alone.all(0, &why);
    const size_t tries = alone.server.ranges.size();
    World        w;
    w.other = true;
    w.server.down = true;
    w.all(0, &why);
    CHECK(!why.empty() && tries == 4 && w.server.ranges.size() == 2);
    // A short cut is still made up for by the same server
    World cut;
    cut.other = true;
    cut.server.cut_once = { { 300'001, false } };
    CHECK(cut.all(0) == cut.server.body);
    // Asked to come back in a while: not waited for; in a moment: it is
    World busy;
    busy.other = true;
    busy.server.most_at_once = 0;
    busy.server.retry_after = 31;
    busy.all(0, &why);
    CHECK(why.contains("HTTP 503") && busy.server.ranges.size() == 1 && busy.later == 0);
    World moment;
    moment.other = true;
    moment.server.most_at_once = 0;
    moment.server.retry_after = 1;
    std::thread free([&moment]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        const std::lock_guard<std::mutex> g(moment.server.lock);
        moment.server.most_at_once = 1000;
    });
    CHECK(moment.all(0) == moment.server.body && moment.later == 1);
    free.join();
}

// Two servers' readings as one download's.
void test_added_up()
{
    RangeStats a, b;
    a.bytes = 10;
    a.network_seconds = 1;
    a.connections = 4;
    a.fewest = 2;
    a.said_seconds[1] = 1;
    a.said = lantern::Pace{};
    b.bytes = 5;
    b.network_seconds = 2;
    b.held_seconds = 3;
    b.connections = 2;
    b.fewest = 2;
    b.said_seconds[1] = 4;
    a += b;
    CHECK(a.bytes == 15 && a.network_seconds == 3 && a.held_seconds == 3 && a.connections == 4 && a.fewest == 2 && a.said_seconds[1] == 5);
    CHECK(!a.said);   // what is said is the last server's
}

void test_piece_for()
{
    constexpr uint64_t MIB = 1 << 20;
    const auto         mib = [](uint64_t used, uint64_t total, int connections) { return piece_for(used * MIB, total * MIB, connections) / MIB; };
    CHECK(mib(40, 3100, 4) == 8 && mib(40, 3100, 8) == 8);   // over a game, whatever the setting
    CHECK(mib(60, 400, 2) == 8);                             // from the Album
    CHECK(mib(160, 400, 2) == 6);
    CHECK(mib(200, 400, 2) == 2 && mib(390, 400, 2) == 2 && mib(500, 400, 2) == 2);
    // What the pieces take always leaves an install its part, once there is more than it.
    for (uint64_t free = 0; free < 1000; free += 7)
        for (int connections = 1; connections <= 8; connections++) {
            const uint64_t each = mib(0, free, connections);
            CHECK(each >= 2 && each <= 8);
            CHECK(each == 2 || each * (uint64_t)connections + 192 <= free);
        }
}

// The size of a request follows what the install really takes, whatever holds it back.
void test_paced()
{
    constexpr uint64_t MIB = 1 << 20, MOST = RangeSource::PIECE;
    CHECK(paced_piece(0, 4, MOST) == 2 * MIB);             // not known yet
    CHECK(paced_piece(2.0 * MIB, 4, MOST) == 2 * MIB);     // a slow card or a far server
    CHECK(paced_piece(6.0 * MIB, 4, MOST) == 4 * MIB);
    CHECK(paced_piece(12.0 * MIB, 4, MOST) == MOST);
    CHECK(paced_piece(12.0 * MIB, 8, MOST) == 4 * MIB);    // more of them at once: smaller
    CHECK(paced_piece(1e12, 1, MOST) == MOST && paced_piece(1e12, 1, 3 * MIB) == 3 * MIB);
    CHECK(paced_piece(1e12, 4, PIECE) == PIECE && paced_piece(0, 4, PIECE) == PIECE);   // never past the most

    Pace pace;
    CHECK(!pace.went(5 * MIB, 0.5) && pace.get() == 0);
    CHECK(pace.went(5 * MIB, 1) && pace.get() == 10.0 * MIB);
    CHECK(pace.went(2 * MIB, 2) && pace.get() == 6.0 * MIB);   // it slows down: half the way at once
}
}   // namespace

int main()
{
    test_read();
    test_stream();
    test_no_range();
    test_parallel();
    test_cuts();
    test_time();
    test_fewer();
    test_pace();
    test_down();
    test_stop();
    test_taken_up();
    test_one_as_it_comes();
    test_maintenance();
    test_in_line();
    test_somebody_else();
    test_added_up();
    test_piece_for();
    test_paced();
    CHECK_DONE("lantern range: a package read by signed ranges, over one connection and several, passed");
}
