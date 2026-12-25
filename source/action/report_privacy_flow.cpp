// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/report_privacy_flow.hpp"

#include <string>

#include "action/peer_flow.hpp"
#include "action/report_privacy_logic.hpp"
#include "util/outgoing.hpp"
#include "util/paths.hpp"

namespace report_privacy_flow
{

namespace
{
// Asked from the UI thread or a worker: the servers and the peers lock what
// they read, and config.json is read from the card, not from the settings the
// UI thread changes.
report_privacy::Known known()
{
    report_privacy::Known out;
    out.servers = lantern_kit::load_servers();
    std::string config;
    if (paths::read_file(paths::config_file(), config)) report_privacy::read_config(config, out);
    std::string sources;
    if (paths::read_file(paths::data_dir() + "/sources.json", sources)) report_privacy::read_homebrew_sources(sources, out);
    out.peer_uid = peer_flow::uid();
    for (const auto& [uid, peer] : peer_flow::pinned()) out.pinned_uids.push_back(uid);
    return out;
}
}   // namespace

void install()
{
    outgoing::add_words([]() { return report_privacy::words(known()); });
    outgoing::add_rule([](const std::string& text) { return report_privacy::hide_addresses(text, known()); });
}

}   // namespace report_privacy_flow
