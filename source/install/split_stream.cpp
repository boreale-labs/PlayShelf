// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/split_stream.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <map>
#include <mutex>
#include <new>
#include <system_error>
#include <thread>
#include <vector>

#include "util/klog.hpp"

namespace install
{
namespace
{
// A piece taken by a connection: its bytes as they arrive.
struct Piece
{
    std::vector<uint8_t> data;   // at least `size`: a buffer goes from piece to piece
    uint64_t             at = 0;   // from the range's start
    size_t               size = 0, filled = 0;
    bool                 done = false;
};

// What the connections and the caller share, under `lock`.
struct Shared
{
    std::mutex                lock;
    std::condition_variable   moved;
    std::map<uint64_t, Piece> held;     // the pieces taken and not handed on yet
    std::vector<std::vector<uint8_t>> spare;   // the buffers of none
    uint64_t                  next = 0;      // the next piece to take
    uint64_t                  taken = 0;     // the bytes of those taken
    uint64_t                  handed = 0;    // the piece being handed on
    std::atomic<bool>         stop{false};
    bool                      failed = false;
    std::string               error;
};

// The size of slices handed to the sink: its progress and its pause checked
// that often.
constexpr size_t SLICE = 256u << 10;

std::string why_of(const Done& got)
{
    return !got && !got.error().empty() ? got.error() : "the range came out short";
}

// The next piece's bytes: what `next_size` says, within a buffer and what is left.
size_t size_of_next(uint64_t chunk, uint64_t at, uint64_t left, const std::function<uint64_t(uint64_t)>& next_size)
{
    const uint64_t wanted = next_size ? std::clamp<uint64_t>(next_size(at), 1, chunk) : chunk;
    return (size_t)std::min(wanted, left);
}

// One piece after the other, on this thread, in one buffer: handed on a slice
// at a time as it fills, so that a slow connection still shows its progress
// and a pause or a cut loses less than a slice.
Done one_by_one(uint64_t offset, uint64_t length, const RangeFill& fill,
                const std::function<bool(const uint8_t*, size_t)>& sink, const std::atomic<bool>* cancel,
                std::vector<uint8_t>& buffer, const std::function<uint64_t(uint64_t)>& next_size)
{
    for (uint64_t at = 0; at < length;) {
        const size_t n = size_of_next(buffer.size(), offset + at, length - at, next_size);
        if (cancel && *cancel) return fail("cancelled");
        size_t       sent = 0;
        bool         refused = false;
        // What came and was not handed on: whole slices, or all of it (`last`).
        const auto hand_on = [&](size_t filled, bool last) {
            while (!refused && sent < filled && (last || filled - sent >= SLICE)) {
                const size_t some = std::min(SLICE, filled - sent);
                refused = !sink(buffer.data() + sent, some);
                sent += some;
            }
            return !refused;
        };
        const Done got = fill(offset + at, { buffer.data(), n }, [&](size_t filled) { return hand_on(std::min(filled, n), false); }, cancel);
        if (refused) return fail("stopped");
        if (cancel && *cancel) return fail("cancelled");
        if (!got) return fail(why_of(got));
        if (!hand_on(n, true)) return fail("stopped");
        at += n;
    }
    return {};
}
}   // namespace

Done split_stream(uint64_t offset, uint64_t length, int connections, const RangeFetch& fetch,
                  const std::function<bool(const uint8_t*, size_t)>& sink, const std::atomic<bool>* cancel, uint64_t chunk)
{
    if (!length) {
        klog::verbose("download", "split stream: nothing to fetch");
        return {};
    }
    if (!chunk) chunk = SPLIT_CHUNK;
    if (connections <= 1 || length <= chunk) {
        klog::debug("download", "split stream: {} bytes at {} in one request", length, offset);
        return fetch(offset, length, sink, cancel);
    }
    const RangeFill fill = [&fetch](uint64_t at, std::span<uint8_t> out, const std::function<bool(size_t)>& told,
                                    const std::atomic<bool>* stop) -> Done {
        size_t     filled = 0;
        const Done got = fetch(
            at, out.size(),
            [&](const uint8_t* data, size_t n) {
                if (n > out.size() - filled) return false;
                std::memcpy(out.data() + filled, data, n);
                filled += n;
                return told(filled);
            },
            stop);
        if (got && filled != out.size()) return fail("the range came out short");
        return got;
    };
    return split_fill(offset, length, connections, fill, sink, cancel, chunk);
}

Done split_fill(uint64_t offset, uint64_t length, int connections, const RangeFill& fill,
                const std::function<bool(const uint8_t*, size_t)>& sink, const std::atomic<bool>* cancel, uint64_t chunk,
                const std::function<uint64_t(uint64_t)>& next_size, const SplitMore& more)
{
    if (!length) return {};
    if (!chunk) chunk = SPLIT_CHUNK;
    const int asked = std::clamp(connections, 1, MAX_CONNECTIONS);

    // Every buffer is had before anything is asked: with less memory than
    // the connections want, the pieces are smaller, then there are fewer of them.
    Shared   s;
    uint64_t held = 0;   // the pieces at once, the one handed on included: as many as there are buffers
    for (;;) {
        // No more of them than there are pieces to take.
        const uint64_t least = size_of_next(chunk, offset, length, next_size);
        connections = (int)std::min<uint64_t>((uint64_t)asked, (length + least - 1) / least);
        held = std::min(std::max<uint64_t>((uint64_t)connections, (uint64_t)std::max(0, more.held)), (length + least - 1) / least);
        try {
            s.spare.reserve((size_t)held);
            for (uint64_t k = 0; k < held; k++) s.spare.emplace_back((size_t)std::min(chunk, length));
            break;
        } catch (const std::bad_alloc&) {
            if (chunk > SPLIT_LEAST) {
                klog::warn("download", "split stream: no memory for {} pieces of {} bytes, smaller ones", connections, chunk);
                s.spare.clear();
                chunk = std::max(SPLIT_LEAST, chunk / 2);
                continue;
            }
            if (s.spare.empty()) return fail("not enough memory for the download");
            klog::warn("download", "split stream: memory for {} of {} pieces", s.spare.size(), held);
            held = s.spare.size();
            connections = (int)std::min<uint64_t>((uint64_t)connections, held);
            break;
        }
    }
    if (connections == 1) {
        klog::debug("download", "split stream: {} bytes at {}, pieces of {} at most one by one", length, offset, chunk);
        return one_by_one(offset, length, fill, sink, cancel, s.spare.front(), next_size);
    }
    const auto started = std::chrono::steady_clock::now();
    klog::debug("download", "split stream: {} bytes at {} in pieces of {} at most over {} connections", length, offset,
                chunk, connections);

    auto   worker = [&]() {
        for (;;) {
            uint64_t i = 0;
            Piece*   p = nullptr;
            {
                std::unique_lock<std::mutex> l(s.lock);
                s.moved.wait(l, [&]() { return s.stop || s.taken >= length || s.next < s.handed + held; });
                if (s.stop || s.taken >= length) return;
                i = s.next++;
                p = &s.held[i];
                p->data = std::move(s.spare.back());
                s.spare.pop_back();
                p->at = s.taken;
                p->size = size_of_next(chunk, offset + s.taken, length - s.taken, next_size);
                s.taken += p->size;
            }
            const Done got = fill(
                offset + p->at, { p->data.data(), p->size },
                [&](size_t filled) {
                    {
                        const std::lock_guard<std::mutex> g(s.lock);
                        p->filled = std::clamp(filled, p->filled, p->size);
                    }
                    s.moved.notify_all();
                    return !s.stop;
                },
                &s.stop);
            {
                const std::lock_guard<std::mutex> g(s.lock);
                if (got) {
                    p->filled = p->size;
                    p->done = true;
                    klog::verbose("download", "split stream: piece {} complete ({} bytes)", i, p->size);
                } else if (!s.stop) {
                    klog::warn("download", "split stream: piece {} failed after {} of {} bytes: {}", i, p->filled,
                               p->size, why_of(got));
                    s.failed = true;
                    s.error = why_of(got);
                    s.stop = true;
                }
            }
            s.moved.notify_all();
        }
    };
    std::vector<std::thread> threads;
    threads.reserve((size_t)connections);
    try {
        for (int k = 0; k < connections; k++) threads.emplace_back(worker);
    } catch (const std::system_error& e) {
        klog::warn("download", "split stream: {} of {} threads ({})", threads.size(), connections, e.what());
        if (threads.empty()) return one_by_one(offset, length, fill, sink, cancel, s.spare.front(), next_size);
    }

    std::string mine;
    bool        ok = true;
    size_t      sent = 0;    // of the piece handed on
    uint64_t    given = 0;   // the pieces before it
    while (ok) {
        const uint8_t* from = nullptr;
        size_t         n = 0;
        bool           last = false;
        {
            std::unique_lock<std::mutex> l(s.lock);
            if (given >= length) break;
            const uint64_t d = s.handed;
            auto           ready = [&]() {
                const auto it = s.held.find(d);
                return s.failed || (it != s.held.end() && (it->second.filled > sent || it->second.done));
            };
            // Woken by the connections, and now and then for the cancel.
            while (!ready() && !(cancel && *cancel)) {
                if (const auto it = s.held.find(d); more.waits && it != s.held.end()) more.waits(offset + it->second.at);
                s.moved.wait_for(l, std::chrono::milliseconds(100));
            }
            if (cancel && *cancel) {
                klog::info("download", "split stream cancelled at {} of {} bytes", given + sent, length);
                mine = "cancelled";
                ok = false;
                break;
            }
            if (s.failed) {
                ok = false;
                break;
            }
            Piece& p = s.held[d];
            from = p.data.data() + sent;
            n = p.filled - sent;
            last = p.done;
        }
        // The bytes up to `filled` are written: handed on without the lock.
        for (size_t at = 0; ok && at < n; at += SLICE)
            if (!sink(from + at, std::min(SLICE, n - at))) {
                klog::debug("download", "split stream: the sink stopped it at {} of {} bytes", given + sent + at, length);
                mine = "stopped";
                ok = false;
            }
        sent += n;
        if (ok && last) {
            {
                const std::lock_guard<std::mutex> g(s.lock);
                const auto it = s.held.find(s.handed);
                s.spare.push_back(std::move(it->second.data));
                given += it->second.size;
                s.held.erase(it);
                s.handed++;
            }
            sent = 0;
            s.moved.notify_all();
        }
    }
    {
        const std::lock_guard<std::mutex> g(s.lock);
        s.stop = true;
    }
    s.moved.notify_all();
    if (more.ending) more.ending();
    for (std::thread& t : threads) t.join();
    const long long ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    if (!ok) {
        klog::debug("download", "split stream ended after {} ms: {}", ms, s.failed ? s.error : mine);
        return fail(s.failed ? s.error : mine);
    }
    klog::debug("download", "split stream done: {} bytes in {} ms", length, ms);
    return {};
}

}   // namespace install
