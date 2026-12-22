// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/free_comm.hpp"

#include <chrono>
#include <mutex>
#include <optional>

#include "util/klog.hpp"

namespace free_comm
{

namespace
{
using Clock = std::chrono::steady_clock;
constexpr auto KEPT_FOR = std::chrono::seconds(3);

std::mutex           s_lock;
std::optional<State> s_last;
Clock::time_point    s_read_at;

State read_locked()
{
    CoreFreeComm raw{};
    core_free_comm_read(&raw);
    const State state = decide(raw);
    if (s_last != state)
        klog::info("peer", "parental controls: exchange with other consoles {} ({}, rc 0x{:08X})", allows(state) ? "allowed" : "refused",
                   name(state), raw.rc);
    s_last    = state;
    s_read_at = Clock::now();
    return state;
}
}   // namespace

State decide(const CoreFreeComm& read)
{
    if (read.setting_ok && !read.restricted) return State::open;
    if (read.lifted_ok && read.lifted) return State::lifted;
    return read.setting_ok ? State::restricted : State::unreadable;
}

const char* name(State state)
{
    switch (state) {
        case State::open: return "open";
        case State::lifted: return "lifted";
        case State::restricted: return "restricted";
        case State::unreadable: break;
    }
    return "unreadable";
}

State now()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    return read_locked();
}

bool allowed()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    if (s_last && Clock::now() - s_read_at < KEPT_FOR) return allows(*s_last);
    return allows(read_locked());
}

}   // namespace free_comm
