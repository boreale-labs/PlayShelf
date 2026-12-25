// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/source_words.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <string_view>

#include "core/sysinfo.h"
#include "ui/ui.hpp"
#include "view/game_parts.hpp"

using namespace aurore::literals;
using open_source::Level;
using open_source::Risk;
using open_source::Status;
using open_source::Upkeep;

namespace source_words
{

Word level(Level level)
{
    switch (level) {
    case Level::Summit: return { "pulka/sources/level/summit"_i18n, "flag", "cadran/teal", "cadran/teal_soft" };
    case Level::Ridge: return { "pulka/sources/level/ridge"_i18n, "flag", "cadran/teal", "cadran/teal_soft" };
    case Level::Trail: return { "pulka/sources/level/trail"_i18n, "flag" };
    case Level::Valley: return { "pulka/sources/level/valley"_i18n, "flag" };
    default: return { "pulka/sources/level/unrated"_i18n, "flag", "cadran/text3" };
    }
}

Word risk(Risk risk)
{
    switch (risk) {
    case Risk::Brick: return { "pulka/sources/risk/brick"_i18n, "alert", "cadran/coral", "cadran/coral_soft" };
    case Risk::Security: return { "pulka/sources/risk/security"_i18n, "shield", "cadran/coral", "cadran/coral_soft" };
    case Risk::Crash: return { "pulka/sources/risk/crash"_i18n, "alert", "cadran/amber", "cadran/amber_surf" };
    case Risk::Other: return { "pulka/sources/risk/other"_i18n, "alert", "cadran/amber", "cadran/amber_surf" };
    case Risk::None: return { "pulka/sources/risk/none"_i18n, "check", "cadran/teal", "cadran/teal_soft" };
    default: return { "pulka/sources/risk/unread"_i18n, "eye" };
    }
}

Word upkeep(Upkeep upkeep)
{
    switch (upkeep) {
    case Upkeep::Active: return { "pulka/sources/upkeep/active"_i18n, "refresh" };
    case Upkeep::Finished: return { "pulka/sources/upkeep/finished"_i18n, "check" };
    case Upkeep::Unmaintained: return { "pulka/sources/upkeep/unmaintained"_i18n, "alert", "cadran/amber", "cadran/amber_surf" };
    case Upkeep::Archived: return { "pulka/sources/upkeep/archived"_i18n, "lock", "cadran/amber", "cadran/amber_surf" };
    default: return {};
    }
}

Word status(Status status)
{
    switch (status) {
    case Status::UpToDate: return { "pulka/sources/status/up"_i18n, "check", "cadran/teal", "cadran/teal_soft" };
    case Status::MayCrash: return { "pulka/sources/status/crash"_i18n, "alert", "cadran/amber", "cadran/amber_surf" };
    case Status::NotVerifiable: return { "pulka/sources/status/unknown"_i18n, "eye" };
    default: return {};
    }
}

std::string category(const std::string& key)
{
    static constexpr std::array<std::string_view, 14> KNOWN = { "controllers", "emulators", "files",  "games",  "launchers", "media",  "mods",
                                                                "network",     "overlays",  "saves",  "stores", "streaming", "system", "themes" };
    if (std::ranges::contains(KNOWN, key)) return aurore::getStr("pulka/sources/category/" + key);
    std::string own = key;
    if (!own.empty()) own[0] = (char)std::toupper((unsigned char)own[0]);
    return own;
}

Word standing(source_flow::Standing standing)
{
    switch (standing) {
    case source_flow::Standing::Update: return { "pulka/homebrew/update_available"_i18n, "download", "cadran/amber", "cadran/amber_surf" };
    case source_flow::Standing::Installed: return { "pulka/homebrew/installed"_i18n, "check", "cadran/teal", "cadran/teal_soft" };
    case source_flow::Standing::ByHand: return { "pulka/sources/by_hand"_i18n, "folder" };
    default: return {};
    }
}

std::string day(const std::string& ymd)
{
    if (ymd.size() != 10) return ymd;
    std::string digits = ymd;
    std::erase(digits, '-');
    return game_parts::date_text((uint32_t)std::strtoul(digits.c_str(), nullptr, 10));
}

std::string firmware(const std::string& min, const std::string& max)
{
    const std::string here = ui::hos_text(sysinfo_hos_version());
    if (here == "?") return "";
    if (!min.empty() && open_source::older(here, min)) return aurore::getStr("pulka/sources/firmware_min", min, here);
    if (!max.empty() && open_source::older(max, here)) return aurore::getStr("pulka/sources/firmware_max", max, here);
    return "";
}

}   // namespace source_words
