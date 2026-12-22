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

// The bell's entry that offers to sign in again, by the server's id
// (activity/insight_notices sets it).
constexpr const char* ACCOUNT_NOTICE = "account.";
// Its entry for the messages that wait on a server, the same way.
constexpr const char* MESSAGES_NOTICE = "messages.";

// `server` is in servers.json already. `done(true)` once signed in and the
// screen closed; `done(false)` when it was left, refused or failed (the
// person was told).
void start(const library::Server& server, std::function<void(bool paired)> done);

// `server` in servers.json as never signed in to: once its credentials are
// erased (action/account_flow signs out and tells the server).
void forget(const library::Server& server);

}   // namespace pairing_flow
