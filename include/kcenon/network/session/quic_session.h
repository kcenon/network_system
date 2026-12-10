// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public QUIC session marker type (ADR-028, R4 section 2.3: file_trans_system)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/interfaces/i_session.h>

#include <cstddef>
#include <cstdint>

namespace kcenon::network {
inline namespace abi {
namespace session {

class KCENON_NETWORK_API quic_session : public interfaces::i_session {
public:
    ~quic_session() override = default;

    [[nodiscard]] virtual std::size_t active_stream_count() const noexcept {
        return 1;
    }

    // Send RFC 9000 RESET_STREAM on the active default stream with an application error code.
    [[nodiscard]] virtual void_result reset_stream(std::uint64_t /*app_error_code*/ = 0) {
        return void_result::err(error_code::operation_not_supported, "reset_stream not supported");
    }

    // Trigger RFC 9001 TLS 1.3 1-RTT QUIC key phase rotation on this connection.
    [[nodiscard]] virtual void_result request_key_update() {
        return void_result::err(error_code::operation_not_supported,
                                "request_key_update not supported");
    }

    // Number of key phase updates executed on this QUIC connection.
    [[nodiscard]] virtual std::uint64_t key_update_count() const noexcept {
        return 0;
    }
};

}  // namespace session
}  // namespace abi
}  // namespace kcenon::network
