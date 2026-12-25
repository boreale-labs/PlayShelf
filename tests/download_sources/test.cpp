// action/download_sources.cpp over scripted servers: a package read from the job's server, then from another one at the
// byte where it failed, each asked with its own token and never told of the other; one set apart, in maintenance or
// removed not asked; what each gave and the time it took; a file fetched whole from several, then from one alone when
// what they gave does not match; one list of the file's chunks for all of them, two that say otherwise, one that nobody
// matches; the mirrors a server names, counted apart.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <algorithm>
#include <atomic>
#include <ctime>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "action/download_sources.hpp"
#include "check.h"
#include "lantern_kit/maintenance.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "temp_dir.hpp"

using namespace download_sources;
using install::RelaySource;

namespace
{
constexpr uint64_t SIZE = 5'000'000;

// A server, at https://<id>.example.org.
struct Server
{
    std::string           id, uid;
    std::atomic<uint64_t> lost_at{ UINT64_MAX };   // its connection breaks at that byte, for good
    std::atomic<int>      status{ 0 };             // what it answers instead of the bytes
    std::atomic<bool>     silent{ false };         // no answer to anything
    std::atomic<uint64_t> flips{ UINT64_MAX };     // sends another byte there
    std::string           index;                   // its list of the file's chunks ("": none)
    std::string           mirror;                  // the host of a mirror it names
    int                   asked = 0, wrong_token = 0, tells = 0;
    std::mutex            lock;
};
std::map<std::string, std::unique_ptr<Server>> s_servers;
std::string                                    s_body;
int                                            s_mirrored = 0, s_told_mirror = 0;   // asked of a mirror; with a token

constexpr size_t CHUNK = 512 << 10;

std::string hex_of(const lantern::Digest& d) { return std::string(lantern::to_hex(d).data(), 64); }

// A list of the file's chunks; the one at `wrong` with another hash.
std::string list_of(size_t wrong = SIZE_MAX, size_t chunk = CHUNK)
{
    std::string chunks;
    for (size_t at = 0; at < s_body.size(); at += chunk) {
        const auto  part = std::string_view(s_body).substr(at, chunk);
        std::string hash = hex_of(lantern::Sha256::of(part));
        if (at / chunk == wrong) hash = std::string(64, '0');
        chunks += (at ? ",[" : "[") + std::to_string(part.size()) + ",\"" + hash + "\"]";
    }
    return R"({"chunker":{"alg":"lantern-fixed-1","size":)" + std::to_string(chunk) + R"(},"chunks":[)" + chunks + R"(],"schema":1,"sha256":")" +
           hex_of(lantern::Sha256::of(s_body)) + R"(","size":)" + std::to_string(SIZE) + "}";
}

lantern::Ed25519Seed grant_seed()
{
    lantern::Ed25519Seed seed{};
    seed.fill(7);
    return seed;
}

std::string grant_of(const Server& s)
{
    const auto        sha = lantern::Sha256::of(s_body);
    const std::time_t until = std::time(nullptr) + 600;
    char              expires[32];
    std::strftime(expires, sizeof expires, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&until));
    return R"({"schema":1,"sha256":")" + hex_of(sha) + R"(","size":)" + std::to_string(SIZE) + R"(,"grant":")" +
           std::string(*lantern::make_grant(grant_seed(), s.uid, sha, SIZE, (std::int64_t)until)) + R"(","expires":")" + expires +
           R"(","sources":[{"url":"https://)" + s.mirror + R"(/blobs/a"}]})";
}

struct Wire final : lantern::Transport
{
    static lantern::Result<void> document(lantern::ResponseHandler& h, const std::string& text)
    {
        if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
        return {};
    }
    static lantern::Result<void> part(lantern::ResponseHandler& h, const std::string& range, uint64_t lost, uint64_t flips)
    {
        char*          dash = nullptr;
        const uint64_t first = std::strtoull(range.c_str() + 6, &dash, 10), last = std::strtoull(dash + 1, nullptr, 10);
        if (first >= lost) return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
        std::string bytes = s_body.substr((size_t)first, (size_t)(std::min(last + 1, lost) - first));
        if (first <= flips && flips < first + bytes.size()) bytes[flips - first] ^= 1;
        if (h.on_status(206) && h.on_header("Content-Range", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(SIZE)))
            (void)h.on_body(std::as_bytes(std::span(bytes)));
        if (last >= lost) return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
        return {};
    }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        const std::string url(r.url);
        if (url.starts_with("https://mirror-of-")) {
            static std::mutex     one;
            const std::lock_guard g(one);
            std::string           range;
            s_mirrored++;
            for (const auto& hd : r.headers) {
                if (hd.name == "Range") range = std::string(hd.value);
                if (hd.name == "Authorization" || std::string_view(hd.value).contains("token-of-")) s_told_mirror++;
            }
            return part(h, range, UINT64_MAX, UINT64_MAX);
        }
        const std::string id = url.substr(8, url.find('.') - 8);
        const auto        it = s_servers.find(id);
        if (it == s_servers.end()) return lantern::fail(lantern::Category::transport, "could not resolve the host");
        Server&     s = *it->second;
        std::string range;
        {
            const std::lock_guard g(s.lock);
            s.asked++;
            for (const auto& hd : r.headers) {
                const std::string value(hd.value);
                if (hd.name == "Range") range = value;
                if (hd.name == "Authorization" && !value.contains("token-of-" + s.uid)) s.wrong_token++;
                for (const auto& [other, server] : s_servers)
                    if (other != id && (value.contains(other) || value.contains(server->uid))) s.tells++;
            }
            for (const auto& [other, server] : s_servers)
                if (other != id && url.contains(other)) s.tells++;
        }
        if (s.silent) return lantern::fail(lantern::Category::transport, "the connection timed out");
        if (url.contains("/chunks/")) return document(h, s.index);
        if (url.contains("/grants/")) return s.mirror.empty() ? document(h, "{}") : document(h, grant_of(s));
        if (range.empty()) {
            const std::string text = "{\"schema\":1,\"uid\":\"" + s.uid +
                                     "\",\"name\":\"" + id + "\",\"motd\":\"\",\"base\":\"/api/lantern\",\"versions\":[1],\"platforms\":[\"switch\"],"
                                     "\"account\":{\"state\":\"active\",\"scopes\":[\"library\"]},\"features\":{\"library\":1" +
                                     (s.mirror.empty() ? "}}" : ",\"peers\":1},\"peers\":{\"grant_lifetime\":600,\"key\":\"" + key() + "\"}}");
            if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        if (s.status) {
            const std::string text = "{\"status\":" + std::to_string(s.status) + ",\"title\":\"no\",\"detail\":\"no\"}";
            if (h.on_status((uint16_t)s.status) && h.on_header("Content-Type", "application/problem+json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        return part(h, range, s.lost_at, s.flips);
    }
    static std::string key()
    {
        lantern::String text;
        const auto      pub = lantern::ed25519_public_key(grant_seed());
        lantern::base64_encode(std::span<const std::uint8_t>(pub.data(), pub.size()), text);
        return std::string(text);
    }
};

struct Store final : lantern::CredentialStore
{
    lantern::Result<std::optional<lantern::Credentials>> load(std::string_view uid, lantern::Allocator allocator) override
    {
        lantern::Credentials c(allocator);
        c.token = "a-token-of-" + std::string(uid);
        return std::optional<lantern::Credentials>(std::move(c));
    }
    lantern::Result<void> store(std::string_view, const lantern::Credentials&) override { return {}; }
    lantern::Result<void> erase(std::string_view) override { return {}; }
};
}   // namespace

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
    lane.trust = std::make_unique<lantern::ServerTrust>();
    lane.transport = std::make_unique<Wire>();
    lane.ok = true;
    return lane;
}
void Platform::close_idle() {}
}   // namespace lantern_kit

namespace
{
download::Place place(const std::string& id) { return { id, "The " + id, "https://" + id + ".example.org/files/a.nsp" }; }

struct World
{
    TempDir                          tmp{ "download_sources", TempDir::Enter };
    std::vector<lantern_kit::Server> servers;
    Others                           others;
    std::vector<Move>                moves;
    std::atomic<bool>                stop{ false };
    std::atomic<int>                 stayed{ 0 };

    World()
    {
        s_servers.clear();
        s_mirrored = s_told_mirror = 0;
        if (s_body.empty()) {
            s_body.resize(SIZE);
            for (size_t i = 0; i < s_body.size(); i++) s_body[i] = (char)((i * 131 + 17) >> 3);
        }
        for (const char* id : { "club", "home", "den" }) {
            auto s = std::make_unique<Server>();
            s->id = id;
            s->uid = "11111111-2222-4333-8444-" + std::string(12, (char)('1' + s_servers.size()));
            lantern_kit::maintenance::forget(s->uid);
            lantern_kit::Server known;
            known.id = id;
            known.name = "The " + std::string(id);
            known.lan_url = "https://" + std::string(id) + ".example.org/";
            known.uid = s->uid;
            servers.push_back(known);
            s_servers[id] = std::move(s);
        }
        save();
        others.set({ place("home"), place("den") });
    }
    ~World() { s_servers.clear(); }
    void save()
    {
        std::string why;
        CHECK(lantern_kit::save_servers(servers, &why));
    }
    // `id` lists the file's chunks so; the places are set again by it.
    void lists(const std::string& id, const std::string& index)
    {
        s_servers.at(id)->index = index;
        others.set({ listed("home"), listed("den") });
    }
    static download::Place listed(const std::string& id)
    {
        download::Place    p = place(id);
        const std::string& index = s_servers.at(id)->index;
        if (!index.empty())
            p.chunks = library::ChunkList{ "https://" + id + ".example.org/chunks/a", index.size(), hex_of(lantern::Sha256::of(index)) };
        return p;
    }
    Supplies supplies()
    {
        Options o;
        o.request = { place("club").url, SIZE, hex_of(lantern::Sha256::of(s_body)), {} };
        o.own = listed("club");
        o.others = &others;
        o.stop = &stop;
        o.connections = 3;
        o.waits.stay = [this]() {
            stayed++;
            return false;
        };
        o.moved = [this](const Move& m) { moves.push_back(m); };
        return Supplies(std::move(o));
    }
};

std::string all_of(RelaySource& relay, std::string* why = nullptr)
{
    std::string got;
    const auto  done = relay.stream(0, SIZE, [&](const uint8_t* d, size_t n) {
        got.append((const char*)d, n);
        return true;
    });
    if (why) *why = done ? "" : done.error();
    else CHECK(done);
    return got;
}

Server& at(const char* id) { return *s_servers.at(id); }

void no_leak()
{
    for (const auto& [id, s] : s_servers) CHECK(s->wrong_token == 0 && s->tells == 0);
}

void test_goes_on()
{
    World w;
    at("club").lost_at = 3'000'001;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    CHECK(w.moves.size() == 1 && w.moves[0].from == "The club" && w.moves[0].to == place("home") && !w.moves[0].wrong);
    const auto served = supplies.served(relay);
    CHECK(served.size() == 2 && served[0].server == "The club" && served[0].bytes + served[1].bytes == SIZE);
    CHECK(at("den").asked == 0);
    const auto stats = supplies.stats();
    CHECK(stats.bytes >= SIZE && stats.retries >= 1);
    no_leak();
}

void test_first_does_not_open()
{
    World w;
    at("club").silent = true;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    CHECK(w.moves.size() == 1 && w.moves[0].from_id == "club" && w.moves[0].to.server_id == "home");
    CHECK(supplies.served(relay).size() == 1);
}

void test_refused_then_the_third()
{
    World w;
    at("club").status = 403;
    at("home").status = 404;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    CHECK(w.moves.size() == 2 && w.moves[1].to.server_id == "den");
    no_leak();
}

void test_nobody()
{
    World w;
    for (const char* id : { "club", "home", "den" }) at(id).lost_at = 100'000;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    std::string why;
    CHECK(all_of(relay, &why) == s_body.substr(0, 100'000));
    CHECK(download::cause_of(why) == download::Cause::Network);
}

// Set apart on either side, gone since, or in maintenance: not asked.
void test_not_asked()
{
    for (const int which : { 0, 1, 2 }) {
        World w;
        at("club").lost_at = 1'000'000;
        auto        supplies = w.supplies();
        RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
        // While it runs
        if (which == 0) w.servers[1].elsewhere = false;
        if (which == 1) w.servers.erase(w.servers.begin() + 1);
        if (which == 2) w.servers[0].elsewhere = false;
        w.save();
        std::string why;
        const auto  got = all_of(relay, &why);
        CHECK(at("home").asked == 0);
        if (which == 2) CHECK(!why.empty() && at("den").asked == 0);
        else CHECK(why.empty() && got == s_body);
    }
}

// One list for all: the server that has none is checked by the first one's, and what it gave wrong is not given.
void test_one_list()
{
    World w;
    w.lists("club", list_of());
    at("club").lost_at = 2'000'001;
    at("home").flips = 3'000'000;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);   // in one go: no byte that was wrong came out
    CHECK(w.moves.size() == 2 && !w.moves[0].wrong && w.moves[1].from_id == "home" && w.moves[1].wrong);
    const auto served = supplies.served(relay);
    CHECK(served.size() == 3 && !served[0].wrong && served[1].wrong && !served[2].wrong);
    CHECK(at("den").asked > 0);
    no_leak();
}

// Two servers that list the same cut with other hashes: their bytes are never in one content together.
void test_two_lists()
{
    World w;
    w.lists("club", list_of());
    w.lists("home", list_of(7));   // a chunk that club never gave
    at("club").lost_at = 2'000'001;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    std::string why;
    const auto  begun = all_of(relay, &why);
    CHECK(why == install::Source::FROM_ITS_START && s_body.starts_with(begun));
    CHECK(relay.again(0, SIZE));
    // Home does not match its own list: den, by the first one's.
    CHECK(s_body.starts_with(all_of(relay, &why)) && why == install::Source::FROM_ITS_START);
    CHECK(relay.again(0, SIZE) && all_of(relay) == s_body);
    // Cut another way: both may be right, the first one goes on
    World other;
    other.lists("club", list_of());
    other.lists("home", list_of(SIZE_MAX, 256 << 10));
    at("club").lost_at = 2'000'001;
    auto        more = other.supplies();
    RelaySource both(SIZE, [&](const RelaySource::Failure* f) { return more.next(f); });
    CHECK(all_of(both) == s_body);
}

// A list that two servers do not match: it is the list that is wrong, and the file is read whole without it.
void test_list_in_doubt()
{
    World w;
    w.lists("club", list_of(3));
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    std::string why;
    std::string got = all_of(relay, &why);
    CHECK(got == s_body.substr(0, 3 * CHUNK) && why == install::Source::FROM_ITS_START);
    CHECK(relay.again(0, SIZE) && all_of(relay) == s_body);
    const auto served = supplies.served(relay);
    CHECK(std::ranges::find(served, "home", &download::Served::server_id)->wrong == false);
    CHECK(at("den").asked == 0);
}

// What a server's mirror gave is that server's, and told apart; the mirror hears of nobody.
void test_mirror()
{
    World w;
    w.lists("club", list_of());
    at("club").mirror = "mirror-of-club.example.net";
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    const auto served = supplies.served(relay);
    CHECK(served.size() == 1 && served[0].server_id == "club" && served[0].bytes == SIZE && served[0].mirrors == SIZE);
    CHECK(s_mirrored > 0 && s_told_mirror == 0 && w.moves.empty());
    no_leak();
}

void test_stopped()
{
    World w;
    at("club").lost_at = 1'000'000;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) {
        if (f) w.stop = true;
        return supplies.next(f);
    });
    std::string why;
    (void)all_of(relay, &why);
    CHECK(why == "cancelled" && at("home").asked == 0);
}

void test_whole_file()
{
    const std::string cut = "transport: connection reset", bad = "integrity: the SHA-256 differs";
    // Cut, then taken up elsewhere
    {
        World                    w;
        Chooser                  c(place("club"), &w.others);
        std::vector<std::string> asked;
        int                      dropped = 0;
        const Fetched            got = fetch_from_any(c, [&](const download::Place& p) {
            asked.push_back(p.server_id);
            return p.server_id == "club" ? Fetched{ .why = cut } : Fetched{ .ok = true };
        }, [&]() { dropped++; }, false, [&](const Move& m) { w.moves.push_back(m); });
        CHECK(got.ok && asked == (std::vector<std::string>{ "club", "home" }) && dropped == 0 && w.moves.size() == 1);
    }
    // What two gave does not match: all of it from one, nobody accused; it is that one then
    {
        World                    w;
        Chooser                  c(place("club"), &w.others);
        std::vector<std::string> asked;
        int                      dropped = 0;
        const Fetched            got = fetch_from_any(c, [&](const download::Place& p) {
            asked.push_back(p.server_id);
            return Fetched{ .ok = p.server_id == "den", .why = p.server_id == "club" ? cut : bad };
        }, [&]() { dropped++; }, false, [&](const Move& m) { w.moves.push_back(m); });
        CHECK(got.ok && asked == (std::vector<std::string>{ "club", "home", "home", "den" }));
        CHECK(dropped >= 2 && w.moves.size() == 2 && !w.moves[0].wrong && w.moves[1].wrong);
    }
    // Checked chunk by chunk: what the file holds is kept, and the next one goes on with it
    {
        World         w;
        Chooser       c(place("club"), &w.others);
        int           dropped = 0, asked = 0;
        const Fetched got = fetch_from_any(c, [&](const download::Place& p) {
            asked++;
            return p.server_id == "club" ? Fetched{ .why = install::Source::WRONG_BYTES } : Fetched{ .ok = true };
        }, [&]() { dropped++; }, true, [&](const Move& m) { w.moves.push_back(m); });
        CHECK(got.ok && dropped == 0 && asked == 2 && w.moves.size() == 1 && w.moves[0].wrong);
    }
    // Stopped
    {
        World   w;
        Chooser c(place("club"), &w.others);
        CHECK(fetch_from_any(c, [&](const download::Place&) { return Fetched{ .stopped = true }; }, []() {}, false, nullptr).stopped);
    }
    // Nobody
    {
        World         w;
        Chooser       c(place("club"), &w.others);
        const Fetched got = fetch_from_any(c, [&](const download::Place&) { return Fetched{ .why = cut }; }, []() {}, false, nullptr);
        CHECK(!got.ok && got.why == cut);
    }
}
}   // namespace

int main()
{
    test_goes_on();
    test_one_list();
    test_two_lists();
    test_list_in_doubt();
    test_mirror();
    test_first_does_not_open();
    test_refused_then_the_third();
    test_nobody();
    test_not_asked();
    test_stopped();
    test_whole_file();
    return CHECK_DONE("download sources: on from another server at the same byte, each with its own token, those set apart not asked passed");
}
