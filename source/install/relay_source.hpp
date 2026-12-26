// A package read from one supply at a time, which goes on from another one at the very byte where the first failed,
// without the install noticing: a compressed content, which cannot be taken up once the install stops, goes on too.
// A supply is whoever has the very file (its SHA-256 and its size): a server today; nothing here knows what it is, so
// that a mirror or a console nearby can be one.
//
// Nothing says which of two supplies gave a wrong byte until a content is whole: the installer checks each content by
// its own hash, and one that does not match is read again from its start (again()), all of it from one supply. One
// that gave a whole content that is wrong is left, and said so (Failure::wrong). One that finds by itself that a part
// is not what its server listed (Source::WRONG_BYTES) gave none of it: it is left the same way, at that byte. What has no hash of its own (the
// package's headers, a content meta, a ticket) comes whole from one supply: read() begins again when it moves.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <expected>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "install/package.hpp"

namespace install
{

struct Supply
{
    std::string             id;   // whose
    std::unique_ptr<Source> source;
    bool                    mixes = true;   // its bytes may follow another's in one content; else the content begins again
    // Who gave what is being handed on, when the source reads from more than one (install/two_sources); null: `id`.
    std::function<const std::string&()> giver = nullptr;
};

class RelaySource final : public Source
{
  public:
    // Why the supply `id` is left.
    struct Failure
    {
        std::string id, why;
        bool        wrong = false;   // a content all its own did not match its hash, or a part what its server listed
        bool        doubt = false;   // it did not fail and is not left: another one is wanted, to compare
    };
    // The supply to read from: the first (null), or after one that failed; else what to say of the read. On the thread that reads.
    using Next = std::function<std::expected<Supply, std::string>(const Failure* failed)>;
    // What each supply gave, in the order they came.
    struct Given
    {
        std::string id;
        uint64_t    bytes = 0;
        bool        wrong = false;
    };

    RelaySource(uint64_t size, Next next);

    uint64_t size() const override { return total; }
    Done     read(uint64_t offset, uint8_t* out, size_t n) override;
    Done     stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override;
    bool     again(uint64_t offset, uint64_t length, bool blame = true) override;
    void     compared(bool same) override;

    const std::vector<Given>& given() const { return gave; }

  private:
    struct Span
    {
        uint64_t    from, to;
        std::string id;
    };
    Done   open(const Failure* failed);
    Done   leave(const Failure& failed);
    Given& note_of(const std::string& id);
    void   note(uint64_t offset, uint64_t n);
    void   forget(uint64_t from, uint64_t to);
    // Who gave all that was read of [from, to), from its start on: what is wrong may show before its end.
    std::optional<std::string> only_giver(uint64_t from, uint64_t to) const;

    const uint64_t                               total;
    const Next                                   next;
    std::optional<Supply>                        now;
    std::optional<Supply>                        doubted;  // the one read until then, while another one's bytes are compared with its own
    std::vector<Given>                           gave;
    std::vector<Span>                            spans;    // of the contents not known to be right
    std::optional<std::pair<uint64_t, uint64_t>> alone;    // from, to: read from one supply from its start to its end
    bool                                         begin_again = false;
    std::map<uint64_t, int>                      tries;    // again(), by offset
};

}   // namespace install
