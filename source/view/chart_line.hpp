// ChartLine — a chart in the Charts screen's column
// (activity/charts_activity): its name, on two lines when it is long, on a
// teal pill while its games are the ones shown. The focus on it, or a tap,
// shows them, as the rail does its tabs.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <functional>
#include <string>

class ChartLine : public aurore::Box
{
  public:
    explicit ChartLine(const std::string& name);

    // The games shown are this chart's.
    void set_active(bool on);
    bool is_active() const { return this->active; }

    std::function<void()> on_focus;

    void onFocusGained() override;

  protected:
    aurore::AccessibilityRole getDefaultAccessibilityRole() override { return aurore::AccessibilityRole::TAB; }
    std::string               getDefaultAccessibilityLabel() override { return this->label->getFullText(); }
    bool                      getDefaultAccessibilitySelected() override { return this->active; }

  private:
    aurore::Label* label = nullptr;
    bool           active = false;
};
