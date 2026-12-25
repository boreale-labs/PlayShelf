// The servers' catalogues being read: a few at a time, so that a server that does not answer keeps no other waiting,
// each told to whoever asked for it (`Done`), and the questions they have for the player, one at a time. No thread nor
// network here: action/library_flow, on the UI thread, does what this says.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace library
{
template <typename Done>
class Reads
{
  public:
    // A big catalogue is read whole in memory: not every server's at once.
    static constexpr size_t AT_ONCE = 2;

    // One asked; false when it was already, `done` told with those before it.
    bool add(const std::string& id, Done done)
    {
        const auto it = this->find(id);
        const bool fresh = it == this->reads.end();
        Read&      r = fresh ? this->reads.emplace_back() : *it;
        r.id = id;
        r.dones.push_back(std::move(done));
        return fresh;
    }

    // Those to read from now on.
    std::vector<std::string> start()
    {
        size_t                   running = (size_t)std::ranges::count(this->reads, State::Running, &Read::state);
        std::vector<std::string> out;
        for (Read& r : this->reads) {
            if (running >= AT_ONCE) break;
            if (r.state != State::Waiting) continue;
            r.state = State::Running;
            running++;
            out.push_back(r.id);
        }
        return out;
    }

    // It has a question for the player, its place given to the next one: true to ask now, false when another one's is
    // on screen (next_question() says when).
    bool ask(const std::string& id)
    {
        const auto it = this->find(id);
        if (it == this->reads.end()) return false;
        const bool free = std::ranges::none_of(this->reads, [](const Read& r) { return r.state == State::Asking; });
        it->state = free ? State::Asking : State::ToAsk;
        return free;
    }
    // Answered: it goes on, at once.
    void answered(const std::string& id)
    {
        if (const auto it = this->find(id); it != this->reads.end()) it->state = State::Running;
    }
    // The one whose question can be asked now, "" when there is none or one is on screen.
    std::string next_question()
    {
        for (Read& r : this->reads)
            if (r.state == State::ToAsk) return this->ask(r.id) ? r.id : "";
        return "";
    }

    // Read, or not: who to tell.
    std::vector<Done> end(const std::string& id)
    {
        const auto it = this->find(id);
        if (it == this->reads.end()) return {};
        std::vector<Done> out = std::move(it->dones);
        this->reads.erase(it);
        return out;
    }

    bool any() const { return !this->reads.empty(); }
    bool has(const std::string& id) const { return std::ranges::contains(this->reads, id, &Read::id); }

  private:
    enum class State { Waiting, Running, ToAsk, Asking };
    struct Read
    {
        std::string       id;
        State             state = State::Waiting;
        std::vector<Done> dones;
    };
    auto find(const std::string& id) { return std::ranges::find(this->reads, id, &Read::id); }

    std::vector<Read> reads;
};
}   // namespace library
