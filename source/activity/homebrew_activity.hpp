// HomebrewActivity — all a source says of a homebrew, on one screen that
// scrolls (action/source_flow): what replaces it when nobody keeps it up, its
// risks from the gravest and how to be safe from them, then what can be done
// with it; what it needs, its pictures, what it does, its keys; the ones like
// it, best rated first, the ones it goes with and the ones it does not, its
// author's others; its file and where it is from.
//
// Under the "horizon" look its page is activity/shore_homebrew, which leads
// here for all it does not say. open() picks.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <optional>
#include <string>
#include <vector>

#include <aurore.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/source_flow.hpp"

class HomebrewActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/homebrew.xml");

    HomebrewActivity(source_flow::Data data, open_source::Row shown) : from(std::move(data)), row(std::move(shown)) {}
    ~HomebrewActivity() override;
    void onContentAvailable() override;

    // The page of `id` in `from`; nothing when it is not in it.
    static void open(const source_flow::Data& from, const std::string& id);
    static void open_whole(const source_flow::Data& from, const open_source::Row& row);

  private:
    void ask();
    void fill();
    void add_head();
    void add_ended();
    void add_risks();
    void add_actions();
    void add_needs();
    void add_shots();
    void add_words();
    void add_links();
    void add_file();
    void         header(const std::string& title);
    void         text(const std::string& words, const char* ink = "cadran/text2");
    aurore::Box* list();
    void         covers(const std::string& title, const std::vector<size_t>& rows);

    source_flow::Data                 from;
    open_source::Row                  row;
    std::optional<open_source::Sheet> sheet;
    source_flow::Needs                needs;
    std::string                       why;     // no sheet: in words
    aurore::View*                     first = nullptr;   // where the focus starts
    int                               listener = 0;
    ui::Alive                         alive = ui::make_alive();
    ui::Alive                         views;   // those of the last fill()

    AURORE_BIND(aurore::Box, column, "hb_column");
};
