// split_stream — a range of a package fetched over several connections at
// once and handed on in order: the range cut into CHUNK pieces, each taken
// by the next free connection (at most `connections` pieces held at once,
// the one handed on included); the first piece's bytes are handed on as they
// arrive, the others kept until their turn. For a server that serves each
// connection slowly: the install still sees one stream, its checkpoints and
// its pause unchanged.
//
// Plain C++ (std::thread) for the host tests (tests/split_stream).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <span>
#include <string>

#include "install/bytes.hpp"

namespace install
{

constexpr uint64_t SPLIT_CHUNK = 4u << 20;
constexpr uint64_t SPLIT_LEAST = 2u << 20;   // pieces are not made smaller than this for want of memory
constexpr int      MAX_CONNECTIONS = 8;

// One request: `length` bytes at `offset` given to `sink` as they arrive;
// why not when it fails or `stop` is set meanwhile.
using RangeFetch = std::function<Done(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink,
                                      const std::atomic<bool>* stop)>;

// `length` bytes at `offset`, over `connections` (1 to MAX_CONNECTIONS; a
// range of less than two chunks takes one), to `sink` in order. Why not when
// a request failed (its why), `sink` refused ("stopped") or `cancel` was set
// ("cancelled"); every request is stopped and waited for first.
Done split_stream(uint64_t offset, uint64_t length, int connections, const RangeFetch& fetch,
                  const std::function<bool(const uint8_t*, size_t)>& sink, const std::atomic<bool>* cancel = nullptr,
                  uint64_t chunk = SPLIT_CHUNK);

// One piece: `out` filled from `offset`, `filled(bytes)` told as they come
// (counted from the piece's start; what it was told is not written again: it
// may be with the sink), false to give up.
using RangeFill = std::function<Done(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t bytes)>& filled,
                                     const std::atomic<bool>* stop)>;

// What a caller that chooses who brings each piece also wants (install/two_sources).
struct SplitMore
{
    int                              held = 0;           // the pieces held at most, when more than the connections: as many buffers
    std::function<void(uint64_t at)> waits = nullptr;    // now and then while the sink waits for the piece at that offset; under a lock
    std::function<void()>            ending = nullptr;   // the requests still under way are of no use, and are about to be waited for
};

// The same, each request writing straight into its piece: `connections`
// buffers of `chunk` bytes in all, had before the first request (when the
// memory is short, smaller pieces down to SPLIT_LEAST, then fewer
// connections). Over one connection the pieces are asked one by one, on the
// caller's thread, their bytes handed on as they arrive too. `next_size`, when
// given, says the size of the piece that begins at an offset as it is taken (1 to
// `chunk`; called under a lock, on any of the threads).
Done split_fill(uint64_t offset, uint64_t length, int connections, const RangeFill& fill,
                const std::function<bool(const uint8_t*, size_t)>& sink, const std::atomic<bool>* cancel = nullptr,
                uint64_t chunk = SPLIT_CHUNK, const std::function<uint64_t(uint64_t at)>& next_size = nullptr,
                const SplitMore& more = {});

}   // namespace install
