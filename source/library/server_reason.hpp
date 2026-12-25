// server_reason — why a server could not be read or did not do what was asked, from what
// the client wrote down (lantern_kit::plain: English, "transport: …"), as the key of words
// everyone reads. What it wrote stays in the journal.
//
// Plain C++ for the host tests (tests/library_server_reason).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace library
{

// The server did not answer: the one the player can do something about.
inline constexpr const char* NO_ANSWER = "pulka/library/why_no_answer";

// The i18n key that says it, "" when `why` is none of the client's own: words already chosen
// for the screen, or an error nothing better can be said of.
std::string reason_key(const std::string& why);

// Its server is in maintenance: nothing failed, it is asked again when that is over.
inline bool in_maintenance(const std::string& why) { return why.starts_with("maintenance:"); }

}   // namespace library
