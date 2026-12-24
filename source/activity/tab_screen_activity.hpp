// TabScreenActivity — one of the main screen's tabs on a screen of its own, for
// the appearance whose main screen is on a shore (activity/shore_home): the same
// tab, its title in the header, B back to the shore. Y opens the bell's list and
// − the language and the theme, as over the sidebar.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>

#include <aurore.hpp>

class TabScreenActivity : public aurore::Activity
{
  public:
    explicit TabScreenActivity(int position);
    ~TabScreenActivity() override;

    void onContentAvailable() override;
    void onResume() override;

    // Opens the tab `position` (activity/tabs) over the screen on top, the focus on
    // the view with id `row` when given and shown. A tab already open under other
    // tabs only is gone back to rather than opened twice.
    static void open(int position, const std::string& row = "");
    // What a tab is called here: the Home tab, beside the home itself, says what it is for.
    static std::string name_of(int position);

    // Closes the screens over `screen`, one after the other; then `next`.
    static void back_to(aurore::Activity* screen, const std::function<void()>& next);

  private:
    void focus_row(const std::string& row);

    const int tab;
    int       notice_listener = 0;
};
