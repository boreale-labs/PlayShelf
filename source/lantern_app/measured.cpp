// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/measured.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>

namespace lantern_app
{

namespace
{
std::chrono::milliseconds ms(double seconds)
{
    return std::chrono::milliseconds((int64_t)(std::max(0.0, seconds) * 1000));
}
}   // namespace

lantern::MeasuredDownload measured_of(const download::TimeSpent& spent, const download::LinkSeen& link, bool internal)
{
    using lantern::SlowCause;
    lantern::MeasuredDownload out;
    out.bytes  = spent.bytes;
    out.lasted = ms(spent.total());
    // What the server said of its bytes is told apart from the rest of the wait for them.
    out.spent_on(SlowCause::network)    = ms(spent.network() - spent.limited - spent.busy - spent.cold);
    out.spent_on(SlowCause::limited)    = ms(spent.limited);
    out.spent_on(SlowCause::busy)       = ms(spent.busy);
    out.spent_on(SlowCause::cold)       = ms(spent.cold);
    out.spent_on(SlowCause::processing) = ms(spent.processing);
    out.spent_on(SlowCause::storage)    = ms(spent.writing);
    if (link.link() == download::Link::Wifi) out.link = lantern::TransferLink::wifi;
    else if (link.link() == download::Link::Wired) out.link = lantern::TransferLink::wired;
    if (const auto bars = link.bars()) out.bars = (uint8_t)*bars;
    out.storage = internal ? lantern::TransferStorage::internal : lantern::TransferStorage::card;
    return out;
}

}   // namespace lantern_app
