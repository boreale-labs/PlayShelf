// pairing_flow — signing this console in to a Lantern server, on the kit's
// sign-in screen (activity/sign_in_activity): a QR code and a code approved on
// a phone, or an invitation's code. lantern_app/sign_in_attempt does the
// protocol and keeps what the server gave.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>

#include "library/servers.hpp"

namespace pairing_flow
{

// `server` is in servers.json already. `done(true)` once signed in and the
// screen closed; `done(false)` when it was left, refused or failed (the
// person was told).
void start(const library::Server& server, std::function<void(bool paired)> done);

// Forgets this console's credentials for `server` and its uid in
// servers.json, so it signs in again. The server is not told: it lists the
// access until someone removes it there.
void unpair(const library::Server& server);

}   // namespace pairing_flow
