// core/net_link — how the console is connected now: nifm on the Switch, PULKA_SIM_LINK on the desktop
// (sim/sim_net_link.cpp). It says nothing of the band, the channel or the speed of the link, nor of what a
// network adapter can do: the console does not tell. And its address, for a phone beside it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool     known;   // connected, and the console said how
    bool     wired;   // the dock's port or a USB adapter; else the Wi-Fi
    int      bars;    // the Wi-Fi's strength, 0 to 3
    uint32_t rc;      // the call that failed, 0 when none did
} CoreNetLink;

// From any thread; one call to the system.
void core_net_link_read(CoreNetLink *out);

// This console's IPv4 address on its network, "192.168.1.20"; false, and "", when it has none.
bool core_net_link_address(char out[16]);

#ifdef __cplusplus
}
#endif
