// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// RFC 7541 Appendix B HPACK Canonical Huffman Encoder & Decoder (ADR-028)
// Strict RFC 7541 section 5.2 validation: rejects >7 padding bits, non-1 padding, and explicit EOS.
// Zero external dependencies.

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kcenon::network::http2_internal {

struct huffman_sym {
    std::uint32_t code;
    std::uint8_t bits;
};

// Complete RFC 7541 Appendix B table (symbols 0..255; EOS is 0x3fffffff, 30 bits)
inline constexpr std::array<huffman_sym, 256> k_huffman_table = {{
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

[[nodiscard]] inline std::size_t huffman_encoded_size(std::string_view input) noexcept {
    std::size_t bit_len = 0;
    for (unsigned char ch : input) {
        bit_len += k_huffman_table[ch].bits;
    }
    return (bit_len + 7U) >> 3U;
}

inline void huffman_encode_into(std::vector<std::uint8_t>& out, std::string_view input) {
    out.reserve(out.size() + input.size());
    std::uint64_t acc = 0;
    int bits = 0;
    for (unsigned char ch : input) {
        const auto& sym = k_huffman_table[ch];
        acc = (acc << sym.bits) | sym.code;
        bits += sym.bits;
        while (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<std::uint8_t>((acc >> bits) & 0xFF));
        }
    }
    if (bits > 0) {
        // Pad remaining bits with 1s (MSB of EOS) per RFC 7541 section 5.2
        const std::uint8_t pad = static_cast<std::uint8_t>((1U << (8 - bits)) - 1U);
        out.push_back(static_cast<std::uint8_t>(((acc << (8 - bits)) | pad) & 0xFF));
    }
}

inline std::vector<std::uint8_t> huffman_encode(std::string_view input) {
    std::vector<std::uint8_t> out;
    huffman_encode_into(out, input);
    return out;
}

class huffman_trie {
public:
    struct node {
        std::int32_t child[2]{-1, -1};
        std::int16_t sym{-1};  // 0..255 for leaf, -1 for internal
        std::uint8_t depth{0};
        bool all_ones{true};
    };

    struct nibble_transition {
        std::int16_t next_state{-1};
        std::int16_t sym{-1};
    };

    huffman_trie() {
        std::vector<node> nodes;
        nodes.reserve(520);
        nodes.push_back(node{{-1, -1}, -1, 0, true});
        for (int s = 0; s < 256; ++s) {
            const auto& entry = k_huffman_table[static_cast<std::size_t>(s)];
            std::int32_t cur = 0;
            for (int b = entry.bits - 1; b >= 0; --b) {
                const int bit = static_cast<int>((entry.code >> b) & 1U);
                if (nodes[static_cast<std::size_t>(cur)].child[bit] == -1) {
                    const auto next_idx = static_cast<std::int32_t>(nodes.size());
                    const std::uint8_t next_depth =
                        static_cast<std::uint8_t>(nodes[static_cast<std::size_t>(cur)].depth + 1U);
                    const bool next_ones =
                        nodes[static_cast<std::size_t>(cur)].all_ones && (bit == 1);
                    nodes[static_cast<std::size_t>(cur)].child[bit] = next_idx;
                    nodes.push_back(node{{-1, -1}, -1, next_depth, next_ones});
                }
                cur = nodes[static_cast<std::size_t>(cur)].child[bit];
            }
            nodes[static_cast<std::size_t>(cur)].sym = static_cast<std::int16_t>(s);
        }

        // Build 4-bit nibble DFA over internal nodes (min RFC 7541 code is 5 bits,
        // so at most one symbol can terminate within any 4-bit nibble).
        std::vector<std::int16_t> state_id(nodes.size(), -1);
        std::vector<std::size_t> internal_nodes;
        internal_nodes.reserve(260);
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (nodes[i].sym < 0) {
                state_id[i] = static_cast<std::int16_t>(internal_nodes.size());
                internal_nodes.push_back(i);
            }
        }

        table_.resize(internal_nodes.size() * 16U);
        valid_end_.resize(internal_nodes.size(), 0);
        for (std::size_t u = 0; u < internal_nodes.size(); ++u) {
            const std::size_t s = internal_nodes[u];
            valid_end_[u] =
                (s == 0 || (nodes[s].all_ones && nodes[s].depth <= 7)) ? std::uint8_t{1}
                                                                       : std::uint8_t{0};
            for (std::uint32_t nib = 0; nib < 16U; ++nib) {
                std::int32_t cur = static_cast<std::int32_t>(s);
                std::int16_t emitted = -1;
                bool ok = true;
                for (int b = 3; b >= 0; --b) {
                    const int bit = static_cast<int>((nib >> b) & 1U);
                    const std::int32_t nxt = nodes[static_cast<std::size_t>(cur)].child[bit];
                    if (nxt == -1) {
                        ok = false;
                        break;
                    }
                    if (nodes[static_cast<std::size_t>(nxt)].sym >= 0) {
                        assert(emitted == -1);
                        emitted = nodes[static_cast<std::size_t>(nxt)].sym;
                        cur = 0;
                    } else {
                        cur = nxt;
                    }
                }
                if (ok) {
                    table_[u * 16U + nib] =
                        nibble_transition{state_id[static_cast<std::size_t>(cur)], emitted};
                } else {
                    table_[u * 16U + nib] = nibble_transition{-1, -1};
                }
            }
        }
    }

    [[nodiscard]] bool decode(std::span<const std::uint8_t> encoded, std::size_t max_out_len,
                              std::string& out) const {
        out.clear();
        if (!encoded.empty() && max_out_len > 0) {
            out.reserve(std::min<std::size_t>(encoded.size() * 2U, max_out_len));
        }
        std::int32_t state = 0;

        for (std::uint8_t byte : encoded) {
            const auto& t0 = table_[static_cast<std::size_t>(state) * 16U + (byte >> 4U)];
            if (t0.next_state < 0) {
                return false;
            }
            if (t0.sym >= 0) {
                if (out.size() >= max_out_len) {
                    return false;
                }
                out.push_back(static_cast<char>(static_cast<unsigned char>(t0.sym)));
            }
            state = t0.next_state;

            const auto& t1 = table_[static_cast<std::size_t>(state) * 16U + (byte & 0x0FU)];
            if (t1.next_state < 0) {
                return false;
            }
            if (t1.sym >= 0) {
                if (out.size() >= max_out_len) {
                    return false;
                }
                out.push_back(static_cast<char>(static_cast<unsigned char>(t1.sym)));
            }
            state = t1.next_state;
        }
        return valid_end_[static_cast<std::size_t>(state)] != 0;
    }

private:
    std::vector<nibble_transition> table_;
    std::vector<std::uint8_t> valid_end_;
};

inline const huffman_trie& global_huffman_trie() {
    static const huffman_trie instance{};
    return instance;
}

[[nodiscard]] inline bool huffman_decode(std::span<const std::uint8_t> encoded,
                                         std::size_t max_out_len, std::string& out) {
    return global_huffman_trie().decode(encoded, max_out_len, out);
}

}  // namespace kcenon::network::http2_internal
