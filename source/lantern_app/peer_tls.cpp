// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/peer_tls.hpp"

#include "util/klog.hpp"

#ifdef PLAYSHELF_PEER_TLS

#include <cerrno>
#include <chrono>
#include <cstdint>
#include <vector>

#include <poll.h>
#include <sys/socket.h>

#include <mbedtls/ecp.h>
#include <mbedtls/pk.h>
#include <mbedtls/ssl.h>
#include <mbedtls/version.h>
#include <mbedtls/x509_crt.h>

#include <lantern/tls.hpp>

namespace lantern_app
{

namespace
{
using Steady = std::chrono::steady_clock;

int random_bytes(void* source, unsigned char* out, size_t size)
{
    return static_cast<lantern::RandomSource*>(source)->fill(std::span<std::uint8_t>(out, size)) ? 0 : MBEDTLS_ERR_ECP_RANDOM_FAILED;
}

struct Key
{
    mbedtls_pk_context pk;
    Key() { mbedtls_pk_init(&pk); }
    ~Key() { mbedtls_pk_free(&pk); }
    Key(const Key&)            = delete;
    Key& operator=(const Key&) = delete;
};

// A secret's bytes, wiped when done with.
struct Secret
{
    std::vector<unsigned char> bytes;
    ~Secret()
    {
        volatile unsigned char* p = this->bytes.data();
        for (size_t i = 0; i < this->bytes.size(); i++) p[i] = 0;
    }
};

bool from_hex(const std::string& hex, Secret& out)
{
    const auto nibble = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    if (hex.empty() || hex.size() % 2 != 0 || hex.size() > 2048) return false;
    out.bytes.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int hi = nibble(hex[i]), lo = nibble(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.bytes.push_back((unsigned char)(hi << 4 | lo));
    }
    return true;
}

int parse_key(Key& key, const Secret& der, [[maybe_unused]] lantern::RandomSource& random)
{
#if MBEDTLS_VERSION_NUMBER >= 0x03000000
    return mbedtls_pk_parse_key(&key.pk, der.bytes.data(), der.bytes.size(), nullptr, 0, random_bytes, &random);
#else
    return mbedtls_pk_parse_key(&key.pk, der.bytes.data(), der.bytes.size(), nullptr, 0);
#endif
}

// The certificate of the key, signed by itself (DER). Its dates are fixed:
// nobody checks them, only the key counts, and a console's clock may be wrong.
int make_certificate(Key& key, lantern::RandomSource& random, std::vector<unsigned char>& der)
{
    mbedtls_x509write_cert crt;
    mbedtls_x509write_crt_init(&crt);
    mbedtls_x509write_crt_set_version(&crt, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_subject_key(&crt, &key.pk);
    mbedtls_x509write_crt_set_issuer_key(&crt, &key.pk);
    int rc = mbedtls_x509write_crt_set_subject_name(&crt, "CN=Lantern peer");
    if (rc == 0) rc = mbedtls_x509write_crt_set_issuer_name(&crt, "CN=Lantern peer");
    if (rc == 0) rc = mbedtls_x509write_crt_set_validity(&crt, "20260101000000", "20491231235959");
#if MBEDTLS_VERSION_NUMBER >= 0x03040000
    unsigned char serial[1] = {1};
    if (rc == 0) rc = mbedtls_x509write_crt_set_serial_raw(&crt, serial, sizeof serial);
#else
    mbedtls_mpi serial;
    mbedtls_mpi_init(&serial);
    if (rc == 0) rc = mbedtls_mpi_lset(&serial, 1);
    if (rc == 0) rc = mbedtls_x509write_crt_set_serial(&crt, &serial);
    mbedtls_mpi_free(&serial);
#endif
    if (rc == 0) rc = mbedtls_x509write_crt_set_basic_constraints(&crt, 0, -1);
    if (rc == 0) {
        unsigned char buffer[2048];   // written from its end
        const int n = mbedtls_x509write_crt_der(&crt, buffer, sizeof buffer, random_bytes, &random);
        if (n > 0) der.assign(buffer + sizeof buffer - n, buffer + sizeof buffer);
        else rc = n < 0 ? n : -1;
    }
    mbedtls_x509write_crt_free(&crt);
    return rc;
}

// The socket under one connection, with the moment its present call gives up.
struct Socket
{
    int                fd = -1;
    Steady::time_point until;

    bool ready(short events) const
    {
        for (;;) {
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(this->until - Steady::now()).count();
            if (left <= 0) return false;
            pollfd    p{this->fd, events, 0};
            const int n = ::poll(&p, 1, (int)left);
            if (n > 0) return true;   // an error on it: the call that follows says it
            if (n == 0 || errno != EINTR) return false;
        }
    }
};

int socket_send(void* context, const unsigned char* data, size_t size)
{
    const Socket& s = *static_cast<Socket*>(context);
    if (!s.ready(POLLOUT)) return MBEDTLS_ERR_SSL_TIMEOUT;
    const ssize_t n = ::send(s.fd, data, size, MSG_NOSIGNAL);
    if (n >= 0) return (int)n;
    return errno == EINTR || errno == EAGAIN ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

int socket_receive(void* context, unsigned char* out, size_t size)
{
    const Socket& s = *static_cast<Socket*>(context);
    if (!s.ready(POLLIN)) return MBEDTLS_ERR_SSL_TIMEOUT;
    const ssize_t n = ::recv(s.fd, out, size, 0);
    if (n >= 0) return (int)n;
    return errno == EINTR || errno == EAGAIN ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

bool again(int rc) { return rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE; }

class TlsLink final : public PeerTls::Link
{
  public:
    explicit TlsLink(int fd)
    {
        mbedtls_ssl_init(&this->ssl_);
        this->socket_.fd = fd;
    }
    ~TlsLink() override
    {
        if (this->open_) {
            this->give(500);
            (void)mbedtls_ssl_close_notify(&this->ssl_);
        }
        mbedtls_ssl_free(&this->ssl_);
    }

    int handshake(const mbedtls_ssl_config& config, int timeout_ms)
    {
        this->give(timeout_ms);
        int rc = mbedtls_ssl_setup(&this->ssl_, &config);
        if (rc != 0) return rc;
        mbedtls_ssl_set_bio(&this->ssl_, &this->socket_, socket_send, socket_receive, nullptr);
        do rc = mbedtls_ssl_handshake(&this->ssl_);
        while (again(rc));
        this->open_ = rc == 0;
        return rc;
    }

    size_t read(char* out, size_t size, int timeout_ms) override
    {
        this->give(timeout_ms);
        int n;
        do n = mbedtls_ssl_read(&this->ssl_, reinterpret_cast<unsigned char*>(out), size);
        while (again(n));
        return n > 0 ? (size_t)n : 0;
    }

    bool write(const char* data, size_t size, int timeout_ms) override
    {
        while (size > 0) {
            this->give(timeout_ms);
            const int n = mbedtls_ssl_write(&this->ssl_, reinterpret_cast<const unsigned char*>(data), size);
            if (again(n)) continue;
            if (n <= 0) {
                this->open_ = false;   // nothing more to say on it
                return false;
            }
            data += n;
            size -= (size_t)n;
        }
        return true;
    }

  private:
    void give(int ms) { this->socket_.until = Steady::now() + std::chrono::milliseconds(ms); }

    mbedtls_ssl_context ssl_;
    Socket              socket_;
    bool                open_ = false;
};

class MbedPeerTls final : public PeerTls
{
  public:
    MbedPeerTls()
    {
        mbedtls_x509_crt_init(&this->crt_);
        mbedtls_ssl_config_init(&this->config_);
    }
    ~MbedPeerTls() override
    {
        mbedtls_ssl_config_free(&this->config_);
        mbedtls_x509_crt_free(&this->crt_);
    }

    int start(const Secret& key_der, lantern::RandomSource& random)
    {
        int rc = parse_key(this->key_, key_der, random);
        if (rc != 0) return rc;
        std::vector<unsigned char> der;
        if ((rc = make_certificate(this->key_, random, der)) != 0) return rc;
        const auto digest = lantern::spki_sha256(std::span<const std::uint8_t>(der.data(), der.size()));
        if (!digest) return MBEDTLS_ERR_X509_INVALID_FORMAT;
        this->spki_ = *digest;
        if ((rc = mbedtls_x509_crt_parse_der(&this->crt_, der.data(), der.size())) != 0) return rc;
        rc = mbedtls_ssl_config_defaults(&this->config_, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
        if (rc != 0) return rc;
        mbedtls_ssl_conf_rng(&this->config_, random_bytes, &random);
        // TLS 1.2 exactly: 2.28 has no newer one, and 3.x's 1.3 needs its PSA random source set up.
#if MBEDTLS_VERSION_NUMBER >= 0x03020000
        mbedtls_ssl_conf_min_tls_version(&this->config_, MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_max_tls_version(&this->config_, MBEDTLS_SSL_VERSION_TLS1_2);
#else
        mbedtls_ssl_conf_min_version(&this->config_, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
        mbedtls_ssl_conf_max_version(&this->config_, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
#endif
        return mbedtls_ssl_conf_own_cert(&this->config_, &this->crt_, &this->key_.pk);
    }

    const lantern::Digest& spki() const override { return this->spki_; }

    std::unique_ptr<Link> accept(int fd, int timeout_ms) override
    {
        auto      link = std::make_unique<TlsLink>(fd);
        const int rc   = link->handshake(this->config_, timeout_ms);
        if (rc != 0) {
            klog::debug("peer", "tls: handshake not completed (-0x{:x})", (unsigned)-rc);
            return nullptr;
        }
        klog::verbose("peer", "tls: handshake done");
        return link;
    }

  private:
    Key                key_;
    mbedtls_x509_crt   crt_;
    mbedtls_ssl_config config_;
    lantern::Digest    spki_{};
};
}   // namespace

bool PeerTls::available() { return true; }

std::string PeerTls::new_key(lantern::RandomSource& random)
{
    Key key;
    int rc = mbedtls_pk_setup(&key.pk, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY));
    if (rc == 0) rc = mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key.pk), random_bytes, &random);
    Secret der;
    der.bytes.resize(512);   // written from its end
    const int n = rc == 0 ? mbedtls_pk_write_key_der(&key.pk, der.bytes.data(), der.bytes.size()) : rc;
    if (n <= 0) {
        klog::warn("peer", "tls: no key could be made (-0x{:x})", (unsigned)-n);
        return {};
    }
    static constexpr char HEX[] = "0123456789abcdef";
    std::string hex;
    hex.reserve((size_t)n * 2);
    for (size_t i = der.bytes.size() - (size_t)n; i < der.bytes.size(); i++) {
        hex += HEX[der.bytes[i] >> 4];
        hex += HEX[der.bytes[i] & 15];
    }
    klog::info("peer", "tls: new key made for this console");
    return hex;
}

std::shared_ptr<PeerTls> PeerTls::open(const std::string& key_hex, lantern::RandomSource& random)
{
    Secret der;
    if (!from_hex(key_hex, der)) {
        klog::warn("peer", "tls: the key kept is not one");
        return nullptr;
    }
    auto tls = std::make_shared<MbedPeerTls>();
    if (const int rc = tls->start(der, random); rc != 0) {
        klog::warn("peer", "tls: the certificate could not be made (-0x{:x})", (unsigned)-rc);
        return nullptr;
    }
    klog::debug("peer", "tls: certificate ready, mbedTLS {}", MBEDTLS_VERSION_STRING);
    return tls;
}

}   // namespace lantern_app

#else   // no mbedTLS in this build

namespace lantern_app
{
bool        PeerTls::available() { return false; }
std::string PeerTls::new_key(lantern::RandomSource&) { return {}; }
std::shared_ptr<PeerTls> PeerTls::open(const std::string&, lantern::RandomSource&)
{
    klog::debug("peer", "tls: not in this build");
    return nullptr;
}
}   // namespace lantern_app

#endif
