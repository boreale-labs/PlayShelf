// ShorePage — a game's page under the "horizon" look: its banner over the
// lake, its name and what it is about; a pane with what there is to install
// of it, each line taken or not (Ⓐ), what the chosen ones weigh and the room
// left on the SD card then; under the shore its score, its year, its
// players, its language. One button gets what is chosen. Ⓧ shows its
// screenshots, Ⓡ its whole page (activity/game_activity): its description,
// every update and add-on, its details, more games like it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "activity/game_activity.hpp"
#include "activity/shore_parts.hpp"
#include "view/horizon_parts.hpp"

class ShorePage : public aurore::Activity
{
  public:
    using Page = GameActivity::Page;

    explicit ShorePage(Page shown);
    ~ShorePage() override;

    aurore::View* createContentView() override;
    void          onContentAvailable() override;

    static void show(Page page);

  private:
    // Something to install: a package, or several of the add-ons on one line.
    struct Line
    {
        std::string         name;
        std::vector<size_t> items;
        uint64_t            size = 0;
        bool                taken = true;
        aurore::View*       mark = nullptr;
    };

    void lay();            // the pane and the buttons, made again when the downloads take the game or end it
    void read_lines();
    void add_pane();
    void add_lines(aurore::Box* pane);
    void add_console(aurore::Box* pane);
    void show_facts();
    void add_buttons();
    void show_choice();
    void install();
    void open_more();
    void open_whole();
    void wear();
    bool queued() const;   // in the downloads, not installed yet

    Page                              page;
    std::vector<Line>                 lines;
    int                               shots = 0;
    bool                              waiting = false;   // queued(), when it was laid out
    int                               listener = 0;
    horizon_scene::Screen*            screen = nullptr;
    std::unique_ptr<shore_parts::Sky> sky;
    aurore::Box*                      words = nullptr;     // the name, what it is about
    aurore::Label*                    about = nullptr;
    aurore::Box*                      pane = nullptr;
    horizon_parts::Actions*           buttons = nullptr;
    aurore::Label*                    go = nullptr;        // the first button's words
    aurore::Label*                    total = nullptr;
    aurore::Label*                    left = nullptr;
    aurore::View*                     room = nullptr;      // the SD card's bar
    aurore::Box*                      facts = nullptr;
    std::shared_ptr<bool>             alive = std::make_shared<bool>(true);
};
