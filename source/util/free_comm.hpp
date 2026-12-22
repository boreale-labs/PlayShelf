// free_comm — whether this console may exchange files with another one, by its
// parental controls: "communicating with others" restricted refuses it both
// ways (giving and taking, the search on the network included), until the
// restriction is taken off or the console's PIN lifts it for a while. When it
// cannot be read, the exchange is refused too.
//
// Only what goes from one person's console to another's asks here. The user's
// own library server does not: no other person is at the end of it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include "core/parental.h"

namespace free_comm
{
enum class State
{
    open,         // not restricted
    lifted,       // restricted, and lifted with the PIN for now
    restricted,
    unreadable,   // the console did not say: refused
};

State       decide(const CoreFreeComm& read);
const char* name(State state);   // for the journal
inline bool allows(State state) { return state == State::open || state == State::lifted; }

// Read from the console now, and kept for allowed(). Any thread.
State now();
// The same, from an answer of the last few seconds when there is one: another
// console's requests must not open a session of the service each.
bool allowed();
}   // namespace free_comm
