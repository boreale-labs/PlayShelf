// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/pairing_flow.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "action/download_flow.hpp"
#include "action/lantern_sign_in_flow.hpp"
#include "action/notices.hpp"
#include "action/server_messages_flow.hpp"

namespace pairing_flow
{

void start(const lantern_kit::Server& server, std::function<void(bool)> done)
{
    lantern_sign_in_flow::start(
        server,
        [server, done = std::move(done)](bool signed_in) {
            if (signed_in) {
                notices::resolved(std::string(ACCOUNT_NOTICE) + server.id);
                server_messages_flow::forget(server);   // read again with the new access
            }
            if (done) done(signed_in);
        },
        // A download still reads with the access the new one took the place of.
        [id = server.id]() {
            return std::ranges::any_of(download_flow::jobs(), [&id](const download::Job& j) {
                return j.state == download::State::Running && j.server_id == id;
            });
        });
}

void forget(const lantern_kit::Server& server)
{
    lantern_sign_in_flow::forget(server);
    notices::resolved(std::string(ACCOUNT_NOTICE) + server.id);
    server_messages_flow::forget(server);
}

}   // namespace pairing_flow
