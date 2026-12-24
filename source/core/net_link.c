// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/net_link.h"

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
