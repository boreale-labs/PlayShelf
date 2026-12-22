// install/http_source.cpp: a content over several connections handed on in
// order; a server that allows fewer of them, read on over one from the byte
// reached; an error that lasts, a sink that refuses, a cancel: ended.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "install/http_source.hpp"
#include "util/http.hpp"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
constexpr size_t SIZE = (18u << 20) + 123;

// The server: `limit` requests at once, those beyond refused; `down`: all are.
struct Server
{
    std::vector<uint8_t> body;
    std::mutex           lock;
    int                  limit = 99, now = 0, most = 0, requests = 0;
    bool                 down = false;

    void reset(int allowed)
    {
        limit = allowed;
        now = most = requests = 0;
        down = false;
    }
};
Server s_server;

bool enter()
{
    const std::lock_guard<std::mutex> g(s_server.lock);
    s_server.requests++;
    if (s_server.down || s_server.now >= s_server.limit) return false;
    s_server.most = std::max(s_server.most, ++s_server.now);
    return true;
}
}   // namespace

namespace http
{
Result<uint64_t> resource_size(const std::string&, const Headers&, const std::string&) { return s_server.body.size(); }

Result<void> range(const std::string&, uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink,
                   const Headers&, const std::atomic<bool>* cancel, const std::string&)
{
    Failure failed;
    failed.error = "HTTP 503";
    if (!enter()) return std::unexpected(failed);
    bool ok = true;
    for (uint64_t at = 0; ok && at < length;) {
        const size_t n = (size_t)std::min<uint64_t>(length - at, 256u << 10);
        std::this_thread::sleep_for(std::chrono::microseconds(200));
        if (cancel && cancel->load()) failed.error = "cancelled", ok = false;
        else if (!sink(s_server.body.data() + offset + at, n)) failed.error = "stopped", ok = false;
        at += n;
    }
    const std::lock_guard<std::mutex> g(s_server.lock);
    s_server.now--;
    if (!ok) return std::unexpected(failed);
    return {};
}
}   // namespace http

namespace
{
using install::Done;
using install::HttpSource;

std::string why(const Done& d) { return d ? "" : d.error(); }

void test_whole(int connections, int limit)
{
    s_server.reset(limit);
    HttpSource src("https://example.org/a.nsp", {}, nullptr, "", connections);
    CHECK(src.open().has_value());
    std::vector<uint8_t> got;
    for (const uint64_t from : { uint64_t(0), uint64_t(777) }) {   // the second goes on as the first ended
        got.clear();
        const Done done = src.stream(from, SIZE - from, [&](const uint8_t* d, size_t n) {
            got.insert(got.end(), d, d + n);
            return true;
        });
        CHECK(done.has_value());
        CHECK(got == std::vector<uint8_t>(s_server.body.begin() + (long)from, s_server.body.end()));
        CHECK(s_server.most <= std::min(connections, limit));
        if (from == 0) s_server.requests = 0;
    }
    if (connections > 1 && limit >= connections) CHECK(s_server.most > 1);
    if (limit < connections) CHECK(s_server.requests == 1);   // one from now on
}

void test_ends()
{
    s_server.reset(99);
    std::atomic<bool> cancel{ false };
    HttpSource        src("https://example.org/a.nsp", {}, &cancel, "", 4);
    CHECK(src.open().has_value());
    const auto take = [](const uint8_t*, size_t) { return true; };

    s_server.down = true;
    CHECK(why(src.stream(0, SIZE, take)) == "HTTP 503");

    s_server.reset(99);
    HttpSource again("https://example.org/a.nsp", {}, &cancel, "", 4);
    CHECK(again.open().has_value());
    size_t taken = 0;
    CHECK(why(again.stream(0, SIZE, [&](const uint8_t*, size_t n) { return (taken += n) < (5u << 20); })) == "stopped");
    CHECK(taken < (6u << 20));   // nothing more was given after the refusal
    CHECK(s_server.now == 0);

    s_server.reset(99);
    CHECK(why(again.stream(0, SIZE, [&](const uint8_t*, size_t) {
        cancel = true;
        return true;
    })) == "cancelled");
    CHECK(s_server.now == 0);
}
}   // namespace

int main()
{
    s_server.body.resize(SIZE);
    for (size_t i = 0; i < SIZE; i++) s_server.body[i] = (uint8_t)(i * 31 + (i >> 9));
    test_whole(1, 99);
    test_whole(4, 99);
    test_whole(8, 2);
    test_whole(4, 1);
    test_ends();
    return CHECK_DONE("http source: whole over 1 to 8 connections, a server that allows fewer, and its ends passed");
}
