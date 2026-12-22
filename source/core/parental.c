// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/parental.h"

#include <string.h>
#include <switch.h>

#include "bl_trace.h"

// The setting (1035) and the temporary unlock (1006), as PlayGuard reads
// them. Not CheckFreeCommunicationPermission (1001), which a game calls to
// start communicating: it is a request, not a reading, and may show in the
// console's list of software that communicates.
void core_free_comm_read(CoreFreeComm *out)
{
    memset(out, 0, sizeof(*out));
    Result rc = pctlInitialize();
    if (R_FAILED(rc)) {
        out->rc = rc;
        BL_TRACE(BL_LOG_WARN, "core", "parental controls: no session, 0x%08X", (unsigned)rc);
        return;
    }
    PctlRestrictionSettings settings = {0};
    rc = pctlGetCurrentSettings(&settings);
    out->setting_ok = R_SUCCEEDED(rc);
    out->restricted = out->setting_ok && settings.free_communication_restriction;
    if (R_FAILED(rc)) out->rc = rc;
    bool lifted = false;
    rc = pctlIsRestrictionTemporaryUnlocked(&lifted);
    out->lifted_ok = R_SUCCEEDED(rc);
    out->lifted    = out->lifted_ok && lifted;
    if (R_FAILED(rc) && !out->rc) out->rc = rc;
    pctlExit();
    BL_TRACE(out->rc ? BL_LOG_WARN : BL_LOG_VERBOSE, "core", "parental controls: communication restricted %d (read %d), lifted %d (read %d), rc 0x%08X",
             out->restricted, out->setting_ok, out->lifted, out->lifted_ok, (unsigned)out->rc);
}
