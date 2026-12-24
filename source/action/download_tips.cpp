// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/download_tips.hpp"

#include <aurore.hpp>

#include "action/download_flow.hpp"
#include "action/download_job.hpp"
#include "core/local_time.h"
#include "core/sys_platform.h"
#include "download/advice.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"

using download::Advice;
using download::Slow;

namespace download_tips
{

namespace
{
struct Reading
{
    Slow   slow;
    Advice advice;
};

Reading read(const download::Job& job)
{
    download::Around around;
    around.switch2    = sys_platform_get_is_switch2();
    around.album      = download_job::connections_here() < config::get().connections;
    around.boost      = config::get().cpu_boost;
    around.internal   = job.internal;
    u64 now = 0;
    time_local_now(&now, nullptr);
    around.limit_ends = job.said.ends > (int64_t)now;
    const Slow slow = download::slowed_by(job.spent, job.link);
    return { slow, download::advice_for(slow, job.spent, job.link, around) };
}

// "23:00", with its day when that is not today.
std::string end_of(const download::Said& said)
{
    char text[48];
    time_format_local((u64)said.ends, text, sizeof text);
    const std::string when = std::string(text).substr(0, 16);
    return when.starts_with(ui::today_date()) ? when.substr(11) : ui::moment_text(when);
}

// The end of a text's key: a storage is named, and whose limit it is.
std::string key_of(const download::Job& job, Slow slow)
{
    std::string name = download::slow_name(slow);
    if (slow == Slow::Storage) name += job.internal ? "_internal" : "_card";
    return name;
}
}   // namespace

std::string finding(const download::Job& job)
{
    const Slow slow = download::slowed_by(job.spent, job.link);
    if (slow == Slow::Limited && job.said.on != download::Said::On::Server)
        return aurore::getStr(job.said.on == download::Said::On::Account ? "pulka/downloads/spent/limited_account" : "pulka/downloads/spent/limited_console");
    return aurore::getStr("pulka/downloads/spent/finding/" + key_of(job, slow));
}

std::string word(const download::Job& job)
{
    const Slow slow = download::slowed_by(job.spent, job.link);
    return slow == Slow::Early || slow == Slow::Nothing ? "" : aurore::getStr("pulka/downloads/spent/word/" + key_of(job, slow));
}

std::string advice(const download::Job& job)
{
    const Reading r = read(job);
    if (r.advice == Advice::None) return "";
    const std::string key = std::string("pulka/downloads/spent/advice/") + download::advice_name(r.advice);
    return r.advice == Advice::Until ? aurore::getStr(key, end_of(job.said)) : aurore::getStr(key);
}

std::string line(const download::Job& job)
{
    if (!config::get().download_tips || job.state != download::State::Running) return "";
    const Reading r = read(job);
    // Its server's limit is worth saying without an end: nothing is wrong with the console.
    if (r.slow == Slow::Limited && r.advice == Advice::None) return aurore::getStr("pulka/downloads/spent/limited_line");
    if (r.advice == Advice::None) return "";
    const std::string key = std::string("pulka/downloads/spent/line/") + download::advice_name(r.advice);
    klog::verbose("downloads", "tip shown: {}, for {}", download::advice_name(r.advice), download::slow_name(r.slow));
    return r.advice == Advice::Until ? aurore::getStr(key, end_of(job.said)) : aurore::getStr(key);
}

void show(bool on)
{
    klog::info("downloads", "tips on the Downloads screen: {} -> {}", config::get().download_tips, on);
    config::get().download_tips = on;
    ui::save_config();
    download_flow::said_again();
}

}   // namespace download_tips
