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
using open_source::Risk;
using open_source::Sheet;
using open_source::Status;
using open_source::Upkeep;

namespace source_words
{

std::string grade(int grade)
{
    static constexpr std::array<const char*, open_source::BEST + 1> WORDS = { "none", "basic", "fair", "good", "very_good", "excellent" };
    return aurore::getStr(std::string("pulka/sources/grade/") + WORDS[(size_t)std::clamp(grade, 0, open_source::BEST)]);
}

std::string grade_short(int grade)
{
    return grade > 0 ? std::to_string(grade) + "/" + std::to_string(open_source::BEST) + " · " + source_words::grade(grade) : source_words::grade(0);
}

Word deep()
{
    return { "pulka/sources/care/mark"_i18n, "chip" };
}

std::vector<Care> care(const Sheet& sheet)
{
    std::vector<Care> out;
    const auto        say = [](std::string& all, const std::string& text) { all += (all.empty() || text.empty() ? "" : "\n") + text; };
    const auto        safe = [](const open_source::RiskNote& risk) { return risk.protect.empty() ? std::string() : aurore::getStr("pulka/sources/protect", risk.protect); };
    std::vector<open_source::RiskNote> notes = sheet.risks.value_or(std::vector<open_source::RiskNote>{});
    std::erase_if(notes, [](const open_source::RiskNote& risk) { return risk.read; });
    if (sheet.deep && !sheet.deep->empty()) {
        // The gravest names the line. What its author says of the same thing goes with it
        Care what;
        what.holds = sheet.holds();
        for (const open_source::Deep one : *sheet.deep) {
            const bool        known = one != open_source::Deep::Other;   // a sign of a later source is said by the mark alone
            const std::string key = std::string("pulka/sources/care/") + (known ? open_source::word(one) : "mark");
            if (what.text.empty()) what.text = aurore::getStr(key);
            if (known) say(what.more, aurore::getStr(key + "_text"));
        }
        for (const open_source::RiskNote& risk : notes)
            if (risk.kind == Risk::Brick) say(what.more, risk.what + (risk.protect.empty() ? "" : "\n" + safe(risk)));
        std::erase_if(notes, [](const open_source::RiskNote& risk) { return risk.kind == Risk::Brick; });
        out.push_back(std::move(what));
    }
    for (const open_source::RiskNote& risk : notes) out.push_back({ risk.what, safe(risk), risk.kind == Risk::Brick && sheet.holds() });
    // The same for all: read in its code, whether or not its author speaks of it
    if (sheet.open_door && !std::ranges::contains(notes, Risk::Security, &open_source::RiskNote::kind))
        out.push_back({ "pulka/sources/care/open"_i18n, "pulka/sources/care/open_text"_i18n });
    const open_source::File* file = sheet.file_of(source_flow::console());
    if (file && file->status == Status::MayCrash) out.push_back({ "pulka/sources/status/crash"_i18n, "pulka/sources/status/crash_long"_i18n });
    return out;
}

Care no_care(const Sheet& sheet)
{
    if (sheet.risks) return { "pulka/sources/risk/none"_i18n, "pulka/sources/risk/none_text"_i18n };
    return { "pulka/sources/risk/unread"_i18n, "pulka/sources/unread_long"_i18n };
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
