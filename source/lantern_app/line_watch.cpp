// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/line_watch.hpp"

#include <thread>

#include "util/klog.hpp"

namespace lantern_app
{

const char* const IN_LINE = "queued: this console waits for its turn";

void LineWatch::heard(const lantern::PaceHeard& said)
{
    if (said.wait.count() > 0) klog::debug("download", "package: the server asks to wait, {} s left", said.wait.count() / 1000);
}

bool LineWatch::pause(std::chrono::milliseconds time)
{
    if (stop && stop->load()) return false;
    std::this_thread::sleep_for(time);
    return !stop || !stop->load();
}

bool LineWatch::queued(const lantern::QueuePlace& place)
{
    klog::debug("download", "package: the server has this console wait, position {}, {} s", place.position.value_or(0), place.wait.value_or(0));
    waits = true;
    over = true;
    return true;
}

}   // namespace lantern_app
