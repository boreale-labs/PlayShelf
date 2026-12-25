// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/sent_games.hpp"

#include <algorithm>
#include <cstdlib>
#include <string_view>

#include <lantern/pickups.hpp>

#include "lantern_app/answers.hpp"
#include "lantern_kit/maintenance.hpp"
#include "library/catalog.hpp"
#include "library/server_reason.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;
using Got = SentLook::Got;

namespace
{
constexpr int MAX_PAGES = 10;
constexpr size_t MAX_NAME = 160;

bool holds(const lantern::Vector<lantern::String>& scopes, std::string_view scope)
{
    return std::ranges::any_of(scopes, [&](const lantern::String& s) { return std::string_view(s) == scope; });
}

uint64_t title_of(std::string_view text)
{
    if (text.size() != 16 || text.find_first_not_of("0123456789ABCDEFabcdef") != std::string_view::npos) return 0;
    return std::strtoull(std::string(text).c_str(), nullptr, 16);
}

// The server has it for the account, not for the access this console was given.
bool may_gain(const Server& server, lantern::Client& client)
{
    const auto& mine = client.server()->account.scopes;
    if (holds(mine, "pickups") || client.offers(lantern::Family::account) == 0 || !holds(mine, "account")) return false;
    const auto account = client.account();
    if (!account) klog::debug("sent", "the account's rights not read: {}", plain(account.error()));
    const bool gains = account && *account && holds((**account).scopes, "pickups");
    klog::debug("sent", "no right to what is sent; signing in again would give it: {} (asked for before: {})", gains,
                std::ranges::find(server.asked, "pickups") != server.asked.end());
    return gains;
}

// Says what this console does with a game; false when nothing more can be said now.
bool tell_accept(lantern::Client& client, const sent_games::Of& mine, SentLook* look)
{
    std::string accept = look->capped && mine.accept == "auto" ? "ask" : mine.accept;
    if (accept == mine.told && !mine.console.empty()) {
        look->accept  = accept;
        look->console = mine.console;
        klog::verbose("sent", "the server knows already: {}", accept);
        return true;
    }
    auto answer = client.say_what_pickups_do(accept);
    if (!answer && answer.error().status() == 403 && accept == "auto") {
        klog::warn("sent", "the server refuses \"auto\" for this console: asking first");
        look->capped = true;
        accept       = "ask";
        answer       = client.say_what_pickups_do(accept);
    }
    if (!answer || !*answer) {
        look->why = answer ? "the server answers in a newer version than this one reads" : plain(answer.error());
        if (library::in_maintenance(look->why)) klog::info("sent", "what this console does with a game said later: the server is in maintenance");
        else klog::warn("sent", "what this console does with a game not said: {}", look->why);
        return false;
    }
    look->accept  = accept;
    look->console = text((*answer)->id);
    klog::info("sent", "the server told what this console does with a game: {}", accept);
    return true;
}

// The answers in their order; false when the server went silent on the way.
bool tell_words(lantern::Client& client, const sent_games::Of& mine, SentLook* look)
{
    for (const sent_games::Word& w : mine.words) {
        const auto answer = client.say_pickup(w.id, w.state, w.reason);
        if (answer) {
            klog::info("sent", "{}: {} {}", w.id, w.state, w.reason);
        } else if (lantern_kit::maintenance::in_maintenance(answer.error()) || no_answer(answer.error()) || session_closed(answer.error()) || answer.error().status() == 429) {
            look->why = plain(answer.error());
            klog::debug("sent", "{} answer(s) to say later: {}", mine.words.size() - look->said.size(), look->why);
            return false;
        } else if (const int status = (int)answer.error().status(); status == 404 || status == 409) {
            klog::debug("sent", "{}: {} not taken ({}): withdrawn, or over already", w.id, w.state, status);
        } else {
            klog::warn("sent", "{}: {} refused, dropped: {}", w.id, w.state, plain(answer.error()));
        }
        look->said.push_back(w);
    }
    return true;
}

bool read_open(lantern::Client& client, SentLook* look)
{
    std::string cursor;
    for (int page = 0; page < MAX_PAGES; page++) {
        lantern::PickupsQuery query;
        query.console = "current";
        query.state   = "open";
        query.cursor  = cursor;
        const auto answer = client.pickups(query);
        if (!answer || !*answer) {
            look->why = answer ? "the server lists them in a newer version than this one reads" : plain(answer.error());
            if (library::in_maintenance(look->why)) klog::info("sent", "what is sent read later: the server is in maintenance");
            else klog::warn("sent", "what is sent not read, page {}: {}", page, look->why);
            look->games.clear();
            return false;
        }
        for (const lantern::Pickup& p : (*answer)->items) {
            // Not this console's, over, of a state or a platform it does not know: left alone (L-23.4-1, L-23.3-7)
            const bool     open  = std::ranges::find(lantern::pickup_open_states, std::string_view(p.state)) != lantern::pickup_open_states.end();
            const uint64_t title = title_of(p.title_id);
            if (!open || !title || std::string_view(p.platform) != "switch" || std::string_view(p.console) != look->console) {
                klog::verbose("sent", "one left aside: {} {} {}", text(p.id), text(p.platform), text(p.state));
                continue;
            }
            klog::verbose("sent", "open: {} {:016X} {}", text(p.id), title, text(p.state));
            look->games.push_back({ .id = text(p.id), .title_id = title, .name = library::display_text(text(p.name), MAX_NAME),
                                    .by = library::display_text(text(p.by), MAX_NAME), .state = text(p.state),
                                    .created = library::posix_time(text(p.created)), .expires = library::posix_time(text(p.expires)) });
        }
        cursor = text((*answer)->next);
        if (cursor.empty()) break;
    }
    look->read = true;
    return true;
}
}   // namespace

SentLook look_at_sent(const Server& server, const sent_games::Of& mine, Env& env, lantern::CredentialStore& store)
{
    SentLook  look;
    Connected c = connect(server, env, store);
    if (c.status != Status::Ok) {
        look.why = c.why;
        klog::debug("sent", "not connected: {}", c.why);
        return look;
    }
    lantern::Client& client = *c.client;
    if (client.offers(lantern::Family::pickups) == 0 || !holds(client.server()->account.scopes, "pickups")) {
        look.got = may_gain(server, client) ? Got::Again : Got::No;
        return look;
    }
    look.capped = client.server()->account.rating_cap.has_value();
    look.got    = Got::Yes;
    if (!tell_accept(client, mine, &look) || !tell_words(client, mine, &look) || look.accept == "none") return look;
    (void)read_open(client, &look);
    klog::debug("sent", "{} game(s) open for this console, accept {}, age limit {}", look.games.size(), look.accept, look.capped);
    return look;
}

}   // namespace lantern_app
