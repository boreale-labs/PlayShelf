// LiveSettings — a short screen of settings (boreale-kit's SettingsActivity)
// whose lines change by themselves while it is shown: a download that goes on,
// an answer of the network. `watch` is given what reads the lines again, and
// returns what stops it once the screen is gone.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <utility>

#include "activity/settings_activity.hpp"
#include "ui/ui.hpp"

class LiveSettings : public SettingsActivity
{
  public:
    using Watch = std::function<std::function<void()>(std::function<void()> refresh)>;

    LiveSettings(Page lines, const Watch& watch) : SettingsActivity(std::move(lines))
    {
        // Under another screen, it reads its lines again when it is back on top.
        this->stop = watch(ui::guarded(this->alive, [this]() {
            if (ui::on_top(this)) this->onResume();
        }));
    }
    ~LiveSettings() override { this->stop(); }

    static void open(Page page, const Watch& watch) { aurore::Application::pushActivity(new LiveSettings(std::move(page), watch)); }

  private:
    std::function<void()> stop;
    ui::Alive             alive = ui::make_alive();
};
