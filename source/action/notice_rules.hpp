// notice_rules — what PlayShelf says of its entries in the notification bell
// (the kit's action/notices): their order, the tab where each is dealt with,
// and which the user may ignore. Plain C++ for the host tests
// (tests/notice_rules).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include "action/notice_logic.hpp"

namespace notice_rules
{

// The tabs are routes (one of the main screen's: tabs::position_of("tab/" +
// tab)), written in the shared bell for the other homebrews; "home" for an
// entry that is not in the table.
notice_logic::Rules table();

}   // namespace notice_rules
