// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// I/O-free HTTP/1.1 Request Serializer & Incremental Response Parser (ISS-136..138 / ADR-024..026)
// Zero OS socket or OpenSSL dependency.

#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kcenon::network::http_internal {

struct http_limits {
    std::size_t max_header_bytes{64 * 1024};
    std::size_t max_header_count{100};
    std::size_t max_body_bytes{16 * 1024 * 1024};
};

struct http_request {
    std::string method{"GET"};
    std::string target{"/"};
    std::vector<std::pair<std::string, std::string>> headers;
    std::vector<std::uint8_t> body;
};

struct http_response {
    int status_code{0};
    std::string reason;
    std::vector<std::pair<std::string, std::string>> headers;
    std::vector<std::uint8_t> body;
};

// Serializes an HTTP/1.1 request, rejecting CRLF injection in method/target/headers.
[[nodiscard]] KCENON_NETWORK_API result<std::vector<std::uint8_t>> serialize_http1_request(
    const http_request& req);

// Serializes an HTTP/1.1 response, rejecting CRLF injection and auto-populating Content-Length.
[[nodiscard]] KCENON_NETWORK_API result<std::vector<std::uint8_t>> serialize_http1_response(
    const http_response& resp);

class KCENON_NETWORK_API http1_request_parser {
public:
    explicit http1_request_parser(http_limits limits = {}) : limits_(limits) {}

    [[nodiscard]] result<bool> feed(std::span<const std::uint8_t> data);

    [[nodiscard]] bool is_complete() const noexcept {
        return state_ == parse_state::complete;
    }
    [[nodiscard]] const http_request& request() const noexcept {
        return req_;
    }
    void reset() {
        state_ = parse_state::headers;
        req_ = http_request{};
        content_length_ = 0;
        current_chunk_remaining_ = 0;
        if (read_pos_ >= buf_.size()) {
            buf_.clear();
        } else if (read_pos_ > 0) {
            buf_.erase(0, read_pos_);
        }
        read_pos_ = 0;
    }

private:
    enum class parse_state : std::uint8_t {
        headers,
        body_fixed,
        body_chunk_size,
        body_chunk_data,
        body_chunk_crlf,
        body_chunk_trailers,
        complete,
    };

    void_result parse_header_block(std::string_view block);

    http_limits limits_;
    parse_state state_{parse_state::headers};
    std::string buf_;
    std::size_t read_pos_{0};
    http_request req_{};
    std::size_t content_length_{0};
    std::size_t current_chunk_remaining_{0};
};

class KCENON_NETWORK_API http1_response_parser {
public:
    explicit http1_response_parser(http_limits limits = {}) : limits_(limits) {}

    // RFC 9110 §6.4.1 / §9.3.2: HEAD responses carry no message body regardless of Content-Length.
    void set_expect_no_body(bool no_body) noexcept {
        expect_no_body_ = no_body;
    }

    // Feed arbitrary chunk sizes (including 1-byte chunks). Returns true when complete.
    [[nodiscard]] result<bool> feed(std::span<const std::uint8_t> data);

    [[nodiscard]] bool is_complete() const noexcept {
        return state_ == parse_state::complete;
    }
    [[nodiscard]] const http_response& response() const noexcept {
        return resp_;
    }

private:
    enum class parse_state : std::uint8_t {
        headers,
        body_fixed,
        body_chunk_size,
        body_chunk_data,
        body_chunk_crlf,
        body_chunk_trailers,
        complete,
    };

    void_result parse_header_block(std::string_view block);

    http_limits limits_;
    parse_state state_{parse_state::headers};
    std::string buf_;
    std::size_t read_pos_{0};
    http_response resp_{};
    std::size_t content_length_{0};
    std::size_t current_chunk_remaining_{0};
    bool expect_no_body_{false};
};

}  // namespace kcenon::network::http_internal
