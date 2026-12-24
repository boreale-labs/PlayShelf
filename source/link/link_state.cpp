// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "link/link_state.hpp"

#include "bl_json.h"
#include "download/recovery.hpp"

namespace link_state
{

namespace
{
const std::string& title_of(const download::Job& j)
{
    return j.game.empty() ? j.name : j.game;
}

const char* cause_code(const download::Job& j)
{
    return download::cause_name(download::cause_of(j.error, j.unsigned_content));
}

// Failed, and Pulka tries it again by itself (Job::retry_at): not given up.
bool tried_again(const download::Job& j)
{
    return j.state == download::State::Failed && j.retry_at > 0;
}

constexpr struct
{
    const char* entity;
    Order       order;
} ORDERS[] = { { "pause_downloads", Order::PauseDownloads }, { "resume_downloads", Order::ResumeDownloads } };
}   // namespace

Summary summarize(const std::vector<download::Job>& jobs, uint64_t running_done, uint64_t running_total,
                  bool free_known, uint64_t free_bytes, const std::string& version)
{
    Summary              s;
    const download::Job* failed = nullptr;
    for (const download::Job& j : jobs) {
        switch (j.state) {
        case download::State::Running: s.running++; s.pending++; s.current = title_of(j); break;
        case download::State::Waiting: s.pending++; break;
        case download::State::Paused:  s.paused++; s.pending++; break;
        case download::State::Failed:
            if (tried_again(j)) s.pending++;
            else s.failed++, failed = &j;
            break;
        case download::State::Done:    s.last_installed = title_of(j); break;
        }
    }
    if (failed) {
        s.failed_title = title_of(*failed);
        s.failed_cause = cause_code(*failed);
    }
    if (s.running && running_total > 0) {
        const uint64_t done = running_done > running_total ? running_total : running_done;
        s.progress = static_cast<int>(done * 100 / running_total);
    }
    s.free_known = free_known;
    s.free_bytes = free_bytes;
    s.version = version;
    return s;
}

std::string state_json(const Summary& s)
{
    char buf[2048];
    BlJson j;
    bl_json_init(&j, buf, sizeof(buf));
    bl_json_obj(&j);
    bl_json_kint(&j, "schema", STATE_SCHEMA);
    bl_json_kstr(&j, "version", s.version.c_str());
    bl_json_key(&j, "downloads");
    bl_json_obj(&j);
    bl_json_kint(&j, "pending", s.pending);
    bl_json_kint(&j, "running", s.running);
    bl_json_kint(&j, "paused", s.paused);
    bl_json_kint(&j, "failed", s.failed);
    bl_json_kint_or_null(&j, "progress", s.progress >= 0, s.progress);
    bl_json_kstr_or_null(&j, "current", s.current.c_str());
    bl_json_key(&j, "failure");
    if (s.failed_cause.empty()) {
        bl_json_null(&j);
    } else {
        bl_json_obj(&j);
        bl_json_kstr(&j, "title", s.failed_title.c_str());
        bl_json_kstr(&j, "cause", s.failed_cause.c_str());
        bl_json_obj_end(&j);
    }
    bl_json_obj_end(&j);
    bl_json_kstr_or_null(&j, "last_installed", s.last_installed.c_str());
    bl_json_key(&j, "storage");
    bl_json_obj(&j);
    bl_json_kint_or_null(&j, "free", s.free_known, static_cast<int64_t>(s.free_bytes));
    bl_json_obj_end(&j);
    bl_json_key(&j, "orders");
    bl_json_arr(&j);
    for (const auto& o : ORDERS) bl_json_str(&j, o.entity);
    bl_json_arr_end(&j);
    bl_json_obj_end(&j);
    const size_t n = bl_json_end(&j);
    return j.overflow ? std::string() : std::string(buf, n);
}

std::vector<Event> watch_events(Watch& w, const std::vector<download::Job>& jobs)
{
    std::vector<Event> out;
    uint32_t           pending = 0;
    bool               ended = false;   // a job finished or failed at this look
    for (const download::Job& j : jobs) {
        if (j.state == download::State::Waiting || j.state == download::State::Running || j.state == download::State::Paused ||
            tried_again(j))
            pending++;
    }
    std::map<std::string, download::State> now;
    for (const download::Job& j : jobs) {
        // Failed and tried again soon: waiting, as far as a reader is concerned
        const download::State state = tried_again(j) ? download::State::Waiting : j.state;
        now[j.id] = state;
        if (!w.primed) continue;
        const auto it = w.seen.find(j.id);
        if (it != w.seen.end() && it->second == state) continue;
        const std::string& title = title_of(j);
        if (state == download::State::Done) {
            out.push_back({"download_finished", title, "", "", pending});
            ended = true;
        } else if (state == download::State::Failed) {
            std::string reason = j.error;
            if (reason.size() > EVENT_REASON_MAX) {   // not in the middle of a UTF-8 character
                size_t cut = EVENT_REASON_MAX;
                while (cut > 0 && (static_cast<unsigned char>(reason[cut]) & 0xC0) == 0x80) cut--;
                reason.resize(cut);
            }
            out.push_back({"download_failed", title, reason, cause_code(j), pending});
            ended = true;
        }
    }
    if (ended && pending == 0) out.push_back({"queue_empty", "", "", "", 0});
    w.seen = std::move(now);
    w.primed = true;
    return out;
}

std::string event_json(const Event& e, int64_t ts)
{
    char   buf[768];
    BlJson j;
    bl_json_init(&j, buf, sizeof(buf));
    bl_json_obj(&j);
    bl_json_kint(&j, "schema", EVENT_SCHEMA);
    bl_json_kstr(&j, "event_type", e.type.c_str());
    bl_json_kint(&j, "ts", ts);
    bl_json_kstr_or_null(&j, "title", e.title.c_str());
    bl_json_kstr_or_null(&j, "reason", e.reason.c_str());
    bl_json_kstr_or_null(&j, "cause", e.cause.c_str());
    bl_json_kint(&j, "pending", e.pending);
    bl_json_obj_end(&j);
    const size_t n = bl_json_end(&j);
    return j.overflow ? std::string() : std::string(buf, n);
}

Order parse_order(std::string_view sub, std::string_view payload)
{
    constexpr std::string_view SET = "/set";
    if (payload != "PRESS" || !sub.ends_with(SET)) return Order::None;
    sub.remove_suffix(SET.size());
    for (const auto& o : ORDERS)
        if (sub == o.entity) return o.order;
    return Order::None;
}

}   // namespace link_state
