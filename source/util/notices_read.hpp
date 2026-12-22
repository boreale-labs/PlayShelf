// notices_read — migrations step 3 (source/main.cpp): the entries of the bell
// marked as read were lines of data_dir()/notices_read.txt (`schema=1`, then
// "id:hash"); they are config.json's `notices_read` now, as in every Boréale
// app (the kit's action/notices). Each line is carried over, without the
// "kit." the kit's own entries had there; those of the sale and lowest-price
// entries PlayShelf no longer has are left behind; then the file goes. The
// hash is made another way now: the kit knows the old one and replaces it
// (notice_logic), so nothing read comes back. This step, and this file, go
// with the first release after the one that brings it (plans:
// playshelf/suivi.md). Plain C++ for the host tests (tests/notices_read).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <string>

namespace notices_read
{

// How many entries were carried over. A `file` or a config.json of a newer
// schema (`config_schema`: config::SCHEMA) is left as it is, `file` with it,
// and so is `file` when config.json could not be written.
size_t carry(const std::string& file, const std::string& config_file, int config_schema);

}   // namespace notices_read
