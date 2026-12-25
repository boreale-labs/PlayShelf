// The games left on a Lantern server for this console (SPEC.md § 23), one look
// at a time: the server told what this console does with them, then what became
// of the ones it knows, then asked for those still open. Every call blocks, off
// the UI thread, on the connection it is given.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "download/sent_games.hpp"
#include "lantern_kit/servers.hpp"
#include "lantern_kit/session.hpp"

namespace lantern_app
{

struct SentGame
{
    std::string id;
    uint64_t    title_id = 0;
    std::string name;            // as the server names it, "" when it does not
    std::string by;              // the device it was sent from, "" when a page of the server did
    std::string state;           // "waiting", "seen" or "queued"
    int64_t     created = 0, expires = 0;   // POSIX, 0: not said
};

struct SentLook
{
    enum class Got : uint8_t
    {
        NoAnswer,   // nothing is known: what was known stands
        No,         // the server has no such thing for this account
        Again,      // it would, once signed in to again: this console's access is older
        Yes,
    };
    Got                           got = Got::NoAnswer;
    std::string                   why;
    bool                          capped = false;   // the account has an age limit here: "auto" does not go with it
    std::string                   accept, console;  // what the server now holds, its id of this console
    std::vector<sent_games::Word> said;             // those of `mine.words` to forget: said, or refused for good
    bool                          read = false;     // `games` is the whole list (never with "none")
    std::vector<SentGame>         games;
};
SentLook look_at_sent(const lantern_kit::Server& server, const sent_games::Of& mine, lantern_kit::Env& env, lantern::CredentialStore& store);

}   // namespace lantern_app
