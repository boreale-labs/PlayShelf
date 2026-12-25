// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/net_link.h"

#include <stdio.h>
#include <string.h>
#include <switch.h>

// nifm is opened for the app's whole life by Aurore (its start-up services).
void core_net_link_read(CoreNetLink *out)
{
    memset(out, 0, sizeof(*out));
    NifmInternetConnectionType   type;
    NifmInternetConnectionStatus status;
    u32                          strength = 0;
    const Result rc = nifmGetInternetConnectionStatus(&type, &strength, &status);
    if (R_FAILED(rc)) {
        out->rc = rc;
        return;
    }
    out->wired = type == NifmInternetConnectionType_Ethernet;
    out->known = out->wired || type == NifmInternetConnectionType_WiFi;
    out->bars  = strength > 3 ? 3 : (int)strength;
}

bool core_net_link_address(char out[16])
{
    u32 address = 0;   // in the network's order: its first number in the lowest byte
    out[0] = '\0';
    if (R_FAILED(nifmGetCurrentIpAddress(&address)) || address == 0) return false;
    snprintf(out, 16, "%u.%u.%u.%u", (unsigned)(address & 0xFF), (unsigned)(address >> 8 & 0xFF), (unsigned)(address >> 16 & 0xFF), (unsigned)(address >> 24));
    return true;
}
