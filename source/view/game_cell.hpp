// GameCell — a game in a list (the Library's list view): its icon on the
// well (a CoverPlaceholder until one arrives, or for a game without one), its name
// and a value at the end of the line. From PlayGuard's.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <cstdint>

class GameCell : public aurore::DetailCell
{
  public:
    GameCell();

    // The side, in pixels, an icon is kept at: its 44 on screen, 1.5 times for the docked 1080p.
    static constexpr int ICON_PX = 66;

    // Its icon (width × height RGBA pixels) in place of the gamepad.
    void set_icon(const uint8_t* rgba, int width, int height);

  private:
    aurore::Box*   slot = nullptr;   // the well, the gamepad, the icon
    aurore::View*  placeholder = nullptr;
    aurore::Image* icon = nullptr;
};
