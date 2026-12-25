// bivouac_moved — migrations step 5 (source/main.cpp): Bivouac moved to its own
// domain, and Pulka knows it by its address (open_source::BIVOUAC). What was
// kept under the earlier one follows, or Bivouac would be there twice, the
// second as a stranger's: its line in sources.json (turned off, it stays off),
// what was installed from it in homebrew.json, and its last copy read. Files
// of a newer schema are left as they are. This step, and this file, go with
// the first release after the one that brings it. Plain C++, host-tested
// (tests/bivouac_moved).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <string>

namespace bivouac_moved
{

constexpr const char* FORMER = "https://boreale-labs.github.io/Bivouac/api/1/source.json";

// How many entries followed: the source's line, the records, the copies.
size_t carry(const std::string& data_dir, const std::string& cache_dir);

}   // namespace bivouac_moved
