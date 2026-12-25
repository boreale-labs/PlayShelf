// The catalogue of each server as it was last read, kept on the SD card
// (cache/catalogues/<server id>.json), so that it can still be looked at while
// that server is in maintenance (SPEC.md L-4.4-15): the packages and where they
// are, the sections, the sheets of the games. No access nor key is in it.
//
// `schema` 1. A file of a newer one is read as absent and never written over;
// the keys this build does not know are written back.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "lantern_app/fetch.hpp"

namespace lantern_app
{

constexpr int KEPT_SCHEMA = 1;

std::string kept_file(const std::string& server_id);

// `f` as the file holds it; `previous`: the file's text before, whose other keys are kept.
std::string kept_to_json(const Fetched& f, const std::string& previous = "");
// Nothing when it does not read, or is of a newer schema.
std::optional<Fetched> kept_from_json(const std::string& text);

// Written when it changed; "" or why not.
std::string            keep_catalogue(const std::string& server_id, const Fetched& f);
// That of the server `uid`, Status::Ok; nothing when none is kept, or another server's was.
std::optional<Fetched> kept_catalogue(const std::string& server_id, const std::string& uid);
void                   drop_catalogue(const std::string& server_id);
// Those of the servers no longer there.
void                   drop_other_catalogues(const std::vector<std::string>& server_ids);

}   // namespace lantern_app
