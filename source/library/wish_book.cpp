// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/wish_book.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <set>
#include <utility>

#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

using nlohmann::json;

namespace wish_book
{

namespace
{
uint64_t id_from(const std::string& text)
{
    if (text.size() != 16 || text.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos) return 0;
    return std::strtoull(text.c_str(), nullptr, 16);
}

std::string text_of(uint64_t id) { return std::format("{:016X}", id); }

json object_of(const std::string& text)
{
    json j;
    return !text.empty() && json_util::parse(text, &j) && j.is_object() ? j : json::object();
}

bool true_at(const json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_boolean() && it->get<bool>();
}

Of read_of(const json& j)
{
    Of                o;
    const std::string choice = json_util::string_at(j, "choice");
    o.choice     = choice == "on" ? Choice::On : choice == "off" ? Choice::Off : Choice::Unanswered;
    o.erased     = true_at(j, "erased");
    o.erase      = true_at(j, "erase");
    o.generation = json_util::string_at(j, "generation");
    if (const auto rev = j.find("rev"); rev != j.end() && rev->is_number_unsigned()) o.rev = rev->get<uint64_t>();
    if (const json* there = json_util::object_at(j, "there"))
        for (const auto& [key, name] : there->items())
            if (const uint64_t id = id_from(key); id && o.there.size() < Book::MAX_THERE) o.there[id] = name.is_string() ? name.get<std::string>() : "";
    if (const json* changes = json_util::array_at(j, "changes"))
        for (const json& c : *changes) {
            if (!c.is_object()) continue;
            const auto at = c.find("at");
            if (const uint64_t id = id_from(json_util::string_at(c, "title_id")); id && at != c.end() && at->is_number_integer())
                o.change(id, true_at(c, "wished"), at->get<int64_t>());
        }
    json rest = j;
    for (const char* key : { "choice", "erased", "erase", "generation", "rev", "there", "changes" }) rest.erase(key);
    if (!rest.empty()) o.kept = rest.dump(-1, ' ', false, json::error_handler_t::replace);
    return o;
}

json json_of(const Of& o)
{
    json j = object_of(o.kept);
    if (o.choice != Choice::Unanswered) j["choice"] = o.choice == Choice::On ? "on" : "off";
    if (o.erased) j["erased"] = true;
    if (o.erase) j["erase"] = true;
    if (!o.generation.empty()) j["generation"] = o.generation;
    if (o.rev) j["rev"] = *o.rev;
    json there = json::object(), changes = json::array();
    for (const auto& [id, name] : o.there) there[text_of(id)] = name;
    for (const Change& c : o.changes) changes.push_back({ { "title_id", text_of(c.id) }, { "wished", c.wished }, { "at", c.at } });
    if (!there.empty()) j["there"] = std::move(there);
    if (!changes.empty()) j["changes"] = std::move(changes);
    return j;
}
}   // namespace

bool Of::changed_here(uint64_t id) const { return std::ranges::contains(this->changes, id, &Change::id); }

void Of::reset()
{
    this->erased = this->erase = false;
    this->generation.clear();
    this->rev.reset();
    this->there.clear();
    this->changes.clear();
}

void Of::agree(const std::vector<uint64_t>& games, int64_t now)
{
    this->reset();
    this->choice = Choice::On;
    // The latest first: a millisecond between two keeps their order there
    for (size_t i = games.size(); i-- > 0;) this->change(games[i], true, now - (int64_t)i);
}

void Of::refuse(bool erase_too)
{
    const std::string last = std::exchange(this->generation, "");
    this->reset();
    this->choice     = Choice::Off;
    this->erase      = erase_too;
    this->generation = erase_too ? last : "";
}

void Of::was_erased()
{
    this->reset();
    this->choice = Choice::Unanswered;
    this->erased = true;
}

void Of::change(uint64_t id, bool wished, int64_t at)
{
    if (!id) return;
    std::erase_if(this->changes, [id](const Change& c) { return c.id == id; });
    if (this->changes.size() >= Book::MAX_CHANGES) this->changes.erase(this->changes.begin());
    this->changes.push_back({ id, wished, at });
}

void Of::compare(const std::vector<uint64_t>& before, const std::vector<uint64_t>& now, int64_t at)
{
    for (const uint64_t id : before)
        if (!std::ranges::contains(now, id)) this->change(id, false, at);
    for (size_t i = now.size(); i-- > 0;)
        if (!std::ranges::contains(before, now[i])) this->change(now[i], true, at - (int64_t)i);
}

void Of::told(const std::vector<Change>& done)
{
    std::erase_if(this->changes, [&](const Change& c) { return std::ranges::contains(done, c); });
}

std::vector<Change> Of::to_tell() const
{
    std::vector<Change> out;
    std::ranges::copy_if(this->changes, std::back_inserter(out), [this](const Change& c) { return c.wished != this->there.contains(c.id); });
    return out;
}

size_t Of::take(bool whole, std::vector<Remote> said, std::vector<uint64_t>* games, size_t most)
{
    if (whole) {
        std::set<uint64_t> now;
        for (const Remote& r : said)
            if (!r.deleted) now.insert(r.id);
        // Taken off the list there: only what was in it before
        std::erase_if(*games, [&](uint64_t id) { return this->there.contains(id) && !now.contains(id) && !this->changed_here(id); });
        this->there.clear();
    }
    std::ranges::stable_sort(said, {}, &Remote::updated);
    size_t no_room = 0;
    for (const Remote& r : said) {
        if (!r.id) continue;
        if (r.deleted) this->there.erase(r.id);
        else if (this->there.contains(r.id) || this->there.size() < Book::MAX_THERE) this->there[r.id] = r.name;
        if (this->changed_here(r.id)) continue;   // changed here since: told first
        const auto it = std::ranges::find(*games, r.id);
        if (r.deleted) {
            if (it != games->end()) games->erase(it);
        } else if (it == games->end()) {
            if (games->size() >= most) no_room++;
            else games->insert(games->begin(), r.id);
        }
    }
    return no_room;
}

const Of* Book::find(const std::string& uid) const
{
    const auto it = this->servers.find(uid);
    return it == this->servers.end() ? nullptr : &it->second;
}

std::string Book::name_of(uint64_t id) const
{
    for (const auto& [uid, of] : this->servers)
        if (const auto it = of.there.find(id); it != of.there.end() && !it->second.empty()) return it->second;
    return "";
}

std::string Book::to_json(const std::string& previous) const
{
    json root = object_of(previous);
    root["schema"]  = SCHEMA;
    root["servers"] = json::object();
    for (const auto& [uid, of] : this->servers)
        if (json one = json_of(of); !uid.empty() && !one.empty()) root["servers"][uid] = std::move(one);
    return root.dump(2, ' ', false, json::error_handler_t::replace) + "\n";
}

bool Book::newer(const std::string& text) { return json_util::newer_schema(object_of(text), SCHEMA); }

bool Book::from_json(const std::string& text)
{
    this->servers.clear();
    json root;
    if (!json_util::parse(text, &root) || !root.is_object() || json_util::newer_schema(root, SCHEMA)) return false;
    if (const json* all = json_util::object_at(root, "servers"))
        for (const auto& [uid, of] : all->items())
            if (of.is_object() && !uid.empty()) this->servers[uid] = read_of(of);
    klog::debug("wishes", "wish_sync.json: {} server(s)", this->servers.size());
    return true;
}

std::string file() { return paths::data_dir() + "/wish_sync.json"; }

}   // namespace wish_book
