// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/peer_session.hpp"

#include <lantern/client.hpp>

#include "util/klog.hpp"

namespace lantern_app
{

namespace
{
const char* choice_name(lantern::PeerChoice c)
{
    switch (c) {
        case lantern::PeerChoice::trust_once: return "once";
        case lantern::PeerChoice::pin: return "pin";
        case lantern::PeerChoice::refuse: break;
    }
    return "refuse";
}
}   // namespace

bool PeerSession::offers(lantern::Client& client, const PeerAddress& peer, const lantern::Grant& grant)
{
    if (this->allowed_ && !this->allowed_()) {
        klog::info("peer", "trust: peer not contacted, refused by the parental controls");
        return false;
    }
    this->peer_ = peer;
    const size_t before = this->asked_;
    auto         holds  = client.peer_holds(this->peer_.endpoint(), grant, this->trust_);
    if (!holds && this->asked_ != before && holds.error().category() != lantern::Category::refused) {
        klog::debug("peer", "trust: the connection did not outlast the question, asking the peer again");
        holds = client.peer_holds(this->peer_.endpoint(), grant, this->trust_);
    }
    if (!holds) {
        klog::debug("peer", "trust: peer not used ({}), state {}", std::string_view(holds.error().detail()),
                    this->trust_.last_state() ? lantern::peer_state_name(*this->trust_.last_state()) : "unknown");
        return false;
    }
    klog::verbose("peer", "trust: peer may be used, holds the file: {}", *holds);
    return *holds;
}

std::string PeerSession::key_of(std::string_view uid, const std::optional<lantern::Digest>& shown) const
{
    std::string key = uid.empty() ? this->peer_.host + ":" + std::to_string(this->peer_.port) : std::string(uid);
    key += '|';
    if (shown) key.append(lantern::to_hex(*shown).data(), 64);
    return key;
}

lantern::Result<std::optional<lantern::PeerPin>> PeerSession::load(std::string_view uid)
{
    return this->pins_.find(std::string(uid));
}

// The SDK keeps a pin in two cases: the user chose to, or it met the peer for
// the first time, which is the user's to decide here.
lantern::Result<void> PeerSession::store(std::string_view uid, const lantern::PeerPin& pin)
{
    const std::string id(uid);
    if (this->pinning_ != id) {
        PeerQuestion q;
        q.state   = lantern::PeerState::first_sight;
        q.can_pin = true;
        q.shown   = pin.spki;
        switch (this->ask(this->key_of(uid, pin.spki), std::move(q))) {
            case lantern::PeerChoice::trust_once: return {};   // nothing kept
            case lantern::PeerChoice::pin: break;
            case lantern::PeerChoice::refuse: return lantern::fail(lantern::Category::refused, "the user refused this peer");
        }
    }
    this->pinning_.clear();
    if (!this->pins_.keep(id, pin, this->peer_.name))
        return lantern::fail(lantern::Category::storage, "the peer could not be pinned");
    return {};
}

lantern::Result<void> PeerSession::forget(std::string_view uid)
{
    this->pins_.forget(std::string(uid));
    return {};
}

lantern::PeerChoice PeerSession::choose(const lantern::PeerPrompt& prompt)
{
    PeerQuestion q;
    q.state   = prompt.state;
    q.can_pin = !prompt.uid.empty();
    q.shown   = prompt.presented;
    q.pinned  = prompt.pinned;
    const lantern::PeerChoice c = this->ask(this->key_of(prompt.uid, prompt.presented), std::move(q));
    if (c == lantern::PeerChoice::pin) this->pinning_ = std::string(prompt.uid);
    return c;
}

lantern::PeerChoice PeerSession::ask(const std::string& key, PeerQuestion question)
{
    if (const auto it = this->answers_.find(key); it != this->answers_.end()) {
        klog::verbose("peer", "trust: answered before for this package ({})", choice_name(it->second));
        return it->second;
    }
    if (!this->ask_) {
        klog::info("peer", "trust: nobody to ask about a peer ({}), refused", lantern::peer_state_name(question.state));
        return lantern::PeerChoice::refuse;
    }
    question.name = this->peer_.name;
    question.host = this->peer_.host;
    klog::info("peer", "trust: asking about a peer: {}", lantern::peer_state_name(question.state));
    this->asked_++;
    lantern::PeerChoice c = this->ask_(question);
    if (c == lantern::PeerChoice::pin && !question.can_pin) c = lantern::PeerChoice::refuse;
    klog::info("peer", "trust: the answer is {}", choice_name(c));
    if (c != lantern::PeerChoice::refuse && this->allowed_ && !this->allowed_()) {
        klog::info("peer", "trust: refused by the parental controls since the question");
        c = lantern::PeerChoice::refuse;
    }
    this->answers_[key] = c;
    return c;
}

}   // namespace lantern_app
