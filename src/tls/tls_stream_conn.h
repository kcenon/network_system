// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Async TLS 1.3 Stream Connection (ISS-129, ISS-131, ISS-132 / ADR-020, ADR-022)
// Bridges OpenSSL memory BIO-pair (tls_bio_engine) with internal::stream_conn on event_loop.
// Keeps src/transport/ completely OpenSSL-free (K-20 / KCENON_NETWORK_NO_TLS boundary).

#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>

#include "core/event_loop.h"
#include "tls/tls_bio_engine.h"
#include "transport/stream_conn.h"

namespace kcenon::network::tls_internal {

struct tls_stream_config {
    tls_role role{tls_role::client};
    transport_security security{transport_security::plaintext()};
    std::chrono::milliseconds handshake_timeout{std::chrono::seconds(10)};
    bool disable_handshake_timeout{false};  // Named opt-out only (REQ-SEC-12)
    std::string pem_cert{};                 // Optional in-memory PEM (tests/embedded)
    std::string pem_key{};
    std::string pem_ca{};
    std::shared_ptr<const tls_context_snapshot> shared_ctx{};  // Optional shared server SSL_CTX
};

class KCENON_NETWORK_API tls_stream_conn {
public:
    using handshake_callback_t = std::function<void()>;
    using recv_callback_t = std::function<void(const std::uint8_t*, std::size_t)>;
    using close_callback_t = std::function<void(int err_code)>;

    [[nodiscard]] static result<std::unique_ptr<tls_stream_conn>> create(
        std::unique_ptr<internal::stream_conn> transport, internal::event_loop* loop,
        tls_stream_config cfg, runtime_metrics* metrics = nullptr);

    ~tls_stream_conn();

    tls_stream_conn(const tls_stream_conn&) = delete;
    tls_stream_conn& operator=(const tls_stream_conn&) = delete;

    void set_handshake_callback(handshake_callback_t cb) {
        on_handshake_ = std::move(cb);
    }
    void set_recv_callback(recv_callback_t cb) {
        on_recv_ = std::move(cb);
    }
    void set_close_callback(close_callback_t cb) {
        on_close_ = std::move(cb);
    }

    [[nodiscard]] void_result start();
    [[nodiscard]] void_result send_plaintext(
        std::span<const std::uint8_t> data,
        internal::send_priority prio = internal::send_priority::data);
    [[nodiscard]] void_result initiate_shutdown();

    // Forward event_loop completion directly to underlying stream_conn.
    void on_completion(const internal::io_completion& c);

    void close(int reason = 0);

    [[nodiscard]] bool is_handshake_complete() const noexcept {
        return handshake_notified_;
    }
    [[nodiscard]] bool is_closed() const noexcept {
        return closed_;
    }
    [[nodiscard]] bool peer_shutdown_received() const noexcept {
        return peer_shutdown_received_;
    }
    [[nodiscard]] int negotiated_protocol_version() const noexcept {
        return engine_.negotiated_protocol_version();
    }
    [[nodiscard]] std::string selected_alpn() const {
        return engine_.selected_alpn();
    }
    [[nodiscard]] internal::io_token token() const noexcept {
        return transport_ ? transport_->token() : internal::io_token{};
    }

private:
    tls_stream_conn(std::unique_ptr<internal::stream_conn> transport, internal::event_loop* loop,
                    tls_stream_config cfg, runtime_metrics* metrics);

    void on_transport_recv(const std::uint8_t* data, std::size_t len);
    void on_transport_close(int reason);
    void arm_handshake_timer();
    void cancel_handshake_timer();

    std::unique_ptr<internal::stream_conn> transport_;
    internal::event_loop* loop_;
    tls_stream_config cfg_;
    runtime_metrics* metrics_;
    tls_bio_engine engine_;

    internal::timer_id handshake_tid_{};
    bool handshake_notified_{false};
    bool shutdown_sent_{false};
    bool peer_shutdown_received_{false};
    bool closed_{false};

    handshake_callback_t on_handshake_{};
    recv_callback_t on_recv_{};
    close_callback_t on_close_{};
};

}  // namespace kcenon::network::tls_internal
