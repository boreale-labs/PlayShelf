// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/relay_source.hpp"

#include <algorithm>
#include <utility>

#include "util/klog.hpp"

namespace install
{
namespace
{
constexpr int MOST_AGAIN = 8;   // of a content, whoever it comes from
}   // namespace

RelaySource::RelaySource(uint64_t size, Next n) : total(size), next(std::move(n)) {}

// The first supply, or the one after `failed`.
Done RelaySource::open(const Failure* failed)
{
    auto got = next(failed);
    if (!got) {
        klog::info("install", "relay: no supply left: {}", got.error());
        return fail(got.error());
    }
    if (failed) klog::info("install", "relay: from {} to {}: {}", failed->id, got->id, failed->why);
    else klog::debug("install", "relay: reading from {}", got->id);
    now = std::move(*got);
    return {};
}

// The one read until now failed: the next one. It is wrong when what it gave is, unless it is asked again by other means.
Done RelaySource::leave(const Failure& failed)
{
    now.reset();   // its connections closed first
    const Done opened = open(&failed);
    if (failed.wrong && (!opened || now->id != failed.id)) {
        klog::warn("install", "relay: a part of what {} has is not what its server listed", failed.id);
        note_of(failed.id).wrong = true;
    }
    return opened;
}

RelaySource::Given& RelaySource::note_of(const std::string& id)
{
    const auto it = std::ranges::find(gave, id, &Given::id);
    return it != gave.end() ? *it : gave.emplace_back(Given{ id });
}

void RelaySource::note(uint64_t offset, uint64_t n)
{
    const std::string& id = now->giver ? now->giver() : now->id;
    note_of(id).bytes += n;
    if (!spans.empty() && spans.back().to == offset && spans.back().id == id) spans.back().to += n;
    else spans.push_back({ offset, offset + n, id });
}

void RelaySource::forget(uint64_t from, uint64_t to)
{
    std::erase_if(spans, [&](const Span& s) { return s.from < to && from < s.to; });
}

std::optional<std::string> RelaySource::only_giver(uint64_t from, uint64_t to) const
{
    uint64_t    at = from;
    std::string id;
    for (const Span& s : spans) {
        if (s.from >= to || s.to <= from) continue;
        if (std::max(s.from, from) != at || (!id.empty() && s.id != id)) return std::nullopt;
        id = s.id;
        at = s.to;
    }
    if (id.empty()) return std::nullopt;
    return id;
}

Done RelaySource::stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink)
{
    if (offset > total || length > total - offset) {
        klog::warn("install", "relay: a read past the end: {} + {} of {}", offset, length, total);
        return fail("a read past the end of the package");
    }
    forget(offset, offset + length);
    if (alone && (offset < alone->first || offset + length > alone->second)) alone.reset();
    const uint64_t begun = offset, end = offset + length;
    while (offset < end) {
        if (!now)
            if (const Done opened = open(nullptr); !opened) return opened;
        bool       refused = false;
        now->source->alone(alone.has_value());
        const Done done = now->source->stream(offset, end - offset, [&](const uint8_t* data, size_t n) {
            note(offset, n);
            offset += n;
            refused = !sink(data, n);
            return !refused;
        });
        if (done) return {};
        if (refused || done.error() == "stopped" || done.error() == "cancelled") return done;
        if (offset == end) return {};   // failed after its last byte
        const Failure failed{ now->id, done.error(), done.error() == WRONG_BYTES };
        klog::debug("install", "relay: {} failed at {}, {} bytes to go: {}", failed.id, offset, end - offset, failed.why);
        if (const Done opened = this->leave(failed); !opened) return opened;
        const uint64_t from = alone ? alone->first : begun;
        if ((alone || !now->mixes) && offset > from) {
            klog::info("install", "relay: the content at {} was read from {} alone, it begins again", from, failed.id);
            begin_again = true;
            return fail(FROM_ITS_START);
        }
    }
    return {};
}

Done RelaySource::read(uint64_t offset, uint8_t* out, size_t n)
{
    if (offset > total || n > total - offset) {
        klog::warn("install", "relay: a read past the end: {} + {} of {}", offset, n, total);
        return fail("a read past the end of the package");
    }
    for (;;) {
        if (!now)
            if (const Done opened = open(nullptr); !opened) return opened;
        const Done done = now->source->read(offset, out, n);
        if (done) {
            forget(offset, offset + n);
            note_of(now->id).bytes += n;
            spans.push_back({ offset, offset + n, now->id });
            return done;
        }
        if (done.error() == "stopped" || done.error() == "cancelled") return done;
        const Failure failed{ now->id, done.error(), done.error() == WRONG_BYTES };
        if (doubted) {
            if (failed.wrong) note_of(failed.id).wrong = true;
            klog::info("install", "relay: {} cannot be compared with, back to {}: {}", failed.id, doubted->id, failed.why);
            now = std::exchange(doubted, std::nullopt);
            continue;
        }
        if (const Done opened = this->leave(failed); !opened) return opened;
    }
}

bool RelaySource::again(uint64_t offset, uint64_t length, bool blame)
{
    const uint64_t end = offset + length;
    if (++tries[offset] > MOST_AGAIN) {
        klog::warn("install", "relay: the content at {} read {} times already", offset, MOST_AGAIN);
        return false;
    }
    const auto giver = only_giver(offset, end);
    forget(offset, end);
    alone.emplace(offset, end);
    if (std::exchange(begin_again, false)) return true;
    if (!giver) {
        klog::info("install", "relay: the content at {} came from several, read again from one alone", offset);
        return true;
    }
    if (blame) {
        note_of(*giver).wrong = true;
        klog::warn("install", "relay: the content at {}, all from {}, does not match its hash", offset, *giver);
    }
    const Failure failed{ *giver, "sha-256 differs", blame, !blame };
    auto kept = std::exchange(now, std::nullopt);
    if (open(&failed)) {
        if (blame) doubted.reset();
        else if (!doubted) doubted = std::move(kept);
        return true;
    }
    now = std::move(kept);   // nobody else: the one that has it goes on
    return false;
}

void RelaySource::compared(bool same)
{
    if (!doubted) return;
    const std::string id = doubted->id;
    if (same) {
        klog::debug("install", "relay: {} gave the same, back to {}", now ? now->id : "", id);
        now = std::exchange(doubted, std::nullopt);
        return;
    }
    klog::warn("install", "relay: what {} gave is wrong", id);
    doubted.reset();
    note_of(id).wrong = true;
    const Failure failed{ id, "sha-256 differs", true };
    auto kept = std::exchange(now, std::nullopt);
    if (!open(&failed)) now = std::move(kept);
}

}   // namespace install
