// homebrew_console — whether a server's homebrew is for this console, a
// Switch 1 or a Switch 2, asked before it is downloaded: the first bytes of
// its program read from the server (homebrew/console_check), the same app
// for this console looked for in the server's list when it is not, and the
// question on the screen. An archive's programs are only known once it is
// here: homebrew_flow asks then, before a file is placed.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "homebrew/console_check.hpp"
#include "lantern_app/homebrew_map.hpp"
#include "lantern_kit/servers.hpp"

namespace homebrew_console
{

// This one, from what the system says of itself (kit core/sys_platform).
homebrew::Console here();

struct Checked
{
    homebrew::Built       built = homebrew::Built::Unknown;   // Unknown: not read yet (an archive, no answer)
    std::optional<size_t> other;   // when it does not suit: the same app, for this console, in the list
};

// Entry `index` of `list` against `console`. Reads from the network, so never
// on the UI thread.
Checked check(const lantern_kit::Server& server, const lantern_app::HomebrewList& list, size_t index, homebrew::Console console);

enum class Answer { No, Anyway, Other };

// Says that `name`, built for `built`, is not for `console`, or may not be;
// `other` is the version of it that is ("" for none). Waits for the answer,
// so never on the UI thread. B, the first button (but for the one that takes
// the right version) and the app quitting are a No; Anyway is never offered
// for a program that cannot run here.
Answer ask(const std::string& name, homebrew::Built built, homebrew::Console console, const std::string& other = "");

}   // namespace homebrew_console
