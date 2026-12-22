// The start of a homebrew program as each toolkit links it, for the suites
// that read which console it was built for.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// libnx's: "NRO0", MOD0 at `mod0` and its three LNY records, then code.
// `platform` adds libounce's record after them (1 Switch 1, 2 Switch 2).
inline std::string program_head(uint32_t platform = 0, size_t mod0 = 0x180)
{
    std::string h(0x1000, '\x1f');
    const auto  word = [&h](size_t at, uint32_t v) {
        for (int i = 0; i < 4; i++) h[at + (size_t)i] = (char)(v >> (8 * i));
    };
    const auto put = [&h](size_t at, std::string_view s) { h.replace(at, s.size(), s); };
    word(4, (uint32_t)mod0);
    put(0x08, "HOMEBREW");
    put(0x10, "NRO0");
    put(mod0, "MOD0");
    put(mod0 + 0x1c, "LNY0");
    put(mod0 + 0x28, "LNY1");
    put(mod0 + 0x34, "LNY2");
    if (platform) {
        put(mod0 + 0x40, "OUN0");
        word(mod0 + 0x44, platform);
        word(mod0 + 0x48, 1);
    }
    return h;
}
