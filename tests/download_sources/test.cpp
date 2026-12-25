// action/download_sources.cpp over scripted servers: a package read from the job's server, then from another one at the
// byte where it failed, each asked with its own token and never told of the other; one set apart, in maintenance or
// removed not asked; what each gave and the time it took; a file fetched whole from several, then from one alone when
// what they gave does not match.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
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
    int                   asked = 0, wrong_token = 0, tells = 0;
    std::mutex            lock;
};
std::map<std::string, std::unique_ptr<Server>> s_servers;
std::string                                    s_body;

struct Wire final : lantern::Transport
{
    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        const std::string url(r.url);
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
        if (range.empty()) {
            const std::string text = "{\"schema\":1,\"uid\":\"" + s.uid +
                                     "\",\"name\":\"" + id + "\",\"motd\":\"\",\"base\":\"/api/lantern\",\"versions\":[1],\"platforms\":[\"switch\"],"
                                     "\"account\":{\"state\":\"active\",\"scopes\":[\"library\"]},\"features\":{\"library\":1}}";
            if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        if (s.status) {
            const std::string text = "{\"status\":" + std::to_string(s.status) + ",\"title\":\"no\",\"detail\":\"no\"}";
            if (h.on_status((uint16_t)s.status) && h.on_header("Content-Type", "application/problem+json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        char*          dash = nullptr;
        const uint64_t first = std::strtoull(range.c_str() + 6, &dash, 10), last = std::strtoull(dash + 1, nullptr, 10);
        const uint64_t lost = s.lost_at;
        if (first >= lost) return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
        const uint64_t n = std::min(last + 1, lost) - first;
        if (h.on_status(206) && h.on_header("Content-Range", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(SIZE)))
            (void)h.on_body(std::as_bytes(std::span(s_body)).subspan((size_t)first, (size_t)n));
        if (first + n <= last) return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
        return {};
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
    Supplies supplies()
    {
        Options o;
        o.request = { place("club").url, SIZE, std::string(64, 'a'), {} };
        o.own = place("club");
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
    test_first_does_not_open();
    test_refused_then_the_third();
    test_nobody();
    test_not_asked();
    test_stopped();
    test_whole_file();
    return CHECK_DONE("download sources: on from another server at the same byte, each with its own token, those set apart not asked passed");
}
