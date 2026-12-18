// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// BIO-pair TLS Transform Layer (ISS-128, ISS-129 / WBS-2.2, 2.3 / ADR-020, ADR-022)
// Decoupled from OS sockets: consumes ciphertext from transport and emits ciphertext to send_queue.

#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace kcenon::network::tls_internal {

struct tls_context_snapshot;

enum class tls_role : std::uint8_t {
    client = 0,
    server = 1,
};

struct tls_step_output {
    std::vector<std::uint8_t> ciphertext_to_send;
    std::vector<std::uint8_t> plaintext_received;
    bool handshake_complete{false};
    bool peer_shutdown_received{false};
};

class KCENON_NETWORK_API tls_bio_engine {
public:
    tls_bio_engine();
    ~tls_bio_engine();

    tls_bio_engine(const tls_bio_engine&) = delete;
    tls_bio_engine& operator=(const tls_bio_engine&) = delete;

    // Initialize with explicit policy; optionally inject in-memory PEM cert/key/ca for tests.
    void_result init(tls_role role, const transport_security& sec,
                     runtime_metrics* metrics = nullptr, const std::string& pem_cert = {},
                     const std::string& pem_key = {}, const std::string& pem_ca = {});

    // Initialize a server-side engine from a shared pre-validated SSL_CTX snapshot (Wave 1-C).
    // Holds the snapshot alive for the lifetime of this connection without disk I/O per accept.
    void_result init_from_snapshot(std::shared_ptr<const tls_context_snapshot> snap);

    // Feed encrypted bytes received from the network transport into network BIO
    result<tls_step_output> feed_ciphertext(std::span<const std::uint8_t> in);

    // Encrypt application plaintext and emit ciphertext for send_queue
    result<std::vector<std::uint8_t>> encrypt_plaintext(std::span<const std::uint8_t> plain);

    // Initiate bidirectional TLS close_notify (PV-20 / ADR-020)
    result<std::vector<std::uint8_t>> initiate_shutdown();

    // Advance handshake (initial ClientHello / ServerHello)
    result<tls_step_output> drive_handshake();

    [[nodiscard]] bool is_handshake_complete() const noexcept;
    [[nodiscard]] int negotiated_protocol_version() const noexcept;
    [[nodiscard]] std::string selected_alpn() const;
    [[nodiscard]] std::vector<std::uint8_t> peer_ocsp_response() const;
    [[nodiscard]] std::string openssl_version_string() const;

private:
    struct impl;
    std::unique_ptr<impl> impl_;
};

}  // namespace kcenon::network::tls_internal
