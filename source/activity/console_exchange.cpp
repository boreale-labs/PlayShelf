// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/console_exchange.hpp"

#include <ctime>
#include <string>
#include <utility>
#include <vector>

#include "action/peer_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/settings_facts.hpp"
#include "activity/prefs_screens.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/date.hpp"
#include "util/free_comm.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;
using settings_lines::Line;
using settings_lines::Lines;
using settings_rules::Setting;

namespace console_exchange
{

namespace
{
using After = std::function<void()>;

size_t s_nearby = 0;   // the consoles that answered last (look()); UI thread

// Why the parental controls refuse the exchange with other consoles, on the
// screen; false, and nothing shown, when they allow it.
bool explain_paused()
{
    const free_comm::State state = free_comm::now();
    if (free_comm::allows(state)) return false;
    ui::info(state == free_comm::State::unreadable ? "pulka/peers/comm_unreadable"_i18n : "pulka/peers/comm_restricted"_i18n);
    return true;
}

std::string paused_text()
{
    const free_comm::State state = free_comm::now();
    if (free_comm::allows(state)) return "";
    return state == free_comm::State::unreadable ? "pulka/peers/paused_unreadable"_i18n : "pulka/peers/paused_restricted"_i18n;
}

// What this console holds for the others, and how many of them are there.
std::string shared_text()
{
    if (!config::get().share_files) return "";
    if (const std::string paused = paused_text(); !paused.empty()) return paused;
    if (!peer_flow::sharing()) return "pulka/downloads/share_failed"_i18n;
    const size_t held = peer_flow::held_count();
    return settings_lines::summary({ held == 0 ? "pulka/downloads/share_none"_i18n : aurore::getStr("pulka/downloads/share_held", held),
                                     s_nearby ? aurore::getStr("pulka/downloads/share_peers", s_nearby) : "" });
}

std::string name_of(const std::string& uid, const lantern_app::PinnedPeer& peer)
{
    return peer.name.empty() ? uid.substr(0, 8) : peer.name;
}

// A console trusted: what it is known by, and Forget.
void console_sheet(const std::string& uid, const After& after)
{
    const auto all = peer_flow::pinned();
    const auto it  = all.find(uid);
    if (it == all.end()) return;
    const lantern_app::PinnedPeer& peer = it->second;
    const std::string              name = name_of(uid, peer);
    std::string text = peer.pin.spki ? peer_flow::fingerprint(*peer.pin.spki) : "pulka/peers/plain"_i18n;
    if (peer.since > 0) text += "\n" + aurore::getStr("pulka/peers/since", ui::day_text(date::local_time((std::time_t)peer.since, "%Y-%m-%d")));
    std::vector<ui::Choice> lines;
    lines.emplace_back("pulka/peers/forget"_i18n, [uid, name, after]() {
        if (ui::refuse_read_only()) return;
        ui::confirm_danger(aurore::getStr("pulka/peers/forget_body", name), "pulka/peers/forget"_i18n, [uid, after]() {
            klog::info("prefs", "a trusted console is forgotten");
            if (!peer_flow::forget(uid)) ui::error("pulka/peers/forget_failed"_i18n);
            after();
        });
    }, "trash", "", "", ui::Choice::Tone::DANGER);
    safe_sheet::open(name, lines, text);
}

void consoles_sheet(const After& after)
{
    std::vector<ui::Choice> lines;
    for (const auto& [uid, peer] : peer_flow::pinned())
        lines.emplace_back(name_of(uid, peer), [uid, after]() { console_sheet(uid, after); }, "server",
                           peer.pin.spki ? peer_flow::fingerprint(*peer.pin.spki) : "pulka/peers/plain"_i18n);
    klog::debug("prefs", "trusted consoles: {} listed", lines.size());
    if (lines.empty()) return ui::info("pulka/peers/none_info"_i18n);
    safe_sheet::open("pulka/peers/row"_i18n, lines, "pulka/peers/info"_i18n);
}

Lines lines()
{
    // Off until turned on: this console then gives the homebrew files it
    // holds to the other consoles of the network (SPEC.md 19.4).
    Line share = settings_lines::toggle("pf_share_files", "upload", "pulka/downloads/share_files"_i18n, []() { return config::get().share_files; }, [](bool on) {
        klog::info("prefs", "share_files: {} -> {}", config::get().share_files, on);
        config::get().share_files = on;
        ui::save_config();
        peer_flow::apply();
        // On, and yet nothing is shared: said once, with the reason.
        if (on && !explain_paused() && !peer_flow::sharing()) ui::error("pulka/downloads/share_failed"_i18n);
    });
    share.help = "pulka/help/share_files";
    // There only while the parental controls refuse it. Lifted meanwhile (the PIN, from the HOME menu), the line goes.
    Line paused = settings_lines::value("pf_comm", "lock", "pulka/peers/exchange"_i18n, paused_text, [](After after) {
        if (!explain_paused()) after();
    });
    paused.applies = settings_facts::applies(Setting::SharingPaused, settings_facts::sharing);
    paused.todo    = []() { return true; };
    // What the other consoles show when they ask about this one, to compare.
    Line key = settings_lines::value("pf_peer_key", "key", "pulka/peers/own_key"_i18n, peer_flow::identity,
                                     [](After) { ui::info(aurore::getStr("pulka/peers/own_key_info", peer_flow::identity())); });
    key.applies = settings_facts::applies(Setting::OwnKey, settings_facts::sharing);
    const Line consoles = settings_lines::value("pf_peers", "list", "pulka/peers/row"_i18n, []() {
        const size_t pinned = peer_flow::pinned().size();
        return pinned ? std::to_string(pinned) : "pulka/peers/none"_i18n;
    }, [](After after) { consoles_sheet(after); });
    return { share, paused, key, consoles };
}
}   // namespace

Line line()
{
    Line line = prefs_screens::section({ .id = "cn_consoles", .icon = "gamepad", .title = "pulka/peers/exchange"_i18n, .lines = lines, .says = shared_text });
    line.todo = []() { return config::get().share_files && (!free_comm::allows(free_comm::now()) || !peer_flow::sharing()); };
    return line;
}

void look(std::function<void()> changed)
{
    if (!config::get().share_files || !peer_flow::sharing()) {
        s_nearby = 0;
        return;
    }
    peer_flow::count_nearby([changed = std::move(changed)](size_t n) {
        if (n == s_nearby) return;
        s_nearby = n;
        changed();
    });
}

}   // namespace console_exchange
