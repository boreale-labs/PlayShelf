// time_spent — where the time of a download goes, and what holds it back:
// waiting for bytes, working on them (decrypting, decompressing, checking),
// writing them. Measured on the way by what does each (lantern_app/range_source,
// install/installer), two readings of the clock around a slice or a write; put
// together by action/download_job.
//
// What it says is no more than what was seen. Waiting for bytes is measured;
// whether the network or the server is behind is not, unless the server says so
// itself with its bytes (Lantern-Pace, § 6.7): `Server` and `Signal`
// are deductions, and shown as such. A cause is named only once there is
// enough to go by and one takes most of the time (the thresholds are those of
// Lantern's SPEC.md § 5.10, L-5.10-60 and L-5.10-62).
//
// Plain C++ for the host tests (tests/time_spent).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace download
{

// Seconds of one download, without those it was paused, or asked to wait by
// the server, or between two tries.
struct TimeSpent
{
    uint64_t bytes = 0;        // read from the server
    double   answer = 0;       // waiting for the first byte of a request
    double   arriving = 0;     // waiting for the rest of its bytes
    // Of these two, the time after the server said that it limits its bytes, that
    // it is busy, or that it fetches them from a slower place.
    double   limited = 0, busy = 0, cold = 0;
    double   processing = 0;   // decrypting, decompressing, checking
    double   writing = 0;      // to the storage installed to
    double   other = 0;        // none of these (a file fetched ahead read, records set)

    double     network() const { return answer + arriving; }
    double     total() const { return network() + processing + writing + other; }
    // Bytes a second over all of it, 0 when nothing was measured.
    double     rate() const { return total() > 0 ? (double)bytes / total() : 0; }
    TimeSpent& operator+=(const TimeSpent& more);
};

// What a server said last of the bytes it sends.
struct Said
{
    enum class On : uint8_t { Server, Account, Console };

    bool    limited = false;   // the rest is about a limit
    On      on = On::Server;   // whose limit it is
    int64_t ends = 0;          // when it ends (seconds since 1970), 0 when it does not say
};

enum class Link : uint8_t { Unknown, Wifi, Wired };

// The console's link, looked at from time to time while a download runs.
class LinkSeen
{
  public:
    static constexpr int MOST_BARS = 3;

    void               saw(Link link, int bars);
    // Unknown when it never was known, or changed on the way.
    Link               link() const;
    // The usual strength of the Wi-Fi, 0 to MOST_BARS: the median, the lower
    // of the two in the middle; nothing by cable.
    std::optional<int> bars() const;
    LinkSeen&          operator+=(const LinkSeen& more);

  private:
    std::array<uint32_t, MOST_BARS + 1> wifi{};   // how many times each strength was seen
    uint32_t                            wired = 0;
};

constexpr uint64_t ENOUGH_BYTES = 200'000'000;
constexpr double   ENOUGH_SECONDS = 60;
constexpr double   MOST_OF_IT = 0.7;       // of the time: a cause takes that much
constexpr double   LONG_ANSWERS = 0.5;     // of the waiting, before a first byte: probably the server
constexpr int      WEAK_BARS = 1;          // or fewer: probably the signal
// Shown from then on, before there is enough to name a cause.
constexpr double   SHOWN_SECONDS = 5;

enum class Slow : uint8_t
{
    Early,        // not enough to go by
    Nothing,      // no cause takes most of the time
    Network,      // waiting for bytes: the network or the server, not known which
    Signal,       // the same, on a weak Wi-Fi: probably that
    Server,       // the same, mostly for its answers: probably that
    Limited,      // its server says it limits its speed
    Busy,         // ... that others download too
    Cold,         // ... that it fetches the bytes from a slower place first
    Processing,
    Storage,
};

Slow slowed_by(const TimeSpent& spent, const LinkSeen& link);

const char* slow_name(Slow slow);   // "network"…, for the log and the texts' keys
const char* link_name(Link link);

// "network 82 % (answers 10 %), processing 9 %, writing 8 %, other 1 %", for the log.
std::string shares_text(const TimeSpent& spent);

}   // namespace download
