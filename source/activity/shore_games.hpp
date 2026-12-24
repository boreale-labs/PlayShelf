// ShoreGames — every game on the shore: the servers' and the console's in one
// grid, each once, its name and what stands out of it under its cover; the one
// under the focus on a pane at the right, with its banner, what it is about, and
// what one can get of it (Ⓧ) before opening its page (Ⓐ). Chips on top keep
// those on the console, those with something to get, or lead to the homebrew.
// − sorts and filters (tab/filter_sheet), Ⓨ searches every server.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "action/insights.hpp"
#include "activity/shore_parts.hpp"
#include "view/horizon_parts.hpp"

class ShoreGames : public shore_parts::Place
{
  public:
    ShoreGames(shore_parts::Home home, horizon_scene::Canvas& canvas, horizon_scene::Scene& scene);
    ~ShoreGames() override;

    void refresh() override;

  private:
    struct Entry
    {
        uint64_t             id = 0;
        std::string          name;
        insights::Pick       found;       // where a server has it
        const installed_flow::Game* own = nullptr;   // on the console (of `games`)
        library::TitleState  state;       // what its server has that the console has not
        uint64_t             size = 0;

        bool to_get() const { return this->own && (this->state.update_available || this->state.dlcs_missing); }
    };

    void read();             // every game
    void show();             // those the chip and the filter keep, in order
    void show_chips();
    void add_page();         // more of the grid, as the focus nears its end
    aurore::Box* tile(size_t i);
    void point(size_t i);    // the focus is on this one
    void show_pane();
    void show_banner(const library_icons::Picture& picture, aurore::ImageScalingType scaling);
    void open_page();
    void get();
    void sort_and_filter();
    std::string line_of(const Entry& e, const char** ink) const;

    shore_parts::Home    home;
    horizon_scene::Canvas& canvas;
    std::shared_ptr<const std::vector<installed_flow::Game>> games;   // Entry::own points in it
    std::vector<Entry>   all;
    std::vector<size_t>  shown;     // indexes in `all`
    std::vector<aurore::View*> tiles;   // of those built
    size_t               at = 0;    // in `shown`
    std::string          key;
    shore_parts::Later   rest{ 180 };
    int                  asked = 0;   // the banner's
    int                  listener = 0;
    bool                 waiting = false;   // the one shown is in the downloads

    aurore::Box*            chips = nullptr;
    aurore::ScrollingFrame* scroll = nullptr;
    aurore::Box*            grid = nullptr;
    aurore::Label*          none = nullptr;
    aurore::Box*            start = nullptr;   // the way to a first server
    aurore::Box*            pane = nullptr;
    aurore::Image*          banner = nullptr;
    aurore::Label*          name = nullptr;
    aurore::Label*          about = nullptr;   // who published it, when
    aurore::Label*          intro = nullptr;   // what it is about, once the choice rests on it
    aurore::Label*          where = nullptr;
    aurore::Label*          offer = nullptr;
    shore_parts::KeyPill*   take = nullptr;
    aurore::Box*            pane_keys = nullptr;
    shore_parts::KeyPill*   page = nullptr;
    std::shared_ptr<bool>   alive = std::make_shared<bool>(true);
};
