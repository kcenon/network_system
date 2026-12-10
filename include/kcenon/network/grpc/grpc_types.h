// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public gRPC over HTTP/2 value types & 5-byte Length-Prefixed-Message codec (ADR-028)
// Zero grpc++ / protobuf / OS / OpenSSL / asio dependencies (REQ-API-04, TST-BLD-02).

#include <kcenon/network/export.h>
#include <kcenon/network/grpc/grpc_gzip.h>
#include <kcenon/network/result.h>
#include <kcenon/network/version.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace grpc {

enum class grpc_status_code : std::uint32_t {
    ok = 0,
    cancelled = 1,
    unknown = 2,
    invalid_argument = 3,
    deadline_exceeded = 4,
    not_found = 5,
    already_exists = 6,
    permission_denied = 7,
    resource_exhausted = 8,
    failed_precondition = 9,
    aborted = 10,
    out_of_range = 11,
    unimplemented = 12,
    internal = 13,
    unavailable = 14,
    data_loss = 15,
    unauthenticated = 16,
};

struct grpc_status {
    grpc_status_code code{grpc_status_code::ok};
    std::string message{};

    [[nodiscard]] bool ok() const noexcept {
        return code == grpc_status_code::ok;
    }
};

struct grpc_request {
    std::string full_method{};  // e.g. "/pkg.EchoService/Echo"
    std::vector<std::pair<std::string, std::string>> metadata{};
    std::vector<std::uint8_t> payload{};
};

struct grpc_response {
    grpc_status status{};
    std::vector<std::pair<std::string, std::string>> metadata{};
    std::vector<std::pair<std::string, std::string>> trailers{};
    std::vector<std::uint8_t> payload{};
};

struct grpc_stream_request {
    std::string full_method{};
    std::vector<std::pair<std::string, std::string>> metadata{};
    std::vector<std::vector<std::uint8_t>> messages{};
};

struct grpc_stream_response {
    grpc_status status{};
    std::vector<std::pair<std::string, std::string>> metadata{};
    std::vector<std::pair<std::string, std::string>> trailers{};
    std::vector<std::vector<std::uint8_t>> messages{};
};

// Standard grpc.health.v1.HealthCheckResponse.ServingStatus values
enum class grpc_health_status : std::uint8_t {
    unknown = 0,
    serving = 1,
    not_serving = 2,
    service_unknown = 3,
};

// Client-side load balancing policy across multi-endpoint channels
enum class grpc_lb_policy : std::uint8_t {
    round_robin = 0,
    pick_first = 1,
};

using unary_handler_t = std::function<grpc_response(const grpc_request&)>;
using server_streaming_handler_t = std::function<grpc_stream_response(const grpc_request&)>;
using client_streaming_handler_t = std::function<grpc_response(const grpc_stream_request&)>;
using bidi_streaming_handler_t = std::function<grpc_stream_response(const grpc_stream_request&)>;
// Interceptor returning non-OK grpc_status short-circuits the RPC before handler execution.
using interceptor_t =
    std::function<grpc_status(const std::string& full_method,
                              const std::vector<std::pair<std::string, std::string>>& metadata)>;

// gRPC message compression algorithm (RFC 1952 gzip supported with zero external dependencies).
enum class grpc_compression : std::uint8_t {
    identity = 0,
    gzip = 1,
};

[[nodiscard]] inline std::string_view grpc_encoding_name(grpc_compression comp) noexcept {
    switch (comp) {
        case grpc_compression::gzip:
            return "gzip";
        case grpc_compression::identity:
        default:
            return "identity";
    }
}

[[nodiscard]] inline result<grpc_compression> parse_grpc_encoding(std::string_view enc) {
    if (enc.empty() || enc == "identity") {
        return result<grpc_compression>::ok(grpc_compression::identity);
    }
    if (enc == "gzip") {
        return result<grpc_compression>::ok(grpc_compression::gzip);
    }
    return result<grpc_compression>::err(error_code::operation_not_supported,
                                         "unsupported grpc-encoding");
}

// Encode gRPC 5-byte Length-Prefixed-Message frame: [compressed:1][length:4 BE][payload:N]
[[nodiscard]] inline result<std::vector<std::uint8_t>> encode_grpc_frame(
    std::span<const std::uint8_t> payload, std::size_t max_message_bytes = 4 * 1024 * 1024,
    bool compressed = false) {
    if (payload.size() > max_message_bytes) {
        return result<std::vector<std::uint8_t>>::err(error_code::message_too_large,
                                                      "gRPC message exceeds max_message_bytes");
    }
    std::vector<std::uint8_t> gz_buf;
    std::span<const std::uint8_t> wire_payload = payload;
    if (compressed) {
        gz_buf = gzip_compress(payload);
        if (gz_buf.size() > max_message_bytes) {
            return result<std::vector<std::uint8_t>>::err(
                error_code::message_too_large, "compressed gRPC message exceeds max_message_bytes");
        }
        wire_payload = gz_buf;
    }
    std::vector<std::uint8_t> out;
    out.reserve(5 + wire_payload.size());
    out.push_back(compressed ? std::uint8_t{1} : std::uint8_t{0});
    const std::uint32_t len = static_cast<std::uint32_t>(wire_payload.size());
    out.push_back(static_cast<std::uint8_t>((len >> 24) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((len >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((len >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(len & 0xFF));
    out.insert(out.end(), wire_payload.begin(), wire_payload.end());
    return result<std::vector<std::uint8_t>>::ok(std::move(out));
}

// Decode a single gRPC 5-byte Length-Prefixed-Message frame.
[[nodiscard]] inline result<std::vector<std::uint8_t>> decode_grpc_frame(
    std::span<const std::uint8_t> framed, std::size_t max_message_bytes = 4 * 1024 * 1024,
    grpc_compression encoding = grpc_compression::identity) {
    if (framed.size() < 5) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "truncated gRPC length-prefixed frame");
    }
    const bool is_compressed = (framed[0] != 0);
    if (framed[0] > 1) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "invalid gRPC compression flag");
    }
    const std::uint32_t len = (static_cast<std::uint32_t>(framed[1]) << 24) |
                              (static_cast<std::uint32_t>(framed[2]) << 16) |
                              (static_cast<std::uint32_t>(framed[3]) << 8) |
                              static_cast<std::uint32_t>(framed[4]);
    if (len > max_message_bytes) {
        return result<std::vector<std::uint8_t>>::err(error_code::message_too_large,
                                                      "gRPC frame exceeds max_message_bytes");
    }
    if (framed.size() < 5 + static_cast<std::size_t>(len)) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "incomplete gRPC frame payload");
    }
    auto slice = framed.subspan(5, static_cast<std::size_t>(len));
    if (is_compressed) {
        if (encoding != grpc_compression::gzip) {
            return result<std::vector<std::uint8_t>>::err(
                error_code::operation_not_supported,
                "compressed gRPC frame received without supported grpc-encoding");
        }
        return gzip_decompress(slice, max_message_bytes);
    }
    return result<std::vector<std::uint8_t>>::ok(
        std::vector<std::uint8_t>(slice.begin(), slice.end()));
}

// Encode multiple gRPC Length-Prefixed-Message frames back-to-back (streaming RPCs).
[[nodiscard]] inline result<std::vector<std::uint8_t>> encode_grpc_frames(
    const std::vector<std::vector<std::uint8_t>>& messages,
    std::size_t max_message_bytes = 4 * 1024 * 1024, bool compressed = false) {
    std::vector<std::uint8_t> out;
    for (const auto& msg : messages) {
        auto f = encode_grpc_frame(std::span<const std::uint8_t>(msg.data(), msg.size()),
                                   max_message_bytes, compressed);
        if (f.is_err())
            return f;
        out.insert(out.end(), f.value().begin(), f.value().end());
    }
    return result<std::vector<std::uint8_t>>::ok(std::move(out));
}

// Decode all concatenated gRPC Length-Prefixed-Message frames in a stream body.
[[nodiscard]] inline result<std::vector<std::vector<std::uint8_t>>> decode_grpc_frames(
    std::span<const std::uint8_t> framed, std::size_t max_message_bytes = 4 * 1024 * 1024,
    std::size_t max_messages = 1024, grpc_compression encoding = grpc_compression::identity) {
    std::vector<std::vector<std::uint8_t>> out;
    std::size_t off = 0;
    while (off < framed.size()) {
        if (out.size() >= max_messages) {
            return result<std::vector<std::vector<std::uint8_t>>>::err(
                error_code::resource_exhausted, "gRPC stream exceeded max_messages");
        }
        if (framed.size() - off < 5) {
            return result<std::vector<std::vector<std::uint8_t>>>::err(
                error_code::protocol_violation, "truncated gRPC stream frame header");
        }
        const bool is_compressed = (framed[off] != 0);
        if (framed[off] > 1) {
            return result<std::vector<std::vector<std::uint8_t>>>::err(
                error_code::protocol_violation, "invalid gRPC compression flag");
        }
        const std::uint32_t len = (static_cast<std::uint32_t>(framed[off + 1]) << 24) |
                                  (static_cast<std::uint32_t>(framed[off + 2]) << 16) |
                                  (static_cast<std::uint32_t>(framed[off + 3]) << 8) |
                                  static_cast<std::uint32_t>(framed[off + 4]);
        if (len > max_message_bytes) {
            return result<std::vector<std::vector<std::uint8_t>>>::err(
                error_code::message_too_large, "gRPC stream frame exceeds max_message_bytes");
        }
        if (framed.size() - off - 5 < static_cast<std::size_t>(len)) {
            return result<std::vector<std::vector<std::uint8_t>>>::err(
                error_code::protocol_violation, "incomplete gRPC stream frame payload");
        }
        auto slice = framed.subspan(off + 5, static_cast<std::size_t>(len));
        if (is_compressed) {
            if (encoding != grpc_compression::gzip) {
                return result<std::vector<std::vector<std::uint8_t>>>::err(
                    error_code::operation_not_supported,
                    "compressed gRPC stream frame received without supported grpc-encoding");
            }
            auto dec = gzip_decompress(slice, max_message_bytes);
            if (dec.is_err()) {
                return result<std::vector<std::vector<std::uint8_t>>>::err(dec.error());
            }
            out.push_back(std::move(dec.value()));
        } else {
            out.emplace_back(slice.begin(), slice.end());
        }
        off += 5 + static_cast<std::size_t>(len);
    }
    return result<std::vector<std::vector<std::uint8_t>>>::ok(std::move(out));
}

// Parse gRPC-over-HTTP/2 "grpc-timeout" header value (e.g. "500m", "2S", "100u", "1H").
[[nodiscard]] inline result<std::chrono::nanoseconds> parse_grpc_timeout(std::string_view raw) {
    if (raw.size() < 2 || raw.size() > 9) {
        return result<std::chrono::nanoseconds>::err(error_code::invalid_argument,
                                                     "invalid grpc-timeout length");
    }
    const char unit = raw.back();
    std::uint64_t val = 0;
    for (std::size_t i = 0; i + 1 < raw.size(); ++i) {
        if (raw[i] < '0' || raw[i] > '9') {
            return result<std::chrono::nanoseconds>::err(error_code::invalid_argument,
                                                         "non-digit in grpc-timeout");
        }
        val = val * 10 + static_cast<std::uint64_t>(raw[i] - '0');
    }
    std::uint64_t mul = 0;
    switch (unit) {
        case 'H':
            mul = 3600ULL * 1000000000ULL;
            break;
        case 'M':
            mul = 60ULL * 1000000000ULL;
            break;
        case 'S':
            mul = 1000000000ULL;
            break;
        case 'm':
            mul = 1000000ULL;
            break;
        case 'u':
            mul = 1000ULL;
            break;
        case 'n':
            mul = 1ULL;
            break;
        default:
            return result<std::chrono::nanoseconds>::err(error_code::invalid_argument,
                                                         "unknown grpc-timeout unit");
    }
    constexpr auto kMaxNs = static_cast<std::uint64_t>(std::chrono::nanoseconds::max().count());
    if (val > kMaxNs / mul) {
        return result<std::chrono::nanoseconds>::ok(std::chrono::nanoseconds::max());
    }
    return result<std::chrono::nanoseconds>::ok(
        std::chrono::nanoseconds(static_cast<std::int64_t>(val * mul)));
}

[[nodiscard]] inline std::string format_grpc_timeout(std::chrono::milliseconds timeout) {
    const auto ms = timeout.count() < 0 ? 0 : timeout.count();
    return std::to_string(ms) + "m";
}

}  // namespace grpc
}  // namespace abi
}  // namespace kcenon::network
