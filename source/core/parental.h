// core/parental — the console's "communicating with others" restriction, read
// and nothing else: PlayShelf never changes a parental control, asks for the
// PIN or lifts a restriction (that is the console's own, or PlayGuard's).
// pctl on the Switch, PLAYSHELF_SIM_COMM on the desktop
// (sim/sim_parental.cpp). Callers go through util/free_comm, which decides.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool     setting_ok;    // the setting was read ...
    bool     restricted;    // ... and it restricts communicating with others
    bool     lifted_ok;     // whether the PIN lifted the restrictions was read ...
    bool     lifted;        // ... and it did, for now
    uint32_t rc;            // the first call that failed, 0 when none did
} CoreFreeComm;

// Opens its own session and closes it before it returns: pctl:a takes a
// single one, and the system's PIN screen needs it.
void core_free_comm_read(CoreFreeComm *out);

#ifdef __cplusplus
}
#endif
