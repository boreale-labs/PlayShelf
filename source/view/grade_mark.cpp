// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/grade_mark.hpp"

#include <string>

#include <aurore/cadran/ui/cadran_kit.hpp>

#include "homebrew/open_source.hpp"
#include "view/source_words.hpp"

namespace kit = cadran::kit;

namespace
{
constexpr float WIDE = 50, HIGH = 18, STEP = 10, FOOT = 17;   // Bivouac's drawing
}

GradeMark::GradeMark(int given, float height) : grade(given)
{
    this->setFocusable(false);
    this->setShrink(0);
    this->setWidth(aurore::dp(height * WIDE / HIGH));
    this->setHeight(aurore::dp(height));
}

void GradeMark::draw(NVGcontext* vg, float x, float y, float width, float, aurore::Style, aurore::FrameContext*)
{
    const float unit = width / WIDE;
    for (int at = 0; at < open_source::BEST; at++) {
        const bool  full = at < this->grade;
        const float left = (float)at * STEP + 1, top = FOOT - (float)(at * 2 + 7);
        nvgBeginPath(vg);
        nvgMoveTo(vg, x + left * unit, y + FOOT * unit);
        nvgLineTo(vg, x + (left + 4) * unit, y + top * unit);
        nvgLineTo(vg, x + (left + 8) * unit, y + FOOT * unit);
        nvgClosePath(vg);
        nvgLineJoin(vg, NVG_ROUND);
        const NVGcolor ink = this->a(kit::color(full ? "cadran/teal" : "cadran/text3"));
        if (full) {
            nvgFillColor(vg, ink);
            nvgFill(vg);
        }
        nvgStrokeColor(vg, ink);
        nvgStrokeWidth(vg, 1.2f * unit);
        nvgStroke(vg);
    }
}

aurore::Box* GradeMark::with_words(int grade, float size, bool narrow)
{
    auto* line = new aurore::Box(aurore::Axis::ROW);
    line->setAlignItems(aurore::AlignItems::CENTER);
    auto* mark = new GradeMark(grade, size);
    mark->setMarginRight(aurore::dp(size * 0.5f));
    line->addView(mark);
    aurore::Label* word = kit::label(source_words::grade(grade), size, grade ? "cadran/text" : "cadran/text2");
    word->setSingleLine(true);
    if (narrow) word->setShrink(0);
    line->addView(word);
    if (!grade) return line;
    aurore::Label* of = kit::label(narrow ? std::to_string(grade) + "/" + std::to_string(open_source::BEST) : aurore::getStr("pulka/sources/grade_of", grade), size, "cadran/text2");
    of->setSingleLine(true);
    of->setMarginLeft(aurore::dp(size * 0.5f));
    line->addView(of);
    return line;
}
