// source/lantern_app/package.cpp, the links a package is read over: the first
// signs in and gives the transport its trust, others come beside it with a
// trust of their own; refused for an address that is not the server's, another
// server at that address, or a console that is not paired; then a package read
// over them.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "check.h"
#include "fs.hpp"
#include "lantern_app/nup_place.hpp"
#include "lantern_app/package.hpp"
#include "lantern_app/range_source.hpp"
#include "lantern_kit/platform.hpp"
#include "temp_dir.hpp"

using namespace lantern_app;

namespace
{
constexpr uint64_t    SIZE = 9'000'000;   // five pieces
constexpr const char* UID = "11111111-2222-4333-8444-555555555555";
constexpr const char* URL = "https://shelf.example.org/files/a.nsp";

// The server, whatever the transport it is reached over.
struct Server
{
    std::string      uid = UID;
    std::string      body;
    std::mutex       lock;
    int              now = 0, most = 0, elsewhere = 0, unsigned_ranges = 0;
    std::atomic<int> transports{ 0 };
    bool             no_more = false;   // no transport but the first

    Server()
    {
        body.resize(SIZE);
        for (size_t i = 0; i < body.size(); i++) body[i] = (char)((i * 131 + 17) >> 3);
    }
};
Server* s_server = nullptr;

struct Wire final : lantern::Transport
{
    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        std::string range, authorization;
        for (const auto& hd : r.headers) {
            if (hd.name == "Range") range = std::string(hd.value);
            if (hd.name == "Authorization") authorization = std::string(hd.value);
        }
        Server& s = *s_server;
        if (!std::string(r.url).starts_with("https://shelf.example.org/")) {
            const std::lock_guard<std::mutex> g(s.lock);
            s.elsewhere++;
        }
        if (range.empty()) {
            const std::string text = "{\"schema\":1,\"uid\":\"" + s.uid +
                                     "\",\"name\":\"Shelf\",\"motd\":\"\",\"base\":\"/api/lantern\",\"versions\":[1],\"platforms\":[\"switch\"],"
                                     "\"account\":{\"state\":\"active\",\"scopes\":[\"library\"]},\"features\":{\"library\":1}}";
            if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        {
            const std::lock_guard<std::mutex> g(s.lock);
            s.most = std::max(s.most, ++s.now);
            if (authorization.empty()) s.unsigned_ranges++;
        }
        char*          dash = nullptr;
        const uint64_t first = std::strtoull(range.c_str() + 6, &dash, 10), last = std::strtoull(dash + 1, nullptr, 10);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        if (h.on_status(206) && h.on_header("Content-Range", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(SIZE)))
            (void)h.on_body(std::as_bytes(std::span(s.body)).subspan((size_t)first, (size_t)(last - first + 1)));
        const std::lock_guard<std::mutex> g(s.lock);
        s.now--;
        return {};
    }
};

struct Store final : lantern::CredentialStore
{
    static inline bool paired = true;
    lantern::Result<std::optional<lantern::Credentials>> load(std::string_view uid, lantern::Allocator allocator) override
    {
        if (!paired || uid != UID) return std::optional<lantern::Credentials>();
        lantern::Credentials c(allocator);
        c.token = "a-token-of-the-test";
        return std::optional<lantern::Credentials>(std::move(c));
    }
    lantern::Result<void> store(std::string_view, const lantern::Credentials&) override { return {}; }
    lantern::Result<void> erase(std::string_view) override { return {}; }
};
}   // namespace

// The platform's part, as on a PC: a transport for each lane, with its trust.
namespace lantern_kit
{
Platform::Platform()
{
    sim_store_ = std::make_unique<Store>();
    transport_ = std::make_unique<Wire>();
    env_ = std::make_unique<Env>(Env{ *transport_, trust_, random_, clock_, "Pulka/test", "switch", "" });
}
Platform::Lane Platform::lane()
{
    Lane lane;
    if (s_server->no_more) return lane;
    s_server->transports++;
    lane.trust = std::make_unique<lantern::ServerTrust>();
    lane.transport = std::make_unique<Wire>();
    lane.ok = true;
    return lane;
}
void Platform::close_idle() {}
}   // namespace lantern_kit

namespace
{
lantern_kit::Server shelf()
{
    lantern_kit::Server s;
    s.id = "s1";
    s.lan_url = "https://shelf.example.org/";
    s.uid = UID;
    return s;
}

struct World
{
    Server   server;
    lantern_kit::Platform platform;
    World()
    {
        s_server = &server;
        Store::paired = true;
    }
};

void test_links()
{
    World       w;
    std::string why;
    const auto  first = open_link(w.platform, shelf(), URL, false, &why);
    CHECK(first && first->client && first->tap && !first->trust && !first->transport);   // the platform's
    CHECK(why.empty());
    const auto more = open_link(w.platform, shelf(), URL, true, &why);
    CHECK(more && more->client && more->trust && more->transport);   // its own
    CHECK(w.server.transports == 1);
    CHECK(w.server.elsewhere == 0);   // the origin asked is the package's, whole
}

void test_refused()
{
    World       w;
    std::string why;
    for (const bool another : { false, true }) {
        why.clear();
        CHECK(!open_link(w.platform, shelf(), "https://elsewhere.example.org/files/a.nsp", another, &why));
        CHECK(!why.empty());
    }
    CHECK(w.server.transports == 0 && w.server.elsewhere == 0);   // nothing was asked of it

    w.server.uid = "99999999-2222-4333-8444-555555555555";
    for (const bool another : { false, true }) {
        why.clear();
        CHECK(!open_link(w.platform, shelf(), URL, another, &why));
        CHECK(why.contains("another server"));
    }
    w.server.uid = UID;
    Store::paired = false;
    for (const bool another : { false, true }) {
        why.clear();
        CHECK(!open_link(w.platform, shelf(), URL, another, &why));
        CHECK(why.contains("not signed in"));
    }
    Store::paired = true;
    w.server.no_more = true;
    why.clear();
    CHECK(!open_link(w.platform, shelf(), URL, true, &why));
    CHECK(!why.empty());
}

void test_read()
{
    for (const bool alone : { false, true }) {
        World w;
        w.server.no_more = alone;
        std::string why;
        auto        first = open_link(w.platform, shelf(), URL, false, &why);
        CHECK(first != nullptr);
        if (!first) return;
        const auto  source = open_ranges(w.platform, shelf(), { URL, SIZE, std::string(64, 'a'), {} }, std::move(first), 4, RangeSource::PIECE, nullptr);
        std::string got;
        CHECK(source->stream(0, SIZE, [&](const uint8_t* p, size_t n) {
            got.append(reinterpret_cast<const char*>(p), n);
            return true;
        }));
        CHECK(got == w.server.body);
        CHECK(alone ? w.server.most == 1 : w.server.most > 1 && w.server.most <= 4);
        CHECK(w.server.unsigned_ranges == 0);   // every link signed in
    }
}

// A NUP package placed on the card, from the server's record to its final name.
void test_place()
{
    World                       w;
    TempDir                     tmp("lantern_link");
    lantern::Sha256             sha;
    sha.update(std::as_bytes(std::span(w.server.body)));
    const std::string           digest(lantern::to_hex(sha.finish()).data(), 64);
    const std::vector<PlaceFile> plan = { { "/Games/a.nup", SIZE } };
    const PackageRequest        request{ URL, SIZE, digest, {} };
    const PlaceResult           r = place_package(w.platform, shelf(), request, plan, tmp.path(), 4, RangeSource::PIECE, nullptr, nullptr);
    CHECK(r.ok);
    CHECK(fs::read(tmp.path() + plan[0].path) == w.server.body);
    CHECK(w.server.most > 1 && w.server.most <= 4);
}
}   // namespace

int main()
{
    test_links();
    test_refused();
    test_read();
    test_place();
    return CHECK_DONE("lantern link: the first link, those beside it, the refusals and a package read and placed over them passed");
}
