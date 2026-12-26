// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/game_stand.hpp"

namespace game_stand
{

Stand of(const Known& known)
{
    if (known.queued) return Stand::Coming;
    if (!known.installed) {
        if (known.base) return Stand::Absent;
        return known.served ? Stand::Baseless : Stand::Unknown;
    }
    if (known.updates) return Stand::ToUpdate;
    if (known.dlcs) return Stand::ToComplete;
    return known.served ? Stand::UpToDate : Stand::Alone;
}

bool can_play(const Known& known)
{
    return known.installed && !known.placed;
}

First first(const Known& known)
{
    if (known.queued) return First::Follow;
    if (known.base || known.updates || known.dlcs) return First::Get;
    return can_play(known) ? First::Play : First::Read;
}

}   // namespace game_stand
