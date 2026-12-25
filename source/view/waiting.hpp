// waiting — a dialog that only says to wait, for work that often ends at once.
// soon() shows it when the work takes a moment, so that what is on the SD card
// already opens without a flash; now() at once. close() lets a dialog finish
// opening first: closed while it still does, Aurore keeps the buttons blocked
// for good (its end of the opening is never said).
// UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <string>

#include <aurore.hpp>

// Closes `dialog`, which nothing covers, once it has finished opening; then `then`.
void close_opened(aurore::Dialog* dialog, std::function<void()> then);

class Waiting
{
  public:
    static std::shared_ptr<Waiting> soon(const std::string& text);
    static std::shared_ptr<Waiting> now(const std::string& text);

    // Once: what comes next goes in `then`, after the dialog is gone.
    void close(std::function<void()> then);

  private:
    void open(const std::string& text);

    aurore::Dialog* dialog = nullptr;
    bool            pending = false;   // not shown yet: the buttons are blocked meanwhile
};
