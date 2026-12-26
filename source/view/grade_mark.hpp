// GradeMark — a homebrew's grade out of five as Bivouac draws it: five crests,
// each higher than the one before, full up to the grade. The full ones differ
// from the others by their fill too, not by their colour alone.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>

class GradeMark : public aurore::View
{
  public:
    // `height` in px; its width follows.
    GradeMark(int grade, float height);
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx) override;

    // The crests, then "Very good" and "4 out of 5" in text of `size` px; `narrow`: "4/5".
    static aurore::Box* with_words(int grade, float size, bool narrow = false);

  private:
    int grade;
};
