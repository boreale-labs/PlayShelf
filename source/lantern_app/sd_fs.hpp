// The file system of the SD card, as far as a `nup` placed on it needs to know: FAT32 holds no file of 4 GiB
// or more, exFAT does. The console does not name it, so the card is asked: a temporary file is grown to
// 4 GiB; a card that refuses it (with room to spare) is FAT32, one that accepts it is exFAT. Nothing is
// written into the file: the size is only set, then the file is removed.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace lantern_app
{

enum class SdFs
{
    Unknown,   // not asked yet, or not told by the probe (no room to try)
    Fat32,
    Exfat,
};

// Preferences › Downloads › Split large NUP packages (config `nup_split`): "auto" splits unless the card is
// known to be exFAT, "always" and "never" force the choice.
inline constexpr const char* NUP_SPLITS[] = { "auto", "always", "never" };

// The first size a FAT32 file cannot reach.
inline constexpr uint64_t FAT32_FILE_LIMIT = 4ull << 30;

// The calls of the probe, apart so a test can script a card.
struct SdProbe
{
    std::function<uint64_t(const std::string& dir)>               free_bytes;   // free bytes of the card
    std::function<bool(const std::string& path, uint64_t size)>   grow;         // creates `path` and sets its size
    std::function<void(const std::string& path)>                  remove;
};

// Fat32 when the card refused a file of FAT32_FILE_LIMIT with room for it, Exfat when it took it, Unknown
// when there was no room to tell (the file is then removed, and so is one left by an earlier cut probe).
SdFs probe_sd_fs(const std::string& sd_root, const SdProbe& probe);

// The probe over the real card.
SdProbe real_probe();

// The card's file system, asked once per run (the first call probes, it is a few milliseconds).
SdFs sd_fs();

// What an earlier call found, Unknown before any: for a screen that must not wait for the probe.
SdFs sd_fs_known();

// Whether a `nup` is placed in parts: `mode` is a NUP_SPLITS entry (anything else reads as "auto").
// "auto" splits on FAT32 and on a card of unknown file system, never on exFAT.
bool nup_split_wanted(std::string_view mode, SdFs fs);

const char* sd_fs_name(SdFs fs);

}   // namespace lantern_app
