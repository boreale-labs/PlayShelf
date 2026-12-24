// console_exchange — Connections › Exchange with other consoles: whether this
// console gives its homebrew files to the others of the network, why nothing
// goes through while the parental controls refuse it, the fingerprint the others
// compare, and the consoles trusted (action/peer_flow).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>

#include "util/settings_lines.hpp"

namespace console_exchange
{

// The line that opens the screen: what is shared at its end, or in amber why nothing is.
settings_lines::Line line();
// Asks who answers on the network, while something is shared; `changed` once that is known.
void look(std::function<void()> changed);

}   // namespace console_exchange
