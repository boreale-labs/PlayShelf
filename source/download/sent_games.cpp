// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "download/sent_games.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>

#include "download/recovery.hpp"
#include "library/titles.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

using nlohmann::json;

namespace sent_games
{

namespace
{
bool is_final(std::string_view state) { return state == "installed" || state == "declined" || state == "failed"; }

bool known_accept(const std::string& accept) { return std::ranges::find(ACCEPTS, accept) != std::end(ACCEPTS); }

uint64_t title_from(const std::string& text)
{
    if (text.size() != 16 || text.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos) return 0;
    return std::strtoull(text.c_str(), nullptr, 16);
}

json object_of(const std::string& text)
{
    json j;
    return !text.empty() && json_util::parse(text, &j) && j.is_object() ? j : json::object();
}

Of read_of(const json& j)
{
    Of o;
    if (const std::string accept = json_util::string_at(j, "accept"); known_accept(accept)) o.accept = accept;
    o.told    = json_util::string_at(j, "told");
    o.console = json_util::string_at(j, "console");
    if (const json* words = json_util::array_at(j, "words"))
        for (const json& w : *words) {
            if (!w.is_object()) continue;
            Word word{ json_util::string_at(w, "id"), json_util::string_at(w, "state"), json_util::string_at(w, "reason") };
            if (!word.id.empty() && !word.state.empty() && o.words.size() < Book::MAX_WORDS) o.words.push_back(std::move(word));
        }
    if (const json* follows = json_util::array_at(j, "follows"))
        for (const json& f : *follows) {
            if (!f.is_object()) continue;
            Follow follow{ json_util::string_at(f, "id"), title_from(json_util::string_at(f, "title_id")) };
            if (!follow.id.empty() && follow.title_id && o.follows.size() < Book::MAX_FOLLOWS) o.follows.push_back(std::move(follow));
        }
    json rest = j;
    for (const char* key : { "accept", "told", "console", "words", "follows" }) rest.erase(key);
    if (!rest.empty()) o.kept = rest.dump(-1, ' ', false, json::error_handler_t::replace);
    return o;
}

json json_of(const Of& o)
{
    json j = object_of(o.kept);
    j["accept"] = o.accept;
    if (!o.told.empty()) j["told"] = o.told;
    if (!o.console.empty()) j["console"] = o.console;
    json words = json::array(), follows = json::array();
    for (const Word& w : o.words) {
        json one = { { "id", w.id }, { "state", w.state } };
        if (!w.reason.empty()) one["reason"] = w.reason;
        words.push_back(std::move(one));
    }
    for (const Follow& f : o.follows) follows.push_back({ { "id", f.id }, { "title_id", std::format("{:016X}", f.title_id) } });
    if (!words.empty()) j["words"] = std::move(words);
    if (!follows.empty()) j["follows"] = std::move(follows);
    return j;
}
}   // namespace

void Of::say(const std::string& id, const std::string& state, const std::string& reason)
{
    if (id.empty()) return;
    for (const Word& w : this->words)
        if (w.id == id && (w.state == state || is_final(w.state))) return;
    if (is_final(state)) std::erase_if(this->follows, [&](const Follow& f) { return f.id == id; });
    if (this->words.size() >= Book::MAX_WORDS) this->words.erase(this->words.begin());
    this->words.push_back({ id, state, reason });
}

void Of::said(const Word& word)
{
    if (const auto it = std::ranges::find(this->words, word); it != this->words.end()) this->words.erase(it);
}

bool Of::decided(const std::string& id) const
{
    return this->follows_it(id) || std::ranges::any_of(this->words, [&](const Word& w) { return w.id == id && w.state != "seen"; });
}

bool Of::follows_it(const std::string& id) const
{
    return std::ranges::any_of(this->follows, [&](const Follow& f) { return f.id == id; });
}

const Of* Book::find(const std::string& uid) const
{
    const auto it = this->servers.find(uid);
    return it == this->servers.end() ? nullptr : &it->second;
}

std::string Book::to_json(const std::string& previous) const
{
    json root = object_of(previous);
    root["schema"]  = SCHEMA;
    root["servers"] = json::object();
    for (const auto& [uid, of] : this->servers)
        if (!uid.empty()) root["servers"][uid] = json_of(of);
    return root.dump(2, ' ', false, json::error_handler_t::replace) + "\n";
}

bool Book::newer(const std::string& text)
{
    return json_util::newer_schema(object_of(text), SCHEMA);
}

bool Book::from_json(const std::string& text)
{
    this->servers.clear();
    json root;
    if (!json_util::parse(text, &root) || !root.is_object() || json_util::newer_schema(root, SCHEMA)) return false;
    if (const json* all = json_util::object_at(root, "servers"))
        for (const auto& [uid, of] : all->items())
            if (of.is_object() && !uid.empty()) this->servers[uid] = read_of(of);
    return true;
}

std::string file() { return paths::data_dir() + "/sent_games.json"; }

Book load()
{
    Book        book;
    std::string text;
    if (!paths::read_file(file(), text)) return book;
    if (!book.from_json(text)) klog::warn("sent", "sent_games.json {}", Book::newer(text) ? "is of a newer version, left alone" : "cannot be read: read as empty");
    return book;
}

bool save(const Book& book, std::string* why)
{
    std::string before;
    if (paths::read_file(file(), before) && Book::newer(before)) {
        *why = "sent_games.json is of a newer version";
        return false;
    }
    if (!paths::ensure_dir(paths::data_dir())) {
        *why = "cannot create the data folder";
        return false;
    }
    return paths::atomic_write(file(), book.to_json(before), why);
}

std::string_view reason_of(const download::Job& job)
{
    using download::Cause;
    if (job.error == download::NEWER_JOURNAL) return "other";
    switch (download::cause_of(job.error, job.unsigned_content)) {
    case Cause::NoSpace:     return "space";
    case Cause::Gone:
    case Cause::ServerGone:  return "gone";
    case Cause::Away:
    case Cause::Network:
    case Cause::Server:
    case Cause::Auth:
    case Cause::Certificate: return "download";
    case Cause::Corrupt:
    case Cause::Unsigned:    return "install";
    default:                 return "other";
    }
}

Outcome outcome(uint64_t title_id, const std::vector<download::Job>& jobs, bool here)
{
    using download::State;
    const uint64_t       game = library::base_of(title_id);
    const download::Job* failed = nullptr;
    bool                 done = false;
    for (const download::Job& j : jobs) {
        if (!game || (library::base_of(j.game_id) != game && library::base_of(j.title_id) != game)) continue;
        if (j.state == State::Waiting || j.state == State::Running || j.state == State::Paused || (j.state == State::Failed && j.retry_at > 0)) return {};
        if (j.state == State::Failed && !failed) failed = &j;
        done = done || j.state == State::Done;
    }
    if (failed) return { End::Failed, std::string(reason_of(*failed)) };
    if (here) return { End::Installed, "" };
    // Its last package just ended: the console's list is read again after it
    return { done ? End::Pending : End::Removed, "" };
}

}   // namespace sent_games
