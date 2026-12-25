// ShorePlay — Home on the shore: the game chosen fills the sky with its banner,
// its name and what one does with it over the lake (Ⓧ gets what it lacks, Ⓐ
// its page); under the shore its cover, large, then the others of the list
// (view/cover_row). ▲ ▼ change the list: played lately, tonight's pick, for
// you, a chart, new on the servers; each one's first games, then a tile that
// leads to all of them. Ⓨ searches every server, − gets every update. The SD
// card's free room at the right, amber when it is nearly full.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "action/insights.hpp"
#include "activity/shore_parts.hpp"
#include "view/cover_row.hpp"
#include "view/horizon_parts.hpp"

class ShorePlay : public shore_parts::Place
{
  public:
    ShorePlay(shore_parts::Home home, horizon_scene::Canvas& canvas, horizon_scene::Scene& scene);
    ~ShorePlay() override;

    void refresh() override;

  private:
    struct Item
    {
        uint64_t           id = 0;
        std::string        name, line;   // under its introduction
        insights::Pick     found;        // where a server has it
        shore_parts::Bytes icon;         // the console's
        bool               installed = false;
        size_t             lacking = 0;  // things to get of it
    };

    struct List
    {
        std::string       id, name;
        std::vector<Item> items;
    };

    std::vector<List> read() const;
    // The names, the covers of the one shown, on `game` when it has it.
    void              show_lists(uint64_t game = 0);
    void              show_covers(uint64_t game);
    void              show_game();    // the one chosen, in the sky
    void              welcome();      // no game and no server
    void              set_keys();
    void              wear();
    bool              change_list(int by);
    void              open_games();
    void              get();          // what the game chosen lacks
    void              open_page();
    const Item*       chosen() const;
    std::string       under(const Item& item) const;   // its line, and that it is on its way
    bool              on_list(const char* id) const;   // the one shown
    bool              of_console() const;              // the list shown is of the console's games

    shore_parts::Home        home;
    horizon_scene::Canvas&   canvas;
    horizon_scene::Scene&    scene;
    shore_parts::Sky         sky;
    shore_parts::Later       details{ 260 };
    std::vector<List>        lists;
    std::string              key;       // what the lists hold: made again when it changes
    size_t                   at = 0;    // the list shown
    bool                     welcoming = false;
    bool                     waiting = false;   // the one chosen is in the downloads
    int                      listener = 0, sent_listener = 0;

    horizon_scene::Headline* head  = nullptr;
    aurore::Box*             keys  = nullptr;
    shore_parts::KeyPill*    to_get = nullptr;
    shore_parts::KeyPill*    page  = nullptr;
    horizon_parts::Actions*  names = nullptr;
    aurore::Box*             room  = nullptr;
    CoverRow*                covers = nullptr;
    std::shared_ptr<bool>    alive = std::make_shared<bool>(true);
};
