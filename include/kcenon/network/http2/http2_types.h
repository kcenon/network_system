// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public HTTP/2 (RFC 9113 + HPACK RFC 7541) value types & DoS limits (ADR-028)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/export.h>
#include <kcenon/network/http/http_types.h>
#include <kcenon/network/version.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace http2 {

enum class h2_error_code : std::uint32_t {
    no_error = 0x0,
    protocol_error = 0x1,
    internal_error = 0x2,
    flow_control_error = 0x3,
    settings_timeout = 0x4,
    stream_closed = 0x5,
    frame_size_error = 0x6,
    refused_stream = 0x7,
    cancel = 0x8,
    compression_error = 0x9,
    connect_error = 0xA,
    enhance_your_calm = 0xB,
    inadequate_security = 0xC,
    http_1_1_required = 0xD,
};

struct h2_limits {
    std::uint32_t max_frame_size{16384};
    std::uint32_t max_concurrent_streams{100};
    std::uint32_t max_header_list_size{65536};
    std::uint32_t initial_window_size{65535};
    std::uint32_t header_table_size{4096};
    std::uint32_t max_rst_stream_per_conn{100};  // Rapid Reset (CVE-2023-44487) defense
    std::uint32_t max_continuation_frames{8};    // CONTINUATION flood defense
    std::size_t max_body_bytes{16 * 1024 * 1024};
    bool enable_connect_protocol{true};  // RFC 8441 SETTINGS_ENABLE_CONNECT_PROTOCOL (0x08)
    bool no_rfc7540_priorities{true};    // RFC 9218 SETTINGS_NO_RFC7540_PRIORITIES (0x09)
};

struct h2_request {
    std::uint32_t stream_id{0};
    http::http_request req{};
    std::vector<std::pair<std::string, std::string>> trailers{};
};

struct h2_response {
    std::uint32_t stream_id{0};
    http::http_response resp{};
    std::vector<std::pair<std::string, std::string>> trailers{};
};

using h2_handler_t = std::function<h2_response(const h2_request&)>;

}  // namespace http2
}  // namespace abi
}  // namespace kcenon::network
