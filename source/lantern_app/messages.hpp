// The messages between the person and the people who run a Lantern server, and
// their announcements (SPEC.md § 5.9), for the kit's screen
// (activity/server_messages_activity). Every call blocks, off the UI thread,
// on the connection it is given. The texts are someone else's: the kit cleans
// them, and nothing here acts on what they say.
//
// A message is read by its text alone: what a later version of the protocol
// adds beside it (a picture, buttons, a priority) goes in message_of() and
// server_space::Message, and is left out until then.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <map>
#include <mutex>
#include <string>

#include "lantern_kit/session.hpp"
#include "lantern_kit/servers.hpp"
#include "util/server_space.hpp"

namespace lantern_app
{

// Where each message read stands in the server's list: the kit asks for the
// ones before a message, the server gives them after a cursor. One for each
// screen, shared by its calls.
class MessagePages
{
  public:
    void        note(const lantern::Messages& page);
    std::string before(const std::string& id) const;   // "": nothing older

  private:
    mutable std::mutex                 lock;
    std::map<std::string, std::string> next;   // a message's id: the page after its own
};

// The newest messages, or with `before` (a message's id) the ones older than it.
server_space::ConversationReply read_messages(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store, MessagePages& pages,
                                              const std::string& before = "");

// Writes to the people who run the server. `draft.key` is what makes the same
// text sent again one message.
server_space::SendReply send_message(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store,
                                     const server_space::Draft& draft);

// Read up to the message `id`, on every device of the account.
bool mark_read(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store, const std::string& id);

// Takes a message out of the person's own view; false, with why.
bool remove_message(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store, const std::string& id, std::string* why);

}   // namespace lantern_app
