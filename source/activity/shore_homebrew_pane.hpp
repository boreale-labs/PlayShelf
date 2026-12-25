// HomebrewPane — the homebrew under the focus, at the right of the grid in the
// "horizon" look (activity/shore_shelf), as GamePane says a game: a picture of
// it, who makes it, what it is, what could go wrong first and how it is rated,
// then what Ⓧ installs of it and its page (Ⓐ).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "activity/shore_parts.hpp"
#include "tab/homebrew_panel.hpp"
#include "view/horizon_parts.hpp"
#include "view/source_words.hpp"

class HomebrewPane : public horizon_parts::Glass
{
  public:
    HomebrewPane(std::function<void()> on_take, std::function<void()> on_open);
    ~HomebrewPane() override;

    void show_item(const HomebrewPanel::Item& item);

  private:
    void show_picture(const std::string& url, bool shot);
    // A mark and its words, then what they mean.
    void point(const source_words::Word& word, const std::string& text, int lines);
    void say(const HomebrewPanel::Item& item, const open_source::Sheet* sheet);

    shore_parts::Later    rest{ 180 };
    int                   asked = 0;           // which one's pictures and sheet are awaited
    std::string           shown;               // the one said, by its key
    aurore::Box*          well = nullptr;      // behind the icon, until a picture of it
    aurore::Image*        icon = nullptr;
    aurore::Image*        shot = nullptr;
    aurore::Label*        name = nullptr;
    aurore::Label*        about = nullptr;
    aurore::Label*        intro = nullptr;
    aurore::Box*          points = nullptr;
    shore_parts::KeyPill* take = nullptr;
    shore_parts::KeyPill* page = nullptr;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
