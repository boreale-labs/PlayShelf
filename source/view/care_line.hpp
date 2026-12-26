// care_line — what to know before a homebrew is installed (source_words::care),
// said calmly: one line that says the first of it, and a dialog, one press
// away, with the whole of it. Nothing of it is an alarm: no colour but the text's.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include <aurore.hpp>

#include "view/source_words.hpp"

namespace care_line
{

// All of it in a dialog, `name` the homebrew's.
void open(const std::string& name, const std::vector<source_words::Care>& all);

// The line itself, for a pane of the "horizon" look: `lines` at most for the first, how many
// others there are, a chevron. It takes the focus, and opens the dialog. `all` is not empty.
aurore::Box* row(const std::string& name, const std::vector<source_words::Care>& all, int lines);

}   // namespace care_line
