// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "download/time_spent.hpp"

#include <algorithm>
#include <format>
#include <numeric>

namespace download
{

TimeSpent& TimeSpent::operator+=(const TimeSpent& more)
{
    bytes += more.bytes;
    answer += more.answer;
    arriving += more.arriving;
    limited += more.limited;
    busy += more.busy;
    cold += more.cold;
    processing += more.processing;
    writing += more.writing;
    other += more.other;
    return *this;
}

void LinkSeen::saw(Link link, int bars)
{
    if (link == Link::Wifi) wifi[(size_t)std::clamp(bars, 0, MOST_BARS)]++;
    else if (link == Link::Wired) wired++;
}

Link LinkSeen::link() const
{
    const bool some = std::ranges::any_of(wifi, [](uint32_t n) { return n > 0; });
    if (some == (wired > 0)) return Link::Unknown;
    return some ? Link::Wifi : Link::Wired;
}

std::optional<int> LinkSeen::bars() const
{
    if (link() != Link::Wifi) return std::nullopt;
    const uint32_t all = std::accumulate(wifi.begin(), wifi.end(), 0u);
    uint32_t       seen = 0;
    for (int b = 0; b < MOST_BARS; b++) {
        seen += wifi[(size_t)b];
        if (seen >= (all + 1) / 2) return b;
    }
    return MOST_BARS;
}

LinkSeen& LinkSeen::operator+=(const LinkSeen& more)
{
    for (size_t i = 0; i < wifi.size(); i++) wifi[i] += more.wifi[i];
    wired += more.wired;
    return *this;
}

Slow slowed_by(const TimeSpent& spent, const LinkSeen& link)
{
    const double total = spent.total();
    if (spent.bytes < ENOUGH_BYTES || total < ENOUGH_SECONDS) return Slow::Early;
    if (spent.processing >= total * MOST_OF_IT) return Slow::Processing;
    if (spent.writing >= total * MOST_OF_IT) return Slow::Storage;
    // Its word before any deduction, as Lantern counts them: each cause alone.
    if (spent.limited >= total * MOST_OF_IT) return Slow::Limited;
    if (spent.busy >= total * MOST_OF_IT) return Slow::Busy;
    if (spent.cold >= total * MOST_OF_IT) return Slow::Cold;
    if (spent.network() - spent.limited - spent.busy - spent.cold < total * MOST_OF_IT) return Slow::Nothing;
    if (link.bars().value_or(LinkSeen::MOST_BARS) <= WEAK_BARS) return Slow::Signal;
    return spent.answer >= spent.network() * LONG_ANSWERS ? Slow::Server : Slow::Network;
}

const char* slow_name(Slow slow)
{
    switch (slow) {
        case Slow::Early: return "early";
        case Slow::Nothing: return "nothing";
        case Slow::Network: return "network";
        case Slow::Signal: return "signal";
        case Slow::Server: return "server";
        case Slow::Limited: return "limited";
        case Slow::Busy: return "busy";
        case Slow::Cold: return "cold";
        case Slow::Processing: return "processing";
        case Slow::Storage: return "storage";
    }
    return "early";
}

const char* link_name(Link link)
{
    return link == Link::Wifi ? "wifi" : link == Link::Wired ? "wired" : "unknown";
}

std::string shares_text(const TimeSpent& spent)
{
    const double total = spent.total();
    const auto   share = [total](double part) { return total > 0 ? part * 100 / total : 0; };
    const double told = spent.limited + spent.busy + spent.cold;
    const std::string server = told > 0 ? std::format(", limited {:.0f} %, busy {:.0f} %, cold {:.0f} %", share(spent.limited), share(spent.busy), share(spent.cold)) : "";
    return std::format("network {:.0f} % (answers {:.0f} %{}), processing {:.0f} %, writing {:.0f} %, other {:.0f} %",
                       share(spent.network()), share(spent.answer), server, share(spent.processing), share(spent.writing), share(spent.other));
}

}   // namespace download
