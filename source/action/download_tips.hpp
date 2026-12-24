// download_tips — what slows a download, in words, and what would make it go
// faster on this console (download/time_spent, download/advice): one short
// line for the Downloads screen, a sentence for "Where the time goes".
//
// Never pressing: the line stands by the running download alone, nothing pops
// up nor rings, and config download_tips takes it away; the cause stays in the
// details.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include "download/queue.hpp"

namespace download_tips
{

// What slows it, in a sentence: also when it is too early to say, or nothing.
std::string finding(const download::Job& job);
// The same in a word or two, "" when nothing is to be said.
std::string word(const download::Job& job);
// What to do about it, "" when there is nothing to do.
std::string advice(const download::Job& job);
// The line of the Downloads screen for a running job: "" when there is nothing
// worth saying, or the user turned them off.
std::string line(const download::Job& job);

// The user wants no line any more, or again.
void show(bool on);

}   // namespace download_tips
