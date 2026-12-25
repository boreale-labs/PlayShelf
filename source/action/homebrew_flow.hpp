// homebrew_flow — what the Homebrew tab does with a server, in the
// background: its homebrew catalogue read (lantern_app/homebrew_map), kept
// for this run; an entry checked to be for this console, a Switch 1 or a
// Switch 2 (action/homebrew_console); a package fetched whole into the data folder and installed
// on the SD card (homebrew/install), the paths that need the user's consent
// asked first; what is installed kept in the book (homebrew.json).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "homebrew/install.hpp"
#include "lantern_app/homebrew_map.hpp"
#include "lantern_app/port_data.hpp"
#include "lantern_kit/servers.hpp"

namespace homebrew_flow
{

struct Loaded
{
    lantern_kit::Server           server;
    lantern_app::HomebrewList list;
    // Several servers' together: theirs, and which one each entry is from (`server` is nobody's then).
    std::vector<std::shared_ptr<const Loaded>> servers;
    std::vector<lantern_app::HomebrewOrigin>   from;
};

// The servers this console is signed in to, which can have homebrew for it.
std::vector<lantern_kit::Server> paired();

// The homebrew read in this run of `servers`, as one list (each id once, its
// highest build); nullptr when none of theirs was read. The same pointer until
// one is read again.
std::shared_ptr<const Loaded> loaded(const std::vector<lantern_kit::Server>& servers);
// The one of `data` that has entry `index`.
const lantern_kit::Server& server_of(const Loaded& data, size_t index);
// Forgets what was read of `servers`.
void forget(const std::vector<lantern_kit::Server>& servers);

// Reads `server`'s homebrew; `done` on the UI thread with it, or nullptr and
// why not. Asked while another server's is read, it waits for its turn.
void load(const lantern_kit::Server& server, const std::function<void(std::shared_ptr<const Loaded>, std::string)>& done);

// Reads the paired servers' homebrew in the background (the rail's badge
// counts its updates before the tab is opened); nothing when none.
void preload();

// How many homebrew have an update: of the paired servers' and of the sources' read.
size_t updates_count();

// `fn` called on the UI thread when that count may have changed (the
// catalogue read, an install, a removal); an empty one forgets it.
void on_change(std::function<void()> fn);

// Where the last install's package came from, in words ("Taken from <console>
// on your network.", "1.2 MB downloaded instead of 14 MB."), empty when it
// was read whole from the server, and that nothing told which console it is
// for when it is so: for the line that says it was installed.
const std::string& origin();
// Why no other console was asked for it: the parental controls refuse the
// exchange, or could not be read. "" when they allow it.
std::string exchange_note();

// What is installed.
const homebrew::Book& book();

// "up to date", "update" or "new": how an entry stands against the book.
enum class Standing { New, Installed, Update };
Standing standing(const lantern_app::HomebrewItem& item);

// Installs entry `index` of `data`, from the server that has it; `done` on the UI thread with "" or why
// not. One at a time. One that is not for this console is said first, and the
// user may take the server's version that is instead.
void install(const std::shared_ptr<const Loaded>& data, size_t index, const std::function<void(std::string)>& done);
bool busy();
// What `done` gets when the user refused the paths that need consent, or when
// the package is not for this console (already said on the screen).
inline constexpr const char* DECLINED = "declined";

// A port's game data looked for on the SD card, in the background (it hashes
// the files it finds); `done` on the UI thread.
void check_data(const lantern_app::HomebrewItem& item, const std::function<void(lantern_app::PortData)>& done);

// Removes an installed one's files and forgets it; "" or why not. `key`: the
// book's (a server's id, homebrew::key_of() for a source's).
std::string remove(const std::string& key);

// ---- For action/source_flow, which installs through the same book and folders.

// One install at a time: false while another one runs.
bool take_turn();
void end_turn();
std::string package_path();
std::string staging_path();
// The record written down before the first file moves, on the worker's thread.
bool note_pending(const homebrew::Record& pending);
// The book has `record`, whose files are no longer anyone else's.
void placed(const homebrew::Record& record);
void source_moved(const std::string& from, const std::string& to);
// updates_count() may have changed.
void tell_changed();

}   // namespace homebrew_flow
