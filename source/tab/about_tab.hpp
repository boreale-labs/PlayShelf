// AboutTab — the installed Pulka and help with it: the hero (the mark, the name,
// the version; Ⓐ opens every version's release notes, seven presses of Ⓨ turn the
// developer tools on), then a line each for the updates, Help & diagnostics, Logs
// and reports, Developer (DevTab, once on), the credits and how to support it, and
// "Made in France". The hero is boreale-kit's (view/about_rows), and the lines too
// (activity/about_screens).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore/cadran/ui/cadran_list.hpp>
#include <memory>

#include "tab/tab_base.hpp"
#include "view/about_rows.hpp"
#include "view/settings_rows.hpp"

class AboutTab : public TabBase
{
  public:
    AboutTab();
    static aurore::View* create();

  protected:
    void refresh() override;

  private:
    cadran::List                         list;
    about_rows::Rows                     about;   // the hero
    std::unique_ptr<settings_rows::Rows> rows;    // after it, in its column
};
