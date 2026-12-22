// Signing in to a Lantern server (SPEC.md § 5) as the kit's sign-in screen
// asks for it (util/sign_in.hpp): an attempt asks one of the server's
// addresses for a code, or redeems an invitation, then asks until it is
// settled. The token stays in memory until the screen has it kept: sealed in
// lantern.json, with the server's uid in servers.json.
//
// The key a server showed is remembered from one attempt to the next: an
// invitation, a secret, goes to that key alone, the one the person could
// compare. A server signed in to before must show the key kept for it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "lantern_app/session.hpp"
#include "library/servers.hpp"
#include "util/sign_in.hpp"

namespace lantern_app
{

// What an attempt runs on, its own: an older one may still be asking.
struct SignInWorld
{
    std::shared_ptr<void>     owner;   // holds the two below
    Env*                      env = nullptr;
    lantern::CredentialStore* store = nullptr;
    std::string               problem;   // why there is no transport, "" when there is one
};

class SignIn
{
  public:
    SignIn(library::Server server, std::function<SignInWorld()> make_world)
        : server_(std::move(server)), make_world_(std::move(make_world))
    {
    }

    // Blocking, off the UI thread (SignInActivity::Service::start).
    sign_in::Started start(const sign_in::Request& request);

    // The credentials the ones just kept took the place of, once: the server
    // still lists their access, to be withdrawn.
    struct Replaced
    {
        std::string          uid;
        lantern::Credentials credentials;
    };
    std::optional<Replaced> take_replaced();

  private:
    library::Server                        server_;
    std::function<SignInWorld()>           make_world_;
    std::mutex                             lock_;
    std::map<std::string, lantern::Digest> shown_;   // by address: the key shown with a code
    std::shared_ptr<std::optional<Replaced>> replaced_ = std::make_shared<std::optional<Replaced>>();   // the UI thread's
};

}   // namespace lantern_app
