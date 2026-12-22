// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/console_check.hpp"

#include <algorithm>
#include <cctype>

namespace homebrew
{
namespace
{
constexpr uint32_t NRO0 = 0x304f524e, MOD0 = 0x30444f4d, OUN0 = 0x304e554f;
constexpr uint32_t LNY = 0x594e4c;   // "LNY" and a digit: libnx's own records

constexpr size_t MOD_OFFSET_AT = 0x04, NRO_MAGIC_AT = 0x10, NRO_HEADER_END = 0x80;
constexpr size_t MOD0_SIZE = 0x1c, RECORD_SIZE = 0x0c, MAX_RECORDS = 8;

uint32_t word(std::span<const uint8_t> b, size_t at)
{
    return (uint32_t)b[at] | (uint32_t)b[at + 1] << 8 | (uint32_t)b[at + 2] << 16 | (uint32_t)b[at + 3] << 24;
}
}   // namespace

Built built_for(std::span<const uint8_t> head)
{
    if (head.size() < NRO_HEADER_END || word(head, NRO_MAGIC_AT) != NRO0) return Built::Unknown;
    const size_t mod0 = word(head, MOD_OFFSET_AT);
    if (mod0 > head.size() || head.size() - mod0 < MOD0_SIZE || word(head, mod0) != MOD0) return Built::Unknown;
    size_t at = mod0 + MOD0_SIZE;
    for (size_t i = 0; i < MAX_RECORDS; i++, at += RECORD_SIZE) {
        if (head.size() - at < RECORD_SIZE) return Built::Unknown;   // cut before the records end
        const uint32_t magic = word(head, at);
        if (magic == OUN0) {
            switch (word(head, at + 4)) {
            case 1: return Built::Switch1;
            case 2: return Built::Switch2;
            default: return Built::Unknown;
            }
        }
        if ((magic & 0xffffff) != LNY) return Built::Unmarked;   // the code starts here
    }
    return Built::Unmarked;
}

Fit fit(Built built, Console console)
{
    switch (built) {
    case Built::Switch2:
        return console == Console::Switch2 ? Fit::Ok : console == Console::Switch1 ? Fit::Refuse : Fit::Warn;
    case Built::Switch1:
    case Built::Unmarked: return console == Console::Switch2 ? Fit::Warn : Fit::Ok;
    default: return console == Console::Switch2 ? Fit::Warn : Fit::Unsaid;
    }
}

Built best_of(std::span<const Built> programs, Console console)
{
    const auto best = std::max_element(programs.begin(), programs.end(),
                                       [console](Built a, Built b) { return fit(a, console) < fit(b, console); });
    return best == programs.end() ? Built::Unknown : *best;
}

Fit fit(std::span<const Built> programs, Console console) { return fit(best_of(programs, console), console); }

bool is_program(std::string_view path)
{
    if (path.size() < 4) return false;
    char end[4];
    std::transform(path.end() - 4, path.end(), end, [](char c) { return (char)std::tolower((unsigned char)c); });
    const std::string_view ext(end, 4);
    return ext == ".nro" || ext == ".ovl";
}

const char* name(Built built)
{
    switch (built) {
    case Built::Unmarked: return "unmarked";
    case Built::Switch1: return "switch1";
    case Built::Switch2: return "switch2";
    default: return "unknown";
    }
}

const char* name(Console console)
{
    switch (console) {
    case Console::Switch1: return "switch1";
    case Console::Switch2: return "switch2";
    default: return "unknown";
    }
}

}   // namespace homebrew
