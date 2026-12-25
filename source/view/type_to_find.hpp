// TypeToFind — letters typed on a keyboard go to the game whose name starts
// with them (Aurore's docs/profiles.md, "Typing in a list"), for the tabs
// whose games are covers or rows of their own, not an aurore::RecyclerFrame.
// When letters are put together, and whether typing does anything, are the
// profile's: nothing on a console. A profile that shows what is typed in a
// field (GNOME) has none here: its letters are put together for a second.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <functional>
#include <ranges>
#include <string>

class TypeToFind : public aurore::TypeAheadTarget
{
  public:
    // What the tab shows, in its order, the ones not built yet included.
    struct Rows
    {
        int                                 count = 0;
        std::function<std::string(int)>     text;
        std::function<aurore::View*(int)>   view;   // built when it was not; nullptr: it cannot be
        int                                 current = -1;   // the one with the focus
    };

    bool takesTyping() override;
    bool isTyping() override;
    bool typed(const std::string& character) override;

  protected:
    virtual Rows find_rows() = 0;

  private:
    aurore::TypeAhead search;
};

// Which of these views the focus is on, or on a part of (a small GameTile's cover), -1 for none.
int focused_in(const std::ranges::range auto& views)
{
    aurore::View*       now = aurore::Application::getCurrentFocus();
    const aurore::View* over = now && now->hasParent() ? now->getParent() : nullptr;
    int                 i = 0;
    for (const aurore::View* view : views) {
        if (view && (view == now || view == over)) return i;
        i++;
    }
    return -1;
}
