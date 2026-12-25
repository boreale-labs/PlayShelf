// lantern_app/without_server — a file read while its server is away (SPEC.md § 27.6): by the permit it signed for this
// console, kept with its catalogue (lantern_app/kept_catalogue), its mirrors give what the catalogue lists. The Lantern
// client does the asking: the server first, its mirrors when it does not answer, the server again each minute. A mirror
// is trusted for nothing: each chunk is checked by the list the catalogue names.
//
// This is for as long as the server is away and no longer: such a reading takes no place in its line (§ 25), so that who
// reads stops with SERVER_BACK once it answers, and opens the file there as ever. In maintenance the server has said what
// it wants of its consoles, and none of this is used.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <chrono>
#include <memory>
#include <string>
#include <utility>

#include <lantern/lantern.hpp>

namespace lantern_app
{

using Permit = std::shared_ptr<const lantern::KeptPermit>;

// What ends a reading without the server: it answers again.
extern const char* const SERVER_BACK;
// What is said of a file that nobody has while it is away.
extern const char* const NOBODY;

// `permit` opens the file `sha256` (64 hex digits) at `now` (Unix seconds), and says who may be asked for it.
bool opens(const Permit& permit, const std::string& sha256, std::int64_t now);
// The same for any file: worth showing the server's games while it is away.
bool opens_some(const Permit& permit, std::int64_t now);

// The server `uid` did not answer, or did: what is read next need not wait for its silence again, for a minute. Any thread.
constexpr std::chrono::seconds AWAY_FOR{60};
void note_away(const std::string& uid, bool away);
bool lately_away(const std::string& uid);

// One file read so, with the permit it goes by.
struct AwayFile
{
    AwayFile(lantern::SourceMemory& memory, const lantern::DownloadTarget& target, Permit p, std::int64_t now)
        : permit(std::move(p)), file(memory, target, permit.get(), {}, now)
    {
    }
    const Permit        permit;   // outlives the file
    lantern::NearbyFile file;
};

}   // namespace lantern_app
