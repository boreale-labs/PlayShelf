// sim_mirrors — the demo server's mirrors (PULKA_SIM_MIRRORS, SPEC.md § 19.7) and the lists of its packages' chunks
// (§ 22.1), by which each chunk is checked whoever sends it. `on`: two mirrors, the one the server puts first and
// another; `wrong`: the first sends bytes that are not the file's.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sim_lantern::mirrors
{

bool there();
// `apps` (the server's /apps), each package with where its list of chunks is; its files are under `dir`.
std::string apps(const std::string& apps, const std::string& dir);
// What it answers to `path`: a list of chunks. "" when there is none there.
std::string list(const std::string& path);
// The package with this SHA-256: its file, "" for none.
std::string file(const std::string& sha256);
// The addresses of `sha256` on each mirror, the one to ask first first.
std::vector<std::string> sources(const std::string& sha256);
// Whether `url` is on one of them, and whether that one sends other bytes.
bool asked(const std::string& url);
bool wrong(const std::string& url);

}   // namespace sim_lantern::mirrors
