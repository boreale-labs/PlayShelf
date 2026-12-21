// ThemeDial — Aurore's dial of the loading screen (LoadingDial), drawn with
// PlayShelf's own theme keys: `playshelf/dial/line`, `playshelf/dial/track`
// and `playshelf/dial/teal` in a theme file (docs/themes.md) stand for the
// keys Aurore's reads, which it shares with other views (its teal is also
// the loading bar's).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>

#include <aurore/cadran/view/loading_dial.hpp>

class ThemeDial : public LoadingDial
{
  public:
    // Declares the keys, in both variants' base colours: once, before Aurore
    // starts (a theme file read then knows them).
    static void declare();

    void draw(NVGcontext* vg, float x, float y, float width, float height,
              aurore::Style style, aurore::FrameContext* ctx) override;

    static aurore::View* create();
};
