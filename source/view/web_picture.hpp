// WebPicture — a picture at an address (action/library_icons: from the cache, or fetched and kept
// there) in a rounded well, which it fills once it came; meanwhile, and without one, a gamepad when it
// stands for a homebrew. It may go before its picture comes.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>
#include <string>

#include <aurore.hpp>

class WebPicture : public aurore::Box
{
  public:
    // `glyph`: the gamepad's width, 0 for none.
    WebPicture(float width, float height, float radius, float glyph, const std::string& url);
    ~WebPicture() override;

  private:
    aurore::View*         empty = nullptr;
    aurore::Image*        image = nullptr;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
