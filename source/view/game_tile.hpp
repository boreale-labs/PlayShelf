// GameTile — a game as a cover in a grid (tab/catalogue_tab, tab/library_tab):
// its icon (a CoverPlaceholder on the well until one arrives, or for a game
// without one), a mark on its corner when the console has it, its number
// on the other one in a chart, its name on two lines at most
// and a value under it (its size, what the server has of it). From
// PlayGuard's.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <cstdint>
#include <string>

class GameTile : public aurore::Box
{
  public:
    // Its width, margins included: the grid fits as many a row as its width
    // takes.
    static constexpr float WIDTH = 176;
    // The room a row of them takes, margins included, whatever their names' length.
    static constexpr float HEIGHT = WIDTH + 84;
    // From its left side to its cover's.
    static constexpr float COVER_LEFT = 16;
    // The side of its cover, and of the smaller one the "horizon" look's grids have (activity/shore_shelf),
    // which stands SMALL_LEFT from its left side, 156 from one to the next.
    static constexpr float COVER = WIDTH - 2 * COVER_LEFT, SMALL = 134, SMALL_LEFT = 11;
    // The side, in pixels, a cover is kept at: its 144 on screen, 1.5 times for the docked 1080p.
    static constexpr int COVER_PX = 216;
    // The tab's room (the screen less the rail and the column's sides) and
    // how many tiles a row of it takes.
    static float room();
    static int   columns();

    explicit GameTile(float cover = COVER);

    void set_name(const std::string& text);
    void set_detail(const std::string& text);
    void wrap_detail();                       // on two lines rather than cut
    void set_detail_color(const char* key);   // a theme key ("cadran/amber")
    // A round mark on the cover's corner: `icon_name` on `ink` ("cadran/teal"
    // installed, "cadran/amber" an update to get); nullptr, none.
    void set_badge(const char* icon_name, const char* ink);
    // Its number in a chart, on the cover's other corner (from 1).
    void set_rank(size_t place);
    // Its icon (width × height RGBA pixels) in place of the gamepad.
    void set_icon(const uint8_t* rgba, int width, int height);
    bool has_icon() const { return this->iconed; }

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
              aurore::FrameContext* ctx) override;

  private:
    const float    side;   // its cover's
    aurore::Box*   cover = nullptr;
    aurore::View*  placeholder = nullptr;   // a CoverPlaceholder
    aurore::Image* icon = nullptr;
    aurore::Label* name = nullptr;
    aurore::Label* detail = nullptr;
    aurore::Box*   badge = nullptr;
    bool         iconed = false;
    bool         square = false, covered = false;   // its cover fills the well, which is not drawn any more
    aurore::Time   icon_since = 0;   // the icon arrived then (µs): it fades in; 0 at rest
};
