// What Pulka reads of a Lantern server once connected to it (the kit's
// lantern_kit/session signs in and keeps the connection): the apps and their
// sections as a library::Catalog, the games' sheets, how many messages wait,
// and whether signing in again would give this console more.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "lantern_app/catalog_map.hpp"
#include "lantern_kit/session.hpp"
#include "library/catalog.hpp"
#include "util/app_backup.hpp"

namespace lantern_app
{

struct Fetched
{
    lantern_kit::Status status = lantern_kit::Status::Failed;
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
    app_backup::Offer app_backups = app_backup::Offer::NONE;   // Pulka's own backups there (§ 9.5)
    std::vector<ServerTitle> titles;   // its sheets for the games of the catalogue (the first MAX_SHEETS)
};

// "Not signed in for that yet": the server offers accounts, this console's
// token cannot read its own, and the console never asked (it paired with an
// earlier Pulka: a token never gains a scope). Not when it asked and was
// refused: asking again would give the same.
bool may_gain_account(const lantern_kit::Server& server, const lantern::Client& client);
// The same for its messages; and when the account was given that right after
// this console signed in, which takes a question to a server that lets it read
// the account. Blocks.
bool may_gain_messages(const lantern_kit::Server& server, lantern::Client& client);
bool has_scope(std::span<const lantern::String> scopes, std::string_view scope);

// The apps and sections of a paired server. NotPaired when no token is kept
// for its uid (it was never paired, or the credentials were erased).
Fetched fetch(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store);

}   // namespace lantern_app
