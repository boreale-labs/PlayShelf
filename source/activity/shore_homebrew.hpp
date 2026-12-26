// ShoreHomebrew — a homebrew's page under the "horizon" look: over the lake
// its icon, its name and what it does; a pane that says what to know before
// it is installed, in one calm line that opens on the whole, then what comes
// with it; under the shore its grade out of five, how its file stands, its
// author, its date. One button installs it, and when nobody keeps it up any
// more the first one leads to what replaces it. Ⓧ shows its pictures, Ⓡ its
// whole page (activity/homebrew_activity).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <optional>
#include <string>

#include <aurore.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/source_flow.hpp"
#include "view/horizon_parts.hpp"
#include "view/horizon_scene.hpp"
#include "view/source_words.hpp"

class ShoreHomebrew : public aurore::Activity
{
  public:
    ShoreHomebrew(source_flow::Data data, open_source::Row shown) : from(std::move(data)), row(std::move(shown)) {}
    ~ShoreHomebrew() override;

    aurore::View* createContentView() override;
    void          onContentAvailable() override;

  private:
    void ask();
    void again();       // its source was read again, or something was installed
    void lay();
    void add_pane();
    void add_buttons();
    void show_facts();
    aurore::Box* grade_fact();
    void point(const source_words::Word& word, const std::string& text, int lines);
    void open_more();

    source_flow::Data                 from;
    open_source::Row                  row;
    std::optional<open_source::Sheet> sheet;
    source_flow::Needs                needs;
    std::string                       why;   // no sheet: in words
    horizon_scene::Screen*            screen = nullptr;
    aurore::Label*                    about = nullptr;
    aurore::Box*                      pane = nullptr;
    aurore::Box*                      care_row = nullptr;   // the line of the pane that opens, nullptr: nothing to know
    horizon_parts::Actions*           buttons = nullptr;
    aurore::Box*                      facts = nullptr;
    int                               listener = 0;
    ui::Alive                         alive = ui::make_alive();
};
