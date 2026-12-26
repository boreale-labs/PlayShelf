// install/split_stream.cpp: a range over several connections handed on in
// order and whole, at most so many requests at once, one connection for a
// small range; a request failing, the sink refusing, a cancel: every
// request stopped, the reason given; pieces made smaller when the memory is
// short.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "install/split_stream.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <new>
#include <random>
#include <set>
#include <thread>
#include <tuple>
#include <vector>

using namespace install;

namespace
{
std::atomic<size_t> s_largest{SIZE_MAX};
std::atomic<int>    s_room{0};

std::vector<uint8_t> bytes(size_t n)
{
    std::vector<uint8_t> b(n);
    for (size_t i = 0; i < n; i++) b[i] = (uint8_t)(i * 31 + (i >> 9));
    return b;
}

// A server in memory: each request sends its bytes in small, randomly late
// pieces; `fail_at`: the request covering that offset fails.
struct Server
{
    const std::vector<uint8_t>& body;
    uint64_t                    fail_at = UINT64_MAX;
    std::mutex                  lock;
    int                         now = 0, most = 0, requests = 0;

    explicit Server(const std::vector<uint8_t>& b) : body(b) {}

    RangeFetch fetch()
    {
        return [this](uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink,
                      const std::atomic<bool>* stop) -> Done {
            {
                const std::lock_guard<std::mutex> g(lock);
                requests++;
                most = std::max(most, ++now);
            }
            std::mt19937 rng((unsigned)offset);
            Done         done;
            for (uint64_t at = 0; done && at < length;) {
                if (stop && *stop) {
                    done = fail("cancelled");
                    break;
                }
                if (offset <= fail_at && fail_at < offset + length && at >= length / 2) {
                    done = fail("Recv failure: Connection reset by peer");
                    break;
                }
                const uint64_t n = std::min<uint64_t>(length - at, 700 + rng() % 3000);
                std::this_thread::sleep_for(std::chrono::microseconds(rng() % 300));
                if (!sink(body.data() + offset + at, (size_t)n)) done = fail("stopped");
                at += n;
            }
            const std::lock_guard<std::mutex> g(lock);
            now--;
            return done;
        };
    }
};

constexpr uint64_t CHUNK = 64 << 10;

// Why a step failed; "" when it did not.
template <class T> std::string error_of(const std::expected<T, std::string>& r) { return r ? "" : r.error(); }

void test_in_order()
{
    const auto body = bytes(1 << 20);
    for (int connections : { 1, 2, 4, 8, 12 }) {
        Server               srv(body);
        std::vector<uint8_t> got;
        // A range not on a chunk's edge, its last piece short.
        const uint64_t from = 1234, length = body.size() - 1234 - 777;
        CHECK(split_stream(from, length, connections, srv.fetch(), [&](const uint8_t* d, size_t n) {
            got.insert(got.end(), d, d + n);
            return true;
        }, nullptr, CHUNK));
        CHECK(got == std::vector<uint8_t>(body.begin() + (long)from, body.begin() + (long)(from + length)));
        // Never more requests at once than connections (8 at most).
        CHECK(srv.most <= std::min(connections, MAX_CONNECTIONS));
        if (connections == 1) CHECK(srv.requests == 1);
        else CHECK(srv.requests == (int)((length + CHUNK - 1) / CHUNK));
    }
}

void test_small()
{
    // Less than two chunks: one request, as it is.
    const auto           body = bytes(50 << 10);
    Server               srv(body);
    std::vector<uint8_t> got;
    CHECK(split_stream(0, body.size(), 8, srv.fetch(), [&](const uint8_t* d, size_t n) {
        got.insert(got.end(), d, d + n);
        return true;
    }, nullptr, CHUNK));
    CHECK(got == body && srv.requests == 1);
    CHECK(split_stream(0, 0, 4, srv.fetch(), [](const uint8_t*, size_t) { return false; }));
}

void test_failures()
{
    const auto body = bytes(1 << 20);
    // A request failing: its reason, what came before it handed on in order.
    {
        Server srv(body);
        srv.fail_at = 600 << 10;
        std::vector<uint8_t> got;
        const Done           failed = split_stream(0, body.size(), 4, srv.fetch(), [&](const uint8_t* d, size_t n) {
            got.insert(got.end(), d, d + n);
            return true;
        }, nullptr, CHUNK);
        CHECK(!failed);
        CHECK(error_of(failed) == "Recv failure: Connection reset by peer");
        // The failing piece (576 to 640 KiB) may have handed on some of its
        // bytes first, none past it.
        CHECK(got.size() < (640u << 10) && std::equal(got.begin(), got.end(), body.begin()));
        CHECK(srv.now == 0);   // every request ended
    }
    // The sink refusing (a pause): "stopped".
    {
        Server     srv(body);
        size_t     taken = 0;
        const Done stopped = split_stream(0, body.size(), 4, srv.fetch(), [&](const uint8_t*, size_t n) {
            taken += n;
            return taken < (300u << 10);
        }, nullptr, CHUNK);
        CHECK(!stopped);
        CHECK(error_of(stopped) == "stopped" && srv.now == 0);
    }
    // A cancel from outside: "cancelled".
    {
        Server            srv(body);
        std::atomic<bool> cancel{false};
        size_t            taken = 0;
        const Done        cancelled = split_stream(0, body.size(), 4, srv.fetch(), [&](const uint8_t*, size_t n) {
            taken += n;
            if (taken > (200u << 10)) cancel = true;
            return true;
        }, &cancel, CHUNK);
        CHECK(!cancelled);
        CHECK(error_of(cancelled) == "cancelled" && srv.now == 0);
    }
}
// Pieces written straight into their buffers: in order and whole, no more
// buffers than connections, the pieces one by one over a single connection.
void test_fill()
{
    const auto body = bytes(1 << 20);
    for (int connections : { 1, 3, 8, 12 }) {
        std::mutex                 lock;
        std::set<const uint8_t*>   buffers;
        std::vector<uint8_t>       got;
        int                        now = 0, most = 0;
        const RangeFill fill = [&](uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& filled,
                                   const std::atomic<bool>*) -> Done {
            {
                const std::lock_guard<std::mutex> g(lock);
                buffers.insert(out.data());
                most = std::max(most, ++now);
            }
            CHECK(out.size() <= CHUNK);
            for (size_t at = 0; at < out.size();) {
                const size_t n = std::min<size_t>(out.size() - at, 9000);
                std::copy_n(body.begin() + (long)(offset + at), n, out.begin() + (long)at);
                at += n;
                std::this_thread::sleep_for(std::chrono::microseconds((offset >> 14) % 90));
                if (!filled(at)) break;
            }
            const std::lock_guard<std::mutex> g(lock);
            now--;
            return {};
        };
        const uint64_t from = 4321, length = body.size() - 5000;
        CHECK(split_fill(from, length, connections, fill, [&](const uint8_t* d, size_t n) {
            got.insert(got.end(), d, d + n);
            return true;
        }, nullptr, CHUNK));
        CHECK(got == std::vector<uint8_t>(body.begin() + (long)from, body.begin() + (long)(from + length)));
        CHECK(most <= std::min(connections, MAX_CONNECTIONS));
        CHECK((int)buffers.size() <= std::min(connections, MAX_CONNECTIONS));
    }
    // One connection: a stop and a refusal end it as over several.
    std::atomic<bool> cancel{false};
    const RangeFill   none = [&](uint64_t, std::span<uint8_t>, const std::function<bool(size_t)>&, const std::atomic<bool>*) -> Done {
        cancel = true;
        return {};
    };
    CHECK(error_of(split_fill(0, body.size(), 1, none, [](const uint8_t*, size_t) { return true; }, &cancel, CHUNK)) == "cancelled");
    CHECK(error_of(split_fill(0, body.size(), 1, none, [](const uint8_t*, size_t) { return false; }, nullptr, CHUNK)) == "stopped");
}

// Pieces whose size changes on the way: in order and whole, over one
// connection and several.
void test_sizes()
{
    const auto body = bytes(3 << 20);
    for (int connections : { 1, 4 }) {
        std::mutex           lock;
        std::set<size_t>     sizes;
        std::vector<uint8_t> got;
        const RangeFill fill = [&](uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& filled,
                                   const std::atomic<bool>*) -> Done {
            {
                const std::lock_guard<std::mutex> g(lock);
                sizes.insert(out.size());
            }
            std::copy_n(body.begin() + (long)offset, out.size(), out.begin());
            std::this_thread::sleep_for(std::chrono::microseconds((offset >> 12) % 700));
            (void)filled(out.size());
            return {};
        };
        uint64_t size = 0;
        CHECK(split_fill(0, body.size(), connections, fill, [&](const uint8_t* d, size_t n) {
            got.insert(got.end(), d, d + n);
            return true;
        }, nullptr, CHUNK, [&](uint64_t) { return size += 5000; }));   // up to past CHUNK: held to it
        CHECK(got == body && sizes.size() > 10 && *sizes.rbegin() == CHUNK);
    }
}

// No room for the pieces asked: smaller ones, over as many connections, then
// fewer connections.
void test_short_of_memory()
{
    const auto body = bytes(20 << 20);
    for (const auto& [largest, room, pieces, connections] :
         { std::tuple<size_t, int, size_t, int>{ 5 << 20, 100, 4 << 20, 3 }, { 3 << 20, 100, 2 << 20, 3 }, { 3 << 20, 2, 2 << 20, 2 } }) {
        std::mutex               lock;
        std::set<const uint8_t*> buffers;
        size_t                   most = 0;
        std::vector<uint8_t>     got;
        got.reserve(body.size());
        const RangeFill fill = [&](uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& filled,
                                   const std::atomic<bool>*) -> Done {
            {
                const std::lock_guard<std::mutex> g(lock);
                buffers.insert(out.data());
                most = std::max(most, out.size());
            }
            std::copy_n(body.begin() + (long)offset, out.size(), out.begin());
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            (void)filled(out.size());
            return {};
        };
        s_largest = largest;
        s_room = room;
        const Done done = split_fill(0, body.size(), 3, fill, [&](const uint8_t* d, size_t n) {
            got.insert(got.end(), d, d + n);
            return true;
        }, nullptr, 8 << 20);
        s_largest = SIZE_MAX;
        CHECK(done && got == body && most == pieces && (int)buffers.size() <= connections);
    }
}

// More pieces held than connections: a slow first one lets the other connection take those after it, and the caller is
// told which one is waited for, then that it is over.
void test_held()
{
    const auto           body = bytes(8 << 16);
    std::vector<uint8_t> got;
    std::atomic<int>     had = 0, ahead = 0, ended = 0;
    std::atomic<bool>    waited = false;
    const Done           done = split_fill(0, body.size(), 2, [&](uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& filled, const std::atomic<bool>*) -> Done {
        if (offset == 0) {
            for (int k = 0; k < 500 && (had < 5 || !waited); k++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
            ahead = had.load();
        }
        std::copy_n(body.begin() + (long)offset, out.size(), out.begin());
        had++;
        (void)filled(out.size());
        return {};
    }, [&](const uint8_t* d, size_t n) {
        got.insert(got.end(), d, d + n);
        return true;
    }, nullptr, 1 << 16, {}, { .held = 6, .waits = [&](uint64_t at) { if (at == 0) waited = true; }, .ending = [&]() { ended++; } });
    CHECK(done && got == body);
    CHECK(ahead == 5 && waited && ended == 1);   // six held, the first one included
}
}   // namespace

// The memory running short: a block of a MiB or more is refused past
// `s_largest` bytes, or once `s_room` of them were given.
void* operator new(size_t n)
{
    if (n >= (1u << 20) && s_largest != SIZE_MAX && (n > s_largest || s_room-- <= 0)) throw std::bad_alloc();
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

int main()
{
    test_in_order();
    test_small();
    test_failures();
    test_fill();
    test_sizes();
    test_short_of_memory();
    test_held();
    return CHECK_DONE("split stream: in order over 1 to 8 connections, a small range, a failure, a refusal and a cancel passed");
}
