// The desktop build's core/net_link: the Wi-Fi at its best, unless PULKA_SIM_LINK says "wired", "none" (the
// console does not tell) or "wifi0" to "wifi3", its bars.
// Its address is always the same one, made up; "none" has none.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <cstdio>
#include <string_view>

#include "core/net_link.h"
#include "core/sim_env.h"

void core_net_link_read(CoreNetLink* out)
{
    const char*            value = sim_env("PULKA_SIM_LINK");
    const std::string_view link  = value ? value : "";
    *out = {};
    if (link == "none") {
        out->rc = 0xD46E;
        return;
    }
    out->known = true;
    out->wired = link == "wired";
    const bool bars = link.size() == 5 && link.starts_with("wifi") && link[4] >= '0' && link[4] <= '3';
    out->bars = out->wired ? 0 : bars ? link[4] - '0' : 3;
}

bool core_net_link_address(char out[16])
{
    CoreNetLink link;
    core_net_link_read(&link);
    std::snprintf(out, 16, "%s", link.known ? "192.168.1.20" : "");
    return link.known;
}
