// source_flow — what the screens do with the sources of homebrew
// (homebrew/sources, homebrew/open_source), in the background. A source's
// files are kept on the SD card (cache/sources/) and read again once a day or
// when asked: source.json with its ETag, the list and the sheets only when
// their fingerprints say they changed. One that does not answer, or answers
// something this version does not read, leaves what was read before.
//
// An install takes the author's own file, checked against the size and the
// SHA-256 the source gives before anything is read of it, then goes through
// the same writing as a server's (homebrew/install) and the same book.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "homebrew/install.hpp"
#include "homebrew/sources.hpp"

namespace source_flow
{

// One source as read, never changed after.
struct Read
{
    std::string                   address;
    open_source::Source           source;
    std::vector<open_source::Row> rows;       // of this console
    bool                          kept = false;   // the last read failed: this is the one before it
    std::string                   why;            // then why
};
using Data = std::shared_ptr<const Read>;

const homebrew::Sources& sources();
// Those turned on that were read, in the user's order.
std::vector<Data> read();
Data read_of(const std::string& address);
// Why the source at `address` has nothing to show, "" when it does or was not read yet.
std::string failure(const std::string& address);

// Reads every source turned on: from the SD card what is a day old at most, unless `fresh`.
// `done` on the UI thread; asked while a read runs, with its end.
void load(bool fresh, std::function<void()> done);
bool loading();
// At start, when something installed came from a source: its updates are on the badge.
void preload();

// The file at `typed` read, for a person to say yes to: the source, or why not (words for the screen).
void look(const std::string& typed, const std::function<void(std::string address, std::optional<open_source::Source>, std::string why)>& done);
void add(const std::string& address, const open_source::Source& source);
void remove(const std::string& address);
void turn(const std::string& address, bool on);
// To the address the source says it moved to.
void follow(const std::string& address);

// One homebrew's sheet, in the user's language; nullopt and why not.
void sheet(const Data& from, const std::string& id, const std::function<void(std::optional<open_source::Sheet>, std::string)>& done);

enum class Standing { New, Installed, Update, ByHand };
Standing standing(const Data& from, const open_source::Row& row);
// The one on the SD card the book does not know, nullptr when none.
const homebrew::ByHand* by_hand(const Data& from, const std::string& id);
// The very file is there: written in the book, its updates followed from now on.
void adopt(const Data& from, const open_source::Row& row);

struct Pending
{
    Data             from;
    open_source::Row row;
};
// What has an update, over every source read.
std::vector<Pending> updates();
// What came from a source and is no longer in it, or whose source is gone or off.
std::vector<homebrew::Record> strays();

// What an install brings with it: the homebrew it needs that are not there.
struct Needed
{
    open_source::Row   row;
    open_source::Sheet sheet;
};
struct Needs
{
    std::vector<Needed>            get;       // in the order to install them
    std::vector<open_source::Link> by_hand;   // that no line of the source can install
};
void needs(const Data& from, const open_source::Sheet& sheet, const std::function<void(Needs)>& done);

// What an install says as it goes, on the UI thread.
using Progress = std::function<void(uint64_t done, uint64_t total)>;
struct Outcome
{
    bool        ok = false, declined = false, restart = false;
    bool        changed = false;   // its source has another version by now, read again: to look at first
    std::string why;
};
// `replaces`: the one put there by hand that gives way, "" none. Asks for the paths outside
// switch/ and config/, and when it is not for this console, by itself. One at a time, with homebrew_flow's.
void install(const Data& from, const open_source::Sheet& sheet, const std::string& replaces, const std::shared_ptr<std::atomic<bool>>& cancel,
             const Progress& progress, const std::function<void(Outcome)>& done);

// Removes one of theirs, by the book's key; "" or why not.
std::string uninstall(const std::string& key);

// "switch" or "switch2": the lists this console reads.
std::string console();
std::string picture(const Data& from, const std::string& file);

// Called on the UI thread when what is read, installed or turned on changed; an id for unlisten().
int  listen(std::function<void()> fn);
void unlisten(int id);

}   // namespace source_flow
