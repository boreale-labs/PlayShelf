// lantern_app/line_watch — what is given to a client that can wait for its turn
// when its server has too many downloads at once (SPEC.md § 25): the read ends
// there, and the queue sees to the wait (action/download_flow).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <chrono>

#include <lantern/lantern.hpp>

namespace lantern_app
{

// The reason of a read that ends because this console waits in the server's line: no failure (download/recovery).
extern const char* const IN_LINE;

// What a client is given to be told of a wait: it ends there, the place kept. One for each client, which it outlives.
class LineWatch final : public lantern::PaceWatch
{
  public:
    explicit LineWatch(const std::atomic<bool>* s) : stop(s) {}
    void heard(const lantern::PaceHeard& said) override;
    bool pause(std::chrono::milliseconds time) override;
    bool queued(const lantern::QueuePlace& place) override;
    // For the client's own reads: set once the server has it wait. The place is given back without it.
    const std::atomic<bool>* ended() const { return &over; }
    // Ends them for another reason, as if the caller had asked for it, until begin() says that another one starts.
    void give_up() { over = true; }
    void begin() { over = waits.load(); }
    bool                     in_line() const { return waits; }

  private:
    const std::atomic<bool>* stop;
    std::atomic<bool>        waits{false}, over{false};
};

}   // namespace lantern_app
