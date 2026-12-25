// source_install — installing a homebrew from a source, as the player goes
// through it: what could go wrong first, from the gravest, and how to be safe
// from it; what comes with it; where it is from. Then the download with its
// progress, one homebrew after the other (action/source_flow), and what is
// left to do. The same for one page, an update and every update.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "action/source_flow.hpp"
#include "ui/ui.hpp"

namespace source_install
{

// True once something is on the SD card that was not.
using Done = std::function<void(bool installed)>;

// `sheet` and what it needs. What there is to know is said first, unless there is nothing to say.
void get(const source_flow::Data& from, const open_source::Row& row, const open_source::Sheet& sheet, const source_flow::Needs& needs, const Done& done);
// The same from a list: its sheet and what it needs are read first.
void get(const source_flow::Data& from, const open_source::Row& row, const Done& done);
// Several of one source chosen together, and what they need: the same, each one's risks under its
// name, and each that can brick confirmed a second time by itself.
void get_all(const source_flow::Data& from, const std::vector<open_source::Row>& rows, const Done& done);
// Each of them, one after the other; what they say of their risks is said once, before the first.
// `before`: the updates of the servers installed just before, for the count said at the end.
void update_all(const std::vector<source_flow::Pending>& pending, size_t before, const Done& done);
// Its files gone from the SD card, once confirmed. `key`: the book's.
void remove(const std::string& key, const std::string& name, const std::function<void()>& done);

// What its button does now: "Install", "Update"…
std::string verb(source_flow::Standing standing, const homebrew::ByHand* by_hand);
// A page to open on a phone: its release, its code, its manual.
std::vector<ui::Choice> pages(const open_source::Sheet& sheet);

}   // namespace source_install
