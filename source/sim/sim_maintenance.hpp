// sim_maintenance — the demo's library servers put in maintenance
// (PULKA_SIM_MAINTENANCE, SPEC.md § 4.4): what their handshake says of it, to
// an access and to nobody in particular, and when they serve nothing else.
// `planned` begins in ten minutes; `now` once the catalogue was read, for an
// hour and a half; `short` as `now`, for forty-five seconds; `start` from the
// start, before anything was read; `second` as `now`, on the second server alone.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace sim_lantern::maintenance
{

enum class Which { First, Second };

// Its catalogue was asked and given.
void read(Which server);
bool closed(Which server);
// `body`, its handshake, with what is said of it.
std::string handshake(Which server, const std::string& body, bool signed_in);
// The problem it answers everything else with, and the seconds to come back in.
std::string problem(Which server);
int         retry();

}   // namespace sim_lantern::maintenance
