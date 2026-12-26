// sim_lantern — the simulators' demo (sim/sim_demo.hpp) as a Lantern server:
// its handshake and its apps (dir()/lantern/, tools/web_demo.cpp's) and its
// packages (dir()/files/), served at DEMO_ORIGIN by a Transport of the
// SDK's, and the pairing that server has already made with this console, or
// the sign-in PULKA_SIM_SIGN_IN asks for.
// Another console beside it, when PULKA_SIM_PEER asks for one. Nothing
// leaves the process.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>
#include <vector>

#include <lantern/credentials.hpp>
#include <lantern/tls.hpp>
#include <lantern/transport.hpp>

#include "lantern_app/peers.hpp"

namespace sim_lantern
{

// The demo's uid, as its handshake gives it.
constexpr const char* DEMO_UID = "d0e0d0e0-0000-4000-8000-00000000d0e0";

// Whether this build has the demo's files.
bool available();

// A Transport answering for the demo's origin and refusing every other
// address as a console without a connection would. PULKA_SIM_SIGN_IN, read
// at each request: the console starts signed out of the demo, whose answer to a
// sign-in is "ok" (approved at the second question), "pending" (never),
// "denied" or "expired"; "closed": it starts with an access the demo no longer
// takes, then as "ok"; "early": with one from before Pulka asked for the
// account, then as "ok". An invitation is accepted, but for "denied".
// PULKA_SIM_MESSAGES: its messages, all read unless "new" (one is not)
// or "rich" (three are not, with a picture, buttons and a question);
// "empty" (none yet), "busy" (too many sent: wait two minutes), "off" (it
// takes none any more), "refused" (not for this access).
// PULKA_SIM_BACKUPS: it takes Pulka's encrypted backups, kept in <data
// folder>/sim_lantern/, unless "closed" (no new ones), "off" (it has no such
// thing) or "old" (the console signed in before Pulka asked for them; signing
// in again gives the right).
// PULKA_SIM_SENT: games were sent to this console (sim_lantern_pickups).
// PULKA_SIM_WISHES: the account has a wish list (sim_lantern_wishes).
// PULKA_SIM_SHARING=on: it asks what the console may share
// (sim_lantern_telemetry). PULKA_SIM_RANKINGS=1: it has its own rankings.
// PULKA_SIM_SERVERS=2: a second server beside it (sim_lantern_second);
// =companion: one it names, to be added.
std::unique_ptr<lantern::Transport> transport(lantern::ServerTrust& trust);

// Whether the console starts with an access to the demo.
bool signed_in_at_start();

// Credentials for the demo's uid, kept in memory.
std::unique_ptr<lantern::CredentialStore> store();

// The consoles that have the demo's files too, as PULKA_SIM_PEER says:
// none unless set; "new" (HTTPS, met for the first time), "changed" (pinned
// with another certificate), "plain" (no HTTPS), "anonymous" (nor a uid).
std::vector<lantern_app::PeerAddress> peers();

}   // namespace sim_lantern
