// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/theme_dial.hpp"

namespace
{
// Its lines (white at half its alpha over the navy, the navy whole on white),
// the day's track, and its teal (the glow and the day's arc).
constexpr const char* LINE  = "playshelf/dial/line";
constexpr const char* TRACK = "playshelf/dial/track";
constexpr const char* TEAL  = "playshelf/dial/teal";
}   // namespace

void ThemeDial::declare()
{
    aurore::Theme& dark = aurore::Theme::getDarkTheme();
    dark.addColor(LINE, nvgRGBA(0xFF, 0xFF, 0xFF, 128));
    dark.addColor(TRACK, nvgRGBA(0x1F, 0x33, 0x55, 71));
    dark.addColor(TEAL, nvgRGB(0x2E, 0xC4, 0xA6));
    aurore::Theme& light = aurore::Theme::getLightTheme();
    light.addColor(LINE, nvgRGBA(0x0B, 0x14, 0x24, 255));
    light.addColor(TRACK, nvgRGBA(0x1F, 0x33, 0x55, 30));
    light.addColor(TEAL, nvgRGB(0x2E, 0xC4, 0xA6));
}

void ThemeDial::draw(NVGcontext* vg, float x, float y, float width, float height,
                     aurore::Style style, aurore::FrameContext* ctx)
{
    // The three keys Aurore's dial reads, for this view alone.
    aurore::ThemeValues colors({ { "cadran/dial/line", ctx->theme[LINE] },
                                 { "cadran/dial/track", ctx->theme[TRACK] },
                                 { "cadran/brand/fill", ctx->theme[TEAL] } });
    aurore::FrameContext own = *ctx;
    own.theme = aurore::Theme(&colors);
    LoadingDial::draw(vg, x, y, width, height, style, &own);
}

aurore::View* ThemeDial::create()
{
    return new ThemeDial();
}
