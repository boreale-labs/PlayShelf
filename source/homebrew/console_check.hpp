// Which console a homebrew was built for, and whether the one it is about to
// be installed on can run it. A Switch 2 program and a Switch 1 program are
// both `.nro` files, of the same id and icon: the difference is a record that
// libounce (the Switch 2 toolkit) puts after the program's MOD0 header,
// "OUN0" and the platform it was built for. libnx (Switch 1) puts none, nor
// did libounce's first versions, so a file without it is "unmarked", never
// said to be a Switch 1 one for sure. An overlay (`.ovl`) is the same kind
// of file. Plain C++, host-tested (tests/homebrew_console).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace homebrew
{

// How much of a program's start holds the record (libounce's own figure).
inline constexpr size_t PROGRAM_HEAD = 0x1000;

enum class Console
{
    Unknown,   // could not be told
    Switch1,
    Switch2,
};

enum class Built
{
    Unknown,    // not a program, not read, or a record this version does not know
    Unmarked,   // no record: libnx (Switch 1), or a Switch 2 toolkit too old to write one
    Switch1,    // libounce, built for Switch 1
    Switch2,    // libounce, built for Switch 2
};

// From worst to best.
enum class Fit
{
    Refuse,    // made for the other console, and it cannot run on this one
    Warn,      // may not run: the user decides
    Unsaid,    // nothing says it does not run, nothing says what it is for either
    Ok,
};

// From the first bytes of a file (PROGRAM_HEAD of them, or the whole file).
Built built_for(std::span<const uint8_t> head);

// A Switch 2 program never runs on a Switch 1. The other way round nothing
// shows it does (the Switch 2's homebrew menu warns before it starts one).
Fit fit(Built built, Console console);

// The programs of one package: it fits as well as its best one does. None is
// Built::Unknown.
Fit   fit(std::span<const Built> programs, Console console);
Built best_of(std::span<const Built> programs, Console console);

// "/switch/x/x.nro", "/switch/.overlays/x.ovl": a file built_for() can read.
bool is_program(std::string_view path);

const char* name(Built built);       // for the log
const char* name(Console console);   // for the log

}   // namespace homebrew
