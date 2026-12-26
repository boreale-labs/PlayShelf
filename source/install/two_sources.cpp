// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/two_sources.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

#include "util/klog.hpp"

namespace install
{
namespace
{
double seconds(std::chrono::steady_clock::duration d) { return std::chrono::duration<double>(d).count(); }
}   // namespace

TwoSources::TwoSources(std::string id, std::unique_ptr<LaneSource> first, Options o) : options(std::move(o))
{
    giving = main.id = std::move(id);
    main.source = std::move(first);
}

TwoSources::~TwoSources()
{
    if (looker.joinable()) looker.join();
}

double TwoSources::streamed() const { return ran + (begun ? seconds(Clock::now() - *begun) : 0); }

// Whether this content is read piece by piece, for another server to have some.
bool TwoSources::worth(uint64_t length)
{
    border = main.source->border();
    if (by_one || !border || main.source->size() < options.least_file || length < 2 * border) return false;
    if (main.source->connections() < 2 || main.source->room() / border < 2) return false;
    {
        const std::lock_guard g(lock);
        if (live() || looking) return true;
        if (none) return false;
    }
    return options.open && options.may && options.may();
}

Done TwoSources::stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink)
{
    if (!this->worth(length)) {
        giving = main.id;
        return main.source->stream(offset, length, sink);
    }
    {
        const std::lock_guard g(lock);
        gave.clear();
        content_end = offset + length;
        begun = Clock::now();
    }
    uint64_t   at = offset;
    const Done done = main.source->stream_by(
        offset, length,
        [&](const uint8_t* data, size_t n) {
            {
                const std::lock_guard g(lock);
                gave.erase(gave.begin(), gave.lower_bound(std::max(offset, at / border * border)));
                if (!gave.empty()) giving = gave.begin()->second;
            }
            at += n;
            return sink(data, n);
        },
        [this](uint64_t from, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop) {
            return this->bring(from, out, told, stop);
        },
        { .held = (int)std::min<uint64_t>(main.source->room() / border, 64),
          .waits = [this](uint64_t piece) { this->late(piece); },
          .ending = [this]() {
              const std::lock_guard g(lock);
              for (auto& [from, piece] : asked) piece->quit = true;
          } });
    const std::lock_guard g(lock);
    ran = this->streamed();
    begun.reset();
    return done;
}

// One piece, from the server that would have it first; from the other one when that one fails or is late.
Done TwoSources::bring(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop)
{
    const auto from = [&](const std::string& id) {
        const std::lock_guard g(lock);
        gave[offset] = id;
    };
    if (offset % border || (out.size() != border && offset + out.size() != this->size())) {   // a part of one, at an end of the content
        from(main.id);
        return main.source->piece(offset, out, told, stop);
    }
    bool  taken = false;
    Lane* lane = nullptr;
    for (;;) {
        const auto piece = std::make_shared<Asked>();
        {
            const std::lock_guard g(lock);
            if (!lane) lane = &this->next_lane();
            piece->lane = lane;
            piece->since = Clock::now();
            piece->beside = ++lane->busy;
            piece->taken = taken;
            asked[offset] = piece;
        }
        if (*stop) piece->quit = true;   // before or after ending() went through them
        const Done done = lane->source->piece(offset, out, [&](size_t n) {
            from(lane->id);
            return told(n);
        }, &piece->quit);
        std::vector<std::function<void()>> say_now;
        Lane*                              then = nullptr;   // who is asked for it now
        {
            const std::lock_guard g(lock);
            const bool            in_time = done || *stop || !piece->quit;
            asked.erase(offset);
            if (done || !in_time) this->measured(*lane, *piece, done.has_value());
            lane->busy--;
            if (done) {
                bytes += out.size();
                marks.push_back({ this->streamed(), bytes, main.source->spent() });
                if (lane != &main && lane->came == 1) marks.clear();   // the pace of the two begins here
                this->judge();
            }
            else if (!in_time) {
                klog::debug("install", "two sources: the piece at {} is late from {}, asked elsewhere", offset, lane->id);
                this->judge();
                then = this->other_than(*lane);
                if (!then) then = &main;
            }
            else if (!*stop && lane != &main) {
                if (!lane->gone) this->drop(Said::Failed, done.error());
                then = &main;
            }
            say_now.swap(to_say);
        }
        for (const auto& tell : say_now) tell();
        if (!then) return done;
        lane = then;
        taken = true;
    }
}

TwoSources::Lane* TwoSources::other_than(const Lane& lane)
{
    if (&lane != &main) return &main;
    return this->live() ? second.get() : nullptr;
}

TwoSources::Lane& TwoSources::next_lane()
{
    if (!this->live()) return main;
    if (!second->came) return second->busy ? main : *second;   // one piece, to see
    for (Lane* lane : { second.get(), &main })
        if (lane->back) return Clock::now() >= *lane->back && !lane->busy ? *lane : *this->other_than(*lane);
    // The one that would have it first, both sharing what they give among the pieces asked of them
    const double first = (main.busy + 1) / main.rate, other = (second->busy + 1) / second->rate;
    return other < first ? *second : main;
}

// What a piece says of its server's pace: `whole`, or not had in the time it was given. Before it is counted off.
void TwoSources::measured(Lane& lane, const Asked& piece, bool whole)
{
    const double took = std::max(1e-6, seconds(Clock::now() - piece.since));
    const double now = (double)border * (piece.beside + lane.busy) / 2 / took;
    const bool   again = lane.back && Clock::now() >= *lane.back;
    if (whole) {
        lane.rate = lane.came && !again ? (lane.rate + now) / 2 : now;
        lane.came++;
    }
    else lane.rate = lane.rate > 0 ? std::min(lane.rate, now) : now;
    if (again) lane.back.reset();
    const Lane* other = this->other_than(lane);
    if (lane.back || !other || other->rate <= 0 || (whole && lane.came < 2) || lane.rate * options.slower > other->rate) return;
    lane.rests = lane.rests > 0 ? lane.rests * 2 : options.rest;
    lane.back = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(lane.rests));
    klog::info("install", "two sources: {} gives {:.1f} MB/s and {} {:.1f}, it is left in case for {:.0f} s", lane.id, lane.rate / 1e6, other->id,
               other->rate / 1e6, lane.rests);
}

// The install waits for the piece at `at`: taken from a server that is late with it, once.
void TwoSources::late(uint64_t at)
{
    const std::lock_guard g(lock);
    const auto            it = asked.find(at);
    if (it == asked.end() || it->second->taken || it->second->quit) return;
    const Lane* other = this->other_than(*it->second->lane);
    if (!other || !other->came) return;
    const double again = (double)border * (other->busy + 1) / other->rate;
    if (seconds(Clock::now() - it->second->since) > 1.5 * again + options.grace) it->second->quit = true;
}

// Whether it is time to try another server, or what the one tried is worth.
void TwoSources::judge()
{
    if (this->live() && !kept && second->back) {
        this->drop(Said::NoFaster, "");
        return;
    }
    if (this->live() && !second->came) return;   // the marks are of before
    // Pieces asked together tend to come together: only as many for each connection say the pace.
    const size_t each = (size_t)std::max(1, main.source->connections());
    size_t       of = std::max((size_t)options.pieces, 1uz);
    of = (of + each - 1) / each * each;
    while (marks.size() > of && marks.back().at - marks[marks.size() - 1 - of].at < options.settle) of += each;
    if (marks.size() <= of) return;
    marks.erase(marks.begin(), marks.end() - (std::ptrdiff_t)of - 1);
    const Mark & a = marks.front(), &b = marks.back();
    const double now = (double)(b.bytes - a.bytes) / (b.at - a.at);
    if (this->live()) {
        if (kept) return;
        klog::info("install", "two sources: {:.1f} MB/s with {} beside {}, {:.1f} without", now / 1e6, second->id, main.id, pace.value_or(0) / 1e6);
        if (now < pace.value_or(0) * options.gain) return this->drop(Said::NoFaster, "");
        kept = true;
        this->say(second->id, Said::Kept);
        return;
    }
    pace = now;
    if (looking || none || (second && second->busy)) return;
    const double network = b.spent.network - a.spent.network, install = b.spent.install - a.spent.install;
    if (network <= install) return;   // the console is what is slow
    uint64_t at = 0;
    for (const auto& [from, who] : gave) at = std::max(at, from);
    if (at + options.least_left > content_end) return;
    this->look_for_one();
}

void TwoSources::look_for_one()
{
    if (looker.joinable()) looker.join();   // it is done with
    looking = true;
    klog::debug("install", "two sources: {:.1f} MB/s from {} alone, another one is looked for", pace.value_or(0) / 1e6, main.id);
    try {
        looker = std::thread([this, before = std::shared_ptr<Lane>(std::move(second))]() mutable {
            before.reset();   // its connections closed first
            auto                  found = options.stop && *options.stop ? std::nullopt : options.open();
            const std::lock_guard g(lock);
            looking = false;
            if (!found) {
                none = true;
                return;
            }
            second = std::make_unique<Lane>();
            second->id = std::move(found->id);
            second->source = std::move(found->source);
            kept = false;
            klog::info("install", "two sources: {} is tried beside {}", second->id, main.id);
        });
    } catch (const std::system_error& e) {
        klog::warn("install", "two sources: no thread to open another one: {}", e.what());
        looking = false;
        none = true;
    }
}

// The second one is asked nothing more; the pieces it has are let come.
void TwoSources::drop(Said how, const std::string& why)
{
    second->gone = true;
    kept = false;
    main.back.reset();
    marks.clear();
    klog::info("install", "two sources: {} alone again{}{}", main.id, why.empty() ? ", it goes as fast" : ": ", why);
    this->say(second->id, how, why);
}

void TwoSources::say(const std::string& id, Said how, const std::string& why)
{
    if (options.told) to_say.push_back([this, id, how, why]() { options.told(id, how, why); });
}

}   // namespace install
