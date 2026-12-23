// message_links — what Pulka gives the kit's messages of the servers
// (action/server_messages_flow): the servers signed in to, what the buttons of
// a message open here (a game's page, a homebrew's sheet, the updates, the
// downloads, the requests, the account), and when none may come over the main
// screen (something is being installed).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace message_links
{

// The main screen's last start-up step. UI thread.
void start();

}   // namespace message_links
