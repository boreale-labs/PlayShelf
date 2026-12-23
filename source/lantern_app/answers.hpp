// What a Lantern server's answer comes to for the kit's screens of a server,
// an account and its messages (util/server_space.hpp).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <string_view>

#include "lantern_app/session.hpp"
#include "util/server_space.hpp"

namespace lantern_app
{

inline std::string text(const lantern::String& s) { return std::string(std::string_view(s)); }

inline server_space::Got got_of(const Connected& c)
{
    switch (c.status) {
        case Status::Ok: return server_space::Got::OK;
        case Status::NotPaired:
        case Status::Closed: return server_space::Got::SIGNED_OUT;
        default: return c.unreachable ? server_space::Got::UNREACHABLE : server_space::Got::FAILED;
    }
}

inline server_space::Got got_of(const lantern::Error& e)
{
    if (session_closed(e)) return server_space::Got::SIGNED_OUT;
    if (unreachable(e)) return server_space::Got::UNREACHABLE;
    if (e.status() == 403) return server_space::Got::NOT_ALLOWED;
    return e.status() == 404 ? server_space::Got::NOT_OFFERED : server_space::Got::FAILED;
}

}   // namespace lantern_app
