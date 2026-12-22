// The HTTPS a console serves its files over (SPEC.md 19.6). Its certificate
// is its own, signed by nobody: what the other consoles trust is the
// fingerprint of its key (SHA-256 of the SubjectPublicKeyInfo), which the
// discovery reply announces and the Preferences show. The key is made once
// and kept (peer_book, sealed); the certificate around it is made again at
// each start, so the fingerprint never moves (L-19.6-9).
//
// mbedTLS, on the console and on a desktop that has it (PLAYSHELF_PEER_TLS);
// elsewhere available() is false and a console serves plain HTTP, which the
// others ask about each time they have not pinned it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <memory>
#include <string>

#include <lantern/device_key.hpp>
#include <lantern/sha256.hpp>

namespace lantern_app
{

class PeerTls
{
  public:
    // One client's connection. Every call gives up at its timeout.
    class Link
    {
      public:
        Link()                       = default;
        Link(const Link&)            = delete;
        Link& operator=(const Link&) = delete;
        virtual ~Link()              = default;
        // Bytes read, 0 when the client closed or the time is up.
        virtual size_t read(char* out, size_t size, int timeout_ms) = 0;
        virtual bool   write(const char* data, size_t size, int timeout_ms) = 0;
    };

    static bool available();
    // A new private key (DER, in hex), "" when it could not be made.
    static std::string new_key(lantern::RandomSource& random);
    // The certificate around `key_hex`, null when the key cannot be used.
    // `random` outlives it.
    static std::shared_ptr<PeerTls> open(const std::string& key_hex, lantern::RandomSource& random);

    virtual ~PeerTls()                 = default;
    PeerTls(const PeerTls&)            = delete;
    PeerTls& operator=(const PeerTls&) = delete;

    // The fingerprint the other consoles see.
    virtual const lantern::Digest& spki() const = 0;
    // The handshake on an accepted connection, null when it fails or takes
    // longer than `timeout_ms` in all. `fd` stays the caller's to close.
    virtual std::unique_ptr<Link> accept(int fd, int timeout_ms) = 0;

  protected:
    PeerTls() = default;
};

}   // namespace lantern_app
