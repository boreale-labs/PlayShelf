// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/account_flow.hpp"

#include <cctype>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <aurore.hpp>
#include <aurore/cadran/util/text.hpp>

#include "action/insights.hpp"
#include "action/library_flow.hpp"
#include "action/notices.hpp"
#include "action/pairing_flow.hpp"
#include "activity/server_account_activity.hpp"
#include "activity/server_info_activity.hpp"
#include "activity/server_messages_activity.hpp"
#include "kit_text.hpp"
#include "lantern_app/account.hpp"
#include "lantern_app/messages.hpp"
#include "lantern_kit/platform.hpp"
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

// The last message said read on each server, by its id. UI thread only.
std::map<std::string, std::string> s_read;

// Seconds between two looks for new messages while their screen is open: no
// stream of the server's events is kept (SPEC.md § 18).
constexpr int LOOK_EVERY = 45;

server_space::Server known(const lantern_kit::Server& server)
{
    {
        const std::lock_guard hold(s_lock);
        if (const auto it = s_known.find(server.id); it != s_known.end()) return it->second;
    }
    server_space::Server s;
    s.name    = server.name;
    s.address = text::short_url(server.lan_url.empty() || server.connection == lantern_kit::Connection::Wan
                                    ? (server.wan_url.empty() ? server.lan_url : server.wan_url)
                                    : server.lan_url);
    return s;
}

// `id`'s entry as servers.json has it now: signing in changed it.
lantern_kit::Server current(const lantern_kit::Server& server)
{
    const auto all = lantern_kit::load_servers();
    if (const lantern_kit::Server* s = lantern_kit::find_server(all, server.id)) return *s;
    return server;
}

void changed_to(const lantern_kit::Server& server, const Changed& changed, bool signed_in)
{
    library_flow::forget(server.id);
    if (changed) return changed(signed_in);
    if (!signed_in) return;
    // Nobody is there to read it again.
    library_flow::load(current(server), [](const std::shared_ptr<const library_flow::Loaded>&, const std::string&) {
        insights::refresh();
        ui::refresh_shown_tab();
    });
}

// A game the server gave only the title id of, by its name in its catalogue
// (`data`, null when it was not read).
void name_game(std::string* subject, const library_flow::Loaded* data)
{
    if (!data || subject->size() != 16) return;
    std::string id = *subject;
    for (char& c : id) c = (char)std::toupper((unsigned char)c);
    for (const library::Title& t : data->titles)
        if (!t.name.empty() && title_id::text(t.id) == id) {
            *subject = t.name;
            return;
        }
}

void name_games(server_space::ConversationReply* reply, const library_flow::Loaded* data)
{
    for (server_space::Message& m : reply->conversation.messages) name_game(&m.about, data);
}

// Whether this console may read its messages, or could by signing in again.
bool has_messages(const library_flow::Loaded* data) { return data && data->fetch.messages; }
}   // namespace

void open(const lantern_kit::Server& server, Changed changed)
{
    klog::info("account", "account of a server opened, signed in {}", !server.uid.empty());
    ServerAccountActivity::Service service;
    service.server = known(server);
    service.load   = [server, data = library_flow::loaded(server.id)]() {
        lantern_kit::Platform      platform;
        server_space::AccountReply reply = lantern_app::read_account(current(server), platform.env(), platform.store());
        if (reply.account.activity)
            for (server_space::Activity& a : *reply.account.activity) name_game(&a.subject, data.get());
        return reply;
    };
    service.sign_out = [server]() {
        lantern_kit::Platform               platform;
        ServerAccountActivity::SignOutReply reply;
        switch (lantern_kit::sign_out(current(server), platform.env(), platform.store(), &reply.detail)) {
            case lantern_kit::SignedOut::Everywhere: reply.how = ServerAccountActivity::SignedOut::EVERYWHERE; break;
            case lantern_kit::SignedOut::HereOnly: reply.how = ServerAccountActivity::SignedOut::HERE_ONLY; break;
            case lantern_kit::SignedOut::Failed: reply.how = ServerAccountActivity::SignedOut::FAILED; break;
        }
        return reply;
    };
    service.clear_activity = [server](std::string* why) {
        lantern_kit::Platform platform;
        return lantern_app::clear_activity(current(server), platform.env(), platform.store(), why);
    };
    service.sign_in_again = [server, changed]() { sign_in_again(server, changed); };
    service.signed_out    = [server, changed]() {
        pairing_flow::forget(server);
        changed_to(server, changed, false);
    };
    if (has_messages(library_flow::loaded(server.id).get()))
        service.open_messages = [server, changed]() { open_messages(server, changed); };
    aurore::Application::pushActivity(new ServerAccountActivity(std::move(service)));
}

void choose()
{
    std::vector<lantern_kit::Server> signed_in = lantern_kit::load_servers();
    std::erase_if(signed_in, [](const lantern_kit::Server& s) { return s.uid.empty(); });
    klog::debug("account", "account asked for: {} server(s) signed in to", signed_in.size());
    if (signed_in.empty()) return;
    if (signed_in.size() == 1) return open(signed_in.front());
    std::vector<ui::Choice> lines;
    for (const lantern_kit::Server& s : signed_in) lines.emplace_back(s.name, [s]() { open(s); }, "server");
    ui::pick_actions(kit_text::str("account/title"), lines);
}

void open_messages(const lantern_kit::Server& server, Changed changed)
{
    klog::info("account", "messages of a server opened");
    ServerMessagesActivity::Service service;
    service.server = known(server);
    service.every  = LOOK_EVERY;
    const auto pages = std::make_shared<lantern_app::MessagePages>();
    const auto data  = library_flow::loaded(server.id);
    const auto read  = [server, pages, data](const std::string& before) {
        lantern_kit::Platform           platform;
        server_space::ConversationReply reply = lantern_app::read_messages(current(server), platform.env(), platform.store(), *pages, before);
        name_games(&reply, data.get());
        return reply;
    };
    service.load  = [read]() { return read(""); };
    service.older = read;
    service.send  = [server, data](const server_space::Draft& draft) {
        lantern_kit::Platform   platform;
        server_space::SendReply reply = lantern_app::send_message(current(server), platform.env(), platform.store(), draft);
        name_game(&reply.message.about, data.get());
        return reply;
    };
    service.mark_read = [server](const std::string& id) {
        lantern_kit::Platform platform;
        const bool            done = lantern_app::mark_read(current(server), platform.env(), platform.store(), id);
        if (done)
            aurore::sync([server, id]() {
                s_read[server.id] = id;
                notices::resolved(std::string(pairing_flow::MESSAGES_NOTICE) + server.id);
            });
        return done;
    };
    service.remove = [server](const std::string& id, std::string* why) {
        lantern_kit::Platform platform;
        return lantern_app::remove_message(current(server), platform.env(), platform.store(), id, why);
    };
    service.sign_in_again = [server, changed]() { sign_in_again(server, changed); };
    aurore::Application::pushActivity(new ServerMessagesActivity(std::move(service)));
}

int unread(const lantern_kit::Server& server)
{
    const auto data = library_flow::loaded(server.id);
    if (!data || !data->fetch.messages || server.uid.empty()) return 0;
    const auto it = s_read.find(server.id);
    return it != s_read.end() && it->second == data->fetch.newest_message ? 0 : data->fetch.unread;
}

void open_server(const lantern_kit::Server& server, Changed changed)
{
    klog::info("account", "page of a server opened");
    ServerInfoActivity::Service service;
    service.server = known(server);
    service.load   = [server]() {
        lantern_kit::Platform          platform;
        const lantern_app::ServerReply read = lantern_app::read_server(current(server), platform.env(), platform.store());
        if (read.got == server_space::Got::OK) {
            const std::lock_guard hold(s_lock);
            s_known.insert_or_assign(server.id, read.server);
        }
        return ServerInfoActivity::Reply{ read.got, read.detail, read.server };
    };
    if (const auto data = library_flow::loaded(server.id); data && data->fetch.account)
        service.open_account = [server, changed]() { open(server, changed); };
    if (has_messages(library_flow::loaded(server.id).get())) {
        service.open_messages = [server, changed]() { open_messages(server, changed); };
        service.unread        = unread(server);
    }
    aurore::Application::pushActivity(new ServerInfoActivity(std::move(service)));
}

void sign_in_again(const lantern_kit::Server& server, Changed changed, std::function<void()> then)
{
    klog::info("account", "signing in again asked");
    pairing_flow::start(current(server), [server, changed, then](bool signed_in) {
        if (!signed_in) return;
        changed_to(server, changed, true);
        if (then) then();
    });
}

void leave(const lantern_kit::Server& server, std::function<void()> after)
{
    const lantern_kit::Server now = current(server);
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
        lantern_kit::Platform        platform;
        std::string                  why;
        const lantern_kit::SignedOut how = lantern_kit::sign_out(now, platform.env(), platform.store(), &why);
        aurore::sync([now, dialog, after, how, why]() {
            dialog->close([now, after, how, why]() {
                if (how == lantern_kit::SignedOut::Failed) return ui::error(kit_text::str("account/sign_out_failed"), why);
                pairing_flow::forget(now);
                library_flow::forget(now.id);
                after();
                if (how == lantern_kit::SignedOut::HereOnly)
                    ui::notice("alert", ui::Check::Warn, kit_text::str("account/signed_out_here"), kit_text::str("account/signed_out_here_text"));
            });
        });
    });
}

}   // namespace account_flow
