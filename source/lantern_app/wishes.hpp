// The wish list of the player's account on a Lantern server (SPEC.md § 20),
// one look at a time: what changed there read, then what changed here told.
// Nothing of the list is asked for nor sent before the player agreed. Every
// call blocks, off the UI thread, on the connection it is given.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "lantern_kit/servers.hpp"
#include "lantern_kit/session.hpp"
#include "library/wish_book.hpp"

namespace lantern_app
{

struct WishLook
{
    enum class Got : uint8_t
    {
        NoAnswer,   // nothing is known: what was known stands
        No,         // the server has no such thing for this account
        Again,      // it would, once signed in to again: this console's access is older
        Yes,
    };
    Got                            got = Got::NoAnswer;
    std::string                    why;
    bool                           gone = false;    // the account's data was deleted there: to be asked again
    bool                           erased = false;  // deleted now, as asked
    bool                           read = false;    // what follows was read
    bool                           whole = false;   // ... the whole list, not what changed in it
    std::string                    generation;
    uint64_t                       rev = 0;
    std::vector<wish_book::Remote> said;
    std::vector<wish_book::Change> done;            // those of `mine.changes` told, or known there already
    std::vector<wish_book::Remote> kept;            // the games of `done` as the server has them now
    bool                           full = false;    // the server's list has no room for them
};
// `names`: of the games wished for here, for those told.
WishLook look_at_wishes(const lantern_kit::Server& server, const wish_book::Of& mine, const std::map<uint64_t, std::string>& names,
                        lantern_kit::Env& env, lantern::CredentialStore& store);

}   // namespace lantern_app
