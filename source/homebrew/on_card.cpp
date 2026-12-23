// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/on_card.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>

#include "core/nacp.h"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace homebrew
{

namespace
{
constexpr size_t   VERSION_AT = 0x3060, VERSION_SIZE = 0x10;   // the NACP's display version
constexpr uint32_t FAR = 0x10000000;                           // no program is that large
constexpr uint32_t AMERICAN_ENGLISH = 0;                       // the same name whatever the console's language

uint32_t word(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

bool read_at(FILE* f, uint32_t at, void* out, size_t n)
{
    return std::fseek(f, (long)at, SEEK_SET) == 0 && std::fread(out, 1, n, f) == n;
}

std::optional<OnCard> read(const std::string& file, const std::string& path)
{
    FILE* f = std::fopen(file.c_str(), "rb");
    if (!f) return std::nullopt;
    // The NRO header ("NRO0" at 0x10, the program's size at 0x18), then the
    // assets ("ASET"; the NACP's place at 0x18 of them, its size at 0x20).
    unsigned char              header[0x20], assets[0x28];
    std::vector<unsigned char> nacp(NACP_SIZE);
    bool ok = read_at(f, 0, header, sizeof header) && std::memcmp(header + 0x10, "NRO0", 4) == 0;
    const uint32_t program = ok ? word(header + 0x18) : 0;
    ok = ok && program < FAR && read_at(f, program, assets, sizeof assets) && std::memcmp(assets, "ASET", 4) == 0;
    const uint32_t at = ok ? word(assets + 0x18) : 0, size = ok ? word(assets + 0x20) : 0;
    ok = ok && at < FAR && size >= nacp.size() && read_at(f, program + at, nacp.data(), nacp.size());
    std::fclose(f);

    char name[0x201] = "", version[VERSION_SIZE + 1] = "";
    if (!ok || !nacp_name(nacp.data(), nacp.size(), AMERICAN_ENGLISH, name, sizeof name) || !*name) {
        klog::verbose("homebrew", "on the card: a program without a name of its own is left out");
        return std::nullopt;
    }
    std::memcpy(version, nacp.data() + VERSION_AT, VERSION_SIZE);
    return OnCard{ path, name, nacp_utf8_valid(version, std::strlen(version)) ? version : "" };
}
}   // namespace

std::vector<OnCard> on_card(const std::string& sd_root)
{
    std::vector<std::string> folders{ "switch" };
    for (const std::string& d : paths::list_dirs(sd_root + "/switch"))
        if (!d.starts_with(".")) folders.push_back("switch/" + d);
    std::vector<std::string> files;
    for (const std::string& d : folders)
        for (const std::string& n : paths::list_files(sd_root + "/" + d, ".nro"))
            if (!n.starts_with(".")) files.push_back(d + "/" + n);
    std::ranges::sort(files);

    std::vector<OnCard> out;
    for (const std::string& path : files) {
        if (out.size() == MAX_ON_CARD) break;
        if (auto one = read(sd_root + "/" + path, path)) out.push_back(std::move(*one));
    }
    klog::debug("homebrew", "on the card: {} program(s), {} with a name", files.size(), out.size());
    return out;
}

}   // namespace homebrew
