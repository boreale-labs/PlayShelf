// ShoreDownloads — the downloads on the shore: how far the game being installed
// is in large figures, its sled (view/sled) pulled along the line to the house
// as far; under it the others as cards, next, stopped, then installed. A on one: its
// packages (action/download_actions). Ⓧ pauses or resumes them all, Ⓨ clears
// the installed ones.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "activity/shore_parts.hpp"
#include "download/queue.hpp"
#include "view/sled.hpp"

class ShoreDownloads : public shore_parts::Place
{
  public:
    ShoreDownloads(shore_parts::Home home, horizon_scene::Canvas& canvas, horizon_scene::Scene& scene);
    ~ShoreDownloads() override;

    void refresh() override;

  private:
    struct Card
    {
        std::vector<std::string> ids;   // its jobs
        aurore::Label*           state = nullptr;
    };

    void build(const std::vector<download::Group>& groups, long subject);
    void add_card(aurore::Box* row, const download::Group& group);
    void show_subject(const download::Group& group);
    void show_nothing();
    void show_tip(const std::string& job_id, const std::string& text);
    void set_keys();

    horizon_scene::Canvas&  canvas;
    std::string             key;   // what is laid out: made again when it changes
    bool                    stuck = false;        // what comes first has failed: the button tries it again
    bool                    serverless = false;   // nothing here, and no server to get anything from
    std::vector<Card>       cards;
    std::vector<aurore::View*> rows;   // the buttons, then the cards: what takes the focus, and the keys
    int                     listener = 0;

    horizon_scene::Headline*    head  = nullptr;
    cadran::horizon::ShoreLine* line  = nullptr;
    Sled*                       sled  = nullptr;
    aurore::Label*              pause = nullptr;   // the button's words
    aurore::Box*                tip = nullptr;     // under the figures: how to go faster, and the way to the details
    aurore::Label*              tip_text = nullptr;
    aurore::View*               beside_tip = nullptr;   // the button on its right
    std::string                 tip_job;           // the package it is about
    std::shared_ptr<bool>       alive = std::make_shared<bool>(true);
};
