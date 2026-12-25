// report_privacy_logic — what a report, a journal shared or an export must not
// say of the user's own servers, over the common rules of the kit
// (util/privacy.hpp, util/outgoing.hpp): each address becomes a mark that says
// which one it was, the same through a whole report, so its lines still read:
//   <server-1>    the first server of servers.json (its LAN and Internet
//                 addresses, its name, its uid and its id), <server-2> the next
//   <source-1>    the first title database the user added (not Pulka's own)
//   <time-1>      the first time server the user saved
//   <console-1>   the uid of a console pinned for sharing files
//   <server>/...  an address of a server this build does not know (any more):
//                 removed since, or typed in Developer › Install from a URL
// Plain C++ (no Aurore screen, no file): host-tested (tests/report_privacy).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include "lantern_kit/servers.hpp"
#include "util/privacy.hpp"

namespace report_privacy
{

// What this console knows, read again for each text sent.
struct Known
{
    std::vector<lantern_kit::Server> servers;
    std::vector<std::string>     sources;        // config.json's title_sources, sources.json's (Bivouac's left out)
    std::vector<std::string>     source_names;   // what those of sources.json call themselves
    std::vector<std::string>     time_servers;   // config.json's custom_servers
    std::string                  peer_uid;       // this console's own as a peer
    std::vector<std::string>     pinned_uids;
};

// The title databases and time servers of config.json's text, into `known`.
void read_config(const std::string& text, Known& known);
// The sources of homebrew added in sources.json's text.
void read_homebrew_sources(const std::string& text, Known& known);

// The values the kit replaces wherever they stand as a whole word. Not in it:
// a host of one label ("nas"), which hide_addresses() replaces where a host
// is expected, and a server named with a word the journal uses ("Lantern"),
// which the marks would tell.
std::vector<privacy::Word> words(const Known& known);

// `text`, already through words(), without the hosts words() leaves, the
// addresses of servers not known, what follows "?" in an address, and the tag
// of a console user in the name of a save's copy. The public sites Pulka
// asks (GitHub, Nlib API…) stay. A text already cleaned comes back as it is.
std::string hide_addresses(const std::string& text, const Known& known);

}   // namespace report_privacy
