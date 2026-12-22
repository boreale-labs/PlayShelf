// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/session.hpp"

#include "lantern_app/catalog_map.hpp"
#include "util/klog.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string_view>
#include <vector>

namespace lantern_app
{
namespace
{
constexpr uint32_t APPS_PER_PAGE = 200;
constexpr size_t    MAX_SHEETS = 300;   // games whose sheet is asked after the catalogue (BATCH at a time)
constexpr size_t    BATCH = 100;        // § 7.2: ids per request
constexpr int      MAX_PAGES = 1000;   // MAX_ITEMS at APPS_PER_PAGE, with room

long long ms_since(std::chrono::steady_clock::time_point t0)
{
    return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
}

std::string without_slash(std::string u)
{
    while (!u.empty() && u.back() == '/') u.pop_back();
    return u;
}

lantern::ClientConfig config_of(const Env& env, const std::string& origin)
{
    lantern::ClientConfig c;
    c.origin          = origin;
    c.user_agent      = env.user_agent;
    c.platform        = env.platform;
    c.accept_language = env.language;
    c.random          = &env.random;
    c.clock           = &env.clock;
    c.trust           = &env.trust;
    return c;
}

// The trust for a server of this uid: the key it pinned, else the
// authorities' word.
void prepare_trust(Env& env, const std::string& uid, lantern::CredentialStore& store)
{
    env.trust.require_ca();
    if (uid.empty()) {
        klog::verbose("lantern", "trust: no uid, authorities only");
        return;
    }
    const auto kept = store.load(uid, {});
    if (kept && *kept && (*kept)->spki) {
        env.trust.pin(*(*kept)->spki);
        klog::verbose("lantern", "trust: key pinned from the credential store");
    } else {
        klog::verbose("lantern", "trust: no pinned key, authorities only");
    }
}
}   // namespace

bool session_closed(const lantern::Error& e)
{
    const lantern::Code code = e.effective_code();
    return e.status() == 401 && code != lantern::Code::signature_expired && code != lantern::Code::signature_replayed;
}

std::string describe(const lantern::Error& e)
{
    return session_closed(e) ? "the server closed this console's session: sign in again" : plain(e);
}

std::string plain(const lantern::Error& e)
{
    const std::string_view cat = lantern::category_name(e.category());
    std::string            out(cat);
    if (!e.detail().empty()) out += ": " + std::string(e.detail());
    else if (e.status() != 0) out += ": HTTP " + std::to_string(e.status());
    return out;
}

bool has_scope(std::span<const lantern::String> scopes, std::string_view scope)
{
    return std::ranges::any_of(scopes, [&](const lantern::String& s) { return std::string_view(s) == scope; });
}

bool may_gain_account(const library::Server& server, const lantern::Client& client)
{
    return client.offers(lantern::Family::account) > 0 && !has_scope(client.server()->account.scopes, "account")
           && std::ranges::find(server.asked, "account") == server.asked.end();
}

bool may_gain_messages(const library::Server& server, lantern::Client& client)
{
    const auto& mine = client.server()->account.scopes;
    if (client.offers(lantern::Family::messages) == 0 || has_scope(mine, "messages")) return false;
    if (std::ranges::find(server.asked, "messages") == server.asked.end()) return true;
    // Asked for and refused, unless the account was given it since.
    if (client.offers(lantern::Family::account) == 0 || !has_scope(mine, "account")) return false;
    const auto account = client.account();
    if (!account) klog::debug("lantern", "messages: the account's rights not read: {}", plain(account.error()));
    return account && *account && has_scope((**account).scopes, "messages");
}

bool unreachable(const lantern::Error& e)
{
    return e.category() == lantern::Category::transport || (e.status() >= 502 && e.status() <= 504);
}

std::string choose(const library::Server& server, Env& env, lantern::CredentialStore& store)
{
    const library::Endpoints e{server.lan_url, server.wan_url, server.connection};
    const auto               t0 = std::chrono::steady_clock::now();
    klog::debug("lantern", "choose endpoint: lan={} wan={} mode={}", !server.lan_url.empty(), !server.wan_url.empty(),
                (int)server.connection);
    std::string chosen = without_slash(library::choose_endpoint(e, [&](const std::string& url) {
        const auto  p0  = std::chrono::steady_clock::now();
        const char* way = url == server.lan_url ? "lan" : "wan";
        prepare_trust(env, server.uid, store);
        auto client = lantern::Client::create(env.transport, config_of(env, without_slash(url)));
        if (!client) {
            klog::debug("lantern", "probe {}: no client ({})", way, describe(client.error()));
            return false;
        }
        const auto shake = client->handshake();
        klog::debug("lantern", "probe {}: handshake {} in {} ms", way, shake.has_value() ? "answered" : "failed",
                    ms_since(p0));
        return shake.has_value();
    }));
    klog::debug("lantern", "choose endpoint: {} in {} ms", chosen.empty() ? "none" : "picked", ms_since(t0));
    return chosen;
}

Status sign_in(lantern::Client& client, lantern::CredentialStore& store, std::string* why)
{
    const auto signed_in = client.sign_in(store);
    if (!signed_in) {
        *why = describe(signed_in.error());
        return Status::Failed;
    }
    if (!*signed_in) {
        *why = "this console is not signed in to the server";
        return Status::NotPaired;
    }
    // What a server offers depends on who asks (SPEC.md § 4.2): a private one
    // offers nothing before the token, so its handshake is read again with it.
    const auto mine = client.handshake();
    if (!mine) {
        *why = describe(mine.error());
        return session_closed(mine.error()) ? Status::Closed : Status::Failed;
    }
    if (!*mine) {
        *why = "the server speaks a newer version of Lantern than this one reads";
        return Status::Failed;
    }
    if ((**mine).account.state == "frozen") {
        *why = "the server suspended this console's access";
        return Status::Failed;
    }
    return Status::Ok;
}

Connected reach(const library::Server& server, Env& env, lantern::CredentialStore& store)
{
    Connected c;
    const auto t0 = std::chrono::steady_clock::now();
    klog::debug("lantern", "connect: uid {}", server.uid.empty() ? "unknown" : "known");
    c.endpoint = choose(server, env, store);
    if (!c.endpoint.starts_with("https://")) {
        c.why = "the server has no https:// address";
        klog::warn("lantern", "connect: {}", c.why);
        return c;
    }
    c.on_lan = !server.lan_url.empty() && c.endpoint == without_slash(server.lan_url);

    prepare_trust(env, server.uid, store);
    auto created = lantern::Client::create(env.transport, config_of(env, c.endpoint));
    if (!created) {
        c.why = describe(created.error());
        klog::warn("lantern", "connect: client not created: {}", c.why);
        return c;
    }
    c.client.emplace(std::move(*created));
    auto shake = c.client->handshake();
    // A saved address that does not answer: the server of this uid asked for on the network, before
    // anything secret is sent (the handshake and its key come first, as ever).
    if (!shake && !server.uid.empty() && env.relocate) {
        const std::string moved = without_slash(env.relocate(server.uid));
        klog::debug("lantern", "connect: saved address silent, relocated on the network: {}",
                    moved.empty() ? "not found" : "found");
        if (moved.starts_with("https://") && moved != c.endpoint) {
            auto again = lantern::Client::create(env.transport, config_of(env, moved));
            if (again) {
                auto answer = again->handshake();
                if (answer && *answer) {
                    c.client.emplace(std::move(*again));
                    c.endpoint = moved;
                    c.on_lan   = true;
                    shake      = std::move(answer);
                }
            }
        }
    }
    if (!shake) {
        c.why = describe(shake.error());
        c.unreachable = unreachable(shake.error());
        klog::warn("lantern", "connect: handshake failed: {} ({} ms)", c.why, ms_since(t0));
        // A server of this network with a certificate of its own, never signed
        // in to: signing in is what shows its key and keeps it.
        if (server.uid.empty() && c.on_lan && shake.error().category() == lantern::Category::refused)
            c.status = Status::NotPaired;
        c.client.reset();
        return c;
    }
    if (!*shake) {
        c.why = "the server speaks a newer version of Lantern than this one reads";
        klog::warn("lantern", "connect: {}", c.why);
        c.client.reset();
        return c;
    }
    c.name = library::display_text(std::string((**shake).name), 128);
    c.uid  = std::string((**shake).uid);
    if (!server.uid.empty() && c.uid != server.uid) {
        c.why = "this is another server than the one that was paired";
        klog::warn("lantern", "connect: {}", c.why);
        c.client.reset();
        return c;
    }
    klog::verbose("lantern", "connect: handshake lan={} in {} ms", c.on_lan, ms_since(t0));
    c.status = Status::Ok;
    return c;
}

Connected connect(const library::Server& server, Env& env, lantern::CredentialStore& store)
{
    const auto t0 = std::chrono::steady_clock::now();
    Connected  c = reach(server, env, store);
    if (c.status != Status::Ok) return c;
    c.status = sign_in(*c.client, store, &c.why);
    if (c.status != Status::Ok) {
        klog::warn("lantern", "connect: not signed in: {}", c.why);
        c.client.reset();
        return c;
    }
    const lantern::Handshake& hs = *c.client->server();
    if (hs.peers) {
        if (const auto key = lantern::grant_key_of(hs)) {
            char hex[3];
            for (uint8_t b : *key) {
                std::snprintf(hex, sizeof hex, "%02x", b);
                c.grant_key += hex;
            }
        }
    }
    klog::info("lantern", "connected ({}) in {} ms", c.on_lan ? "lan" : "wan", ms_since(t0));
    klog::debug("lantern", "connect: grant key {}", c.grant_key.empty() ? "none" : "held");
    return c;
}

Fetched fetch(const library::Server& server, Env& env, lantern::CredentialStore& store)
{
    Fetched f;
    const auto t0 = std::chrono::steady_clock::now();
    klog::debug("lantern", "fetch: catalogue start");
    Connected c = connect(server, env, store);
    f.status   = c.status;
    f.why      = c.why;
    f.endpoint = c.endpoint;
    f.on_lan   = c.on_lan;
    f.name     = c.name;
    f.uid      = c.uid;
    if (c.status != Status::Ok) {
        klog::debug("lantern", "fetch: stopped, not connected");
        return f;
    }
    f.status = Status::Failed;
    lantern::Client& client = *c.client;
    f.catalog.motd = library::display_text(std::string(client.server()->motd), 512);
    f.cheats   = client.offers(lantern::Family::cheats) > 0;
    f.saves    = client.offers(lantern::Family::saves) > 0;
    f.requests = client.offers(lantern::Family::requests) > 0;
    f.account  = client.offers(lantern::Family::account) > 0;
    f.account_again = may_gain_account(server, client);
    klog::debug("lantern", "fetch: offers cheats={} saves={} requests={} account={} (to sign in again for: {})", f.cheats, f.saves,
                f.requests, f.account, f.account_again);

    AppIndex index;
    lantern::AppsQuery query;
    query.page_size = APPS_PER_PAGE;
    std::string cursor;
    for (int page = 0; page < MAX_PAGES; page++) {
        query.cursor = cursor;
        const auto p0   = std::chrono::steady_clock::now();
        const auto apps = client.apps(query);
        if (!apps) {
            f.why = describe(apps.error());
            if (session_closed(apps.error())) f.status = Status::Closed;
            klog::warn("lantern", "fetch: apps page {} failed: {}", page, f.why);
            return f;
        }
        if (!*apps) {
            f.why = "the server lists its apps in a newer version than this one reads";
            klog::warn("lantern", "fetch: {}", f.why);
            return f;
        }
        add_apps(f.catalog, index, (*apps)->items, f.endpoint);
        klog::verbose("lantern", "fetch: apps page {} -> {} items in {} ms (total {})", page, (*apps)->items.size(),
                      ms_since(p0), f.catalog.items.size());
        cursor.assign((*apps)->next);
        if (cursor.empty() || f.catalog.truncated) break;
    }
    if (!cursor.empty()) f.catalog.truncated = true;
    klog::debug("lantern", "fetch: {} items, truncated={}, {} ms", f.catalog.items.size(), f.catalog.truncated,
                ms_since(t0));

    if (client.offers(lantern::Family::sections) > 0) {
        const auto sections = client.sections();
        if (sections && *sections) {
            add_sections(f.catalog, index, (*sections)->sections);
            klog::debug("lantern", "fetch: {} sections", (*sections)->sections.size());
        } else {
            klog::warn("lantern", "fetch: sections unavailable, left out");
        }
    }
    // The sheets of the first games (name, publisher, date, genres, icon): a
    // failure only leaves them out, the catalogue is read.
    if (client.offers(lantern::Family::titles) > 0) {
        std::vector<std::string> ids;
        for (const library::Item& item : f.catalog.items) {
            if (ids.size() >= MAX_SHEETS) break;
            char hex[17];
            std::snprintf(hex, sizeof hex, "%016llx", (unsigned long long)library::base_of(item.title_id));
            if (std::ranges::find(ids, hex) == ids.end()) ids.emplace_back(hex);
        }
        for (size_t at = 0; at < ids.size(); at += BATCH) {
            std::vector<std::string_view> batch;
            for (size_t i = at; i < ids.size() && i < at + BATCH; i++) batch.emplace_back(ids[i]);
            const auto sheets = client.titles(batch);
            if (!sheets || !*sheets) {
                klog::warn("lantern", "fetch: sheets batch at {} unavailable, the rest left out", at);
                break;
            }
            add_titles(f.catalog, f.titles, (*sheets)->titles, f.endpoint);
            klog::verbose("lantern", "fetch: sheets batch at {}: {} of {} asked", at, (*sheets)->titles.size(),
                          batch.size());
        }
        klog::debug("lantern", "fetch: sheets asked for {} games", ids.size());
    }
    // How many messages wait: a failure only leaves them out.
    if (client.offers(lantern::Family::messages) > 0) {
        f.messages_again = may_gain_messages(server, client);
        f.messages       = f.messages_again || has_scope(client.server()->account.scopes, "messages");
        if (f.messages && !f.messages_again) {
            lantern::PageQuery newest;
            newest.page_size = 1;
            const auto page = client.messages(newest);
            if (page && *page) {
                f.unread = (int)std::min<uint64_t>((*page)->unread, 9999);
                if (!(*page)->items.empty()) f.newest_message = std::string((*page)->items.front().id);
            } else {
                klog::warn("lantern", "fetch: messages left out: {}", page ? "a newer version" : plain(page.error()));
            }
        }
        klog::debug("lantern", "fetch: messages={} (to sign in again for: {}), {} unread", f.messages, f.messages_again, f.unread);
    }
    f.status = Status::Ok;
    klog::info("lantern", "catalogue fetched: {} items, {} ms", f.catalog.items.size(), ms_since(t0));
    return f;
}

lantern::Result<Pairing> begin_pairing(const std::string& endpoint, bool on_lan, const PairingAsk& ask, Env& env)
{
    // A LAN server vouched for by no authority: its key is taken, shown
    // next to the code and pinned once the code is given (§ 5.3).
    const bool take = !ask.key && on_lan && ask.invitation.empty();
    klog::info("lantern", "pairing: begin ({}, {})", on_lan ? "lan" : "wan",
               ask.key ? "one key accepted" : take ? "key unverified" : "authorities only");
    if (ask.key) env.trust.pin(*ask.key);
    else if (take) env.trust.allow_unverified();
    else env.trust.require_ca();
    auto created = lantern::Client::create(env.transport, config_of(env, without_slash(endpoint)));
    if (!created) {
        klog::warn("lantern", "pairing: client not created: {}", plain(created.error()));
        return std::unexpected(created.error());
    }
    Pairing p;
    p.client   = std::make_unique<lantern::Client>(std::move(*created));
    p.endpoint = endpoint;
    p.on_lan   = on_lan;
    const auto shake = p.client->handshake();
    if (!shake) {
        klog::warn("lantern", "pairing: handshake failed: {}", plain(shake.error()));
        return std::unexpected(shake.error());
    }
    if (!*shake) {
        klog::warn("lantern", "pairing: the server speaks a newer version");
        return lantern::fail(lantern::Category::unsupported, "a newer version of Lantern than this one reads");
    }
    p.uid  = std::string((*shake)->uid);
    p.name = library::display_text(std::string((*shake)->name), 128);

    // "Pulka/1.2.0": the app beside the console's name in the server's lists.
    lantern::ClientApp app;
    const size_t       slash = env.user_agent.find('/');
    app.name.assign(env.user_agent.substr(0, slash));
    if (slash != std::string::npos) app.version.assign(env.user_agent.substr(slash + 1));
    lantern::PairingOptions opt;
    opt.device = ask.device;
    opt.invitation = ask.invitation;
    opt.scopes = SCOPES;
    opt.app    = &app;
    auto started = p.client->start_pairing(opt);
    if (!started) {
        klog::warn("lantern", "pairing: start refused: {}", plain(started.error()));
        return std::unexpected(started.error());
    }
    p.pairing         = std::move(*started);
    p.code            = std::string(p.pairing.code.code);
    p.verify          = std::string(p.pairing.code.verify);
    p.verify_complete = std::string(p.pairing.code.verify_complete);
    p.fingerprint     = std::string(p.pairing.fingerprint_view());
    klog::info("lantern", "pairing: code issued, waiting for approval");
    return p;
}

lantern::Result<bool> poll_pairing(Pairing& p, lantern::CredentialStore& store)
{
    const auto state = p.client->poll_pairing(p.pairing, &store);
    if (!state) {
        klog::warn("lantern", "pairing: poll failed: {}", plain(state.error()));
        return std::unexpected(state.error());
    }
    klog::verbose("lantern", "pairing: poll state {}", (int)*state);
    if (*state == lantern::PollState::paired) klog::info("lantern", "pairing: paired");
    return *state == lantern::PollState::paired;
}

}   // namespace lantern_app
