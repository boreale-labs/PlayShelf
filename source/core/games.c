// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/games.h"

#include <switch.h>

#include "bl_trace.h"

Result core_game_delete(u64 app_id)
{
    BL_TRACE(BL_LOG_INFO, "core", "deleting game %016llX", (unsigned long long)app_id);
    Result rc = nsInitialize();
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_WARN, "core", "ns open failed for delete: 0x%08X", (unsigned)rc);
        return rc;
    }
    rc = nsDeleteApplicationCompletely(app_id);
    nsExit();
    BL_TRACE(BL_LOG_DEBUG, "core", "delete %016llX rc=0x%08X", (unsigned long long)app_id, (unsigned)rc);
    if (R_FAILED(rc))
        BL_TRACE(BL_LOG_WARN, "core", "game %016llX delete failed: 0x%08X", (unsigned long long)app_id, (unsigned)rc);
    return rc;
}

bool core_sd_space(u64 *total, u64 *free_bytes)
{
    *total = *free_bytes = 0;
    const Result rn = nsInitialize();
    if (R_FAILED(rn)) {
        BL_TRACE(BL_LOG_WARN, "core", "ns open failed for SD space: 0x%08X", (unsigned)rn);
        return false;
    }
    s64 all = 0, left = 0;
    const bool ok = R_SUCCEEDED(nsGetTotalSpaceSize(NcmStorageId_SdCard, &all)) &&
                    R_SUCCEEDED(nsGetFreeSpaceSize(NcmStorageId_SdCard, &left)) && all > 0 && left >= 0;
    nsExit();
    if (!ok) {
        BL_TRACE(BL_LOG_WARN, "core", "SD space query failed (total=%lld free=%lld)", (long long)all, (long long)left);
        return false;
    }
    *total = (u64)all;
    *free_bytes = (u64)left;
    BL_TRACE(BL_LOG_DEBUG, "core", "SD space: %llu free of %llu bytes", (unsigned long long)*free_bytes,
             (unsigned long long)*total);
    return true;
}

Result core_game_launch(u64 app_id)
{
    BL_TRACE(BL_LOG_INFO, "core", "starting game %016llX", (unsigned long long)app_id);
    const Result rc = appletRequestLaunchApplication(app_id, NULL);
    if (R_FAILED(rc))
        BL_TRACE(BL_LOG_WARN, "core", "game %016llX not started: 0x%08X", (unsigned long long)app_id, (unsigned)rc);
    return rc;
}
