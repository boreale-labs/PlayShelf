// TimeSpentCard — where the time of a download goes, in a dialog's body
// (action/download_actions): a bar for each step (receiving, processing,
// writing), what holds the download back, in one sentence, what to do about it
// when something can be done (action/download_tips), and what the console says
// of its link. A deduction says "probably"; with too little to go by it says so
// (download/time_spent).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include <aurore.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>

#include "download/queue.hpp"

class TimeSpentCard : public aurore::Box
{
  public:
    explicit TimeSpentCard(const download::Job& job);
    void set(const download::Job& job);

    // Whether there is something to show of it.
    static bool has(const download::Job& job);

  private:
    struct Step
    {
        aurore::Label*    share = nullptr;
        cadran::kit::Bar* bar = nullptr;
    };
    Step           add(const std::string& name);
    Step           receiving, processing, writing;
    aurore::Label* facts;
    aurore::Label* finding;
    aurore::Label* advice;
};
