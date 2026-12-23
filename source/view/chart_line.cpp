// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/chart_line.hpp"

#include <aurore/cadran/ui/cadran_kit.hpp>

ChartLine::ChartLine(const std::string& name)
{
    this->setAxis(aurore::Axis::ROW);
    this->setAlignItems(aurore::AlignItems::CENTER);
    this->setMinHeight(46);
    this->setPadding(8, 14, 8, 14);
    this->setMarginBottom(4);
    this->setCornerRadius(cadran::kit::RADIUS_ROW);
    this->setHighlightCornerRadius(cadran::kit::RADIUS_ROW + 2);
    this->setFocusable(true);
    this->label = cadran::kit::label(name, 18);
    this->label->setGrow(1);
    this->label->setShrink(1);
    this->addView(this->label);
}

void ChartLine::set_active(bool on)
{
    if (on == this->active) return;
    this->active = on;
    if (on) this->setThemeColor("backgroundColor", "cadran/teal_soft");
    else this->setBackgroundColor(nvgRGBA(0, 0, 0, 0));
    this->label->setThemeColor("textColor", on ? "cadran/teal" : "cadran/text");
}

void ChartLine::onFocusGained()
{
    aurore::Box::onFocusGained();
    if (this->on_focus) this->on_focus();
}
