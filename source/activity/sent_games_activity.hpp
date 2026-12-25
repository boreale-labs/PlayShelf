// SentGamesActivity — the games sent to this console from a server's page or
// another device (action/sent_games_flow): the SD card's room and what they
// would take of it, then a card for each, with who sent it and when, what comes
// with it and its size, Download and No thanks. Those on their way stay below.
// Then, for each server that has them, what this console does with one: the
// server learns what becomes of it, said where that is chosen.
//
// Opened from the bell, Home's first list or the settings of a server; its
// servers are told that the games were seen.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <memory>
#include <string>
#include <vector>

#include "action/sent_games_flow.hpp"

class SentGamesActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/sent_games.xml");
    ~SentGamesActivity() override;

    void onContentAvailable() override;
    void onResume() override;

    static void open();

  private:
    int                                listener = 0;
    std::shared_ptr<bool>              alive = std::make_shared<bool>(true);
    aurore::Box*                       content = nullptr;
    std::string                        key;             // what it shows: made again when it changes
    std::vector<sent_games_flow::Game> games;

    void          rebuild();
    void          add_room(aurore::Box* box);
    void          add_settings(aurore::Box* box);
    aurore::Box*  card(const sent_games_flow::Game& game);
    void          take(const std::string& id);          // Download, or what to do without the room
    void          take_all();
    const sent_games_flow::Game* find(const std::string& id) const;

    AURORE_BIND(aurore::Box, root, "sg_root");
};
