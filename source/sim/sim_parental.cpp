// The desktop build's core/parental: no restriction, unless PLAYSHELF_SIM_COMM
// says "restricted", "lifted" (restricted, and the PIN entered) or
// "unreadable" (the console does not answer).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string_view>

#include "core/parental.h"
#include "core/sim_env.h"

void core_free_comm_read(CoreFreeComm* out)
{
    const char*            value = sim_env("PLAYSHELF_SIM_COMM");
    const std::string_view mode  = value ? value : "";
    *out = {};
    if (mode == "unreadable") {
        out->rc = 0xF601;
        return;
    }
    out->setting_ok = out->lifted_ok = true;
    out->restricted = mode == "restricted" || mode == "lifted";
    out->lifted     = mode == "lifted";
}
