// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "download/advice.hpp"

namespace download
{

namespace
{
// Waiting for bytes, the server saying nothing: what the console's own side can do about it.
Advice for_network(double rate, const LinkSeen& link, const Around& around)
{
    if (link.link() == Link::Wired && rate >= HUNDRED_FROM && rate <= HUNDRED_TO) return Advice::Hundred;
    const bool wifi = link.link() == Link::Wifi;
    // On a Switch 2 a cable is hardly faster than a good Wi-Fi: not said.
    if (wifi && rate >= (around.switch2 ? USUAL_WIFI_2 : USUAL_WIFI)) return around.switch2 ? Advice::None : Advice::Cable;
    if (around.album) return Advice::Album;
    return wifi ? Advice::Band : Advice::None;
}
}   // namespace

Advice advice_for(Slow slow, const TimeSpent& spent, const LinkSeen& link, const Around& around)
{
    switch (slow) {
        case Slow::Early:
        case Slow::Nothing:
        case Slow::Server: return Advice::None;
        case Slow::Limited: return around.limit_ends ? Advice::Until : Advice::None;
        case Slow::Busy: return Advice::Quieter;
        case Slow::Cold: return Advice::Next;
        case Slow::Signal: return Advice::Closer;
        case Slow::Network: return for_network(spent.rate(), link, around);
        case Slow::Processing: return around.boost ? Advice::None : Advice::Boost;
        // A Switch 2 installs games to microSD Express cards only, and the internal memory is what it is.
        case Slow::Storage: return around.internal || around.switch2 ? Advice::None : Advice::Card;
    }
    return Advice::None;
}

const char* advice_name(Advice advice)
{
    switch (advice) {
        case Advice::None: return "";
        case Advice::Until: return "until";
        case Advice::Quieter: return "quieter";
        case Advice::Next: return "next";
        case Advice::Closer: return "closer";
        case Advice::Album: return "album";
        case Advice::Band: return "band";
        case Advice::Cable: return "cable";
        case Advice::Hundred: return "hundred";
        case Advice::Boost: return "boost";
        case Advice::Card: return "card";
    }
    return "";
}

}   // namespace download
