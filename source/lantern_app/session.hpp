// A Lantern server read from this console: the address chosen (LAN or WAN),
// the key pinned at pairing, the handshake, the apps and their sections
// as a library::Catalog. The platform gives the transport (libcurl on a PC,
// mbedTLS on the console), its trust, a random source and a clock.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <lantern/lantern.hpp>

#include "lantern_app/catalog_map.hpp"
#include "library/catalog.hpp"
#include "library/servers.hpp"

namespace lantern_app
{

// What this console asks to be allowed when it pairs: all that Pulka can use.
// A server ignores the scopes it does not know and gives those of the account
// alone (SPEC.md § 5.2), so an older one pairs as before.
inline constexpr std::string_view SCOPES[] = { "library", "saves", "cheats", "requests", "account", "messages" };

// What the platform provides; `trust` is the one the transport was made with.
struct Env
{
    lantern::Transport&   transport;
    lantern::ServerTrust& trust;
    lantern::RandomSource& random;
    lantern::Clock&       clock;
    std::string           user_agent;
    std::string           platform = "switch";
    std::string           language;   // Accept-Language, "" for none
    // The https:// address a server of this uid answers at on the local network now ("" when none is
    // found): asked when the one saved does not answer (a router gave the server another address).
    // Left empty where nothing can be asked (the simulator, the tests).
    std::function<std::string(const std::string& uid)> relocate = nullptr;
};

// Closed: the server no longer takes the token kept here (401: revoked on its
// side, or expired): the person signs in again.
enum class Status { Ok, Failed, NotPaired, Closed };

struct Fetched
{
    Status          status = Status::Failed;
    std::string     why;
    library::Catalog catalog;
    std::string     endpoint;   // the address used
    bool            on_lan = false;
    std::string     name;       // the server's own (handshake)
    std::string     uid;
    bool            cheats = false, saves = false, requests = false;   // what the server offers besides packages
    bool            account = false;         // the server has an account to show (§ 5.8)
    bool            account_again = false;   // signing in again would let this console read it (may_gain_account)
    bool            messages = false;        // its messages can be read here (§ 5.9), or could after signing in again
    bool            messages_again = false;  // they could (may_gain_messages)
    int             unread = 0;              // the messages not read
    std::string     newest_message;          // the id of the last one, "" for none
    std::vector<ServerTitle> titles;   // its sheets for the games of the catalogue (the first MAX_SHEETS)
};

// Whether this answer says that the token sent is no good any more (§ 5.1), as
// opposed to a request to sign again (a clock or a nonce, § 5.4).
bool session_closed(const lantern::Error& e);

// An SDK error, for a person: that the session was closed, else plain().
std::string describe(const lantern::Error& e);
// "category: detail" of it.
std::string plain(const lantern::Error& e);

// "Not signed in for that yet": the server offers accounts, this console's
// token cannot read its own, and the console never asked (it paired with an
// earlier Pulka: a token never gains a scope). Not when it asked and was
// refused: asking again would give the same.
bool may_gain_account(const library::Server& server, const lantern::Client& client);
// The same for its messages; and when the account was given that right after
// this console signed in, which takes a question to a server that lets it read
// the account. Blocks.
bool may_gain_messages(const library::Server& server, lantern::Client& client);
bool has_scope(std::span<const lantern::String> scopes, std::string_view scope);

// An error that means no answer: no connection, or a proxy whose server is away.
bool unreachable(const lantern::Error& e);

// The address to use: the one set, or in Auto the LAN one when its
// handshake answers, else the WAN one. "" when there is none.
std::string choose(const library::Server& server, Env& env, lantern::CredentialStore& store);

// The credentials kept for the server `client` shook hands with, given to it,
// then its handshake read again: what it offers this console. `why` says why
// not: NotPaired when none are kept, Closed when it no longer takes them.
Status sign_in(lantern::Client& client, lantern::CredentialStore& store, std::string* why);

// A client for `server`, signed in: its address chosen, the key pinned at
// pairing trusted, its handshake read (the uid must be the paired one) and
// this console's token loaded (sign_in()). `status` tells why not.
struct Connected
{
    Status                       status = Status::Failed;
    std::string                  why;
    std::optional<lantern::Client> client;
    std::string                  endpoint;
    bool                         on_lan = false;
    bool                         unreachable = false;   // Failed: it did not answer
    std::string                  name, uid;
    std::string                  grant_key;   // the handshake's `peers.key` as 64 hex digits, "" when it gives none
};
Connected connect(const library::Server& server, Env& env, lantern::CredentialStore& store);
// The same without signing in: Ok once the paired server answered. What
// signing out needs, which a suspended account does too.
Connected reach(const library::Server& server, Env& env, lantern::CredentialStore& store);

// The apps and sections of a paired server. NotPaired when no token is kept
// for its uid (it was never paired, or the credentials were erased).
Fetched fetch(const library::Server& server, Env& env, lantern::CredentialStore& store);

// A pairing in progress: the code to enter on the server's page, the
// address to open (a QR code carries `verify_complete`), the key it showed
// for a person to compare.
struct Pairing
{
    std::unique_ptr<lantern::Client> client;
    lantern::Pairing                 pairing;
    std::string                      code, verify, verify_complete, fingerprint;
    std::string                      uid, name, endpoint;
    bool                             on_lan = false;
};

struct PairingAsk
{
    std::string device;       // what the server's list calls this console
    std::string invitation;   // § 5.5, or empty. A secret: never logged, and
                              // sent only to a key vouched for or given below
    std::optional<lantern::Digest> key;   // the only key accepted: the one kept, or shown before
};

// Opens a pairing with the server at `endpoint`. Without `key`, a self-signed
// LAN server's key is taken and shown, pinned once paired; not for an
// invitation, which would go to whoever answers.
lantern::Result<Pairing> begin_pairing(const std::string& endpoint, bool on_lan, const PairingAsk& ask, Env& env);
// One poll: true once paired (the credentials are in `store`).
lantern::Result<bool> poll_pairing(Pairing& p, lantern::CredentialStore& store);

}   // namespace lantern_app
