// journal_exports — migrations step 2 (source/main.cpp): the journals
// exported from the journal screen were text files in logs/exports/
// (journal-<date>-<time>.txt); every export now goes to exports/ (the kit's
// paths::exports_dir()), so they are moved there and the old folder goes.
// This step, and this file, go with the first release after the one that
// brings it (plans: playshelf/suivi.md). Plain C++ for the host tests
// (tests/journal_exports).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <string>

namespace journal_exports
{

// The exported journals of `from` moved to `to`, never over a file already
// there ("journal-….1.txt" then), and `from` removed once empty: what the user
// put there stays, and the folder with it. How many were moved.
size_t move(const std::string& from, const std::string& to);

}   // namespace journal_exports
