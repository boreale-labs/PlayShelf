// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/sled.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>

#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/motion.hpp>

namespace
{
// The drawing is the site's: its coordinates, the ground at GROUND, from FROM to TO.
constexpr float GROUND = 484, FROM = 520, TO = 964;
constexpr float SCALE = Sled::LONG / (TO - FROM);
constexpr float SLED_LONG = 226;      // of it, the sled alone
constexpr float PUSH_US = 1500000;    // a push on the skis
constexpr int   MOVE_MS = 700;

struct Joint
{
    float x, y, r;
};

// An arm or a leg through its joints, each part tapering from one to the next.
void limb(NVGcontext* vg, NVGcolor ink, std::initializer_list<Joint> joints)
{
    nvgFillColor(vg, ink);
    for (const Joint* a = joints.begin(); a + 1 != joints.end(); a++) {
        const Joint* b = a + 1;
        const float  length = std::hypot(b->x - a->x, b->y - a->y);
        const float  along = std::atan2(b->y - a->y, b->x - a->x), off = std::acos(std::clamp((a->r - b->r) / length, -1.0f, 1.0f));
        const auto   on = [](const Joint& j, float angle) { return std::pair{ j.x + j.r * std::cos(angle), j.y + j.r * std::sin(angle) }; };
        const auto [ax, ay] = on(*a, along + off);
        const auto [bx, by] = on(*b, along + off);
        const auto [cx, cy] = on(*b, along - off);
        const auto [dx, dy] = on(*a, along - off);
        nvgBeginPath(vg);
        nvgMoveTo(vg, ax, ay);
        nvgLineTo(vg, bx, by);
        nvgLineTo(vg, cx, cy);
        nvgLineTo(vg, dx, dy);
        nvgClosePath(vg);
        nvgFill(vg);
        for (const Joint* j : { a, b }) {
            nvgBeginPath(vg);
            nvgCircle(vg, j->x, j->y, j->r);
            nvgFill(vg);
        }
    }
}

// A game's case standing in the sled, its foot at `x`, lit as a window is.
void box(NVGcontext* vg, NVGcolor lit, float x, float height, float width, float lean, int texture = 0)
{
    nvgSave(vg);
    nvgTranslate(vg, x, 452);
    nvgRotate(vg, lean * std::numbers::pi_v<float> / 180);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, -width / 2, -height, width, height + 6, 5);
    nvgFillColor(vg, lit);
    nvgFill(vg);
    if (texture) {
        constexpr float EDGE = 3;
        const float     side = width - EDGE * 2;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, -side / 2, -height + EDGE, side, side, 3);
        nvgFillPaint(vg, nvgImagePattern(vg, -side / 2, -height + EDGE, side, side, 0, texture, 1));
        nvgFill(vg);
    }
    nvgRestore(vg);
}

void stroke(NVGcontext* vg, NVGcolor ink, float width, float alpha = 1)
{
    ink.a *= alpha;
    nvgStrokeColor(vg, ink);
    nvgStrokeWidth(vg, width);
    nvgStroke(vg);
}
}   // namespace

Sled::Sled()
{
    this->setFocusable(false);
    this->setHeight(aurore::dp(TALL));
}

Sled::~Sled()
{
    if (this->texture) nvgDeleteImage(aurore::Application::getNVGContext(), this->texture);
}

void Sled::set(How now, float far)
{
    far = std::clamp(far, 0.0f, 1.0f);
    this->how = now;
    if (this->placed && far == this->target) return;
    this->target = far;
    // From where it was; at once the first time, and when another game takes the sled back
    if (!this->placed || !effects::motion() || far < this->at.getValue()) {
        this->at.reset(far);
    } else {
        this->at.reset();
        this->at.addStep(far, MOVE_MS, aurore::EasingFunction::linear);
        this->at.start();
    }
    this->placed = true;
}

void Sled::set_picture(const library_icons::Picture& picture)
{
    NVGcontext* vg = aurore::Application::getNVGContext();
    if (this->texture) nvgDeleteImage(vg, this->texture);
    this->texture = picture && picture->width > 0 && picture->height > 0
                        ? nvgCreateImageRGBA(vg, picture->width, picture->height, 0, picture->rgba.data())
                        : 0;
}

void Sled::draw_sled(NVGcontext* vg, NVGcolor dark, NVGcolor line, NVGcolor lit) const
{
    if (this->how != How::EMPTY) {
        NVGcolor glow = lit, gone = lit;
        glow.a = 0.42f;
        gone.a = 0;
        nvgBeginPath(vg);
        nvgCircle(vg, 612, 424, 128);
        nvgFillPaint(vg, nvgRadialGradient(vg, 612, 424, 0, 128, glow, gone));
        nvgFill(vg);
        box(vg, lit, 562, 50, 34, -5);
        box(vg, lit, 590, 58, 15, -3);
        box(vg, lit, 629, 74, 58, 2, this->texture);
        box(vg, lit, 672, 48, 15, 8);
    }
    // The tub, low and long, its bow raised; then the runner under it
    nvgBeginPath(vg);
    nvgMoveTo(vg, 524, 444);
    nvgQuadTo(vg, 600, 454, 690, 442);
    nvgQuadTo(vg, 716, 438, 730, 418);
    nvgQuadTo(vg, 736, 414, 738, 420);
    nvgQuadTo(vg, 734, 456, 704, 470);
    nvgQuadTo(vg, 690, 476, 670, 476);
    nvgLineTo(vg, 556, 476);
    nvgQuadTo(vg, 534, 476, 527, 458);
    nvgQuadTo(vg, 522, 446, 524, 444);
    nvgClosePath(vg);
    nvgFillColor(vg, dark);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 520, 483);
    nvgLineTo(vg, 684, 483);
    nvgBezierTo(vg, 716, 483, 740, 462, 744, 424);
    stroke(vg, line, 4);
    nvgBeginPath(vg);
    for (const float x : { 560.0f, 620.0f, 676.0f }) {
        nvgMoveTo(vg, x, 476);
        nvgLineTo(vg, x, 483);
    }
    stroke(vg, line, 3);
}

void Sled::draw_skier(NVGcontext* vg, NVGcolor dark, NVGcolor line, float lean)
{
    // The shafts, from the bow to the belt
    nvgBeginPath(vg);
    nvgMoveTo(vg, 739, 434);
    nvgBezierTo(vg, 776, 436, 806, 428, 846, 416);
    stroke(vg, line, 2.5f, 0.7f);
    // The skis stay on the snow, the back one still pushing
    nvgBeginPath(vg);
    nvgMoveTo(vg, 764, 477);
    nvgLineTo(vg, 858, 484);
    nvgMoveTo(vg, 832, 484);
    nvgLineTo(vg, 944, 484);
    nvgQuadTo(vg, 956, 484, 963, 475);
    stroke(vg, line, 3.5f);

    nvgSave(vg);
    nvgTranslate(vg, 873, 478);
    nvgRotate(vg, lean);
    nvgTranslate(vg, -873, -478);
    // The poles, the far one planted, the near one trailing
    nvgBeginPath(vg);
    nvgMoveTo(vg, 921, 380);
    nvgLineTo(vg, 902, 484);
    nvgMoveTo(vg, 815, 402);
    nvgLineTo(vg, 770, 474);
    stroke(vg, line, 2.5f, 0.7f);
    // Behind: the leg that pushes, its heel up, and the arm; then the leg in front, on its ski
    limb(vg, dark, { { 848, 418, 9 }, { 836, 446, 7 }, { 806, 464, 4.5f }, { 818, 478, 3.5f } });
    limb(vg, dark, { { 868, 370, 7 }, { 844, 390, 5.5f }, { 817, 398, 4 }, { 813, 404, 4 } });
    limb(vg, dark, { { 850, 418, 10 }, { 884, 440, 7.5f }, { 873, 474, 4.8f }, { 889, 479, 3.8f } });
    // The jacket, leaning into it; the scarf, behind in the wind
    nvgBeginPath(vg);
    nvgMoveTo(vg, 836, 424);
    nvgBezierTo(vg, 835, 400, 844, 374, 860, 362);
    nvgBezierTo(vg, 868, 356, 882, 358, 886, 368);
    nvgBezierTo(vg, 888, 380, 878, 404, 868, 426);
    nvgBezierTo(vg, 862, 434, 838, 434, 836, 424);
    nvgClosePath(vg);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 880, 360);
    nvgBezierTo(vg, 864, 352, 852, 360, 840, 354);
    nvgBezierTo(vg, 834, 351, 830, 346, 824, 348);
    nvgBezierTo(vg, 829, 356, 838, 362, 848, 364);
    nvgBezierTo(vg, 860, 366, 870, 368, 880, 368);
    nvgClosePath(vg);
    nvgFill(vg);
    limb(vg, dark, { { 874, 370, 7 }, { 898, 392, 5.5f }, { 919, 380, 4.4f }, { 923, 376, 4 } });
    // The head, in its hat
    limb(vg, dark, { { 878, 366, 6 }, { 887, 352, 6 } });
    nvgBeginPath(vg);
    nvgCircle(vg, 890, 349, 9.5f);
    nvgCircle(vg, 886, 328, 4.2f);
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgMoveTo(vg, 879, 347);
    nvgBezierTo(vg, 878, 334, 888, 327, 896, 331);
    nvgBezierTo(vg, 903, 334, 904, 342, 902, 347);
    nvgClosePath(vg);
    nvgFill(vg);
    nvgRestore(vg);
}

void Sled::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext*)
{
    // As the house's roof, its trees and its windows (the kit's view/horizon_scene)
    const bool     night = aurore::Application::getThemeVariant() == aurore::ThemeVariant::DARK;
    const NVGcolor dark = night ? nvgRGB(0x05, 0x0b, 0x18) : nvgRGB(0x22, 0x37, 0x5f);
    const NVGcolor line = night ? nvgRGB(0x9f, 0xb6, 0xd8) : nvgRGB(0x5d, 0x78, 0xa8);
    const NVGcolor lit = night ? nvgRGB(0xff, 0xc9, 0x83) : nvgRGB(0xff, 0xe0, 0xa3);
    const float    size = aurore::dp(SCALE);
    const bool     alone = this->how == How::EMPTY;
    const float    room = width - (alone ? SLED_LONG : TO - FROM) * size;
    nvgSave(vg);
    nvgGlobalAlpha(vg, this->getAlpha());
    nvgLineCap(vg, NVG_ROUND);
    nvgLineJoin(vg, NVG_ROUND);
    nvgTranslate(vg, x + std::max(0.0f, room) * (alone ? 1 : this->at.getValue()), y + height);
    nvgScale(vg, size, size);
    nvgTranslate(vg, -FROM, -GROUND);
    this->draw_sled(vg, dark, line, lit);
    // Resting: the sled waits on the snow, nobody before it
    if (this->how == How::PULLED) {
        float lean = 0;
        if (effects::motion()) {
            const float turn = (float)std::fmod((double)motion::now(), (double)PUSH_US) / PUSH_US;
            lean = 0.035f * std::sin(turn * 2 * std::numbers::pi_v<float>);
            aurore::Application::requestRedraw();
        }
        draw_skier(vg, dark, line, lean);
    }
    nvgRestore(vg);
}
