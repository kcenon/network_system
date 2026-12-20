// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "http2/hpack.h"

#include <array>
#include <string_view>

#include "http2/hpack_huffman.h"

namespace kcenon::network::http2_internal {

namespace {

struct static_entry {
    std::string_view name;
    std::string_view value;
};

// Complete RFC 7541 Appendix A static table (indices 1..61)
constexpr std::array<static_entry, 61> k_static_table = {{
    {":authority", ""},
    {":method", "GET"},
    {":method", "POST"},
    {":path", "/"},
    {":path", "/index.html"},
    {":scheme", "http"},
    {":scheme", "https"},
    {":status", "200"},
    {":status", "204"},
    {":status", "206"},
    {":status", "304"},
    {":status", "400"},
    {":status", "404"},
    {":status", "500"},
    {"accept-charset", ""},
    {"accept-encoding", "gzip, deflate"},
    {"accept-language", ""},
    {"accept-ranges", ""},
    {"accept", ""},
    {"access-control-allow-origin", ""},
    {"age", ""},
    {"allow", ""},
    {"authorization", ""},
    {"cache-control", ""},
    {"content-disposition", ""},
    {"content-encoding", ""},
    {"content-language", ""},
    {"content-length", ""},
    {"content-location", ""},
    {"content-range", ""},
    {"content-type", ""},
    {"cookie", ""},
    {"date", ""},
    {"etag", ""},
    {"expect", ""},
    {"expires", ""},
    {"from", ""},
    {"host", ""},
    {"if-match", ""},
    {"if-modified-since", ""},
    {"if-none-match", ""},
    {"if-range", ""},
    {"if-unmodified-since", ""},
    {"last-modified", ""},
    {"link", ""},
    {"location", ""},
    {"max-forwards", ""},
    {"proxy-authenticate", ""},
    {"proxy-authorization", ""},
    {"range", ""},
    {"referer", ""},
    {"refresh", ""},
    {"retry-after", ""},
    {"server", ""},
    {"set-cookie", ""},
    {"strict-transport-security", ""},
    {"transfer-encoding", ""},
    {"user-agent", ""},
    {"vary", ""},
    {"via", ""},
    {"www-authenticate", ""},
}};

void encode_int(std::vector<std::uint8_t>& out, std::uint64_t value, std::uint8_t prefix_bits,
                std::uint8_t prefix_mask) {
    const std::uint64_t max_prefix = (1ULL << prefix_bits) - 1ULL;
    if (value < max_prefix) {
        out.push_back(static_cast<std::uint8_t>(prefix_mask | value));
        return;
    }
    out.push_back(static_cast<std::uint8_t>(prefix_mask | max_prefix));
    value -= max_prefix;
    while (value >= 128) {
        out.push_back(static_cast<std::uint8_t>((value & 0x7F) | 0x80));
        value >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(value));
}

bool decode_int(std::span<const std::uint8_t> in, std::size_t& pos, std::uint8_t prefix_bits,
                std::uint64_t& out) {
    if (pos >= in.size())
        return false;
    const std::uint64_t max_prefix = (1ULL << prefix_bits) - 1ULL;
    std::uint64_t value = in[pos++] & max_prefix;
    if (value < max_prefix) {
        out = value;
        return true;
    }
    std::uint64_t shift = 0;
    while (pos < in.size()) {
        const std::uint8_t b = in[pos++];
        if (shift > 56)
            return false;
        value += static_cast<std::uint64_t>(b & 0x7F) << shift;
        if ((b & 0x80) == 0) {
            out = value;
            return true;
        }
        shift += 7;
    }
    return false;
}

void encode_string(std::vector<std::uint8_t>& out, std::string_view s) {
    if (!s.empty()) {
        const std::size_t huff_len = huffman_encoded_size(s);
        if (huff_len < s.size()) {
            encode_int(out, huff_len, 7, 0x80);
            huffman_encode_into(out, s);
            return;
        }
    }
    encode_int(out, s.size(), 7, 0x00);
    out.insert(out.end(), s.begin(), s.end());
}

bool decode_string(std::span<const std::uint8_t> in, std::size_t& pos, std::size_t max_len,
                   std::string& out) {
    if (pos >= in.size())
        return false;
    const bool huffman = (in[pos] & 0x80) != 0;
    std::uint64_t len = 0;
    if (!decode_int(in, pos, 7, len))
        return false;
    if (len > max_len || pos + len > in.size())
        return false;
    if (huffman) {
        const auto slice = in.subspan(pos, static_cast<std::size_t>(len));
        pos += static_cast<std::size_t>(len);
        return huffman_decode(slice, max_len, out);
    }
    out.assign(reinterpret_cast<const char*>(in.data() + pos), static_cast<std::size_t>(len));
    pos += static_cast<std::size_t>(len);
    return true;
}

std::size_t find_static_exact(std::string_view name, std::string_view value) {
    for (std::size_t i = 0; i < k_static_table.size(); ++i) {
        if (name == k_static_table[i].name && value == k_static_table[i].value) {
            return i + 1;
        }
    }
    return 0;
}

std::size_t find_static_name(std::string_view name) {
    for (std::size_t i = 0; i < k_static_table.size(); ++i) {
        if (name == k_static_table[i].name) {
            return i + 1;
        }
    }
    return 0;
}

}  // namespace

void hpack_codec::set_max_table_size(std::size_t max_bytes) {
    max_table_bytes_ = max_bytes;
    while (current_table_bytes_ > max_table_bytes_ && !dynamic_table_.empty()) {
        current_table_bytes_ -= dynamic_table_.back().entry_size();
        dynamic_table_.pop_back();
    }
}

void hpack_codec::insert_dynamic(std::string name, std::string value) {
    table_entry entry{std::move(name), std::move(value)};
    const std::size_t sz = entry.entry_size();
    if (sz > max_table_bytes_) {
        dynamic_table_.clear();
        current_table_bytes_ = 0;
        return;
    }
    while (current_table_bytes_ + sz > max_table_bytes_ && !dynamic_table_.empty()) {
        current_table_bytes_ -= dynamic_table_.back().entry_size();
        dynamic_table_.pop_back();
    }
    dynamic_table_.push_front(std::move(entry));
    current_table_bytes_ += sz;
}

bool hpack_codec::lookup_view(std::size_t index, std::string_view& name,
                              std::string_view& value) const noexcept {
    if (index == 0)
        return false;
    if (index <= k_static_table.size()) {
        name = k_static_table[index - 1].name;
        value = k_static_table[index - 1].value;
        return true;
    }
    const std::size_t dyn_idx = index - k_static_table.size() - 1;
    if (dyn_idx >= dynamic_table_.size())
        return false;
    name = dynamic_table_[dyn_idx].name;
    value = dynamic_table_[dyn_idx].value;
    return true;
}

bool hpack_codec::lookup_name(std::size_t index, std::string& name) const {
    if (index == 0)
        return false;
    if (index <= k_static_table.size()) {
        const auto sv = k_static_table[index - 1].name;
        name.assign(sv.data(), sv.size());
        return true;
    }
    const std::size_t dyn_idx = index - k_static_table.size() - 1;
    if (dyn_idx >= dynamic_table_.size())
        return false;
    name = dynamic_table_[dyn_idx].name;
    return true;
}

std::vector<std::uint8_t> hpack_codec::encode(const header_list_t& headers) {
    std::vector<std::uint8_t> out;
    out.reserve(headers.size() * 24);
    for (const auto& [name, value] : headers) {
        // 1. Exact static match -> Indexed Header Field (1xxxxxxx)
        if (const std::size_t exact = find_static_exact(name, value); exact != 0) {
            encode_int(out, exact, 7, 0x80);
            continue;
        }
        // 2. Exact dynamic match -> Indexed Header Field
        std::size_t dyn_exact = 0;
        for (std::size_t i = 0; i < dynamic_table_.size(); ++i) {
            if (dynamic_table_[i].name == name && dynamic_table_[i].value == value) {
                dyn_exact = k_static_table.size() + 1 + i;
                break;
            }
        }
        if (dyn_exact != 0) {
            encode_int(out, dyn_exact, 7, 0x80);
            continue;
        }
        // 3. Literal Header Field without Indexing (0000xxxx) — avoids HPACK bomb / table churn
        const std::size_t name_idx = find_static_name(name);
        if (name_idx != 0) {
            encode_int(out, name_idx, 4, 0x00);
        } else {
            out.push_back(0x00);
            encode_string(out, name);
        }
        encode_string(out, value);
    }
    return out;
}

result<header_list_t> hpack_codec::decode(std::span<const std::uint8_t> block) {
    header_list_t out;
    out.reserve(16);
    std::size_t pos = 0;
    std::size_t total_size = 0;

    while (pos < block.size()) {
        const std::uint8_t first = block[pos];
        if ((first & 0x80) != 0) {
            // Indexed Header Field (RFC 7541 section 6.1)
            std::uint64_t idx = 0;
            if (!decode_int(block, pos, 7, idx) || idx == 0) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "invalid HPACK indexed header");
            }
            std::string_view name_sv;
            std::string_view val_sv;
            if (!lookup_view(static_cast<std::size_t>(idx), name_sv, val_sv)) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "HPACK index out of bounds");
            }
            total_size += name_sv.size() + val_sv.size() + 32;
            if (total_size > max_header_list_bytes_) {
                return result<header_list_t>::err(error_code::message_too_large,
                                                  "HPACK header list exceeds limit");
            }
            out.emplace_back(std::string(name_sv), std::string(val_sv));
        } else if ((first & 0xC0) == 0x40) {
            // Literal Header Field with Incremental Indexing (RFC 7541 section 6.2.1)
            std::uint64_t idx = 0;
            if (!decode_int(block, pos, 6, idx)) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "invalid HPACK literal indexed header");
            }
            std::string name;
            if (idx > 0) {
                if (!lookup_name(static_cast<std::size_t>(idx), name)) {
                    return result<header_list_t>::err(error_code::protocol_violation,
                                                      "HPACK name index out of bounds");
                }
            } else if (!decode_string(block, pos, max_header_list_bytes_, name)) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "invalid HPACK header name");
            }
            std::string value;
            if (!decode_string(block, pos, max_header_list_bytes_, value)) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "invalid HPACK header value");
            }
            total_size += name.size() + value.size() + 32;
            if (total_size > max_header_list_bytes_) {
                return result<header_list_t>::err(error_code::message_too_large,
                                                  "HPACK header list exceeds limit");
            }
            insert_dynamic(name, value);
            out.emplace_back(std::move(name), std::move(value));
        } else if ((first & 0xE0) == 0x20) {
            // Dynamic Table Size Update (RFC 7541 section 6.3)
            std::uint64_t new_sz = 0;
            if (!decode_int(block, pos, 5, new_sz)) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "invalid HPACK table size update");
            }
            set_max_table_size(static_cast<std::size_t>(new_sz));
        } else {
            // Literal without indexing (0000xxxx) or never indexed (0001xxxx)
            std::uint64_t idx = 0;
            if (!decode_int(block, pos, 4, idx)) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "invalid HPACK literal header");
            }
            std::string name;
            if (idx > 0) {
                if (!lookup_name(static_cast<std::size_t>(idx), name)) {
                    return result<header_list_t>::err(error_code::protocol_violation,
                                                      "HPACK name index out of bounds");
                }
            } else if (!decode_string(block, pos, max_header_list_bytes_, name)) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "invalid HPACK header name");
            }
            std::string value;
            if (!decode_string(block, pos, max_header_list_bytes_, value)) {
                return result<header_list_t>::err(error_code::protocol_violation,
                                                  "invalid HPACK header value");
            }
            total_size += name.size() + value.size() + 32;
            if (total_size > max_header_list_bytes_) {
                return result<header_list_t>::err(error_code::message_too_large,
                                                  "HPACK header list exceeds limit");
            }
            out.emplace_back(std::move(name), std::move(value));
        }
    }
    return result<header_list_t>::ok(std::move(out));
}

}  // namespace kcenon::network::http2_internal
