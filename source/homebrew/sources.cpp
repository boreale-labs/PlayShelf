// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/sources.hpp"

#include <algorithm>
#include <cctype>

#include "library/catalog.hpp"
#include "util/klog.hpp"
#include "util/sha256.hpp"

namespace homebrew
{

namespace
{
// A name for comparing: letters and digits only, lower case ("NX-Shell" is "nxshell").
std::string bare(const std::string& name)
{
    std::string out;
    for (const unsigned char c : name)
        if (std::isalnum(c) || c >= 0x80) out += (char)std::tolower(c);
    return out;
}
}   // namespace

void Sources::load(const std::string& path)
{
    this->list.clear();
    this->file = shared_json::read(path, SCHEMA);
    if (this->file.newer) klog::warn("sources", "sources.json is a newer version's: left alone");
    if (this->file.damaged) klog::warn("sources", "sources.json cannot be read");
    if (const nlohmann::json* kept = json_util::array_at(this->file.root, "sources"))
        for (const nlohmann::json& one : *kept) {
            if (!one.is_object() || this->list.size() >= MOST) continue;
            Source s{ json_util::string_at(one, "address"), json_util::string_at(one, "id"), library::display_text(json_util::string_at(one, "name"), 64),
                      !one.contains("on") || json_util::flag_at(one, "on") };
            if (open_source::host_of(s.address).empty() || this->find(s.address)) continue;
            this->list.push_back(std::move(s));
        }
    if (!this->find(open_source::BIVOUAC)) this->list.insert(this->list.begin(), Source{ open_source::BIVOUAC, "", "Bivouac" });
    klog::debug("sources", "{} source(s), {} on", this->list.size(), std::ranges::count(this->list, true, &Source::on));
}

bool Sources::save(const std::string& path, std::string* why)
{
    // Each one's own object kept: what a later version added to it stays
    std::map<std::string, nlohmann::json> was;
    if (const nlohmann::json* kept = json_util::array_at(this->file.root, "sources"))
        for (const nlohmann::json& one : *kept)
            if (one.is_object()) was.emplace(json_util::string_at(one, "address"), one);
    nlohmann::json all = nlohmann::json::array();
    for (const Source& s : this->list) {
        nlohmann::json one = was.contains(s.address) ? was[s.address] : nlohmann::json::object();
        one["address"] = s.address;
        one["id"] = s.id;
        one["name"] = s.name;
        one["on"] = s.on;
        all.push_back(std::move(one));
    }
    this->file.root["sources"] = std::move(all);
    const bool ok = shared_json::write(path, this->file, SCHEMA, why);
    if (ok) {
        this->file.damaged = false;
        klog::debug("sources", "{} source(s) written", this->list.size());
    } else {
        klog::warn("sources", "sources.json not written: {}", *why);
    }
    return ok;
}

const Source* Sources::find(const std::string& address) const
{
    const auto it = std::ranges::find(this->list, address, &Source::address);
    return it == this->list.end() ? nullptr : &*it;
}

bool Sources::add(const Source& source)
{
    if (open_source::host_of(source.address).empty() || this->find(source.address) || this->list.size() >= MOST) return false;
    this->list.push_back(source);
    return true;
}

bool Sources::remove(const std::string& address)
{
    return address != open_source::BIVOUAC && std::erase_if(this->list, [&](const Source& s) { return s.address == address; }) > 0;
}

void Sources::turn(const std::string& address, bool on)
{
    for (Source& s : this->list)
        if (s.address == address) s.on = on;
}

bool Sources::named(const std::string& address, const std::string& id, const std::string& name)
{
    const auto it = std::ranges::find(this->list, address, &Source::address);
    if (it == this->list.end() || (it->id == id && it->name == name)) return false;
    it->id = id;
    it->name = name;
    return true;
}

bool Sources::move(const std::string& from, const std::string& to)
{
    const auto it = std::ranges::find(this->list, from, &Source::address);
    if (it == this->list.end() || it->ours() || open_source::host_of(to).empty() || this->find(to)) return false;
    it->address = to;
    return true;
}

std::string copies_dir(const std::string& cache_dir, const std::string& address)
{
    Sha256 h;
    h.update(address);
    return cache_dir + "/sources/" + h.hex().substr(0, 16);
}

std::map<std::string, ByHand> by_hand(const std::vector<open_source::Row>& rows, const std::vector<Program>& programs,
                                      const std::function<std::string(const std::string& path)>& digest,
                                      const std::function<bool(const std::string& path)>& owned)
{
    std::map<std::string, ByHand> out;
    size_t                        same = 0;
    for (const Program& p : programs) {
        if (owned(p.path)) continue;
        // The very file, by its size then its fingerprint
        std::string sha256;
        for (const open_source::Row& r : rows)
            if (r.size && r.size == p.size && !r.sha256.empty()) {
                if (sha256.empty()) sha256 = digest(p.path);
                if (sha256 == r.sha256) {
                    out[r.id] = { p.path, r.version, true };
                    same++;
                }
            }
        const std::string name = bare(p.name);
        if (name.empty()) continue;
        for (const open_source::Row& r : rows)
            if (r.installs && !out.contains(r.id) && bare(r.name) == name) out[r.id] = { p.path, p.version, false };
    }
    klog::debug("sources", "{} program(s) on the card, {} of a source's homebrew among them, {} by their fingerprint", programs.size(), out.size(), same);
    return out;
}

}   // namespace homebrew
