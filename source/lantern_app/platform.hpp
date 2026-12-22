// The Lantern client's world on this platform: its transport (libcurl on a
// PC, mbedTLS over the console's sockets on the Switch, none in a browser),
// the trust that transport applies, random bytes, the time, and the
// credentials on the SD card. One per operation: it holds its connections
// and the key it saw, and is not shared between threads, but for lane() and
// close_idle().
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "lantern_app/credential_store.hpp"
#include "lantern_app/session.hpp"
#include "lantern_app/system.hpp"

namespace lantern_app
{

// The simulators' demo (sim/sim_lantern): in their place, a transport that
// answers for the demo server (its key looked at by the trust, as a real one has
// it) and the credentials of its pairing. Set at the
// simulator's start; never on a console.
struct SimHooks
{
    std::function<std::unique_ptr<lantern::Transport>(lantern::ServerTrust&)> transport;
    std::function<std::unique_ptr<lantern::CredentialStore>()> store;
};
void set_sim(SimHooks hooks);

class Platform
{
  public:
    Platform();
    Platform(const Platform&)            = delete;
    Platform& operator=(const Platform&) = delete;

    Env&                      env() { return *env_; }
    lantern::CredentialStore& store() { return sim_store_ ? *sim_store_ : store_; }
    // For one more request at the same time: a transport of its own with the
    // trust it applies (still to be set), or neither when env()'s transport
    // serves several threads at once, each request on a connection of its own
    // (mbedTLS's). None at all when it could not be made. From any thread.
    struct Lane
    {
        bool                                  ok = false;
        std::unique_ptr<lantern::ServerTrust> trust;
        std::unique_ptr<lantern::Transport>   transport;
    };
    Lane lane();
    // The connections kept open between requests are closed: after a cut (the
    // console slept, the network changed) they may be dead too. From any thread.
    void close_idle();

    // Why the transport could not be made ("" when it was).
    const std::string& problem() const { return problem_; }

  private:
    lantern::ServerTrust               trust_;
    SystemRandom                       random_;
    SystemClock                        clock_;
    FileCredentialStore                store_;
    std::unique_ptr<lantern::CredentialStore> sim_store_;
    std::string                        ca_;   // the Switch's authorities (PEM)
    std::unique_ptr<lantern::Transport> transport_;
    std::unique_ptr<Env>               env_;
    std::string                        problem_;
};

// "Pulka/<version>", as the client names itself to servers.
std::string user_agent();

}   // namespace lantern_app
