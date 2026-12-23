// ChartsActivity — the rankings of the servers' games (action/charts_flow),
// opened from Home's row and the Catalogue. The charts there are in a column
// at the left, those of a source together under its name (a server, then
// Atlas): the focus on one, or a tap, shows its games, as covers with their
// number, the figure they are ranked by (a server gives none) and a mark
// when the console has them; the last one looked at is Home's. A server
// without a chart yet has a line that says what it takes. What a
// chart ranks is said above its games (Atlas' score is how widely known a
// game is, not how good). Y: the Catalogue's filters, which hide games and
// leave the others their number. A on a game: its page.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <memory>
#include <string>
#include <vector>

#include <aurore/cadran/ui/guarded.hpp>

#include "action/charts_flow.hpp"

class ChartLine;
class GameTile;
class ToolChip;

class ChartsActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/charts.xml");
    ~ChartsActivity() override;

    void onContentAvailable() override;
    void onResume() override;

    // On the chart Home shows.
    static void open();

  private:
    // The chart shown, nullptr when there is none.
    const charts_flow::List* list() const;
    // The charts read again: the column and the games built again when they changed.
    void refresh();
    void build_nav();
    void show(const std::string& id);
    // The games built again when what they show changed.
    void build_grid();
    void add_page();
    GameTile* make_tile(const charts_flow::List& of, size_t place);
    // The places of the chart's games the filters keep.
    std::vector<size_t> kept(const charts_flow::List& of) const;
    void pick_filter();
    void ask_facts() const;

    ui::Alive           alive = ui::make_alive();
    charts_flow::Lists  lists;
    std::string         selected;    // the chart shown
    std::string         nav_key, grid_key;
    std::vector<std::pair<std::string, ChartLine*>> lines;   // the column, by chart
    std::vector<size_t>    places;   // the games shown, by their place in the chart
    std::vector<GameTile*> tiles;    // the covers built, the first of them
    int                 generation = 0;   // the covers' build: a picture for an older one is dropped
    int                 listener = 0;

    ToolChip* filter_chip = nullptr;

    AURORE_BIND(aurore::Box, root, "ch_root");
    AURORE_BIND(aurore::Box, nav, "ch_nav");
    AURORE_BIND(aurore::ScrollingFrame, frame, "ch_frame");
    AURORE_BIND(aurore::Box, games, "ch_games");
    AURORE_BIND(aurore::Box, head, "ch_head");
    AURORE_BIND(aurore::Label, line, "ch_line");
    AURORE_BIND(aurore::Label, about, "ch_about");
    AURORE_BIND(aurore::Box, grid, "ch_grid");
    AURORE_BIND(aurore::Button, more, "ch_more");
};
