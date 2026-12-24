// server_menu — what the Catalogue offers of its servers, in a sheet: another
// one, what the one shown has for the player (its messages, the account, the
// cheats, the saves, the requests), its settings in a sheet of their own, and to
// add one. For the Catalogue tab and for its place in the "horizon" look
// (activity/shore_catalogue), which may show every server at once.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "action/library_flow.hpp"
#include "lantern_kit/servers.hpp"

namespace server_menu
{

struct Menu
{
    std::vector<lantern_kit::Server>            servers;
    std::string                                 shown;   // its id; "": every one
    std::shared_ptr<const library_flow::Loaded> data;    // its catalogue, once read
    std::string                                 about;   // under the title, "": its name
    bool                                        every = false;   // they may be shown together

    std::function<void(const std::string& id)>                 choose;   // another one, "" every one
    std::function<void(const std::string& id)>                 saved;    // as the server editor's: "" once deleted
    std::function<void(const std::string& id, bool signed_in)> access_changed;
    std::function<void()>                                      reload;
};
void open(Menu menu);

}   // namespace server_menu
