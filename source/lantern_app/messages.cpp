// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/messages.hpp"

#include <algorithm>
#include <utility>

#include "lantern_app/answers.hpp"
#include "library/catalog.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
using server_space::Got;
using server_space::Sent;

constexpr uint32_t PER_PAGE = 50;
constexpr int      MAX_WAIT = 86400;   // of a server that asks to wait

server_space::Message message_of(const lantern::Message& m)
{
    server_space::Message out;
    out.id        = text(m.id);
    out.mine      = m.from == "account";
    out.everyone  = m.announcement.value_or(false);
    out.important = m.level == "important";   // an unknown level is an ordinary one
    out.unread    = !out.mine && m.read && !*m.read;
    out.author    = text(m.author);
    out.device    = text(m.device);
    if (m.subject) out.about = text(!m.subject->name.empty() ? m.subject->name : m.subject->title_id.empty() ? m.subject->homebrew : m.subject->title_id);
    out.body      = text(m.body);
    out.when      = library::posix_time(text(m.created));
    return out;
}

Sent sent_of(Got got)
{
    switch (got) {
        case Got::UNREACHABLE: return Sent::UNREACHABLE;
        case Got::SIGNED_OUT: return Sent::SIGNED_OUT;
        case Got::NOT_ALLOWED: return Sent::NOT_ALLOWED;
        case Got::NOT_OFFERED: return Sent::NOT_OFFERED;
        default: return Sent::FAILED;
    }
}

size_t max_bytes(const lantern::Client& client)
{
    const auto& limits = client.server()->limits;
    return limits && limits->message_size ? (size_t)*limits->message_size : server_space::Conversation{}.max_bytes;
}

// Signed in to a server that has messages; else `got` and `why` say why not.
Connected open(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store, Got* got, std::string* why)
{
    Connected c = connect(server, env, store);
    *got = got_of(c);
    *why = c.why;
    if (*got == Got::OK && c.client->offers(lantern::Family::messages) == 0) {
        *got = Got::NOT_OFFERED;
        *why = "this server has no messages";
    }
    if (*got != Got::OK) klog::warn("lantern", "messages: {}", *why);
    return c;
}
}   // namespace

void MessagePages::note(const lantern::Messages& page)
{
    const std::lock_guard hold(lock);
    for (const lantern::Message& m : page.items) next.insert_or_assign(text(m.id), text(page.next));
}

std::string MessagePages::before(const std::string& id) const
{
    const std::lock_guard hold(lock);
    const auto            it = next.find(id);
    return it == next.end() ? "" : it->second;
}

server_space::ConversationReply read_messages(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store, MessagePages& pages,
                                              const std::string& before)
{
    server_space::ConversationReply r;
    lantern::PageQuery              query;
    query.page_size = PER_PAGE;
    const std::string cursor = before.empty() ? "" : pages.before(before);
    if (!before.empty() && cursor.empty()) {
        klog::debug("lantern", "messages: nothing older");
        r.got = Got::OK;
        return r;
    }
    query.cursor = cursor;
    Connected c = open(server, env, store, &r.got, &r.detail);
    if (r.got != Got::OK) return r;
    const auto answer = c.client->messages(query);
    if (!answer) {
        r.got    = got_of(answer.error());
        r.detail = plain(answer.error());
        klog::warn("lantern", "messages: not read: {}", r.detail);
        return r;
    }
    if (!*answer) {
        r.got    = Got::FAILED;
        r.detail = "the messages are in a newer version than this one reads";
        klog::warn("lantern", "messages: {}", r.detail);
        return r;
    }
    const lantern::Messages& page = **answer;
    pages.note(page);
    for (const lantern::Message& m : page.items) r.conversation.messages.push_back(message_of(m));
    r.conversation.more      = !page.next.empty();
    r.conversation.max_bytes = max_bytes(*c.client);
    klog::debug("lantern", "messages: {} read, {} unread, older ones {}", page.items.size(), page.unread, r.conversation.more);
    return r;
}

server_space::SendReply send_message(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store,
                                     const server_space::Draft& draft)
{
    server_space::SendReply r;
    Got                     got = Got::FAILED;
    Connected               c = open(server, env, store, &got, &r.detail);
    if (got != Got::OK) {
        r.sent = sent_of(got);
        return r;
    }
    if (draft.text.size() > max_bytes(*c.client)) {   // lowered since the screen read it
        r.sent = Sent::TOO_LONG;
        return r;
    }
    lantern::MessageCreate message;
    message.client_id = draft.key;
    message.body      = draft.text;
    const auto answer = c.client->send_message(message);
    if (!answer) {
        const lantern::Error& e = answer.error();
        r.sent   = e.status() == 429 ? Sent::TOO_MANY : e.status() == 413 ? Sent::TOO_LONG : sent_of(got_of(e));
        r.detail = plain(e);
        r.wait   = (int)std::min<uint32_t>(e.retry_after(), MAX_WAIT);
        klog::warn("lantern", "messages: not sent: {}", r.detail);
        return r;
    }
    r.sent = Sent::OK;
    if (*answer) r.message = message_of(**answer);   // else in a newer version: the screen reads them again
    klog::info("lantern", "messages: one sent ({} byte(s))", draft.text.size());
    return r;
}

bool mark_read(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store, const std::string& id)
{
    Got         got = Got::FAILED;
    std::string why;
    Connected   c = open(server, env, store, &got, &why);
    if (got != Got::OK) return false;
    if (const auto done = c.client->mark_messages_read(id); !done) {
        klog::warn("lantern", "messages: not marked as read: {}", plain(done.error()));
        return false;
    }
    klog::debug("lantern", "messages: marked as read");
    return true;
}

bool remove_message(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store, const std::string& id, std::string* why)
{
    Got       got = Got::FAILED;
    Connected c = open(server, env, store, &got, why);
    if (got != Got::OK) return false;
    // Gone already (from another device): what was asked for.
    if (const auto done = c.client->remove_message(id); !done && done.error().status() != 404) {
        *why = describe(done.error());
        klog::warn("lantern", "messages: not removed: {}", *why);
        return false;
    }
    klog::info("lantern", "messages: one removed from the account's view");
    return true;
}

}   // namespace lantern_app
