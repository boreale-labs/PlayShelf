// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/time_spent_card.hpp"

#include <cmath>
#include <format>

#include <aurore/cadran/ui/cadran_modal.hpp>

#include "action/library_flow.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;
using download::Slow;

namespace
{
// The end of a finding's keys: a storage is named.
std::string key_of(const download::Job& job, Slow slow)
{
    std::string name = download::slow_name(slow);
    if (slow == Slow::Storage) name += job.internal ? "_internal" : "_card";
    return name;
}
}   // namespace

bool TimeSpentCard::has(const download::Job& job)
{
    return job.spent.bytes > 0 && job.spent.total() >= download::SHOWN_SECONDS;
}

std::string TimeSpentCard::word(const download::Job& job)
{
    const Slow slow = download::slowed_by(job.spent, job.link);
    return slow == Slow::Early || slow == Slow::Nothing ? "" : aurore::getStr("pulka/downloads/spent/word/" + key_of(job, slow));
}

TimeSpentCard::TimeSpentCard(const download::Job& job)
    : aurore::Box(aurore::Axis::COLUMN)
{
    this->setAlignItems(aurore::AlignItems::STRETCH);
    cadran::pad_dialog_body(this, 30, 40, 26);
    this->addView(cadran::dialog_title("pulka/downloads/spent/title"_i18n));
    this->receiving = this->add("pulka/downloads/spent/receiving"_i18n);
    this->processing = this->add("pulka/downloads/spent/processing"_i18n);
    this->writing = this->add(job.internal ? "pulka/downloads/spent/writing_internal"_i18n : "pulka/downloads/spent/writing_card"_i18n);
    this->finding = cadran::kit::label(" ", cadran::kit::TEXT_BODY);
    this->finding->setSingleLine(false);
    this->finding->setMarginTop(aurore::dp(24));
    this->addView(this->finding);
    this->facts = cadran::kit::label(" ", cadran::kit::TEXT_NOTE, "cadran/text2");
    this->facts->setSingleLine(false);
    this->facts->setMarginTop(aurore::dp(8));
    this->addView(this->facts);
    this->set(job);
}

TimeSpentCard::Step TimeSpentCard::add(const std::string& name)
{
    Step  step;
    auto* line = new aurore::Box(aurore::Axis::ROW);
    line->setAlignItems(aurore::AlignItems::CENTER);
    line->setMarginTop(aurore::dp(18));
    aurore::Label* label = cadran::kit::label(name, cadran::kit::TEXT_BODY);
    label->setSingleLine(false);
    label->setGrow(1);
    label->setWidth(0);
    line->addView(label);
    step.share = cadran::kit::display(" ", cadran::kit::TEXT_BODY);
    step.share->setMarginLeft(aurore::dp(16));
    step.share->setShrink(0);
    line->addView(step.share);
    this->addView(line);
    step.bar = new cadran::kit::Bar();
    step.bar->setMarginTop(aurore::dp(8));
    this->addView(step.bar);
    return step;
}

void TimeSpentCard::set(const download::Job& job)
{
    const download::TimeSpent& spent = job.spent;
    const double               total = spent.total();
    const auto                 show = [total](Step& step, double part) {
        const double share = total > 0 ? part / total : 0;
        ui::set_text(step.share, std::format("{} %", (int)std::lround(share * 100)));
        step.bar->set((float)share);
    };
    show(this->receiving, spent.network());
    show(this->processing, spent.processing);
    show(this->writing, spent.writing);
    const Slow slow = download::slowed_by(spent, job.link);
    ui::set_text(this->finding, aurore::getStr("pulka/downloads/spent/finding/" + key_of(job, slow)));

    std::string known;
    if (const auto bars = job.link.bars()) known = aurore::getStr("pulka/downloads/spent/wifi", *bars, download::LinkSeen::MOST_BARS);
    else if (job.link.link() == download::Link::Wired) known = "pulka/downloads/spent/wired"_i18n;
    if (!known.empty()) known += " · ";
    known += aurore::getStr("pulka/downloads/spent/average", aurore::getStr("pulka/downloads/speed", library_flow::size_text((uint64_t)spent.rate())));
    ui::set_text(this->facts, known);
    klog::verbose("downloads", "time spent shown: {}, {}", download::shares_text(spent), download::slow_name(slow));
}
