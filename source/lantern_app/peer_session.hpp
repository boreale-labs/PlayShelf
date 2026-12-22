// Whom this console takes a file from (SPEC.md 19.6), for one package: the
// SDK's PeerTrust over the peers pinned in the book, and the user asked when
// a peer is not one of them. Nothing goes to a peer before the answer, and
// with nobody to ask the answer is no.
//
// Stricter than the SDK in one state: a peer met for the first time, whose
// certificate is the one it announces, is not pinned by itself. The user is
// asked, with the fingerprint to compare with the one the other console
// shows (an impostor that answers first would be pinned otherwise).
//
// An answer holds for the package: the same peer showing the same
// certificate is not asked about twice, whatever the transfer does (a probe,
// then the file, then the whole file when an update could not be put
// together).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>

#include <lantern/peer_trust.hpp>

#include "lantern_app/peers.hpp"

namespace lantern
{
class Client;
}   // namespace lantern

namespace lantern_app
{

// What the user is asked about a peer.
struct PeerQuestion
{
    std::string                    name;   // the one it gives ("" for none): a label, no proof of anything
    std::string                    host;   // its address on this network
    lantern::PeerState             state = lantern::PeerState::unprotected;
    bool                           can_pin = false;   // it has a uid: "pin" is offered
    std::optional<lantern::Digest> shown;    // the fingerprint of the certificate it shows now
    std::optional<lantern::Digest> pinned;   // the one that was pinned
};

// Where the pins are kept (action/peer_flow: the book).
class PeerPins
{
  public:
    PeerPins()                           = default;
    PeerPins(const PeerPins&)            = delete;
    PeerPins& operator=(const PeerPins&) = delete;
    virtual ~PeerPins()                  = default;

    virtual std::optional<lantern::PeerPin> find(const std::string& uid) = 0;
    // False when it could not be kept: the peer is then not used.
    virtual bool keep(const std::string& uid, const lantern::PeerPin& pin, const std::string& name) = 0;
    virtual void forget(const std::string& uid) = 0;
};

class PeerSession final : private lantern::PeerPinStore, private lantern::PeerPrompter
{
  public:
    using Ask = std::function<lantern::PeerChoice(const PeerQuestion&)>;

    // `ask` is called on the thread of the transfer and may take its time;
    // none: every peer that is not pinned is refused. `allowed` says whether
    // the console lets it exchange with others (its parental controls), before
    // a peer is contacted and again after the user's answer, which may come
    // much later; none: always.
    PeerSession(PeerPins& pins, Ask ask, std::function<bool()> allowed = {})
        : pins_(pins), ask_(std::move(ask)), allowed_(std::move(allowed)), trust_(*this, this)
    {
    }

    // Whether `peer` holds the file of `grant` and may be used for it. A
    // peer closes a connection left waiting while the user thinks: once the
    // answer is given, it is asked again.
    bool offers(lantern::Client& client, const PeerAddress& peer, const lantern::Grant& grant);

    lantern::PeerTrust& trust() { return this->trust_; }

  private:
    lantern::Result<std::optional<lantern::PeerPin>> load(std::string_view uid) override;
    lantern::Result<void>                            store(std::string_view uid, const lantern::PeerPin& pin) override;
    lantern::Result<void>                            forget(std::string_view uid) override;
    lantern::PeerChoice                              choose(const lantern::PeerPrompt& prompt) override;
    lantern::PeerChoice                              ask(const std::string& key, PeerQuestion question);
    std::string                                      key_of(std::string_view uid, const std::optional<lantern::Digest>& shown) const;

    PeerPins&                                  pins_;
    Ask                                        ask_;
    std::function<bool()>                      allowed_;
    lantern::PeerTrust                         trust_;
    PeerAddress                                peer_;       // the one being asked
    std::map<std::string, lantern::PeerChoice> answers_;    // by key_of()
    size_t                                     asked_ = 0;  // questions put to the user
    std::string                                pinning_;    // the uid the user just chose to pin
};

}   // namespace lantern_app
