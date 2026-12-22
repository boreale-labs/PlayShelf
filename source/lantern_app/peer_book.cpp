// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/peer_book.hpp"

#include <algorithm>
#include <cstdio>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace lantern_app
{

namespace
{
constexpr int SCHEMA = 1;

bool hex64(const std::string& s)
{
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

// A pin as the file has it, nothing for one this version cannot read.
std::optional<PinnedPeer> pin_from(const nlohmann::json& j)
{
    if (!j.is_object()) return std::nullopt;
    const auto text = [&](const char* key) {
        const auto it = j.find(key);
        return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    PinnedPeer        p;
    const std::string mode = text("mode"), spki = text("spki");
    if (mode == "tls" && hex64(spki)) {
        const auto digest = lantern::digest_from_hex(spki);
        if (!digest) return std::nullopt;
        p.pin.mode = lantern::PeerPinMode::tls;
        p.pin.spki = *digest;
    } else if (mode == "plain") {
        p.pin.mode = lantern::PeerPinMode::plain;
    } else {
        return std::nullopt;
    }
    p.name = text("name");
    if (const auto it = j.find("since"); it != j.end() && it->is_number_integer()) p.since = it->get<int64_t>();
    return p;
}
}   // namespace

bool PeerBook::load(const std::string& path)
{
    this->uid_.clear();
    this->servers_.clear();
    this->held_.clear();
    this->tls_key_.clear();
    this->pins_.clear();
    this->pins_read_.clear();
    this->extra_.clear();
    this->newer = false;
    std::string text;
    if (!paths::read_file(path, text)) {
        klog::debug("peer", "book: none yet");
        return true;   // none yet
    }
    const auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("schema") || !doc["schema"].is_number_integer()) {
        klog::warn("peer", "book: unreadable ({} bytes)", text.size());
        return false;
    }
    if (doc["schema"].get<int>() > SCHEMA) {
        klog::warn("peer", "book: schema {} is newer than {}, left alone", doc["schema"].get<int>(), SCHEMA);
        this->newer = true;
        return true;
    }
    nlohmann::json extra = nlohmann::json::object();
    for (auto it = doc.begin(); it != doc.end(); ++it) {
        const std::string& k = it.key();
        if (k != "schema" && k != "uid" && k != "servers" && k != "held" && k != "tls_key" && k != "pins") extra[k] = it.value();
    }
    this->extra_ = extra.dump();
    this->uid_   = doc.value("uid", std::string());
    if (doc.contains("servers") && doc["servers"].is_object())
        for (auto it = doc["servers"].begin(); it != doc["servers"].end(); ++it)
            if (it.value().is_string() && hex64(it.value().get<std::string>()) && this->servers_.size() < MAX_SERVERS)
                this->servers_[it.key()] = it.value().get<std::string>();
    if (doc.contains("held") && doc["held"].is_array())
        for (const auto& h : doc["held"]) {
            if (!h.is_object() || this->held_.size() >= MAX_HELD) continue;
            HeldFile f;
            f.sha256 = h.value("sha256", std::string());
            f.size   = h.value("size", uint64_t(0));
            f.path   = h.value("path", std::string());
            if (hex64(f.sha256) && !f.path.empty() && f.path[0] == '/') this->held_.push_back(std::move(f));
            else klog::verbose("peer", "book: held entry dropped (bad hash or path)");
        }
    if (doc.contains("tls_key") && doc["tls_key"].is_string()) this->tls_key_ = doc["tls_key"].get<std::string>();
    if (doc.contains("pins") && doc["pins"].is_object()) {
        this->pins_read_ = doc["pins"].dump();
        for (auto it = doc["pins"].begin(); it != doc["pins"].end(); ++it) {
            const auto p = pin_from(it.value());
            if (p && lantern::is_peer_uid(it.key()) && this->pins_.size() < MAX_PINS) this->pins_[it.key()] = *p;
            else klog::warn("peer", "book: a pinned peer could not be read, it will be asked about again");
        }
    }
    klog::debug("peer", "book: loaded {} servers, {} held files, {} pinned peers, key {}", this->servers_.size(),
                this->held_.size(), this->pins_.size(), !this->tls_key_.empty());
    return true;
}

bool PeerBook::save(const std::string& path) const
{
    if (this->newer) {
        klog::warn("peer", "book: save refused, the file is from a newer schema");
        return false;   // never over a newer schema
    }
    nlohmann::json doc = nlohmann::json::parse(this->extra_.empty() ? "{}" : this->extra_, nullptr, false);
    if (!doc.is_object()) doc = nlohmann::json::object();
    doc["schema"]  = SCHEMA;
    doc["uid"]     = this->uid_;
    doc["servers"] = this->servers_;
    nlohmann::json held = nlohmann::json::array();
    for (const HeldFile& f : this->held_) held.push_back({ { "sha256", f.sha256 }, { "size", f.size }, { "path", f.path } });
    doc["held"] = held;
    if (!this->tls_key_.empty()) doc["tls_key"] = this->tls_key_;
    // From the file's own pins: an entry this version could not read stays, one it forgot goes.
    nlohmann::json pins = nlohmann::json::parse(this->pins_read_.empty() ? "{}" : this->pins_read_, nullptr, false);
    if (!pins.is_object()) pins = nlohmann::json::object();
    for (auto it = pins.begin(); it != pins.end();)
        it = pin_from(it.value()) && !this->pins_.contains(it.key()) ? pins.erase(it) : std::next(it);
    for (const auto& [uid, p] : this->pins_) {
        nlohmann::json& j = pins[uid];
        if (!j.is_object()) j = nlohmann::json::object();
        const bool tls = p.pin.mode == lantern::PeerPinMode::tls && p.pin.spki;
        j["mode"] = tls ? "tls" : "plain";
        if (tls) j["spki"] = std::string(lantern::to_hex(*p.pin.spki).data(), 64);
        else j.erase("spki");
        j["name"]  = p.name;
        j["since"] = p.since;
    }
    if (!pins.empty()) doc["pins"] = pins;
    const bool ok = paths::atomic_write(path, doc.dump(1));
    if (ok) klog::debug("peer", "book: saved {} servers, {} held files", this->servers_.size(), this->held_.size());
    else klog::warn("peer", "book: save failed");
    return ok;
}

void PeerBook::set_server(const std::string& server_uid, const std::string& key_hex)
{
    if (!hex64(key_hex) || server_uid.empty()) {
        klog::debug("peer", "book: server key ignored (bad key or empty uid)");
        return;
    }
    if (this->servers_.size() < MAX_SERVERS || this->servers_.count(server_uid)) {
        this->servers_[server_uid] = key_hex;
        klog::debug("peer", "book: server key set ({} known)", this->servers_.size());
    } else {
        klog::warn("peer", "book: server key dropped, {} servers is the limit", MAX_SERVERS);
    }
}

bool PeerBook::pin(const std::string& peer_uid, const PinnedPeer& peer)
{
    if (!lantern::is_peer_uid(peer_uid)) {
        klog::warn("peer", "book: a peer without a uid is not pinned");
        return false;
    }
    if (this->pins_.size() >= MAX_PINS && !this->pins_.contains(peer_uid)) {
        klog::warn("peer", "book: pin refused, {} peers is the limit", MAX_PINS);
        return false;
    }
    this->pins_[peer_uid] = peer;
    klog::debug("peer", "book: peer pinned ({}, {} in all)", peer.pin.mode == lantern::PeerPinMode::tls ? "certificate" : "plain",
                this->pins_.size());
    return true;
}

bool PeerBook::unpin(const std::string& peer_uid)
{
    const bool had = this->pins_.erase(peer_uid) > 0;
    klog::debug("peer", "book: peer forgotten: {} ({} left)", had, this->pins_.size());
    return had;
}

void PeerBook::hold(const HeldFile& file)
{
    if (!hex64(file.sha256) || file.path.empty() || file.path[0] != '/') {
        klog::debug("peer", "book: hold ignored (bad hash or path)");
        return;
    }
    this->release(file.path);
    if (this->held_.size() < MAX_HELD) {
        this->held_.push_back(file);
        klog::debug("peer", "book: holding {} bytes ({} files held)", file.size, this->held_.size());
    } else {
        klog::warn("peer", "book: hold dropped, {} files is the limit", MAX_HELD);
    }
}

void PeerBook::release(const std::string& path)
{
    const size_t before = this->held_.size();
    this->held_.erase(std::remove_if(this->held_.begin(), this->held_.end(), [&](const HeldFile& f) { return f.path == path; }),
                      this->held_.end());
    if (this->held_.size() != before) klog::debug("peer", "book: released {} file(s), {} held", before - this->held_.size(), this->held_.size());
}

const HeldFile* PeerBook::find(const std::string& sha256) const
{
    for (const HeldFile& f : this->held_)
        if (f.sha256 == sha256) return &f;
    return nullptr;
}

std::string uuid_from(const uint8_t b[16])
{
    uint8_t v[16];
    std::copy(b, b + 16, v);
    v[6] = (uint8_t)((v[6] & 0x0f) | 0x40);
    v[8] = (uint8_t)((v[8] & 0x3f) | 0x80);
    char out[37];
    std::snprintf(out, sizeof out, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", v[0], v[1], v[2],
                  v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13], v[14], v[15]);
    return out;
}

}   // namespace lantern_app
