// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/pairing_flow.hpp"

#include <memory>
#include <utility>

#include <aurore.hpp>
#include <aurore/cadran/util/text.hpp>

#include "action/download_flow.hpp"
#include "action/notices.hpp"
#include "activity/sign_in_activity.hpp"
#include "lantern_app/account.hpp"
#include "lantern_app/memory_store.hpp"
#include "lantern_app/platform.hpp"
#include "lantern_app/sign_in_attempt.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

namespace pairing_flow
{
namespace
{
lantern_app::SignInWorld make_world()
{
    auto platform = std::make_shared<lantern_app::Platform>();
    return { platform, &platform->env(), &platform->store(), platform->problem() };
}

// The access the new one took the place of, withdrawn from the server: its
// list of devices would show this console twice. Left there while a download
// still reads with it; an answer that fails changes nothing here.
void withdraw_replaced(lantern_app::SignIn& attempts, library::Server server)
{
    auto old = attempts.take_replaced();
    if (!old) return;
    for (const download::Job& j : download_flow::jobs())
        if (j.state == download::State::Running && j.server_id == server.id) {
            klog::info("pairing", "the access replaced is still used by a download: left on the server");
            return;
        }
    server.uid = old->uid;
    ui::in_background("Old access", [server, credentials = std::move(old->credentials)]() {
        lantern_app::Platform    platform;
        lantern_app::MemoryStore store;
        store.held = credentials;
        std::string why;
        (void)lantern_app::sign_out(server, platform.env(), store, &why);
    });
}
}   // namespace

void start(const library::Server& server, std::function<void(bool)> done)
{
    if (ui::refuse_read_only()) {
        klog::debug("pairing", "start: refused, read-only mode");
        if (done) done(false);
        return;
    }
    klog::info("pairing", "sign-in asked (connection mode {}, lan={}, wan={})", (int)server.connection,
               !server.lan_url.empty(), !server.wan_url.empty());
    auto attempts = std::make_shared<lantern_app::SignIn>(server, make_world);

    SignInActivity::Service service;
    service.server     = server.name;
    service.address    = text::short_url(server.lan_url.empty() || server.connection == library::Connection::Wan
                                             ? (server.wan_url.empty() ? server.lan_url : server.wan_url)
                                             : server.lan_url);
    service.device     = library::load_device_name();
    service.invitation = true;   // every server that pairs takes one (SPEC.md § 5.5)
    service.rename     = [](const std::string& name) {
        std::string why;
        if (!library::save_device_name(name, &why)) ui::error(aurore::getStr("pulka/library/save_failed"), why);
    };
    service.start = [attempts](const sign_in::Request& request) {
        sign_in::Started started = attempts->start(request);
        if (started.reply.outcome == sign_in::Outcome::FAILED && started.reply.wait > 0)
            started.reply.detail = aurore::getStr("pulka/pairing/too_many", started.reply.wait);
        return started;
    };
    service.done = [done, attempts, server](bool signed_in) {
        klog::info("pairing", "sign-in screen closed: {}", signed_in ? "signed in" : "not signed in");
        if (signed_in) {
            notices::resolved(std::string(ACCOUNT_NOTICE) + server.id);
            withdraw_replaced(*attempts, server);
        }
        if (done) done(signed_in);
    };
    if (!SignInActivity::show(std::move(service)) && done) done(false);
}

void forget(const library::Server& server)
{
    std::vector<library::Server> all = library::load_servers();
    for (library::Server& s : all)
        if (s.id == server.id) {
            s.uid.clear();
            s.asked.clear();
        }
    std::string why;
    const bool  saved = library::save_servers(all, &why);
    if (!saved) klog::error("pairing", "signed out, servers.json not saved: {}", why);
    notices::resolved(std::string(ACCOUNT_NOTICE) + server.id);
    notices::resolved(std::string(MESSAGES_NOTICE) + server.id);
}

}   // namespace pairing_flow
