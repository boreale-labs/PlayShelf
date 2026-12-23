// sim_rich_messages — what the demo server writes with more than a text
// (SPEC.md § 5.9, PULKA_SIM_MESSAGES=rich): an evening as a poster, with a
// picture, a game, a question and a link; an important banner with what Pulka
// opens; a brief notice. All made up.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <ctime>
#include <string>
#include <vector>

#include <aurore/extern/nlohmann/json.hpp>

namespace sim_lantern::rich
{

// The three of them, the oldest first, as written before `now`.
std::vector<nlohmann::json> messages(std::time_t now);
// What the server takes of them, for its handshake's `limits`.
nlohmann::json limits();
// The bytes of the picture of that SHA-256; "" for another one.
std::string picture(const std::string& sha256);

}   // namespace sim_lantern::rich
