// source/lantern_app/package.cpp, the links a package is read over: the first
// signs in and gives the transport its trust, others come beside it with a
// trust of their own; refused for an address that is not the server's, another
// server at that address, or a console that is not paired; then a package read
// over them; a package fetched into a file by its chunks, some of it from a mirror.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <ctime>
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
    std::string      index;             // its list of the file's chunks
    uint64_t         flips = UINT64_MAX;   // sends another byte there
    bool             mirror = false;    // names one, at https://ash.example.org
    int              mirrored = 0;
    std::vector<uint64_t> from;         // where the ranges asked begin

    Server()
    {
        body.resize(SIZE);
        for (size_t i = 0; i < body.size(); i++) body[i] = (char)((i * 131 + 17) >> 3);
    }
};
Server* s_server = nullptr;

constexpr size_t CHUNK = 1 << 20;
std::string hex_of(const lantern::Digest& d) { return std::string(lantern::to_hex(d).data(), 64); }

std::string list_of(const std::string& body)
{
    std::string chunks;
    for (size_t at = 0; at < body.size(); at += CHUNK) {
        const auto part = std::string_view(body).substr(at, CHUNK);
        chunks += (at ? ",[" : "[") + std::to_string(part.size()) + ",\"" + hex_of(lantern::Sha256::of(part)) + "\"]";
    }
    return R"({"chunker":{"alg":"lantern-fixed-1","size":)" + std::to_string(CHUNK) + R"(},"chunks":[)" + chunks + R"(],"schema":1,"sha256":")" +
           hex_of(lantern::Sha256::of(body)) + R"(","size":)" + std::to_string(body.size()) + "}";
}

lantern::Ed25519Seed grant_seed()
{
    lantern::Ed25519Seed seed{};
    seed.fill(7);
    return seed;
}

std::string grant_key()
{
    lantern::String text;
    const auto      pub = lantern::ed25519_public_key(grant_seed());
    lantern::base64_encode(std::span<const std::uint8_t>(pub.data(), pub.size()), text);
    return std::string(text);
}

std::string grant_of(const Server& s)
{
    const auto        sha = lantern::Sha256::of(s.body);
    const std::time_t until = std::time(nullptr) + 600;
    char              expires[32];
    std::strftime(expires, sizeof expires, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&until));
    return R"({"schema":1,"sha256":")" + hex_of(sha) + R"(","size":)" + std::to_string(SIZE) + R"(,"grant":")" +
           std::string(*lantern::make_grant(grant_seed(), s.uid, sha, SIZE, (std::int64_t)until)) + R"(","expires":")" + expires +
           R"(","sources":[{"url":"https://ash.example.org/blobs/a"}]})";
}

struct Wire final : lantern::Transport
{
    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        std::string range, authorization;
        for (const auto& hd : r.headers) {
            if (hd.name == "Range") range = std::string(hd.value);
            if (hd.name == "Authorization") authorization = std::string(hd.value);
        }
        Server&           s = *s_server;
        const std::string url(r.url);
        const auto        document = [&h](const std::string& text) -> lantern::Result<void> {
            if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        };
        if (url.contains("/chunks/")) return document(s.index);
        if (url.contains("/grants/")) return document(grant_of(s));
        const bool mirror = url.starts_with("https://ash.example.org/");
        if (mirror) {
            const std::lock_guard<std::mutex> g(s.lock);
            s.mirrored++;
        }
        else if (!url.starts_with("https://shelf.example.org/")) {
            const std::lock_guard<std::mutex> g(s.lock);
            s.elsewhere++;
        }
        if (range.empty()) {
            const std::string text = "{\"schema\":1,\"uid\":\"" + s.uid +
                                     "\",\"name\":\"Shelf\",\"motd\":\"\",\"base\":\"/api/lantern\",\"versions\":[1],\"platforms\":[\"switch\"],"
                                     "\"account\":{\"state\":\"active\",\"scopes\":[\"library\"]},\"features\":{\"library\":1" +
                                     (s.mirror ? ",\"peers\":1},\"peers\":{\"grant_lifetime\":600,\"key\":\"" + grant_key() + "\"}}" : "}}");
            if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        {
            const std::lock_guard<std::mutex> g(s.lock);
            s.most = std::max(s.most, ++s.now);
            if (authorization.empty() != mirror) s.unsigned_ranges++;
        }
        char*          dash = nullptr;
        const uint64_t first = std::strtoull(range.c_str() + 6, &dash, 10), last = std::strtoull(dash + 1, nullptr, 10);
        std::string part = s.body.substr((size_t)first, (size_t)(last - first + 1));
        if (!mirror) {
            const std::lock_guard<std::mutex> g(s.lock);
            s.from.push_back(first);
            if (first <= s.flips && s.flips <= last) part[s.flips - first] ^= 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        if (h.on_status(206) && h.on_header("Content-Range", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(SIZE)))
            for (size_t at = 0; at < part.size(); at += 100'000)
                if (!h.on_body(std::as_bytes(std::span(part)).subspan(at, std::min<size_t>(100'000, part.size() - at)))) break;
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

// A file fetched by its chunks: taken up at the last whole one, a mirror's bytes counted, a wrong one never written.
void test_fetch_by_chunks()
{
    World w;
    w.server.index = list_of(w.server.body);
    TempDir           tmp("lantern_link_fetch");
    const std::string path = tmp.path() + "/a.nsp";
    PackageRequest    request{ URL, SIZE, hex_of(lantern::Sha256::of(w.server.body)), {} };
    request.chunks = library::ChunkList{ "https://shelf.example.org/chunks/a", w.server.index.size(), hex_of(lantern::Sha256::of(w.server.index)) };

    fs::write(path, w.server.body.substr(0, 2 * CHUNK + 5));
    const PackageResult whole = fetch_package(w.platform, shelf(), request, path, nullptr, nullptr);
    CHECK(whole.ok && whole.from_mirrors == 0 && fs::read(path) == w.server.body);
    CHECK(w.server.from.front() == 2 * CHUNK);

    fs::write(path, "");
    w.server.flips = 3 * CHUNK + 9;
    const PackageResult wrong = fetch_package(w.platform, shelf(), request, path, nullptr, nullptr);
    CHECK(!wrong.ok && wrong.why == install::Source::WRONG_BYTES && fs::read(path) == w.server.body.substr(0, 3 * CHUNK));
    // The rest from a mirror: the server is not asked for a byte
    w.server.mirror = true;
    w.server.from.clear();
    const PackageResult mirrored = fetch_package(w.platform, shelf(), request, path, nullptr, nullptr);
    CHECK(mirrored.ok && mirrored.from_mirrors == SIZE - 3 * CHUNK && fs::read(path) == w.server.body && w.server.from.empty());
    CHECK(w.server.mirrored > 0 && w.server.unsigned_ranges == 0 && w.server.elsewhere == 0);
}

void test_place_by_chunks()
{
    World w;
    w.server.index = list_of(w.server.body);
    TempDir                      tmp("lantern_link_place");
    const std::vector<PlaceFile> plan = { { "/Games/a.nup", SIZE } };
    PackageRequest               request{ URL, SIZE, hex_of(lantern::Sha256::of(w.server.body)), {} };
    request.chunks = library::ChunkList{ "https://shelf.example.org/chunks/a", w.server.index.size(), hex_of(lantern::Sha256::of(w.server.index)) };
    w.server.flips = 3 * CHUNK + 9;
    const PlaceResult wrong = place_package(w.platform, shelf(), request, plan, tmp.path(), 4, RangeSource::PIECE, nullptr, nullptr);
    CHECK(!wrong.ok && wrong.why == install::Source::WRONG_BYTES);
    const std::string kept = fs::read(tmp.path() + plan[0].path + ".part");
    CHECK(kept.size() <= 3 * CHUNK && w.server.body.starts_with(kept));
    w.server.mirror = true;
    const PlaceResult r = place_package(w.platform, shelf(), request, plan, tmp.path(), 1, RangeSource::PIECE, nullptr, nullptr);
    CHECK(r.ok && r.from_mirrors > 0 && fs::read(tmp.path() + plan[0].path) == w.server.body);
}
}   // namespace

int main()
{
    test_links();
    test_refused();
    test_read();
    test_place();
    test_fetch_by_chunks();
    test_place_by_chunks();
    return CHECK_DONE("lantern link: the first link, those beside it, the refusals and a package read and placed over them passed");
}
