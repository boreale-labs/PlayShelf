// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/account_flow.hpp"

#include <cctype>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

#include <aurore.hpp>
#include <aurore/cadran/util/text.hpp>

#include "action/insights.hpp"
#include "action/library_flow.hpp"
#include "action/pairing_flow.hpp"
#include "activity/server_account_activity.hpp"
#include "activity/server_info_activity.hpp"
#include "kit_text.hpp"
#include "lantern_app/account.hpp"
#include "lantern_app/platform.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/title_id.hpp"

namespace account_flow
{
namespace
{
// What each server said of itself in this run, by its id: its name and
// picture at once on the next screen.
std::mutex                                  s_lock;
std::map<std::string, server_space::Server> s_known;

server_space::Server known(const library::Server& server)
{
    {
        const std::lock_guard hold(s_lock);
        if (const auto it = s_known.find(server.id); it != s_known.end()) return it->second;
    }
    server_space::Server s;
    s.name    = server.name;
    s.address = text::short_url(server.lan_url.empty() || server.connection == library::Connection::Wan
                                    ? (server.wan_url.empty() ? server.lan_url : server.wan_url)
                                    : server.lan_url);
    return s;
}

// `id`'s entry as servers.json has it now: signing in changed it.
library::Server current(const library::Server& server)
{
    const auto all = library::load_servers();
    if (const library::Server* s = library::find_server(all, server.id)) return *s;
    return server;
}

void changed_to(const library::Server& server, const Changed& changed, bool signed_in)
{
    library_flow::forget(server.id);
    if (changed) return changed(signed_in);
    if (!signed_in) return;
    // Nobody is there to read it again.
    library_flow::load(current(server), [](const std::shared_ptr<const library_flow::Loaded>&, const std::string&) { insights::refresh(); });
}

// The games the server gave only the title id of, by their name in its
// catalogue (`data`, null when it was not read).
void name_games(server_space::Account* account, const library_flow::Loaded* data)
{
    if (!account->activity || !data) return;
    for (server_space::Activity& a : *account->activity) {
        if (a.subject.size() != 16) continue;
        std::string id = a.subject;
        for (char& c : id) c = (char)std::toupper((unsigned char)c);
        for (const library::Title& t : data->titles)
            if (!t.name.empty() && title_id::text(t.id) == id) a.subject = t.name;
    }
}
}   // namespace

void open(const library::Server& server, Changed changed)
{
    klog::info("account", "account of a server opened, signed in {}", !server.uid.empty());
    ServerAccountActivity::Service service;
    service.server = known(server);
    service.load   = [server, data = library_flow::loaded(server.id)]() {
        lantern_app::Platform      platform;
        server_space::AccountReply reply = lantern_app::read_account(current(server), platform.env(), platform.store());
        name_games(&reply.account, data.get());
        return reply;
    };
    service.sign_out = [server]() {
        lantern_app::Platform               platform;
        ServerAccountActivity::SignOutReply reply;
        switch (lantern_app::sign_out(current(server), platform.env(), platform.store(), &reply.detail)) {
            case lantern_app::SignedOut::Everywhere: reply.how = ServerAccountActivity::SignedOut::EVERYWHERE; break;
            case lantern_app::SignedOut::HereOnly: reply.how = ServerAccountActivity::SignedOut::HERE_ONLY; break;
            case lantern_app::SignedOut::Failed: reply.how = ServerAccountActivity::SignedOut::FAILED; break;
        }
        return reply;
    };
    service.clear_activity = [server](std::string* why) {
        lantern_app::Platform platform;
        return lantern_app::clear_activity(current(server), platform.env(), platform.store(), why);
    };
    service.sign_in_again = [server, changed]() { sign_in_again(server, changed); };
    service.signed_out    = [server, changed]() {
        pairing_flow::forget(server);
        changed_to(server, changed, false);
    };
    aurore::Application::pushActivity(new ServerAccountActivity(std::move(service)));
}

void open_server(const library::Server& server, Changed changed)
{
    klog::info("account", "page of a server opened");
    ServerInfoActivity::Service service;
    service.server = known(server);
    service.load   = [server]() {
        lantern_app::Platform          platform;
        const lantern_app::ServerReply read = lantern_app::read_server(current(server), platform.env(), platform.store());
        if (read.got == server_space::Got::OK) {
            const std::lock_guard hold(s_lock);
            s_known.insert_or_assign(server.id, read.server);
        }
        return ServerInfoActivity::Reply{ read.got, read.detail, read.server };
    };
    if (const auto data = library_flow::loaded(server.id); data && data->fetch.account)
        service.open_account = [server, changed]() { open(server, changed); };
    aurore::Application::pushActivity(new ServerInfoActivity(std::move(service)));
}

void sign_in_again(const library::Server& server, Changed changed)
{
    klog::info("account", "signing in again asked");
    pairing_flow::start(current(server), [server, changed](bool signed_in) {
        if (signed_in) changed_to(server, changed, true);
    });
}

void leave(const library::Server& server, std::function<void()> after)
{
    const library::Server now = current(server);
    if (now.uid.empty()) {
        klog::debug("account", "leave: not signed in, nothing to tell the server");
        return after();
    }
    klog::info("account", "leaving a server: signing out first");
    auto* line = new aurore::Label();
    line->setText(" ");
    aurore::Dialog* dialog = ui::dialog(kit_text::str("account/signing_out"), line);
    dialog->setCancelable(false);
    dialog->open();
    ui::in_background("Sign out", [now, dialog, after = std::move(after)]() {
        lantern_app::Platform        platform;
        std::string                  why;
        const lantern_app::SignedOut how = lantern_app::sign_out(now, platform.env(), platform.store(), &why);
        aurore::sync([now, dialog, after, how, why]() {
            dialog->close([now, after, how, why]() {
                if (how == lantern_app::SignedOut::Failed) return ui::error(kit_text::str("account/sign_out_failed"), why);
                pairing_flow::forget(now);
                library_flow::forget(now.id);
                after();
                if (how == lantern_app::SignedOut::HereOnly)
                    ui::notice("alert", ui::Check::Warn, kit_text::str("account/signed_out_here"), kit_text::str("account/signed_out_here_text"));
            });
        });
    });
}

}   // namespace account_flow
