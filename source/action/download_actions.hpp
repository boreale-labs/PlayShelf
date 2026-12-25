// download_actions — what the user can do about a download (action/download_flow),
// the same wherever it is shown (tab/downloads_tab, activity/shore_downloads):
// the sheet of a game's packages, a package's own, and the words that say how
// one runs or why it failed.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include "action/download_flow.hpp"

namespace download_actions
{

// The sheet of a game's packages (its jobs' ids): paused, resumed or removed together, or one of
// them opened. A game of one package: that package's.
void open_game(const std::vector<std::string>& ids);
// A package's sheet: pause or resume it, what can be done about a failure, remove it.
void open_job(const std::string& job_id);
// Where a package's time goes, what slows it and what to do about it.
void open_time_spent(const std::string& job_id);

// "34 % · 1,2 GB of 3,4 GB · 12 MB/s · 3 min left"
std::string running_text(const download_flow::Live& live);
// "12 s" under a minute, else as ui::fmt_duration words it.
std::string short_duration(double seconds);
// The name of the job's server, "" when it is gone.
std::string server_name(const download::Job& job);
// Why a job failed, in a few words ("network cut"); its own error when none fits.
std::string cause_text(const download::Job& job);
// The server it went on without in this run, and the one the rest comes from, in a sentence; "" when it changed of none.
std::string elsewhere_text(const download::Job& job);
// The same in a few words, for the running download.
std::string elsewhere_line(const download::Job& job);
// Which servers gave what of it, "" when it is one.
std::string served_text(const download::Job& job);

}   // namespace download_actions
