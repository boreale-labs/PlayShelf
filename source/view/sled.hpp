// Sled — Pulka's sled, drawn on the shore of the downloads' place (activity/
// shore_downloads) as on the site's pages (tools/site_scene.py): someone on
// skis pulls it towards the house, the game being installed on it among other
// cases, as far as the download is. Nothing to install: the sled alone, empty,
// waits by the house. It takes no focus.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>

#include "action/library_icons.hpp"

class Sled : public aurore::View
{
  public:
    static constexpr float TALL = 134;   // over its ground
    static constexpr float LONG = 366;   // with who pulls it

    Sled();
    ~Sled() override;

    enum class How
    {
        PULLED,    // on its way
        RESTING,   // stopped there: paused, failed, waiting
        EMPTY,     // at the house, nothing on it
    };
    // `far`: 0 at the left of the view, 1 at its right.
    void set(How now, float far);
    // The game on it.
    void set_picture(const library_icons::Picture& picture);

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
              aurore::FrameContext* ctx) override;

  private:
    void draw_sled(NVGcontext* vg, NVGcolor dark, NVGcolor line, NVGcolor lit) const;
    static void draw_skier(NVGcontext* vg, NVGcolor dark, NVGcolor line, float lean);

    How               how = How::EMPTY;
    float             target = 0;
    aurore::Animatable at{ 0 };
    bool              placed = false;
    int               texture = 0;
};
