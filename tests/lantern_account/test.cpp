// source/lantern_app/account.cpp over a scripted server: what it says of
// itself, the account with and without the right to read it, a server that has
// none, when signing in again is worth offering, and signing out: told to the
// server first, a suspended account's too, and always done here. Then its
// messages: read by pages, sent once, marked as read, removed, and each way
// they are refused.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <algorithm>
#include <functional>
#include <map>

#include "check.h"
#include "lantern_app/account.hpp"
#include "lantern_app/memory_store.hpp"
#include "lantern_app/messages.hpp"

using namespace lantern_app;
using server_space::Got;
using server_space::Sent;

namespace
{
constexpr const char* HOST = "https://shelf.example.org";

struct Script
{
    std::string account = "1";   // features.account
    std::string state = "active";
    std::string scopes = R"("library","account")";                // of the token
    std::string account_scopes = R"("library","account")";       // of the account
    std::string messages = "0";  // features.messages
    int         days = 30;
    bool        down = false;
    std::map<std::string, uint16_t> fails;   // the status of a route, by its end
};

struct Net final : lantern::Transport
{
    Script                   s;
    std::vector<std::string> asked;    // "DELETE /account/devices/current"
    std::vector<std::string> bearer;   // of each, "" without one
    std::vector<std::string> query;    // the same
    std::string              body;     // the last one sent

    static lantern::Result<void> say(lantern::ResponseHandler& h, uint16_t status, const std::string& body)
    {
        if (!h.on_status(status) || !h.on_header("Content-Type", status < 400 ? "application/json" : "application/problem+json")) return {};
        if (!body.empty()) (void)h.on_body({ reinterpret_cast<const std::byte*>(body.data()), body.size() });
        return {};
    }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        if (s.down) return lantern::fail(lantern::Category::transport, "connection refused");
        std::string token;
        for (const auto& header : r.headers)
            if (header.name == "Authorization") token = std::string(header.value);
        std::string path(r.url.substr(std::string_view(HOST).size()));
        if (path == "/.well-known/lantern") {
            const bool mine = !token.empty();
            return say(h, 200, R"({"schema":1,"uid":"u-1","name":"Living room shelf","base":"/api/lantern","versions":[1],"platforms":["switch"],
              "software":{"name":"ExampleShelf","version":"2.7.0"},
              "about":{"provider":"Camille","text":"The family's shelf.","website":{"url":"https://example.org","external":true},"account_url":"https://shelf.example.org/account"},
              "account":{"name":"lea","state":")" + (mine ? s.state : "anonymous") + R"(","scopes":[)" + (mine ? s.scopes : "") + R"(],"rating_cap":{"age":12}},
              "limits":{"page_size":200,"message_size":600,"activity_days":)" + std::to_string(s.days) + R"(},
              "features":{"library":1,"pairing":1,"signatures":1,"account":)" + (mine && s.state == "active" ? s.account : "0") + ",\"messages\":" + (mine ? s.messages : "0") + "}}");
        }
        path = path.substr(std::string_view("/api/lantern/v1").size());
        query.push_back(path.find('?') == std::string::npos ? "" : path.substr(path.find('?') + 1));
        path = path.substr(0, path.find('?'));
        body.assign(reinterpret_cast<const char*>(r.body.data()), r.body.size());
        asked.push_back((r.method == lantern::Method::delete_ ? "DELETE " : r.method == lantern::Method::post ? "POST " : "GET ") + path);
        bearer.push_back(token);
        if (const auto it = s.fails.find(path); it != s.fails.end())
            return say(h, it->second, "{\"status\":" + std::to_string(it->second) + (it->second == 401 ? R"(,"code":"unauthorized"})" : "}"));
        if (r.method == lantern::Method::delete_ || path == "/messages/read") return say(h, 204, "");
        if (path == "/messages" && r.method == lantern::Method::post)
            return say(h, 200, R"({"schema":1,"id":"m_9","from":"account","device":"Living room","created":"2026-12-21T20:05:00Z","body":"Hello"})");
        if (path == "/messages" && query.back().find("cursor=") != std::string::npos)
            return say(h, 200, R"({"schema":1,"unread":1,"next":null,"items":[
              {"id":"m_1","from":"server","announcement":true,"level":"loud","author":"Camille","created":"2026-12-20T20:00:00Z","body":"Welcome","read":true}]})");
        if (path == "/messages")
            return say(h, 200, R"({"schema":1,"unread":1,"next":"c_2","items":[
              {"id":"m_3","from":"server","level":"important","author":"Camille","created":"2026-12-21T20:03:00Z","body":"Try again","read":false,
               "subject":{"kind":"title","platform":"switch","title_id":"0100ABCD00020000"}},
              {"id":"m_2","from":"account","device":"Living room","created":"2026-12-21T20:00:00Z","body":"It stops"}]})");
        if (path == "/apps") return say(h, 200, R"({"schema":1,"items":[],"next":null})");
        const std::string device = R"({"id":"d_1","device":"Living room","current":true,"app":{"name":"Pulka","version":"1.2.0"},"scopes":[)" + s.scopes
                                   + R"(],"bound":true,"created":"2026-11-02T09:12:03Z","last_used":"2026-12-21T20:03:00Z","rating_cap":{"age":12}})";
        const bool reads = s.scopes.find("account") != std::string::npos;
        if (path == "/account")
            return say(h, 200, R"({"schema":1,"name":"lea","state":"active","created":"2026-10-30T18:00:00Z",)"
                                   + (reads ? "\"scopes\":[" + s.account_scopes + "]," : "") + "\"device\":" + device + R"(,"totals":{"saves":14}})");
        if (path == "/account/devices") return say(h, 200, R"({"schema":1,"items":[)" + device + R"(],"total":1,"next":null})");
        if (path == "/account/activity")
            return say(h, 200, R"({"schema":1,"next":null,"items":[
              {"id":"a4","kind":"download","time":"2026-12-21T20:03:00Z","device":"Living room","platform":"switch","title_id":"0100ABCD00010000","name":"Tide Runner"},
              {"id":"a3","kind":"download","time":"2026-12-21T20:02:00Z","device":"Living room","platform":"switch","title_id":"0100ABCD00020000"},
              {"id":"a2","kind":"danced","time":"2026-12-21T20:01:00Z","device":"Living room"},
              {"id":"a1","kind":"signed_in","time":"2026-12-21T19:58:00Z","device":"Living room"}]})");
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
    library::Server      server;

    World()
    {
        server.id = "a1";
        server.wan_url = HOST;
        server.uid = "u-1";
        store.held.emplace();
        store.held->token = "et_fictional";
    }
    server_space::AccountReply account() { return read_account(server, env, store); }
};

void test_server()
{
    World w;
    const ServerReply r = read_server(w.server, w.env, w.store);
    CHECK(r.got == Got::OK && r.server.name == "Living room shelf" && r.server.address == "shelf.example.org");
    CHECK(r.server.provider == "Camille" && r.server.software == "ExampleShelf 2.7.0" && r.server.website == "https://example.org");
    CHECK(r.server.account_url == "https://shelf.example.org/account" && r.server.logo.empty() && !r.server.key_checked);
    w.net.s.down = true;
    CHECK(read_server(w.server, w.env, w.store).got == Got::UNREACHABLE);
}

void test_account()
{
    World w;
    const auto r = w.account();
    CHECK(r.got == Got::OK && r.account.name == "lea" && r.account.max_age == 12 && r.account.saves == 14 && r.account.requests == -1);
    CHECK(r.account.since == 1793383200 && !r.account.limited && r.account.activity_days == 30);
    if (!CHECK(r.account.devices && r.account.devices->size() == 1 && r.account.activity)) return;
    CHECK(r.account.devices->front().current && r.account.devices->front().app == "Pulka");
    // The kind it does not know is skipped; a game without a name keeps its id.
    if (!CHECK(r.account.activity->size() == 3)) return;
    CHECK((*r.account.activity)[0].subject == "Tide Runner" && (*r.account.activity)[1].subject == "0100ABCD00020000");
    CHECK((*r.account.activity)[2].kind == server_space::Activity::Kind::SIGNED_IN && (*r.account.activity)[2].subject == "Living room");

    // The server keeps no activity: not an empty list.
    w.net.s.days = 0;
    CHECK(!w.account().account.activity && w.account().account.devices);
    // A list that fails takes nothing else away.
    w.net.s.days = 30;
    w.net.s.fails["/account/devices"] = 500;
    const auto part = w.account();
    CHECK(part.got == Got::OK && !part.account.devices && part.account.activity);
}

// An access of before Pulka asked for the account: said, with no list asked
// for; not when it asked and the server refused, nor on a server without one.
void test_limited()
{
    World w;
    w.net.s.scopes = R"("library")";
    auto r = w.account();
    CHECK(r.got == Got::OK && r.account.limited && !r.account.devices && !r.account.activity);
    CHECK(w.net.asked == std::vector<std::string>{ "GET /account" });
    CHECK(fetch(w.server, w.env, w.store).account_again);
    Connected c = connect(w.server, w.env, w.store);
    if (!CHECK(c.client.has_value())) return;
    CHECK(may_gain_account(w.server, *c.client));
    w.server.asked = { "library", "account" };
    CHECK(!may_gain_account(w.server, *c.client) && !w.account().account.limited);
    CHECK(!fetch(w.server, w.env, w.store).account_again);

    w.server.asked.clear();
    w.net.s.account = "0";
    w.net.asked.clear();
    r = w.account();
    CHECK(r.got == Got::OK && r.account.name == "lea" && r.account.max_age == 12 && !r.account.limited && w.net.asked.empty());

    // The account was given more since: signing in again would show it.
    World more;
    more.server.asked = { "library", "account" };
    more.net.s.account_scopes = R"("library","account","messages")";
    CHECK(more.account().account.limited);
    more.net.s.account_scopes = R"("library","account")";
    CHECK(!more.account().account.limited);
    more.net.s.account_scopes = R"("library","account","saves")";
    CHECK(more.account().account.limited);
}

void test_errors()
{
    World w;
    w.net.s.fails["/account"] = 401;
    CHECK(w.account().got == Got::SIGNED_OUT);
    w.net.s.fails["/account"] = 403;
    CHECK(w.account().got == Got::NOT_ALLOWED);
    w.net.s.fails["/account"] = 503;
    CHECK(w.account().got == Got::UNREACHABLE);
    w.net.s.fails["/account"] = 500;
    CHECK(w.account().got == Got::FAILED);
    w.net.s.down = true;
    CHECK(w.account().got == Got::UNREACHABLE);
    w.net.s.down = false;
    w.store.held.reset();
    CHECK(w.account().got == Got::SIGNED_OUT);
}

void test_clear()
{
    World       w;
    std::string why;
    CHECK(clear_activity(w.server, w.env, w.store, &why) && w.net.asked.back() == "DELETE /account/activity");
    w.net.s.fails["/account/activity"] = 500;
    CHECK(!clear_activity(w.server, w.env, w.store, &why) && !why.empty());
}

void test_sign_out()
{
    std::string why;
    for (const std::string how : { "active", "frozen" }) {
        World w;
        w.net.s.state = how;
        CHECK(sign_out(w.server, w.env, w.store, &why) == SignedOut::Everywhere && !w.store.held);
        CHECK(w.net.asked == std::vector<std::string>{ "DELETE /account/devices/current" } && w.net.bearer.back() == "Bearer et_fictional");
    }
    // Withdrawn there already: nothing is left. A server too old, or one that
    // fails: forgotten here all the same, and said.
    for (const auto& [status, end] : std::map<uint16_t, SignedOut>{ { 401, SignedOut::Everywhere }, { 404, SignedOut::HereOnly }, { 500, SignedOut::HereOnly } }) {
        World w;
        w.net.s.fails["/account/devices/current"] = status;
        CHECK(sign_out(w.server, w.env, w.store, &why) == end && !w.store.held);
    }
    World w;
    w.net.s.down = true;
    CHECK(sign_out(w.server, w.env, w.store, &why) == SignedOut::HereOnly && !w.store.held && !why.empty());
    // Another server at the address: never given the token.
    World other;
    other.server.uid = "u-2";
    CHECK(sign_out(other.server, other.env, other.store, &why) == SignedOut::HereOnly && !other.store.held && other.net.asked.empty());
}
// Signed in to a server with messages, and allowed to read them.
struct MessagesWorld : World
{
    MessagePages pages;
    MessagesWorld()
    {
        net.s.messages = "1";
        net.s.scopes = net.s.account_scopes = R"("library","account","messages")";
    }
    server_space::ConversationReply read(const std::string& before = "") { return read_messages(server, env, store, pages, before); }
    server_space::SendReply send(const std::string& text) { return send_message(server, env, store, { text, "00112233445566778899aabbccddeeff" }); }
};

void test_messages()
{
    MessagesWorld w;
    const auto    r = w.read();
    if (!CHECK(r.got == Got::OK && r.conversation.messages.size() == 2 && r.conversation.more)) return;
    CHECK(r.conversation.max_bytes == 600 && r.conversation.can_write);
    const auto& theirs = r.conversation.messages[0];
    CHECK(theirs.id == "m_3" && !theirs.mine && theirs.unread && theirs.important && !theirs.everyone && theirs.author == "Camille");
    CHECK(theirs.about == "0100ABCD00020000" && theirs.when > r.conversation.messages[1].when);
    const auto& mine = r.conversation.messages[1];
    CHECK(mine.mine && !mine.unread && mine.device == "Living room" && mine.body == "It stops");

    // The ones before any of that page are on the next one, which is the last.
    const auto older = w.read("m_2");
    CHECK(w.net.query.back().find("cursor=c_2") != std::string::npos);
    if (!CHECK(older.got == Got::OK && older.conversation.messages.size() == 1 && !older.conversation.more)) return;
    CHECK(older.conversation.messages[0].everyone && !older.conversation.messages[0].important && !older.conversation.messages[0].unread);
    const size_t asked = w.net.asked.size();
    CHECK(w.read("m_1").got == Got::OK && w.net.asked.size() == asked);   // nothing older: not asked

    const auto sent = w.send("Hello");
    CHECK(sent.sent == Sent::OK && sent.message.id == "m_9" && sent.message.mine && w.net.asked.back() == "POST /messages");
    CHECK(w.net.body.find("00112233445566778899aabbccddeeff") != std::string::npos && w.net.body.find("Hello") != std::string::npos);
    CHECK(mark_read(w.server, w.env, w.store, "m_3") && w.net.asked.back() == "POST /messages/read" && w.net.body.find("m_3") != std::string::npos);
    std::string why;
    CHECK(remove_message(w.server, w.env, w.store, "m_3", &why) && w.net.asked.back() == "DELETE /messages/m_3");
    w.net.s.fails["/messages/m_3"] = 404;   // removed from another device
    CHECK(remove_message(w.server, w.env, w.store, "m_3", &why));
    w.net.s.fails["/messages/m_3"] = 500;
    CHECK(!remove_message(w.server, w.env, w.store, "m_3", &why) && !why.empty());
    w.net.s.fails["/messages/read"] = 500;
    CHECK(!mark_read(w.server, w.env, w.store, "m_3"));
}

void test_messages_refused()
{
    const std::map<uint16_t, std::pair<Got, Sent>> ends = {
        { 401, { Got::SIGNED_OUT, Sent::SIGNED_OUT } },    { 403, { Got::NOT_ALLOWED, Sent::NOT_ALLOWED } },
        { 404, { Got::NOT_OFFERED, Sent::NOT_OFFERED } },  { 413, { Got::FAILED, Sent::TOO_LONG } },
        { 429, { Got::FAILED, Sent::TOO_MANY } },          { 500, { Got::FAILED, Sent::FAILED } },
        { 503, { Got::UNREACHABLE, Sent::UNREACHABLE } },
    };
    for (const auto& [status, end] : ends) {
        MessagesWorld w;
        w.net.s.fails["/messages"] = status;
        CHECK(w.read().got == end.first && w.send("Hello").sent == end.second);
    }
    MessagesWorld w;
    w.net.asked.clear();
    CHECK(w.send(std::string(601, 'a')).sent == Sent::TOO_LONG && w.net.asked.empty());   // not even sent
    w.net.s.messages = "0";   // turned off by who runs the server
    CHECK(w.read().got == Got::NOT_OFFERED && w.send("Hello").sent == Sent::NOT_OFFERED && w.net.asked.empty());
    w.net.s.down = true;
    CHECK(w.read().got == Got::UNREACHABLE && w.send("Hello").sent == Sent::UNREACHABLE);
}

// What the catalogue's reading says of the messages, for the bell.
void test_messages_waiting()
{
    MessagesWorld w;
    Fetched       f = fetch(w.server, w.env, w.store);
    CHECK(f.status == Status::Ok && f.messages && !f.messages_again && f.unread == 1 && f.newest_message == "m_3");
    w.net.s.fails["/messages"] = 500;   // the catalogue is read all the same
    f = fetch(w.server, w.env, w.store);
    CHECK(f.status == Status::Ok && f.messages && f.unread == 0);

    // Not a right of this access: never asked for, then refused, then given to
    // the account since.
    w.net.s.scopes = w.net.s.account_scopes = R"("library","account")";
    w.net.asked.clear();
    f = fetch(w.server, w.env, w.store);
    CHECK(f.messages && f.messages_again && f.unread == 0 && std::ranges::count(w.net.asked, "GET /messages") == 0);
    w.server.asked = { "library", "account", "messages" };
    f = fetch(w.server, w.env, w.store);
    CHECK(!f.messages && !f.messages_again);
    w.net.s.account_scopes = R"("library","account","messages")";
    f = fetch(w.server, w.env, w.store);
    CHECK(f.messages && f.messages_again);

    w.net.s.messages = "0";
    f = fetch(w.server, w.env, w.store);
    CHECK(!f.messages && !f.messages_again);
}
}   // namespace

int main()
{
    test_server();
    test_account();
    test_limited();
    test_errors();
    test_clear();
    test_sign_out();
    test_messages();
    test_messages_refused();
    test_messages_waiting();
    CHECK_DONE("lantern account: the server's page, the account and its lists, when to sign in again, signing out, the messages passed");
}
