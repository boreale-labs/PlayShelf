// measured — a download as Pulka measured it (download/time_spent), as Lantern
// tells it to the server it came from (SPEC.md 5.10): the bytes, the time, what
// it went to, the link and the storage. Neither the game nor the day. Whether
// it is long enough to count, and may be told at all, is the kit's to say
// (action/sharing_flow). Plain C++, host-tested (tests/lantern_measured).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <lantern/transfers.hpp>

#include "download/time_spent.hpp"

namespace lantern_app
{

// `internal`: installed to the console's memory, else to the SD card. The week
// is left to whoever keeps it.
lantern::MeasuredDownload measured_of(const download::TimeSpent& spent, const download::LinkSeen& link, bool internal);

}   // namespace lantern_app
