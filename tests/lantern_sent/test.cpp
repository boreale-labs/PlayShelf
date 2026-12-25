// source/lantern_app/sent_games.cpp over a scripted server: what this console
// does with a game told once, an age limit that rules "auto" out, the answers
// said in their order and forgotten once the server has them or will never
// take them, the games read page after page, and an access older than them.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <functional>
#include <map>

#include "check.h"
#include "lantern_app/sent_games.hpp"
#include "lantern_kit/memory_store.hpp"

using namespace lantern_app;
using namespace lantern_kit;
using Got = SentLook::Got;

namespace
{
constexpr const char* HOST = "https://shelf.example.org";

struct Net final : lantern::Transport
{
    std::string scopes = R"("library","account","pickups")", account_scopes = scopes, offered = "1", cap;
    bool        down = false, refuses_auto = false;
    std::map<std::string, uint16_t> fails;   // the status of a route, by its end
    std::string                     closes;  // the route, by its end, where its maintenance begins
    std::vector<std::string>        asked;   // "PUT /pickups/pk_1/state {...}"

    static lantern::Result<void> say(lantern::ResponseHandler& h, uint16_t status, const std::string& body)
    {
        if (!h.on_status(status) || !h.on_header("Content-Type", status < 400 ? "application/json" : "application/problem+json")) return {};
        if (!body.empty()) (void)h.on_body({ reinterpret_cast<const std::byte*>(body.data()), body.size() });
        return {};
    }
    static std::string pickup(const std::string& id, const std::string& title, const std::string& more)
    {
        return R"({"id":")" + id + R"(","platform":"switch","title_id":")" + title + R"(","created":"2026-12-24T09:12:00Z","updated":"2026-12-24T09:12:00Z",)" + more + "}";
    }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        if (down) return lantern::fail(lantern::Category::transport, "connection refused");
        std::string token;
        for (const auto& header : r.headers)
            if (header.name == "Authorization") token = std::string(header.value);
        std::string path(r.url.substr(std::string_view(HOST).size()));
        if (path == "/.well-known/lantern") {
            const bool mine = !token.empty();
            return say(h, 200, R"({"schema":1,"uid":"u-1","name":"Living room shelf","base":"/api/lantern","versions":[1],"platforms":["switch"],
              "account":{"name":"lea","state":")" + std::string(mine ? "active" : "anonymous") + R"(","scopes":[)" + (mine ? scopes : "") + "]" + cap + R"(},
              "limits":{"page_size":200,"pickup_days":30},
              "features":{"library":1,"pairing":1,"signatures":1,"account":)" + (mine ? "1" : "0") + ",\"pickups\":" + (mine ? offered : "0") + "}}");
        }
        path = path.substr(std::string_view("/api/lantern/v1").size());
        const std::string query = path.find('?') == std::string::npos ? "" : path.substr(path.find('?'));
        path = path.substr(0, path.find('?'));
        const std::string body(reinterpret_cast<const char*>(r.body.data()), r.body.size());
        const std::string how = r.method == lantern::Method::put ? "PUT " : r.method == lantern::Method::get ? "GET " : "? ";
        asked.push_back(how + path + query + (body.empty() ? "" : " " + body));
        if (!closes.empty() && path.ends_with(closes)) return say(h, 503, R"({"schema":1,"status":503,"code":"maintenance","title":"In maintenance"})");
        for (const auto& [end, status] : fails)
            if (path.ends_with(end)) return say(h, status, "{\"status\":" + std::to_string(status) + "}");
        if (path == "/account")
            return say(h, 200, R"({"schema":1,"name":"lea","state":"active","created":"2026-10-30T18:00:00Z","scopes":[)" + account_scopes
                                   + R"(],"device":{"id":"d_1","device":"Living room","current":true,"scopes":[)" + scopes + R"(],"app":{"name":"Pulka","version":"1.2.0"},"bound":true,"created":"2026-11-02T09:12:03Z","last_used":"2026-12-21T20:03:00Z"},"totals":{"saves":1}})");
        if (path == "/pickups/consoles/current") {
            if (refuses_auto && body.find("auto") != std::string::npos) return say(h, 403, R"({"status":403,"code":"forbidden"})");
            const std::string accept = body.find("auto") != std::string::npos ? "auto" : body.find("none") != std::string::npos ? "none" : "ask";
            return say(h, 200, R"({"schema":1,"id":"d_1","device":"Living room","platform":"switch","accept":")" + accept + R"(","current":true,"last_used":"2026-12-24T18:03:00Z"})");
        }
        if (path.starts_with("/pickups/"))
            return say(h, 200, R"({"schema":1,)" + pickup("pk_1", "0100ABCD00010000", R"("console":"d_1","state":"queued")").substr(1));
        if (path == "/pickups" && query.find("cursor=") == std::string::npos)
            return say(h, 200, R"({"schema":1,"total":6,"next":"p2","items":[)"
                                   + pickup("pk_1", "0100ABCD00010000", R"("name":"Frostline Tales","console":"d_1","state":"waiting","by":"Lea's phone","expires":"2027-01-23T09:12:00Z")") + ","
                                   + pickup("pk_2", "0100ABCD00020000", R"("console":"d_2","state":"waiting")") + ","
                                   + pickup("pk_3", "0100ABCD00030000", R"("console":"d_1","state":"dancing")") + ","
                                   + pickup("pk_4", "0100ABCD00040000", R"("console":"d_1","state":"installed")") + "]}");
        if (path == "/pickups") return say(h, 200, R"({"schema":1,"next":null,"items":[)" + pickup("pk_5", "0100ABCD00050000", R"("console":"d_1","state":"queued")") + "]}");
        return say(h, 404, R"({"status":404})");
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

struct FixedClock final : lantern::Clock
{
    std::int64_t unix_seconds() override { return 1'800'000'000; }
};

struct World
{
    Net                  net;
    Random               random;
    FixedClock           clock;
    MemoryStore          store;
    lantern::ServerTrust trust;
    Env                  env{ net, trust, random, clock, "Pulka/test", "switch", "" };
    Server               server;
    sent_games::Of       mine;

    World()
    {
        server.id = "a1", server.wan_url = HOST, server.uid = "u-1";
        store.held.emplace();
        store.held->token = "et_fictional";
    }
    SentLook look() { return look_at_sent(server, mine, env, store); }
};

void test_first_look()
{
    World          w;
    const SentLook l = w.look();
    CHECK(l.got == Got::Yes && l.read && l.accept == "ask" && l.console == "d_1" && !l.capped);
    CHECK(w.net.asked.size() == 3 && w.net.asked[0].starts_with("PUT /pickups/consoles/current") && w.net.asked[0].find("\"ask\"") != std::string::npos);
    CHECK(w.net.asked[1].find("console=current") != std::string::npos && w.net.asked[1].find("state=open") != std::string::npos);
    // Another console's, one over, and one of a state it does not know: left aside.
    CHECK(l.games.size() == 2);
    if (l.games.size() != 2) return;
    CHECK(l.games[0].id == "pk_1" && l.games[0].title_id == 0x0100ABCD00010000 && l.games[0].name == "Frostline Tales" && l.games[0].by == "Lea's phone");
    CHECK(l.games[0].created > 0 && l.games[0].expires > l.games[0].created && l.games[0].state == "waiting");
    CHECK(l.games[1].id == "pk_5" && l.games[1].by.empty() && l.games[1].state == "queued" && l.games[1].expires == 0);
}

void test_told_once()
{
    World w;
    w.mine.told = "ask", w.mine.console = "d_1";
    CHECK(w.look().read && w.net.asked.size() == 2);   // the list alone
    w.net.asked.clear();
    w.mine.accept = "none";   // stopped: said, and nothing asked for
    const SentLook l = w.look();
    CHECK(l.got == Got::Yes && l.accept == "none" && !l.read && l.games.empty() && w.net.asked.size() == 1);
}

void test_age_limit()
{
    World w;
    w.net.cap = R"(,"rating_cap":{"age":12})";
    w.mine.accept = "auto";
    const SentLook l = w.look();
    CHECK(l.capped && l.accept == "ask" && w.net.asked[0].find("auto") == std::string::npos);
    // A limit the server knows of and did not say
    World late;
    late.net.refuses_auto = true;
    late.mine.accept = "auto";
    const SentLook m = late.look();
    CHECK(m.capped && m.accept == "ask" && m.read && late.net.asked.size() == 4);
    World free;
    free.mine.accept = "auto";
    CHECK(free.look().accept == "auto");
}

void test_words()
{
    World w;
    w.mine.told = "ask", w.mine.console = "d_1";
    w.mine.say("pk_1", "seen");
    w.mine.say("pk_7", "declined");
    w.mine.say("pk_8", "failed", "space");
    w.net.fails["/pickups/pk_7/state"] = 409;
    const SentLook l = w.look();
    CHECK(l.said == w.mine.words && l.read);
    CHECK(w.net.asked[0].starts_with("PUT /pickups/pk_1/state") && w.net.asked[2].find("space") != std::string::npos);
    // The server goes away on the way: what follows waits, in its order.
    w.net.fails.clear();
    w.net.fails["/pickups/pk_7/state"] = 503;
    const SentLook cut = w.look();
    CHECK(cut.said.size() == 1 && cut.said[0].id == "pk_1" && !cut.read);
    // In maintenance: no refusal, it waits just as well.
    w.net.fails.clear();
    w.net.closes = "/pickups/pk_7/state";
    const SentLook closed = w.look();
    CHECK(closed.said.size() == 1 && closed.said[0].id == "pk_1" && !closed.read);
}

void test_not_there()
{
    World down;
    down.net.down = true;
    CHECK(down.look().got == Got::NoAnswer);
    World none;
    none.net.offered = "0";
    none.net.scopes = none.net.account_scopes = R"("library","account")";
    CHECK(none.look().got == Got::No);
    World old;   // signed in before Pulka asked for it
    old.net.offered = "0";
    old.net.scopes = R"("library","account")";
    CHECK(old.look().got == Got::Again);
    World silent;   // the list alone does not come: nothing is known of it
    silent.net.fails["/pickups"] = 500;
    const SentLook l = silent.look();
    CHECK(l.got == Got::Yes && !l.read && l.games.empty() && l.console == "d_1");
}
}   // namespace

int main()
{
    test_first_look();
    test_told_once();
    test_age_limit();
    test_words();
    test_not_there();
    return CHECK_DONE("lantern sent: told once, the age limit, answers in order, pages, older access passed");
}
