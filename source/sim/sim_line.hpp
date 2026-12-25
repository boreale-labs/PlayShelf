// sim_line — the demo's library servers with too many downloads at once
// (PULKA_SIM_LINE, SPEC.md § 25): a console that can wait gets a place in the
// line, which goes on by itself, and a pass to go first.
// `on` waits about six minutes, `short` half a minute, on the first server; `both`
// as `on`, on the second one too.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>

namespace sim_lantern::line
{

enum class Which { First, Second };

struct Answer
{
    uint16_t    status = 200;
    std::string body;
};

bool there(Which server);
// `body`, its handshake, with the family it offers.
std::string handshake(Which server, const std::string& body);
// `method` on /queue or /queue/pass (`rest`: what follows /queue).
Answer handle(Which server, const std::string& method, const std::string& rest);
// Before a file goes to a console that can wait: whether it may; else the problem, and when to come back.
bool        may_have(Which server);
std::string problem(Which server);
int         retry();

}   // namespace sim_lantern::line
