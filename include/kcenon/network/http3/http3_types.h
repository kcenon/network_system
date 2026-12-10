// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public HTTP/3 (RFC 9114) & QPACK (RFC 9204) sans-I/O frame/header codec (ADR-028)
// Supports RFC 9204 Appendix A static table indexed lines + literal lines + SETTINGS frames.
// Zero OS / OpenSSL / asio / external library dependencies (REQ-API-04, TST-BLD-02).

#include <kcenon/network/export.h>
#include <kcenon/network/http/http_types.h>
#include <kcenon/network/result.h>
#include <kcenon/network/version.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace http3 {

enum class h3_frame_type : std::uint64_t {
    data = 0x00,
    headers = 0x01,
    cancel_push = 0x03,
    settings = 0x04,
    push_promise = 0x05,
    goaway = 0x07,
    max_push_id = 0x0D,
    // Extension frame (RFC 9114 §7.2.8) carrying inline QPACK encoder stream instructions
    qpack_encoder = 0x3F01,
    // RFC 9218 §7.2 PRIORITY_UPDATE frame for request streams
    priority_update = 0x0F0700,
};

struct h3_limits {
    std::size_t max_field_section_size{65536};
    std::size_t max_body_bytes{16 * 1024 * 1024};
    std::size_t qpack_max_table_capacity{4096};
    std::size_t qpack_blocked_streams{16};
    bool enable_connect_protocol{true};  // RFC 9220 SETTINGS_ENABLE_CONNECT_PROTOCOL (0x08)
    bool enable_h3_datagram{true};       // RFC 9297 SETTINGS_H3_DATAGRAM (0x33)
};

// RFC 9000 section 16 Variable-Length Integer Encoding
inline void encode_varint(std::vector<std::uint8_t>& out, std::uint64_t v) {
    if (v < (1ULL << 6)) {
        out.push_back(static_cast<std::uint8_t>(v));
    } else if (v < (1ULL << 14)) {
        out.push_back(static_cast<std::uint8_t>(0x40 | ((v >> 8) & 0x3F)));
        out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    } else if (v < (1ULL << 30)) {
        out.push_back(static_cast<std::uint8_t>(0x80 | ((v >> 24) & 0x3F)));
        out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
        out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    } else {
        out.push_back(static_cast<std::uint8_t>(0xC0 | ((v >> 56) & 0x3F)));
        for (int i = 6; i >= 0; --i) {
            out.push_back(static_cast<std::uint8_t>((v >> (i * 8)) & 0xFF));
        }
    }
}

[[nodiscard]] inline bool decode_varint(std::span<const std::uint8_t> in, std::size_t& pos,
                                        std::uint64_t& out) noexcept {
    if (pos >= in.size())
        return false;
    const std::uint8_t first = in[pos];
    const std::uint8_t tag = (first >> 6) & 0x03;
    const std::size_t len = std::size_t{1} << tag;
    if (pos + len > in.size())
        return false;
    std::uint64_t v = first & 0x3F;
    for (std::size_t i = 1; i < len; ++i) {
        v = (v << 8) | in[pos + i];
    }
    pos += len;
    out = v;
    return true;
}

namespace detail {

struct qpack_static_entry {
    const char* name;
    const char* value;
};

// RFC 9204 Appendix A QPACK Static Table (complete 99 entries, indices 0..98)
inline constexpr std::array<qpack_static_entry, 99> k_qpack_static = {{
    {":authority", ""},
    {":path", "/"},
    {"age", "0"},
    {"content-disposition", ""},
    {"content-length", "0"},
    {"cookie", ""},
    {"date", ""},
    {"etag", ""},
    {"if-modified-since", ""},
    {"if-none-match", ""},
    {"last-modified", ""},
    {"link", ""},
    {"location", ""},
    {"referer", ""},
    {"set-cookie", ""},
    {":method", "CONNECT"},
    {":method", "DELETE"},
    {":method", "GET"},
    {":method", "HEAD"},
    {":method", "OPTIONS"},
    {":method", "POST"},
    {":method", "PUT"},
    {":scheme", "http"},
    {":scheme", "https"},
    {":status", "103"},
    {":status", "200"},
    {":status", "304"},
    {":status", "404"},
    {":status", "503"},
    {"accept", "*/*"},
    {"accept", "application/dns-message"},
    {"accept-encoding", "gzip, deflate, br"},
    {"accept-ranges", "bytes"},
    {"access-control-allow-headers", "cache-control"},
    {"access-control-allow-headers", "content-type"},
    {"access-control-allow-origin", "*"},
    {"cache-control", "max-age=0"},
    {"cache-control", "max-age=2592000"},
    {"cache-control", "max-age=604800"},
    {"cache-control", "no-cache"},
    {"cache-control", "no-store"},
    {"cache-control", "public, max-age=31536000"},
    {"content-encoding", "br"},
    {"content-encoding", "gzip"},
    {"content-type", "application/dns-message"},
    {"content-type", "application/javascript"},
    {"content-type", "application/json"},
    {"content-type", "application/x-www-form-urlencoded"},
    {"content-type", "image/gif"},
    {"content-type", "image/jpeg"},
    {"content-type", "image/png"},
    {"content-type", "text/css"},
    {"content-type", "text/html; charset=utf-8"},
    {"content-type", "text/plain"},
    {"content-type", "text/plain;charset=utf-8"},
    {"range", "bytes=0-"},
    {"strict-transport-security", "max-age=31536000"},
    {"strict-transport-security", "max-age=31536000; includesubdomains"},
    {"strict-transport-security", "max-age=31536000; includesubdomains; preload"},
    {"vary", "accept-encoding"},
    {"vary", "origin"},
    {"x-content-type-options", "nosniff"},
    {"x-xss-protection", "1; mode=block"},
    {":status", "100"},
    {":status", "204"},
    {":status", "206"},
    {":status", "302"},
    {":status", "400"},
    {":status", "403"},
    {":status", "421"},
    {":status", "425"},
    {":status", "500"},
    {"accept-language", ""},
    {"access-control-allow-credentials", "FALSE"},
    {"access-control-allow-credentials", "TRUE"},
    {"access-control-allow-headers", "*"},
    {"access-control-allow-methods", "get"},
    {"access-control-allow-methods", "get, post, options"},
    {"access-control-allow-methods", "options"},
    {"access-control-expose-headers", "content-length"},
    {"access-control-request-headers", "content-type"},
    {"access-control-request-method", "get"},
    {"access-control-request-method", "post"},
    {"alt-svc", "clear"},
    {"authorization", ""},
    {"content-security-policy", "script-src 'none'; object-src 'none'; base-uri 'none'"},
    {"early-data", "1"},
    {"expect-ct", ""},
    {"forwarded", ""},
    {"if-range", ""},
    {"origin", ""},
    {"purpose", "prefetch"},
    {"server", ""},
    {"timing-allow-origin", "*"},
    {"upgrade-insecure-requests", "1"},
    {"user-agent", ""},
    {"x-forwarded-for", ""},
    {"x-frame-options", "deny"},
    {"x-frame-options", "sameorigin"},
}};

inline void encode_prefixed_int(std::vector<std::uint8_t>& out, std::uint64_t val,
                                std::uint8_t prefix_bits, std::uint8_t mask) {
    const std::uint64_t max_p = (1ULL << prefix_bits) - 1ULL;
    if (val < max_p) {
        out.push_back(static_cast<std::uint8_t>(mask | val));
        return;
    }
    out.push_back(static_cast<std::uint8_t>(mask | max_p));
    val -= max_p;
    while (val >= 128) {
        out.push_back(static_cast<std::uint8_t>((val & 0x7F) | 0x80));
        val >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(val));
}

inline bool decode_prefixed_int(std::span<const std::uint8_t> in, std::size_t& pos,
                                std::uint8_t prefix_bits, std::uint64_t& val) noexcept {
    if (pos >= in.size())
        return false;
    const std::uint64_t max_p = (1ULL << prefix_bits) - 1ULL;
    val = in[pos++] & max_p;
    if (val < max_p)
        return true;
    std::uint64_t shift = 0;
    while (pos < in.size()) {
        const std::uint8_t b = in[pos++];
        if (shift > 56)
            return false;
        val += static_cast<std::uint64_t>(b & 0x7F) << shift;
        if ((b & 0x80) == 0)
            return true;
        shift += 7;
    }
    return false;
}

inline int find_qpack_static_exact(std::string_view name, std::string_view value) noexcept {
    for (std::size_t i = 0; i < k_qpack_static.size(); ++i) {
        if (name == k_qpack_static[i].name && value == k_qpack_static[i].value) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

inline int find_qpack_static_name(std::string_view name) noexcept {
    for (std::size_t i = 0; i < k_qpack_static.size(); ++i) {
        if (name == k_qpack_static[i].name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

struct qpack_huffman_sym {
    std::uint32_t code;
    std::uint8_t bits;
};

// RFC 7541 Appendix B canonical Huffman table (used identically by QPACK RFC 9204 §4.1.2)
inline constexpr std::array<qpack_huffman_sym, 256> k_qpack_huffman = {{
    {0x1ff8, 13},     {0x7fffd8, 23},  {0xfffffe2, 28},  {0xfffffe3, 28},  {0xfffffe4, 28},
    {0xfffffe5, 28},  {0xfffffe6, 28}, {0xfffffe7, 28},  {0xfffffe8, 28},  {0xffffea, 24},
    {0x3ffffffc, 30}, {0xfffffe9, 28}, {0xfffffea, 28},  {0x3ffffffd, 30}, {0xfffffeb, 28},
    {0xfffffec, 28},  {0xfffffed, 28}, {0xfffffee, 28},  {0xfffffef, 28},  {0xffffff0, 28},
    {0xffffff1, 28},  {0xffffff2, 28}, {0x3ffffffe, 30}, {0xffffff3, 28},  {0xffffff4, 28},
    {0xffffff5, 28},  {0xffffff6, 28}, {0xffffff7, 28},  {0xffffff8, 28},  {0xffffff9, 28},
    {0xffffffa, 28},  {0xffffffb, 28}, {0x14, 6},        {0x3f8, 10},      {0x3f9, 10},
    {0xffa, 12},      {0x1ff9, 13},    {0x15, 6},        {0xf8, 8},        {0x7fa, 11},
    {0x3fa, 10},      {0x3fb, 10},     {0xf9, 8},        {0x7fb, 11},      {0xfa, 8},
    {0x16, 6},        {0x17, 6},       {0x18, 6},        {0x0, 5},         {0x1, 5},
    {0x2, 5},         {0x19, 6},       {0x1a, 6},        {0x1b, 6},        {0x1c, 6},
    {0x1d, 6},        {0x1e, 6},       {0x1f, 6},        {0x5c, 7},        {0xfb, 8},
    {0x7ffc, 15},     {0x20, 6},       {0xffb, 12},      {0x3fc, 10},      {0x1ffa, 13},
    {0x21, 6},        {0x5d, 7},       {0x5e, 7},        {0x5f, 7},        {0x60, 7},
    {0x61, 7},        {0x62, 7},       {0x63, 7},        {0x64, 7},        {0x65, 7},
    {0x66, 7},        {0x67, 7},       {0x68, 7},        {0x69, 7},        {0x6a, 7},
    {0x6b, 7},        {0x6c, 7},       {0x6d, 7},        {0x6e, 7},        {0x6f, 7},
    {0x70, 7},        {0x71, 7},       {0x72, 7},        {0xfc, 8},        {0x73, 7},
    {0xfd, 8},        {0x1ffb, 13},    {0x7fff0, 19},    {0x1ffc, 13},     {0x3ffc, 14},
    {0x22, 6},        {0x7ffd, 15},    {0x3, 5},         {0x23, 6},        {0x4, 5},
    {0x24, 6},        {0x5, 5},        {0x25, 6},        {0x26, 6},        {0x27, 6},
    {0x6, 5},         {0x74, 7},       {0x75, 7},        {0x28, 6},        {0x29, 6},
    {0x2a, 6},        {0x7, 5},        {0x2b, 6},        {0x76, 7},        {0x2c, 6},
    {0x8, 5},         {0x9, 5},        {0x2d, 6},        {0x77, 7},        {0x78, 7},
    {0x79, 7},        {0x7a, 7},       {0x7b, 7},        {0x7ffe, 15},     {0x7fc, 11},
    {0x3ffd, 14},     {0x1ffd, 13},    {0xffffffc, 28},  {0xfffe6, 20},    {0x3fffd2, 22},
    {0xfffe7, 20},    {0xfffe8, 20},   {0x3fffd3, 22},   {0x3fffd4, 22},   {0x3fffd5, 22},
    {0x7fffd9, 23},   {0x3fffd6, 22},  {0x7fffda, 23},   {0x7fffdb, 23},   {0x7fffdc, 23},
    {0x7fffdd, 23},   {0x7fffde, 23},  {0xffffeb, 24},   {0x7fffdf, 23},   {0xffffec, 24},
    {0xffffed, 24},   {0x3fffd7, 22},  {0x7fffe0, 23},   {0xffffee, 24},   {0x7fffe1, 23},
    {0x7fffe2, 23},   {0x7fffe3, 23},  {0x7fffe4, 23},   {0x1fffdc, 21},   {0x3fffd8, 22},
    {0x7fffe5, 23},   {0x3fffd9, 22},  {0x7fffe6, 23},   {0x7fffe7, 23},   {0xffffef, 24},
    {0x3fffda, 22},   {0x1fffdd, 21},  {0xfffe9, 20},    {0x3fffdb, 22},   {0x3fffdc, 22},
    {0x7fffe8, 23},   {0x7fffe9, 23},  {0x1fffde, 21},   {0x7fffea, 23},   {0x3fffdd, 22},
    {0x3fffde, 22},   {0xfffff0, 24},  {0x1fffdf, 21},   {0x3fffdf, 22},   {0x7fffeb, 23},
    {0x7fffec, 23},   {0x1fffe0, 21},  {0x1fffe1, 21},   {0x3fffe0, 22},   {0x1fffe2, 21},
    {0x7fffed, 23},   {0x3fffe1, 22},  {0x7fffee, 23},   {0x7fffef, 23},   {0xfffea, 20},
    {0x3fffe2, 22},   {0x3fffe3, 22},  {0x3fffe4, 22},   {0x7ffff0, 23},   {0x3fffe5, 22},
    {0x3fffe6, 22},   {0x7ffff1, 23},  {0x3ffffe0, 26},  {0x3ffffe1, 26},  {0xfffeb, 20},
    {0x7fff1, 19},    {0x3fffe7, 22},  {0x7ffff2, 23},   {0x3fffe8, 22},   {0x1ffffec, 25},
    {0x3ffffe2, 26},  {0x3ffffe3, 26}, {0x3ffffe4, 26},  {0x7ffffde, 27},  {0x7ffffdf, 27},
    {0x3ffffe5, 26},  {0xfffff1, 24},  {0x1ffffed, 25},  {0x7fff2, 19},    {0x1fffe3, 21},
    {0x3ffffe6, 26},  {0x7ffffe0, 27}, {0x7ffffe1, 27},  {0x3ffffe7, 26},  {0x7ffffe2, 27},
    {0xfffff2, 24},   {0x1fffe4, 21},  {0x1fffe5, 21},   {0x3ffffe8, 26},  {0x3ffffe9, 26},
    {0xffffffd, 28},  {0x7ffffe3, 27}, {0x7ffffe4, 27},  {0x7ffffe5, 27},  {0xfffec, 20},
    {0xfffff3, 24},   {0xfffed, 20},   {0x1fffe6, 21},   {0x3fffe9, 22},   {0x1fffe7, 21},
    {0x1fffe8, 21},   {0x7ffff3, 23},  {0x3fffea, 22},   {0x3fffeb, 22},   {0x1ffffee, 25},
    {0x1ffffef, 25},  {0xfffff4, 24},  {0xfffff5, 24},   {0x3ffffea, 26},  {0x7ffff4, 23},
    {0x3ffffeb, 26},  {0x7ffffe6, 27}, {0x3ffffec, 26},  {0x3ffffed, 26},  {0x7ffffe7, 27},
    {0x7ffffe8, 27},  {0x7ffffe9, 27}, {0x7ffffea, 27},  {0x7ffffeb, 27},  {0xffffffe, 28},
    {0x7ffffec, 27},  {0x7ffffed, 27}, {0x7ffffee, 27},  {0x7ffffef, 27},  {0x7fffff0, 27},
    {0x3ffffee, 26},
}};

inline std::vector<std::uint8_t> qpack_huffman_encode(std::string_view input) {
    std::vector<std::uint8_t> out;
    out.reserve(input.size());
    std::uint64_t acc = 0;
    int bits = 0;
    for (unsigned char ch : input) {
        const auto& sym = k_qpack_huffman[ch];
        acc = (acc << sym.bits) | sym.code;
        bits += sym.bits;
        while (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<std::uint8_t>((acc >> bits) & 0xFFU));
        }
    }
    if (bits > 0) {
        const std::uint8_t pad = static_cast<std::uint8_t>((1U << (8 - bits)) - 1U);
        out.push_back(static_cast<std::uint8_t>(((acc << (8 - bits)) | pad) & 0xFFU));
    }
    return out;
}

class qpack_huffman_trie {
public:
    struct node {
        std::int32_t child[2]{-1, -1};
        std::int16_t sym{-1};
    };

    qpack_huffman_trie() {
        nodes_.reserve(520);
        nodes_.push_back(node{});
        for (int s = 0; s < 256; ++s) {
            const auto& entry = k_qpack_huffman[static_cast<std::size_t>(s)];
            std::int32_t cur = 0;
            for (int b = entry.bits - 1; b >= 0; --b) {
                const int bit = static_cast<int>((entry.code >> b) & 1U);
                if (nodes_[static_cast<std::size_t>(cur)].child[bit] == -1) {
                    const auto next_idx = static_cast<std::int32_t>(nodes_.size());
                    nodes_[static_cast<std::size_t>(cur)].child[bit] = next_idx;
                    nodes_.push_back(node{});
                }
                cur = nodes_[static_cast<std::size_t>(cur)].child[bit];
            }
            nodes_[static_cast<std::size_t>(cur)].sym = static_cast<std::int16_t>(s);
        }
    }

    [[nodiscard]] bool decode(std::span<const std::uint8_t> encoded, std::size_t max_out_len,
                              std::string& out) const {
        out.clear();
        std::int32_t cur = 0;
        int depth = 0;
        bool all_ones_since_root = true;
        for (std::uint8_t byte : encoded) {
            for (int i = 7; i >= 0; --i) {
                const int bit = (byte >> i) & 1;
                if (bit == 0)
                    all_ones_since_root = false;
                const std::int32_t next = nodes_[static_cast<std::size_t>(cur)].child[bit];
                if (next == -1)
                    return false;
                cur = next;
                ++depth;
                const std::int16_t sym = nodes_[static_cast<std::size_t>(cur)].sym;
                if (sym >= 0) {
                    if (out.size() >= max_out_len)
                        return false;
                    out.push_back(static_cast<char>(static_cast<unsigned char>(sym)));
                    cur = 0;
                    depth = 0;
                    all_ones_since_root = true;
                }
            }
        }
        return !(depth > 7 || (depth > 0 && !all_ones_since_root));
    }

private:
    std::vector<node> nodes_;
};

[[nodiscard]] inline bool qpack_huffman_decode(std::span<const std::uint8_t> encoded,
                                               std::size_t max_out_len, std::string& out) {
    static const qpack_huffman_trie k_trie{};
    return k_trie.decode(encoded, max_out_len, out);
}

inline void encode_qpack_string(std::vector<std::uint8_t>& out, std::string_view s, int prefix_bits,
                                std::uint8_t base_mask, bool allow_huffman = true) {
    if (allow_huffman && !s.empty()) {
        auto h = qpack_huffman_encode(s);
        if (h.size() < s.size()) {
            const std::uint8_t h_mask =
                static_cast<std::uint8_t>(base_mask | static_cast<std::uint8_t>(1U << prefix_bits));
            encode_prefixed_int(out, h.size(), prefix_bits, h_mask);
            out.insert(out.end(), h.begin(), h.end());
            return;
        }
    }
    encode_prefixed_int(out, s.size(), prefix_bits, base_mask);
    out.insert(out.end(), s.begin(), s.end());
}

[[nodiscard]] inline bool decode_qpack_string(std::span<const std::uint8_t> in, std::size_t& pos,
                                              int prefix_bits, std::size_t max_out_len,
                                              std::string& out) {
    if (pos >= in.size()) {
        return false;
    }
    const bool is_huffman = (in[pos] & static_cast<std::uint8_t>(1U << prefix_bits)) != 0;
    std::uint64_t len = 0;
    if (!decode_prefixed_int(in, pos, prefix_bits, len) || pos + len > in.size()) {
        return false;
    }
    auto slice = in.subspan(pos, static_cast<std::size_t>(len));
    pos += static_cast<std::size_t>(len);
    if (is_huffman) {
        return qpack_huffman_decode(slice, max_out_len, out);
    }
    if (slice.size() > max_out_len) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(slice.data()), slice.size());
    return true;
}

}  // namespace detail

// QPACK (RFC 9204) field section encoder using static table indexed + name-ref + literal lines.
inline std::vector<std::uint8_t> encode_qpack_fields(
    const std::vector<std::pair<std::string, std::string>>& fields) {
    std::vector<std::uint8_t> out;
    out.push_back(0x00);  // Required Insert Count = 0
    out.push_back(0x00);  // Delta Base = 0

    for (const auto& [name, value] : fields) {
        std::size_t exact_idx = detail::k_qpack_static.size();
        std::size_t name_idx = detail::k_qpack_static.size();
        for (std::size_t i = 0; i < detail::k_qpack_static.size(); ++i) {
            if (name == detail::k_qpack_static[i].name) {
                if (name_idx == detail::k_qpack_static.size())
                    name_idx = i;
                if (value == detail::k_qpack_static[i].value) {
                    exact_idx = i;
                    break;
                }
            }
        }
        if (exact_idx < detail::k_qpack_static.size()) {
            // Indexed Field Line (static: 1 1 Index(6+)) per RFC 9204 section 4.5.2
            detail::encode_prefixed_int(out, exact_idx, 6, 0xC0);
        } else if (name_idx < detail::k_qpack_static.size()) {
            // Literal Field Line With Name Reference (static: 0 1 N=0 T=1 Index(4+)) per RFC 9204
            // section 4.5.4
            detail::encode_prefixed_int(out, name_idx, 4, 0x50);
            detail::encode_qpack_string(out, value, 7, 0x00);
        } else {
            // Literal Field Line With Literal Name (0 0 1 N=0 H NameLen(3+)) per RFC 9204 §4.5.6
            detail::encode_qpack_string(out, name, 3, 0x20);
            detail::encode_qpack_string(out, value, 7, 0x00);
        }
    }
    return out;
}

[[nodiscard]] inline result<std::vector<std::pair<std::string, std::string>>> decode_qpack_fields(
    std::span<const std::uint8_t> in, std::size_t max_field_section_size = 65536) {
    if (in.size() < 2 || in.size() > max_field_section_size) {
        return result<std::vector<std::pair<std::string, std::string>>>::err(
            error_code::protocol_violation, "invalid QPACK field section size");
    }
    std::size_t pos = 2;  // Required Insert Count = 0, Delta Base = 0
    std::vector<std::pair<std::string, std::string>> fields;

    while (pos < in.size()) {
        const std::uint8_t first = in[pos];
        if ((first & 0xC0) == 0xC0) {
            // Indexed Field Line (static: 11xxxxxx)
            std::uint64_t idx = 0;
            if (!detail::decode_prefixed_int(in, pos, 6, idx) ||
                idx >= detail::k_qpack_static.size()) {
                return result<std::vector<std::pair<std::string, std::string>>>::err(
                    error_code::protocol_violation, "invalid QPACK static index");
            }
            fields.emplace_back(detail::k_qpack_static[static_cast<std::size_t>(idx)].name,
                                detail::k_qpack_static[static_cast<std::size_t>(idx)].value);
        } else if ((first & 0xD0) == 0x50) {
            // Literal Field Line With Static Name Reference (01x1xxxx)
            std::uint64_t idx = 0;
            if (!detail::decode_prefixed_int(in, pos, 4, idx) ||
                idx >= detail::k_qpack_static.size()) {
                return result<std::vector<std::pair<std::string, std::string>>>::err(
                    error_code::protocol_violation, "invalid QPACK static name index");
            }
            std::string value;
            if (!detail::decode_qpack_string(in, pos, 7, max_field_section_size, value)) {
                return result<std::vector<std::pair<std::string, std::string>>>::err(
                    error_code::protocol_violation, "malformed QPACK literal value");
            }
            fields.emplace_back(detail::k_qpack_static[static_cast<std::size_t>(idx)].name,
                                std::move(value));
        } else if ((first & 0xE0) == 0x20) {
            // Literal Field Line With Literal Name (001N H xxx)
            std::string name;
            if (!detail::decode_qpack_string(in, pos, 3, max_field_section_size, name)) {
                return result<std::vector<std::pair<std::string, std::string>>>::err(
                    error_code::protocol_violation, "malformed QPACK field name");
            }
            std::string value;
            if (!detail::decode_qpack_string(in, pos, 7, max_field_section_size, value)) {
                return result<std::vector<std::pair<std::string, std::string>>>::err(
                    error_code::protocol_violation, "malformed QPACK field value");
            }
            fields.emplace_back(std::move(name), std::move(value));
        } else {
            return result<std::vector<std::pair<std::string, std::string>>>::err(
                error_code::protocol_violation, "unsupported QPACK dynamic field line");
        }
    }
    return result<std::vector<std::pair<std::string, std::string>>>::ok(std::move(fields));
}

inline void write_h3_frame(std::vector<std::uint8_t>& out, h3_frame_type type,
                           std::span<const std::uint8_t> payload) {
    encode_varint(out, static_cast<std::uint64_t>(type));
    encode_varint(out, payload.size());
    out.insert(out.end(), payload.begin(), payload.end());
}

inline std::vector<std::uint8_t> encode_h3_settings_frame(const h3_limits& limits) {
    std::vector<std::uint8_t> payload;
    encode_varint(payload, 0x06);  // SETTINGS_MAX_FIELD_SECTION_SIZE
    encode_varint(payload, limits.max_field_section_size);
    encode_varint(payload, 0x01);  // SETTINGS_QPACK_MAX_TABLE_CAPACITY
    encode_varint(payload, limits.qpack_max_table_capacity);
    encode_varint(payload, 0x07);  // SETTINGS_QPACK_BLOCKED_STREAMS
    encode_varint(payload, limits.qpack_blocked_streams);
    if (limits.enable_connect_protocol) {
        encode_varint(payload, 0x08);  // RFC 9220 SETTINGS_ENABLE_CONNECT_PROTOCOL
        encode_varint(payload, 1);
    }
    if (limits.enable_h3_datagram) {
        encode_varint(payload, 0x33);  // RFC 9297 SETTINGS_H3_DATAGRAM
        encode_varint(payload, 1);
    }
    std::vector<std::uint8_t> frame;
    write_h3_frame(frame, h3_frame_type::settings, payload);
    return frame;
}

// RFC 9218 §7.2 PRIORITY_UPDATE frame encoder/decoder for HTTP/3 request streams.
inline std::vector<std::uint8_t> encode_h3_priority_update(std::uint64_t stream_id,
                                                           const http::http_priority& prio) {
    std::vector<std::uint8_t> payload;
    encode_varint(payload, stream_id);
    const std::string field = http::format_http_priority(prio);
    payload.insert(payload.end(), field.begin(), field.end());
    std::vector<std::uint8_t> frame;
    write_h3_frame(frame, h3_frame_type::priority_update, payload);
    return frame;
}

[[nodiscard]] inline bool decode_h3_priority_update(std::span<const std::uint8_t> payload,
                                                    std::uint64_t& stream_id_out,
                                                    http::http_priority& prio_out) noexcept {
    std::size_t pos = 0;
    if (!decode_varint(payload, pos, stream_id_out)) {
        return false;
    }
    const std::string_view field(reinterpret_cast<const char*>(payload.data() + pos),
                                 payload.size() - pos);
    prio_out = http::parse_http_priority(field);
    return true;
}

// RFC 9204 QPACK Dynamic Table + Encoder/Decoder Stream Codec (zero third-party deps)
class qpack_dynamic_table {
public:
    explicit qpack_dynamic_table(std::size_t max_capacity = 4096) : max_capacity_(max_capacity) {}

    [[nodiscard]] std::size_t capacity() const noexcept {
        return max_capacity_;
    }
    [[nodiscard]] std::size_t size_bytes() const noexcept {
        return current_size_;
    }
    [[nodiscard]] std::uint64_t insert_count() const noexcept {
        return insert_count_;
    }
    [[nodiscard]] std::size_t entry_count() const noexcept {
        return entries_.size();
    }

    void set_capacity(std::size_t cap) {
        max_capacity_ = cap;
        evict_to_fit(0);
    }

    // Insert entry into dynamic table (RFC 9204 §3.2.1: size = name + value + 32)
    bool insert(std::string name, std::string value) {
        const std::size_t esz = name.size() + value.size() + 32;
        if (esz > max_capacity_)
            return false;
        evict_to_fit(esz);
        entries_.push_back({std::move(name), std::move(value), insert_count_});
        current_size_ += esz;
        ++insert_count_;
        return true;
    }

    // Encode a field section using static + dynamic tables.
    // Emits RFC 9204 §4.3 encoder stream instructions into encoder_stream_out.
    [[nodiscard]] std::vector<std::uint8_t> encode_field_section(
        const std::vector<std::pair<std::string, std::string>>& fields,
        std::vector<std::uint8_t>& encoder_stream_out) {
        std::vector<std::uint8_t> body;
        std::uint64_t req_insert_count = 0;

        // First pass: insert cacheable custom headers not in static table into dynamic table
        struct plan_item {
            int static_exact{-1};
            int static_name{-1};
            std::uint64_t dyn_abs_idx{UINT64_MAX};
        };
        std::vector<plan_item> plan(fields.size());

        for (std::size_t i = 0; i < fields.size(); ++i) {
            const auto& [name, value] = fields[i];
            const int s_exact = detail::find_qpack_static_exact(name, value);
            if (s_exact >= 0) {
                plan[i].static_exact = s_exact;
                continue;
            }
            // Check existing dynamic table for exact match
            bool found_dyn = false;
            for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
                if (it->name == name && it->value == value) {
                    plan[i].dyn_abs_idx = it->abs_idx;
                    req_insert_count = std::max(req_insert_count, it->abs_idx + 1);
                    found_dyn = true;
                    break;
                }
            }
            if (found_dyn)
                continue;

            // Insert into dynamic table if it fits and emit RFC 9204 §4.3.3 Insert With Literal
            // Name
            if (name.size() + value.size() + 32 <= max_capacity_ && insert(name, value)) {
                const std::uint64_t abs_idx = insert_count_ - 1;
                // Insert With Literal Name: 01 | H | NameLen(5+) | Name | H | ValLen(7+) | Val
                detail::encode_qpack_string(encoder_stream_out, name, 5, 0x40);
                detail::encode_qpack_string(encoder_stream_out, value, 7, 0x00);
                plan[i].dyn_abs_idx = abs_idx;
                req_insert_count = std::max(req_insert_count, abs_idx + 1);
            } else {
                plan[i].static_name = detail::find_qpack_static_name(name);
            }
        }

        const std::uint64_t base = req_insert_count;
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const auto& [name, value] = fields[i];
            if (plan[i].static_exact >= 0) {
                detail::encode_prefixed_int(body, static_cast<std::uint64_t>(plan[i].static_exact),
                                            6, 0xC0);
            } else if (plan[i].dyn_abs_idx != UINT64_MAX && plan[i].dyn_abs_idx < base) {
                // Dynamic Indexed Field Line: 10xxxxxx (T=0, relative index = base - abs_idx - 1)
                const std::uint64_t rel = base - plan[i].dyn_abs_idx - 1;
                detail::encode_prefixed_int(body, rel, 6, 0x80);
            } else if (plan[i].static_name >= 0) {
                detail::encode_prefixed_int(body, static_cast<std::uint64_t>(plan[i].static_name),
                                            4, 0x50);
                detail::encode_qpack_string(body, value, 7, 0x00);
            } else {
                detail::encode_qpack_string(body, name, 3, 0x20);
                detail::encode_qpack_string(body, value, 7, 0x00);
            }
        }

        // Prefix: Encoded Required Insert Count (RFC 9204 §4.5.1.1) + Sign(0) + Delta Base(0)
        std::vector<std::uint8_t> out;
        const std::uint64_t max_entries = max_capacity_ / 32;
        const std::uint64_t encoded_ric = (req_insert_count == 0 || max_entries == 0)
                                              ? 0
                                              : ((req_insert_count % (2 * max_entries)) + 1);
        detail::encode_prefixed_int(out, encoded_ric, 8, 0x00);
        detail::encode_prefixed_int(out, 0, 7, 0x00);  // S=0, Delta Base=0 => Base = RIC
        out.insert(out.end(), body.begin(), body.end());
        return out;
    }

    // Apply RFC 9204 §4.3 encoder stream instructions to this decoder's dynamic table.
    [[nodiscard]] void_result apply_encoder_stream(std::span<const std::uint8_t> in) {
        std::size_t pos = 0;
        while (pos < in.size()) {
            const std::uint8_t first = in[pos];
            if ((first & 0xE0) == 0x20) {
                // Set Dynamic Table Capacity: 001xxxxx (5-bit prefix)
                std::uint64_t cap = 0;
                if (!detail::decode_prefixed_int(in, pos, 5, cap)) {
                    return void_result::err(error_code::protocol_violation,
                                            "malformed QPACK set capacity instruction");
                }
                set_capacity(static_cast<std::size_t>(cap));
            } else if ((first & 0xC0) == 0x40) {
                // Insert With Literal Name: 01 | H | NameLen(5+) | Name | H | ValLen(7+) | Val
                std::string name;
                if (!detail::decode_qpack_string(in, pos, 5, 65536, name)) {
                    return void_result::err(error_code::protocol_violation,
                                            "malformed QPACK insert literal name");
                }
                std::string value;
                if (!detail::decode_qpack_string(in, pos, 7, 65536, value)) {
                    return void_result::err(error_code::protocol_violation,
                                            "malformed QPACK insert literal value");
                }
                if (!insert(std::move(name), std::move(value))) {
                    return void_result::err(error_code::protocol_violation,
                                            "QPACK dynamic table entry exceeds capacity");
                }
            } else if ((first & 0x80) != 0) {
                // Insert With Name Reference: 1 | T | NameIdx(6+) | H | ValLen(7+) | Val
                const bool is_static = (first & 0x40) != 0;
                std::uint64_t idx = 0;
                if (!detail::decode_prefixed_int(in, pos, 6, idx)) {
                    return void_result::err(error_code::protocol_violation,
                                            "malformed QPACK insert name-ref index");
                }
                std::string name;
                if (is_static) {
                    if (idx >= detail::k_qpack_static.size()) {
                        return void_result::err(error_code::protocol_violation,
                                                "QPACK static name-ref out of range");
                    }
                    name = std::string(detail::k_qpack_static[static_cast<std::size_t>(idx)].name);
                } else {
                    const auto* e = lookup_relative(insert_count_, idx);
                    if (!e) {
                        return void_result::err(error_code::protocol_violation,
                                                "QPACK dynamic name-ref out of range");
                    }
                    name = e->name;
                }
                std::string value;
                if (!detail::decode_qpack_string(in, pos, 7, 65536, value)) {
                    return void_result::err(error_code::protocol_violation,
                                            "malformed QPACK insert name-ref value");
                }
                if (!insert(std::move(name), std::move(value))) {
                    return void_result::err(error_code::protocol_violation,
                                            "QPACK dynamic table entry exceeds capacity");
                }
            } else if ((first & 0xE0) == 0x00) {
                // Duplicate: 000xxxxx (5-bit prefix)
                std::uint64_t rel = 0;
                if (!detail::decode_prefixed_int(in, pos, 5, rel)) {
                    return void_result::err(error_code::protocol_violation,
                                            "malformed QPACK duplicate instruction");
                }
                const auto* e = lookup_relative(insert_count_, rel);
                if (!e) {
                    return void_result::err(error_code::protocol_violation,
                                            "QPACK duplicate index out of range");
                }
                std::string n = e->name;
                std::string v = e->value;
                if (!insert(std::move(n), std::move(v))) {
                    return void_result::err(error_code::protocol_violation,
                                            "QPACK duplicate exceeds capacity");
                }
            }
        }
        return kcenon::network::ok();
    }

    // Decode a QPACK field section referencing both static and dynamic tables.
    [[nodiscard]] result<std::vector<std::pair<std::string, std::string>>> decode_field_section(
        std::span<const std::uint8_t> in, std::size_t max_section_size = 65536) const {
        if (in.size() > max_section_size) {
            return result<std::vector<std::pair<std::string, std::string>>>::err(
                error_code::message_too_large, "QPACK field section exceeds limit");
        }
        if (in.size() < 2) {
            return result<std::vector<std::pair<std::string, std::string>>>::err(
                error_code::protocol_violation, "truncated QPACK prefix");
        }
        std::size_t pos = 0;
        std::uint64_t encoded_ric = 0;
        if (!detail::decode_prefixed_int(in, pos, 8, encoded_ric) || pos >= in.size()) {
            return result<std::vector<std::pair<std::string, std::string>>>::err(
                error_code::protocol_violation, "malformed QPACK RIC");
        }
        const bool sign = (in[pos] & 0x80) != 0;
        std::uint64_t delta_base = 0;
        if (!detail::decode_prefixed_int(in, pos, 7, delta_base)) {
            return result<std::vector<std::pair<std::string, std::string>>>::err(
                error_code::protocol_violation, "malformed QPACK delta base");
        }

        // Decode Required Insert Count per RFC 9204 §4.5.1.1
        std::uint64_t ric = 0;
        if (encoded_ric != 0) {
            const std::uint64_t max_entries = max_capacity_ / 32;
            if (max_entries == 0) {
                return result<std::vector<std::pair<std::string, std::string>>>::err(
                    error_code::protocol_violation, "non-zero QPACK RIC with zero capacity");
            }
            const std::uint64_t full_range = 2 * max_entries;
            if (encoded_ric > full_range) {
                return result<std::vector<std::pair<std::string, std::string>>>::err(
                    error_code::protocol_violation, "QPACK encoded RIC out of range");
            }
            const std::uint64_t max_value = insert_count_ + max_entries;
            const std::uint64_t max_wrapped = (max_value / full_range) * full_range;
            ric = max_wrapped + encoded_ric - 1;
            if (ric > max_value) {
                if (ric <= full_range) {
                    return result<std::vector<std::pair<std::string, std::string>>>::err(
                        error_code::protocol_violation, "QPACK RIC wrap underflow");
                }
                ric -= full_range;
            }
        }
        if (ric > insert_count_) {
            return result<std::vector<std::pair<std::string, std::string>>>::err(
                error_code::protocol_violation, "QPACK required insert count exceeds table state");
        }
        const std::uint64_t base = sign ? (ric - delta_base - 1) : (ric + delta_base);

        std::vector<std::pair<std::string, std::string>> fields;
        while (pos < in.size()) {
            const std::uint8_t first = in[pos];
            if ((first & 0xC0) == 0xC0) {
                std::uint64_t idx = 0;
                if (!detail::decode_prefixed_int(in, pos, 6, idx) ||
                    idx >= detail::k_qpack_static.size()) {
                    return result<std::vector<std::pair<std::string, std::string>>>::err(
                        error_code::protocol_violation, "invalid QPACK static index");
                }
                const auto& e = detail::k_qpack_static[static_cast<std::size_t>(idx)];
                fields.emplace_back(e.name, e.value);
            } else if ((first & 0xC0) == 0x80) {
                // Dynamic Indexed Field Line (10xxxxxx, relative to base)
                std::uint64_t rel = 0;
                if (!detail::decode_prefixed_int(in, pos, 6, rel)) {
                    return result<std::vector<std::pair<std::string, std::string>>>::err(
                        error_code::protocol_violation, "malformed QPACK dynamic index");
                }
                const auto* e = lookup_relative(base, rel);
                if (!e) {
                    return result<std::vector<std::pair<std::string, std::string>>>::err(
                        error_code::protocol_violation, "QPACK dynamic index out of range");
                }
                fields.emplace_back(e->name, e->value);
            } else if ((first & 0xF0) == 0x50) {
                std::uint64_t idx = 0;
                if (!detail::decode_prefixed_int(in, pos, 4, idx) ||
                    idx >= detail::k_qpack_static.size()) {
                    return result<std::vector<std::pair<std::string, std::string>>>::err(
                        error_code::protocol_violation, "invalid QPACK static name index");
                }
                std::string value;
                if (!detail::decode_qpack_string(in, pos, 7, max_section_size, value)) {
                    return result<std::vector<std::pair<std::string, std::string>>>::err(
                        error_code::protocol_violation, "malformed QPACK literal value");
                }
                fields.emplace_back(detail::k_qpack_static[static_cast<std::size_t>(idx)].name,
                                    std::move(value));
            } else if ((first & 0xE0) == 0x20) {
                std::string name;
                if (!detail::decode_qpack_string(in, pos, 3, max_section_size, name)) {
                    return result<std::vector<std::pair<std::string, std::string>>>::err(
                        error_code::protocol_violation, "malformed QPACK field name");
                }
                std::string value;
                if (!detail::decode_qpack_string(in, pos, 7, max_section_size, value)) {
                    return result<std::vector<std::pair<std::string, std::string>>>::err(
                        error_code::protocol_violation, "malformed QPACK field value");
                }
                fields.emplace_back(std::move(name), std::move(value));
            } else {
                return result<std::vector<std::pair<std::string, std::string>>>::err(
                    error_code::protocol_violation, "unsupported QPACK field line");
            }
        }
        return result<std::vector<std::pair<std::string, std::string>>>::ok(std::move(fields));
    }

private:
    struct entry {
        std::string name;
        std::string value;
        std::uint64_t abs_idx{0};
    };

    const entry* lookup_relative(std::uint64_t base, std::uint64_t rel) const noexcept {
        if (rel >= base)
            return nullptr;
        const std::uint64_t abs_idx = base - rel - 1;
        for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
            if (it->abs_idx == abs_idx)
                return &(*it);
        }
        return nullptr;
    }

    void evict_to_fit(std::size_t incoming) {
        while (!entries_.empty() && current_size_ + incoming > max_capacity_) {
            const auto& front = entries_.front();
            current_size_ -= (front.name.size() + front.value.size() + 32);
            entries_.pop_front();
        }
    }

    std::size_t max_capacity_{4096};
    std::size_t current_size_{0};
    std::uint64_t insert_count_{0};
    std::deque<entry> entries_{};
};

// Complete HTTP/3 message with initial HEADERS, DATA, and optional trailing HEADERS (RFC 9114 §4.1)
struct h3_message {
    std::vector<std::pair<std::string, std::string>> headers{};
    std::vector<std::uint8_t> body{};
    std::vector<std::pair<std::string, std::string>> trailers{};
};

inline std::vector<std::uint8_t> encode_h3_message(const h3_message& msg) {
    std::vector<std::uint8_t> wire;
    write_h3_frame(wire, h3_frame_type::headers, encode_qpack_fields(msg.headers));
    write_h3_frame(wire, h3_frame_type::data, msg.body);
    if (!msg.trailers.empty()) {
        write_h3_frame(wire, h3_frame_type::headers, encode_qpack_fields(msg.trailers));
    }
    return wire;
}

[[nodiscard]] inline result<h3_message> decode_h3_message(std::span<const std::uint8_t> wire,
                                                          const h3_limits& limits = {}) {
    h3_message msg{};
    std::size_t pos = 0;
    bool got_headers = false;
    while (pos < wire.size()) {
        std::uint64_t ftype = 0;
        std::uint64_t flen = 0;
        if (!decode_varint(wire, pos, ftype) || !decode_varint(wire, pos, flen) ||
            pos + flen > wire.size()) {
            return result<h3_message>::err(error_code::protocol_violation,
                                           "truncated HTTP/3 frame");
        }
        const auto payload = wire.subspan(pos, static_cast<std::size_t>(flen));
        pos += static_cast<std::size_t>(flen);
        if (ftype == static_cast<std::uint64_t>(h3_frame_type::headers)) {
            auto dec = decode_qpack_fields(payload, limits.max_field_section_size);
            if (dec.is_err())
                return result<h3_message>::err(dec.error());
            if (!got_headers) {
                msg.headers = std::move(dec.value());
                got_headers = true;
            } else {
                msg.trailers = std::move(dec.value());
            }
        } else if (ftype == static_cast<std::uint64_t>(h3_frame_type::data)) {
            if (msg.body.size() + payload.size() > limits.max_body_bytes) {
                return result<h3_message>::err(error_code::message_too_large,
                                               "HTTP/3 body exceeds max_body_bytes");
            }
            msg.body.insert(msg.body.end(), payload.begin(), payload.end());
        }
    }
    if (!got_headers) {
        return result<h3_message>::err(error_code::protocol_violation,
                                       "HTTP/3 message missing HEADERS frame");
    }
    return result<h3_message>::ok(std::move(msg));
}

}  // namespace http3
}  // namespace abi
}  // namespace kcenon::network
