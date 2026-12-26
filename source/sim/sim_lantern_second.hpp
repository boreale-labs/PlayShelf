// sim_lantern_second — the demo's second library server, for a console with
// several (PULKA_SIM_SERVERS=2): "Friends' shelf", at SECOND_ORIGIN, made of
// the first one's files. Each has a part of some games the other has not: an
// update, add-ons, a whole game. The second wants its own access, and neither
// takes the other's: a package asked of one with the other's is refused.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <string>

namespace sim_lantern::second
{

constexpr const char* UID = "d0e0d0e0-0000-4000-8000-00000000d0e2";
constexpr const char* TOKEN = "friends-token";

// Whether the demo has it.
bool there();
// PULKA_SIM_SERVERS=together: both list the chunks of their packages, each shares its speed between its connections, and
// a game both have is big enough to come from the two at once.
bool          together();
// PULKA_SIM_SERVERS=down: it does not answer; =slow: its catalogue takes SLOW_S to come.
bool          down();
bool          slow();
// =late: the first one's does, so that the second one is read before it.
bool          first_slow();
constexpr int SLOW_S = 10;
// =companion: it is "Holiday house", at HOLIDAY_ORIGIN, another server of the same person, which the first one names and
// invites this console to (SPEC.md § 26); the console does not know it at first. =other: the same, but another server
// answers there.
bool        companion();
const char* origin();
// GET /companions, and the invitation; "" for another path. The first server's handshake that says it has them.
std::string companions(const std::string& path);
std::string naming(const std::string& handshake);
// Its answer to a pairing with that invitation: `path` after /pairing, `body` what was sent. "" when it is refused.
std::string pairing(const std::string& path, const std::string& body);
// The access it gave, kept or taken back.
void set_joined(bool joined);
bool joined();
// `apps` (the first server's /apps) without what only the second has.
std::string first_apps(const std::string& apps);
// The same, only what the second one has.
std::string apps(const std::string& apps);
// PULKA_SIM_CUT=<bytes>: the first server gave that many of the packages, and answers nothing any more. `count`: these
// were given; false when they are one too many.
bool          first_gone();
bool          first_gives(size_t count);
// Its handshake, made from the first's: its name, and packages alone.
std::string handshake(const std::string& first);

}   // namespace sim_lantern::second
