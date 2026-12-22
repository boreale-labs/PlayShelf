// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/pairing_flow.hpp"

#include <memory>
#include <utility>

#include <aurore.hpp>
#include <aurore/cadran/util/text.hpp>

#include "activity/sign_in_activity.hpp"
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
        if (!library::save_device_name(name, &why)) ui::error(aurore::getStr("playshelf/library/save_failed"), why);
    };
    service.start = [attempts](const sign_in::Request& request) {
        sign_in::Started started = attempts->start(request);
        if (started.reply.outcome == sign_in::Outcome::FAILED && started.reply.wait > 0)
            started.reply.detail = aurore::getStr("playshelf/pairing/too_many", started.reply.wait);
        return started;
    };
    service.done = [done](bool signed_in) {
        klog::info("pairing", "sign-in screen closed: {}", signed_in ? "signed in" : "not signed in");
        if (done) done(signed_in);
    };
    if (!SignInActivity::show(std::move(service)) && done) done(false);
}

void unpair(const library::Server& server)
{
    if (server.uid.empty()) {
        klog::debug("pairing", "unpair: server was not paired, nothing to do");
        return;
    }
    klog::info("pairing", "unpairing a server");
    lantern_app::FileCredentialStore store;
    (void)store.erase(server.uid);
    std::vector<library::Server> all = library::load_servers();
    for (library::Server& s : all)
        if (s.id == server.id) s.uid.clear();
    std::string why;
    const bool saved = library::save_servers(all, &why);
    klog::debug("pairing", "unpair: credential erased, servers.json {}", saved ? "saved" : "not saved: " + why);
}

}   // namespace pairing_flow
