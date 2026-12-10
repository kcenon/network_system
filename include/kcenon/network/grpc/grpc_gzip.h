// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Zero-dependency RFC 1952 (GZIP) + RFC 1951 (DEFLATE / INFLATE) codec for gRPC compression.
// Supports:
//   - Compression: LZ77 hash-chain + Fixed Huffman (BTYPE=01) with automatic stored-block
//     fallback (BTYPE=00) when input is incompressible.
//   - Decompression: Full RFC 1951 Inflate (BTYPE=00 stored, BTYPE=01 fixed Huffman,
//     BTYPE=10 dynamic Huffman) with strict max_output_bytes zip-bomb protection and
//     CRC-32 / ISIZE integrity verification.
// Zero OS / OpenSSL / zlib / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/export.h>
#include <kcenon/network/result.h>
#include <kcenon/network/version.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace grpc {
namespace detail {

inline std::uint32_t crc32_ieee(std::span<const std::uint8_t> data) noexcept {
    static const std::array<std::uint32_t, 256> k_table = []() {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1U) ? (0xEDB88320U ^ (c >> 1U)) : (c >> 1U);
            }
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::uint8_t b : data) {
        crc = k_table[(crc ^ b) & 0xFFU] ^ (crc >> 8U);
    }
    return crc ^ 0xFFFFFFFFU;
}

inline std::uint16_t reverse_bits(std::uint16_t code, int bits) noexcept {
    std::uint16_t out = 0;
    for (int i = 0; i < bits; ++i) {
        out = static_cast<std::uint16_t>((out << 1U) | (code & 1U));
        code >>= 1U;
    }
    return out;
}

struct bit_writer {
    std::vector<std::uint8_t> out;
    std::uint32_t buf{0};
    int bit_count{0};

    void write_bits(std::uint32_t val, int nbits) {
        buf |= (val << bit_count);
        bit_count += nbits;
        while (bit_count >= 8) {
            out.push_back(static_cast<std::uint8_t>(buf & 0xFFU));
            buf >>= 8U;
            bit_count -= 8;
        }
    }

    void flush_to_byte() {
        if (bit_count > 0) {
            out.push_back(static_cast<std::uint8_t>(buf & 0xFFU));
            buf = 0;
            bit_count = 0;
        }
    }
};

struct bit_reader {
    std::span<const std::uint8_t> in;
    std::size_t pos{0};
    std::uint32_t buf{0};
    int bit_count{0};

    bool ensure(int nbits) noexcept {
        while (bit_count < nbits) {
            if (pos >= in.size()) {
                return false;
            }
            buf |= static_cast<std::uint32_t>(in[pos++]) << bit_count;
            bit_count += 8;
        }
        return true;
    }

    bool read_bits(int nbits, std::uint32_t& out) noexcept {
        if (nbits == 0) {
            out = 0;
            return true;
        }
        if (!ensure(nbits)) {
            return false;
        }
        out = buf & ((1U << nbits) - 1U);
        buf >>= nbits;
        bit_count -= nbits;
        return true;
    }

    void align_byte() noexcept {
        const int drop = bit_count & 7;
        buf >>= drop;
        bit_count -= drop;
    }

    bool read_aligned_u16(std::uint16_t& out) noexcept {
        std::uint32_t v = 0;
        if (!read_bits(16, v)) {
            return false;
        }
        out = static_cast<std::uint16_t>(v);
        return true;
    }

    bool read_aligned_bytes(std::size_t n, std::vector<std::uint8_t>& dst) {
        // Drain any whole bytes already sitting in bit buffer
        while (n > 0 && bit_count >= 8) {
            dst.push_back(static_cast<std::uint8_t>(buf & 0xFFU));
            buf >>= 8U;
            bit_count -= 8;
            --n;
        }
        if (n > in.size() - pos) {
            return false;
        }
        dst.insert(dst.end(), in.begin() + static_cast<std::ptrdiff_t>(pos),
                   in.begin() + static_cast<std::ptrdiff_t>(pos + n));
        pos += n;
        return true;
    }

    std::size_t remaining_bytes_aligned() const noexcept {
        return (in.size() - pos) + static_cast<std::size_t>(bit_count / 8);
    }

    std::size_t byte_cursor() const noexcept {
        return pos - static_cast<std::size_t>(bit_count / 8);
    }
};

// Canonical Huffman decoder (RFC 1951 §3.2.2)
struct huffman_decoder {
    static constexpr int k_max_bits = 15;
    std::array<int, k_max_bits + 1> count{};
    std::vector<std::uint16_t> symbols;

    bool build(std::span<const std::uint8_t> lengths) {
        count.fill(0);
        for (std::uint8_t len : lengths) {
            if (len > k_max_bits) {
                return false;
            }
            if (len > 0) {
                ++count[len];
            }
        }
        // Check over-subscribed tree
        int left = 1;
        for (int b = 1; b <= k_max_bits; ++b) {
            left <<= 1;
            left -= count[b];
            if (left < 0) {
                return false;
            }
        }
        std::array<int, k_max_bits + 1> offs{};
        int total = 0;
        for (int b = 1; b <= k_max_bits; ++b) {
            offs[b] = total;
            total += count[b];
        }
        symbols.assign(static_cast<std::size_t>(total), 0);
        for (std::size_t sym = 0; sym < lengths.size(); ++sym) {
            const int len = lengths[sym];
            if (len > 0) {
                symbols[static_cast<std::size_t>(offs[len]++)] = static_cast<std::uint16_t>(sym);
            }
        }
        return true;
    }

    bool decode(bit_reader& br, std::uint16_t& sym_out) const noexcept {
        int code = 0;
        int first = 0;
        int index = 0;
        for (int len = 1; len <= k_max_bits; ++len) {
            std::uint32_t bit = 0;
            if (!br.read_bits(1, bit)) {
                return false;
            }
            code |= static_cast<int>(bit);
            const int cnt = count[len];
            if (code - cnt < first) {
                sym_out = symbols[static_cast<std::size_t>(index + (code - first))];
                return true;
            }
            index += cnt;
            first += cnt;
            first <<= 1;
            code <<= 1;
        }
        return false;
    }
};

inline constexpr std::array<std::uint16_t, 29> k_len_base = {
    3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
inline constexpr std::array<std::uint8_t, 29> k_len_extra = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};

inline constexpr std::array<std::uint16_t, 30> k_dist_base = {
    1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
inline constexpr std::array<std::uint8_t, 30> k_dist_extra = {0, 0, 0,  0,  1,  1,  2,  2,  3,  3,
                                                              4, 4, 5,  5,  6,  6,  7,  7,  8,  8,
                                                              9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

inline void write_fixed_litlen(bit_writer& bw, std::uint16_t sym) {
    if (sym <= 143) {
        bw.write_bits(reverse_bits(static_cast<std::uint16_t>(0x30U + sym), 8), 8);
    } else if (sym <= 255) {
        bw.write_bits(reverse_bits(static_cast<std::uint16_t>(0x190U + (sym - 144U)), 9), 9);
    } else if (sym <= 279) {
        bw.write_bits(reverse_bits(static_cast<std::uint16_t>(sym - 256U), 7), 7);
    } else {
        bw.write_bits(reverse_bits(static_cast<std::uint16_t>(0xC0U + (sym - 280U)), 8), 8);
    }
}

inline void write_fixed_length(bit_writer& bw, std::size_t length) {
    for (std::size_t i = 0; i < k_len_base.size(); ++i) {
        const std::size_t base = k_len_base[i];
        const std::size_t max_l =
            (i == 28) ? 258 : (base + (static_cast<std::size_t>(1U) << k_len_extra[i]) - 1);
        if (length >= base && length <= max_l) {
            write_fixed_litlen(bw, static_cast<std::uint16_t>(257 + i));
            if (k_len_extra[i] > 0) {
                bw.write_bits(static_cast<std::uint32_t>(length - base), k_len_extra[i]);
            }
            return;
        }
    }
}

inline void write_fixed_distance(bit_writer& bw, std::size_t dist) {
    for (std::size_t i = 0; i < k_dist_base.size(); ++i) {
        const std::size_t base = k_dist_base[i];
        const std::size_t max_d = base + (static_cast<std::size_t>(1U) << k_dist_extra[i]) - 1;
        if (dist >= base && dist <= max_d) {
            bw.write_bits(reverse_bits(static_cast<std::uint16_t>(i), 5), 5);
            if (k_dist_extra[i] > 0) {
                bw.write_bits(static_cast<std::uint32_t>(dist - base), k_dist_extra[i]);
            }
            return;
        }
    }
}

inline std::vector<std::uint8_t> deflate_fixed_lz77(std::span<const std::uint8_t> input) {
    bit_writer bw;
    bw.out.reserve(input.size() / 2 + 16);
    // BFINAL=1, BTYPE=01 (Fixed Huffman)
    bw.write_bits(1, 1);
    bw.write_bits(1, 2);

    constexpr std::size_t k_hash_bits = 12;
    constexpr std::size_t k_hash_size = 1U << k_hash_bits;
    constexpr std::uint32_t k_empty = 0xFFFFFFFFU;
    std::vector<std::uint32_t> head(k_hash_size, k_empty);

    auto hash3 = [&](std::size_t p) -> std::size_t {
        const std::uint32_t v = (static_cast<std::uint32_t>(input[p]) << 16U) |
                                (static_cast<std::uint32_t>(input[p + 1]) << 8U) |
                                static_cast<std::uint32_t>(input[p + 2]);
        return ((v * 2654435761U) >> (32U - k_hash_bits)) & (k_hash_size - 1U);
    };

    std::size_t i = 0;
    while (i < input.size()) {
        std::size_t best_len = 0;
        std::size_t best_dist = 0;
        if (i + 2 < input.size()) {
            const std::size_t h = hash3(i);
            const std::uint32_t cand = head[h];
            head[h] = static_cast<std::uint32_t>(i);
            if (cand != k_empty && i > cand && (i - cand) <= 32768) {
                const std::size_t max_len = std::min<std::size_t>(258, input.size() - i);
                std::size_t len = 0;
                while (len < max_len && input[cand + len] == input[i + len]) {
                    ++len;
                }
                if (len >= 3) {
                    best_len = len;
                    best_dist = i - cand;
                }
            }
        }
        if (best_len >= 3) {
            write_fixed_length(bw, best_len);
            write_fixed_distance(bw, best_dist);
            const std::size_t end_p = std::min(i + best_len, input.size());
            for (std::size_t k = i + 1; k + 2 < end_p; ++k) {
                head[hash3(k)] = static_cast<std::uint32_t>(k);
            }
            i += best_len;
        } else {
            write_fixed_litlen(bw, input[i]);
            ++i;
        }
    }
    write_fixed_litlen(bw, 256);  // End of block
    bw.flush_to_byte();
    return bw.out;
}

inline std::vector<std::uint8_t> deflate_stored(std::span<const std::uint8_t> input) {
    std::vector<std::uint8_t> out;
    std::size_t pos = 0;
    do {
        const std::size_t chunk = std::min<std::size_t>(65535, input.size() - pos);
        const bool is_final = (pos + chunk == input.size());
        out.push_back(is_final ? std::uint8_t{0x01} : std::uint8_t{0x00});
        const std::uint16_t len = static_cast<std::uint16_t>(chunk);
        const std::uint16_t nlen = static_cast<std::uint16_t>(~len);
        out.push_back(static_cast<std::uint8_t>(len & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((len >> 8U) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>(nlen & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((nlen >> 8U) & 0xFFU));
        out.insert(out.end(), input.begin() + static_cast<std::ptrdiff_t>(pos),
                   input.begin() + static_cast<std::ptrdiff_t>(pos + chunk));
        pos += chunk;
    } while (pos < input.size());
    return out;
}

inline void_result inflate_huffman_block(bit_reader& br, const huffman_decoder& litlen_dec,
                                         const huffman_decoder& dist_dec,
                                         std::size_t max_output_bytes,
                                         std::vector<std::uint8_t>& out) {
    while (true) {
        std::uint16_t sym = 0;
        if (!litlen_dec.decode(br, sym)) {
            return void_result::err(error_code::protocol_violation,
                                    "malformed deflate literal/length symbol");
        }
        if (sym < 256) {
            if (out.size() >= max_output_bytes) {
                return void_result::err(error_code::message_too_large,
                                        "gzip decompressed output exceeds max_output_bytes");
            }
            out.push_back(static_cast<std::uint8_t>(sym));
        } else if (sym == 256) {
            return kcenon::network::ok();
        } else if (sym <= 285) {
            const std::size_t lidx = static_cast<std::size_t>(sym - 257);
            std::uint32_t extra = 0;
            if (!br.read_bits(k_len_extra[lidx], extra)) {
                return void_result::err(error_code::protocol_violation,
                                        "truncated deflate length extra bits");
            }
            const std::size_t length = static_cast<std::size_t>(k_len_base[lidx]) + extra;

            std::uint16_t dsym = 0;
            if (!dist_dec.decode(br, dsym) || dsym >= 30) {
                return void_result::err(error_code::protocol_violation,
                                        "malformed deflate distance symbol");
            }
            std::uint32_t dextra = 0;
            if (!br.read_bits(k_dist_extra[dsym], dextra)) {
                return void_result::err(error_code::protocol_violation,
                                        "truncated deflate distance extra bits");
            }
            const std::size_t dist = static_cast<std::size_t>(k_dist_base[dsym]) + dextra;
            if (dist == 0 || dist > out.size()) {
                return void_result::err(error_code::protocol_violation,
                                        "deflate back-reference distance out of range");
            }
            if (out.size() + length > max_output_bytes) {
                return void_result::err(error_code::message_too_large,
                                        "gzip decompressed output exceeds max_output_bytes");
            }
            for (std::size_t k = 0; k < length; ++k) {
                out.push_back(out[out.size() - dist]);
            }
        } else {
            return void_result::err(error_code::protocol_violation, "invalid deflate symbol > 285");
        }
    }
}

}  // namespace detail

// Compress raw bytes into RFC 1951 raw DEFLATE stream (zero external dependencies).
[[nodiscard]] inline std::vector<std::uint8_t> deflate_raw(std::span<const std::uint8_t> input) {
    auto compressed = detail::deflate_fixed_lz77(input);
    auto stored = detail::deflate_stored(input);
    return (compressed.size() <= stored.size()) ? std::move(compressed) : std::move(stored);
}

// Decompress RFC 1951 raw DEFLATE stream with strict max_output_bytes zip-bomb protection.
// When allow_sync_flush_eof is true, stops cleanly after consuming an empty sync-flush block
// (0x00 0x00 0xFF 0xFF) at EOF, as required by RFC 7692 (WebSocket permessage-deflate).
[[nodiscard]] inline result<std::vector<std::uint8_t>> inflate_raw(
    std::span<const std::uint8_t> raw, std::size_t max_output_bytes = 4 * 1024 * 1024,
    bool allow_sync_flush_eof = false) {
    // Build fixed Huffman tables once
    static const detail::huffman_decoder k_fixed_litlen = []() {
        std::array<std::uint8_t, 288> lens{};
        for (int i = 0; i <= 143; ++i)
            lens[static_cast<std::size_t>(i)] = 8;
        for (int i = 144; i <= 255; ++i)
            lens[static_cast<std::size_t>(i)] = 9;
        for (int i = 256; i <= 279; ++i)
            lens[static_cast<std::size_t>(i)] = 7;
        for (int i = 280; i <= 287; ++i)
            lens[static_cast<std::size_t>(i)] = 8;
        detail::huffman_decoder d;
        (void)d.build(lens);
        return d;
    }();
    static const detail::huffman_decoder k_fixed_dist = []() {
        std::array<std::uint8_t, 32> lens{};
        lens.fill(5);
        detail::huffman_decoder d;
        (void)d.build(lens);
        return d;
    }();

    detail::bit_reader br{raw};
    std::vector<std::uint8_t> out;

    bool bfinal = false;
    while (!bfinal) {
        std::uint32_t bf = 0;
        std::uint32_t btype = 0;
        if (!br.read_bits(1, bf) || !br.read_bits(2, btype)) {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "truncated deflate block header");
        }
        bfinal = (bf != 0);
        if (btype == 0) {
            br.align_byte();
            std::uint16_t len = 0;
            std::uint16_t nlen = 0;
            if (!br.read_aligned_u16(len) || !br.read_aligned_u16(nlen)) {
                return result<std::vector<std::uint8_t>>::err(
                    error_code::protocol_violation, "truncated deflate stored block header");
            }
            if (static_cast<std::uint16_t>(len ^ 0xFFFFU) != nlen) {
                return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                              "invalid deflate stored block NLEN");
            }
            if (out.size() + len > max_output_bytes) {
                return result<std::vector<std::uint8_t>>::err(
                    error_code::message_too_large,
                    "gzip decompressed output exceeds max_output_bytes");
            }
            if (!br.read_aligned_bytes(len, out)) {
                return result<std::vector<std::uint8_t>>::err(
                    error_code::protocol_violation, "truncated deflate stored block payload");
            }
            if (allow_sync_flush_eof && !bfinal && len == 0 && br.remaining_bytes_aligned() == 0) {
                break;
            }
        } else if (btype == 1) {
            auto r = detail::inflate_huffman_block(br, k_fixed_litlen, k_fixed_dist,
                                                   max_output_bytes, out);
            if (r.is_err()) {
                return result<std::vector<std::uint8_t>>::err(r.error());
            }
        } else if (btype == 2) {
            std::uint32_t hlit = 0;
            std::uint32_t hdist = 0;
            std::uint32_t hclen = 0;
            if (!br.read_bits(5, hlit) || !br.read_bits(5, hdist) || !br.read_bits(4, hclen)) {
                return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                              "truncated dynamic Huffman header");
            }
            const std::size_t nlit = hlit + 257;
            const std::size_t ndist = hdist + 1;
            const std::size_t nclen = hclen + 4;
            if (nlit > 286 || ndist > 30) {
                return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                              "invalid dynamic Huffman table size");
            }
            static constexpr std::array<std::uint8_t, 19> k_cl_order = {
                16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            std::array<std::uint8_t, 19> cl_lens{};
            for (std::size_t i = 0; i < nclen; ++i) {
                std::uint32_t v = 0;
                if (!br.read_bits(3, v)) {
                    return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                                  "truncated code-length alphabet");
                }
                cl_lens[k_cl_order[i]] = static_cast<std::uint8_t>(v);
            }
            detail::huffman_decoder cl_dec;
            if (!cl_dec.build(cl_lens)) {
                return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                              "invalid code-length Huffman tree");
            }
            std::vector<std::uint8_t> lengths;
            lengths.reserve(nlit + ndist);
            while (lengths.size() < nlit + ndist) {
                std::uint16_t sym = 0;
                if (!cl_dec.decode(br, sym)) {
                    return result<std::vector<std::uint8_t>>::err(
                        error_code::protocol_violation, "malformed dynamic code-length stream");
                }
                if (sym < 16) {
                    lengths.push_back(static_cast<std::uint8_t>(sym));
                } else if (sym == 16) {
                    if (lengths.empty()) {
                        return result<std::vector<std::uint8_t>>::err(
                            error_code::protocol_violation, "repeat-prev with empty table");
                    }
                    std::uint32_t rep = 0;
                    if (!br.read_bits(2, rep)) {
                        return result<std::vector<std::uint8_t>>::err(
                            error_code::protocol_violation, "truncated repeat-prev count");
                    }
                    const std::uint8_t prev = lengths.back();
                    for (std::uint32_t r = 0; r < 3 + rep; ++r) {
                        lengths.push_back(prev);
                    }
                } else if (sym == 17) {
                    std::uint32_t rep = 0;
                    if (!br.read_bits(3, rep)) {
                        return result<std::vector<std::uint8_t>>::err(
                            error_code::protocol_violation, "truncated zero-repeat-3 count");
                    }
                    lengths.insert(lengths.end(), 3 + rep, 0);
                } else if (sym == 18) {
                    std::uint32_t rep = 0;
                    if (!br.read_bits(7, rep)) {
                        return result<std::vector<std::uint8_t>>::err(
                            error_code::protocol_violation, "truncated zero-repeat-11 count");
                    }
                    lengths.insert(lengths.end(), 11 + rep, 0);
                } else {
                    return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                                  "invalid code-length symbol");
                }
                if (lengths.size() > nlit + ndist) {
                    return result<std::vector<std::uint8_t>>::err(
                        error_code::protocol_violation, "dynamic Huffman code lengths overflow");
                }
            }
            detail::huffman_decoder dyn_litlen;
            detail::huffman_decoder dyn_dist;
            if (!dyn_litlen.build(std::span<const std::uint8_t>(lengths.data(), nlit)) ||
                !dyn_dist.build(std::span<const std::uint8_t>(lengths.data() + nlit, ndist))) {
                return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                              "invalid dynamic Huffman trees");
            }
            auto r = detail::inflate_huffman_block(br, dyn_litlen, dyn_dist, max_output_bytes, out);
            if (r.is_err()) {
                return result<std::vector<std::uint8_t>>::err(r.error());
            }
        } else {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "reserved deflate block type 3");
        }
    }
    return result<std::vector<std::uint8_t>>::ok(std::move(out));
}

// Compress raw bytes into RFC 1952 GZIP format (zero external dependencies).
[[nodiscard]] inline std::vector<std::uint8_t> gzip_compress(std::span<const std::uint8_t> input) {
    auto payload = deflate_raw(input);

    std::vector<std::uint8_t> out;
    out.reserve(10 + payload.size() + 8);
    // RFC 1952 10-byte header: ID1, ID2, CM=8 (deflate), FLG=0, MTIME=0, XFL=0, OS=255
    out.push_back(0x1F);
    out.push_back(0x8B);
    out.push_back(0x08);
    out.push_back(0x00);
    out.push_back(0x00);
    out.push_back(0x00);
    out.push_back(0x00);
    out.push_back(0x00);
    out.push_back(0x00);
    out.push_back(0xFF);

    out.insert(out.end(), payload.begin(), payload.end());

    const std::uint32_t crc = detail::crc32_ieee(input);
    const std::uint32_t isize = static_cast<std::uint32_t>(input.size() & 0xFFFFFFFFU);
    out.push_back(static_cast<std::uint8_t>(crc & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((crc >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((crc >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((crc >> 24U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(isize & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((isize >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((isize >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((isize >> 24U) & 0xFFU));
    return out;
}

// Decompress RFC 1952 GZIP stream with strict max_output_bytes zip-bomb protection.
[[nodiscard]] inline result<std::vector<std::uint8_t>> gzip_decompress(
    std::span<const std::uint8_t> gz, std::size_t max_output_bytes = 4 * 1024 * 1024) {
    if (gz.size() < 18) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "truncated gzip stream");
    }
    if (gz[0] != 0x1F || gz[1] != 0x8B || gz[2] != 0x08) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "invalid gzip magic or compression method");
    }
    const std::uint8_t flg = gz[3];
    if ((flg & 0xE0U) != 0) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "reserved gzip header flags set");
    }

    std::size_t pos = 10;
    if ((flg & 0x04U) != 0) {  // FEXTRA
        if (pos + 2 > gz.size() - 8) {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "truncated gzip FEXTRA length");
        }
        const std::size_t xlen =
            static_cast<std::size_t>(gz[pos]) | (static_cast<std::size_t>(gz[pos + 1]) << 8U);
        pos += 2;
        if (pos + xlen > gz.size() - 8) {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "truncated gzip FEXTRA data");
        }
        pos += xlen;
    }
    if ((flg & 0x08U) != 0) {  // FNAME
        while (pos < gz.size() - 8 && gz[pos] != 0) {
            ++pos;
        }
        if (pos >= gz.size() - 8) {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "unterminated gzip FNAME");
        }
        ++pos;
    }
    if ((flg & 0x10U) != 0) {  // FCOMMENT
        while (pos < gz.size() - 8 && gz[pos] != 0) {
            ++pos;
        }
        if (pos >= gz.size() - 8) {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "unterminated gzip FCOMMENT");
        }
        ++pos;
    }
    if ((flg & 0x02U) != 0) {  // FHCRC
        if (pos + 2 > gz.size() - 8) {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "truncated gzip FHCRC");
        }
        pos += 2;
    }

    auto inflated = inflate_raw(gz.subspan(pos, gz.size() - pos - 8), max_output_bytes, false);
    if (inflated.is_err()) {
        return result<std::vector<std::uint8_t>>::err(inflated.error());
    }
    auto out = std::move(inflated.value());

    // Verify 8-byte RFC 1952 trailer (CRC-32 + ISIZE)
    const std::size_t tr = gz.size() - 8;
    const std::uint32_t expected_crc = static_cast<std::uint32_t>(gz[tr]) |
                                       (static_cast<std::uint32_t>(gz[tr + 1]) << 8U) |
                                       (static_cast<std::uint32_t>(gz[tr + 2]) << 16U) |
                                       (static_cast<std::uint32_t>(gz[tr + 3]) << 24U);
    const std::uint32_t expected_isize = static_cast<std::uint32_t>(gz[tr + 4]) |
                                         (static_cast<std::uint32_t>(gz[tr + 5]) << 8U) |
                                         (static_cast<std::uint32_t>(gz[tr + 6]) << 16U) |
                                         (static_cast<std::uint32_t>(gz[tr + 7]) << 24U);

    if (detail::crc32_ieee(out) != expected_crc) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "gzip CRC-32 mismatch");
    }
    if (static_cast<std::uint32_t>(out.size() & 0xFFFFFFFFU) != expected_isize) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "gzip ISIZE mismatch");
    }
    return result<std::vector<std::uint8_t>>::ok(std::move(out));
}

}  // namespace grpc
}  // namespace abi
}  // namespace kcenon::network
