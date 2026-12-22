// report_privacy_flow — tells the kit's way out (util/outgoing.hpp) what a
// report, a journal shared or an export must not say of the user's servers
// (action/report_privacy_logic).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace report_privacy_flow
{

// Once at start-up, before any screen opens.
void install();

}   // namespace report_privacy_flow
