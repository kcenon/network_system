// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "ws/ws_frame.h"

#include <kcenon/network/crypto_random.h>

#include <array>
#include <cstring>

namespace kcenon::network::ws_internal {

namespace {

inline std::uint32_t rotl32(std::uint32_t x, unsigned int n) noexcept {
    return (x << n) | (x >> (32U - n));
}

// Minimal RFC 3174 SHA-1 strictly for RFC 6455 Sec-WebSocket-Accept (non-cryptographic handshake
// hash)
std::array<std::uint8_t, 20> sha1_bytes(std::string_view input) {
    std::uint32_t h0 = 0x67452301U;
    std::uint32_t h1 = 0xEFCDAB89U;
    std::uint32_t h2 = 0x98BADCFEU;
    std::uint32_t h3 = 0x10325476U;
    std::uint32_t h4 = 0xC3D2E1F0U;

    std::vector<std::uint8_t> msg(input.begin(), input.end());
    const std::uint64_t bit_len = static_cast<std::uint64_t>(msg.size()) * 8ULL;
    msg.push_back(0x80U);
    while ((msg.size() % 64U) != 56U) {
        msg.push_back(0x00U);
    }
    for (int i = 7; i >= 0; --i) {
        msg.push_back(static_cast<std::uint8_t>((bit_len >> (i * 8)) & 0xFFU));
    }

    for (std::size_t off = 0; off < msg.size(); off += 64) {
        std::uint32_t w[80]{};
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<std::uint32_t>(msg[off + i * 4]) << 24) |
                   (static_cast<std::uint32_t>(msg[off + i * 4 + 1]) << 16) |
                   (static_cast<std::uint32_t>(msg[off + i * 4 + 2]) << 8) |
                   (static_cast<std::uint32_t>(msg[off + i * 4 + 3]));
        }
        for (int i = 16; i < 80; ++i) {
            w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }
        std::uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; ++i) {
            std::uint32_t f = 0, k = 0;
            if (i < 20) {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999U;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1U;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCU;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6U;
            }
            std::uint32_t temp = rotl32(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = rotl32(b, 30);
            b = a;
            a = temp;
        }
        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
    }

    std::array<std::uint8_t, 20> out{};
    const std::uint32_t hs[5] = {h0, h1, h2, h3, h4};
    for (int i = 0; i < 5; ++i) {
        out[i * 4] = static_cast<std::uint8_t>((hs[i] >> 24) & 0xFFU);
        out[i * 4 + 1] = static_cast<std::uint8_t>((hs[i] >> 16) & 0xFFU);
        out[i * 4 + 2] = static_cast<std::uint8_t>((hs[i] >> 8) & 0xFFU);
        out[i * 4 + 3] = static_cast<std::uint8_t>(hs[i] & 0xFFU);
    }
    return out;
}

std::string base64_encode(std::span<const std::uint8_t> data) {
    static constexpr char tbl[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    for (std::size_t i = 0; i < data.size(); i += 3) {
        std::uint32_t v = static_cast<std::uint32_t>(data[i]) << 16;
        if (i + 1 < data.size())
            v |= static_cast<std::uint32_t>(data[i + 1]) << 8;
        if (i + 2 < data.size())
            v |= static_cast<std::uint32_t>(data[i + 2]);
        out.push_back(tbl[(v >> 18) & 0x3FU]);
        out.push_back(tbl[(v >> 12) & 0x3FU]);
        out.push_back((i + 1 < data.size()) ? tbl[(v >> 6) & 0x3FU] : '=');
        out.push_back((i + 2 < data.size()) ? tbl[v & 0x3FU] : '=');
    }
    return out;
}

bool is_control_opcode(ws_opcode op) noexcept {
    return (static_cast<std::uint8_t>(op) & 0x08U) != 0;
}

bool is_valid_opcode(std::uint8_t raw) noexcept {
    return raw == 0x0 || raw == 0x1 || raw == 0x2 || raw == 0x8 || raw == 0x9 || raw == 0xA;
}

bool is_valid_close_code(std::uint16_t code) noexcept {
    if (code < 1000 || code >= 5000)
        return false;
    if (code == 1004 || code == 1005 || code == 1006 || code == 1015)
        return false;
    if (code >= 1016 && code <= 2999)
        return false;
    return true;
}

}  // namespace

std::string compute_ws_accept_key(std::string_view client_key) {
    static constexpr std::string_view guid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::string combined;
    combined.reserve(client_key.size() + guid.size());
    combined.append(client_key);
    combined.append(guid);
    auto digest = sha1_bytes(combined);
    return base64_encode(digest);
}

bool is_valid_utf8(std::span<const std::uint8_t> bytes) noexcept {
    std::size_t i = 0;
    while (i < bytes.size()) {
        std::uint8_t c = bytes[i];
        if (c <= 0x7F) {
            ++i;
        } else if (c >= 0xC2 && c <= 0xDF) {
            if (i + 1 >= bytes.size() || (bytes[i + 1] & 0xC0) != 0x80)
                return false;
            i += 2;
        } else if (c >= 0xE0 && c <= 0xEF) {
            if (i + 2 >= bytes.size())
                return false;
            std::uint8_t c1 = bytes[i + 1], c2 = bytes[i + 2];
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80)
                return false;
            if (c == 0xE0 && c1 < 0xA0)
                return false;  // overlong
            if (c == 0xED && c1 >= 0xA0)
                return false;  // surrogate
            i += 3;
        } else if (c >= 0xF0 && c <= 0xF4) {
            if (i + 3 >= bytes.size())
                return false;
            std::uint8_t c1 = bytes[i + 1], c2 = bytes[i + 2], c3 = bytes[i + 3];
            if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80)
                return false;
            if (c == 0xF0 && c1 < 0x90)
                return false;  // overlong
            if (c == 0xF4 && c1 > 0x8F)
                return false;  // > U+10FFFF
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

result<std::vector<std::uint8_t>> encode_ws_frame(const ws_frame& frame, bool mask) {
    if (is_control_opcode(frame.opcode)) {
        if (!frame.fin || frame.payload.size() > 125 || frame.rsv1) {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "invalid WebSocket control frame");
        }
    }
    std::vector<std::uint8_t> out;
    out.reserve(14 + frame.payload.size());
    std::uint8_t b0 =
        static_cast<std::uint8_t>((frame.fin ? 0x80U : 0x00U) | (frame.rsv1 ? 0x40U : 0x00U) |
                                  (static_cast<std::uint8_t>(frame.opcode) & 0x0FU));
    out.push_back(b0);

    const std::size_t len = frame.payload.size();
    std::uint8_t mask_bit = mask ? 0x80U : 0x00U;
    if (len <= 125) {
        out.push_back(static_cast<std::uint8_t>(mask_bit | len));
    } else if (len <= 0xFFFF) {
        out.push_back(static_cast<std::uint8_t>(mask_bit | 126U));
        out.push_back(static_cast<std::uint8_t>((len >> 8) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>(len & 0xFFU));
    } else {
        out.push_back(static_cast<std::uint8_t>(mask_bit | 127U));
        for (int i = 7; i >= 0; --i) {
            out.push_back(
                static_cast<std::uint8_t>((static_cast<std::uint64_t>(len) >> (i * 8)) & 0xFFU));
        }
    }

    if (mask) {
        std::array<std::uint8_t, 4> key{};
        auto rng = crypto_random_bytes(key);
        if (rng.is_err()) {
            return result<std::vector<std::uint8_t>>::err(rng.error());
        }
        out.insert(out.end(), key.begin(), key.end());
        for (std::size_t i = 0; i < len; ++i) {
            out.push_back(frame.payload[i] ^ key[i % 4]);
        }
    } else {
        out.insert(out.end(), frame.payload.begin(), frame.payload.end());
    }
    return result<std::vector<std::uint8_t>>::ok(std::move(out));
}

result<std::vector<ws_frame>> ws_frame_decoder::feed(std::span<const std::uint8_t> data) {
    buf_.insert(buf_.end(), data.begin(), data.end());
    std::vector<ws_frame> frames;

    while (buf_.size() >= 2) {
        std::uint8_t b0 = buf_[0];
        std::uint8_t b1 = buf_[1];

        if ((b0 & 0x30U) != 0) {
            return result<std::vector<ws_frame>>::err(
                error_code::protocol_violation,
                "non-zero WebSocket RSV2/RSV3 bits without extension");
        }
        const bool rsv1 = (b0 & 0x40U) != 0;
        std::uint8_t op_raw = b0 & 0x0FU;
        if (!is_valid_opcode(op_raw)) {
            return result<std::vector<ws_frame>>::err(error_code::protocol_violation,
                                                      "reserved WebSocket opcode");
        }
        ws_opcode op = static_cast<ws_opcode>(op_raw);
        if (rsv1 &&
            (!limits_.allow_rsv1 || is_control_opcode(op) || op == ws_opcode::continuation)) {
            return result<std::vector<ws_frame>>::err(error_code::protocol_violation,
                                                      "non-zero WebSocket RSV1 bit not permitted");
        }
        bool fin = (b0 & 0x80U) != 0;
        bool masked = (b1 & 0x80U) != 0;

        if (masked != expect_masked_) {
            return result<std::vector<ws_frame>>::err(error_code::protocol_violation,
                                                      "WebSocket mask direction violation");
        }

        std::size_t pos = 2;
        std::uint64_t payload_len = b1 & 0x7FU;
        if (payload_len == 126) {
            if (buf_.size() < pos + 2)
                break;
            payload_len = (static_cast<std::uint64_t>(buf_[pos]) << 8) | buf_[pos + 1];
            if (payload_len < 126) {
                return result<std::vector<ws_frame>>::err(error_code::protocol_violation,
                                                          "non-canonical 16-bit WebSocket length");
            }
            pos += 2;
        } else if (payload_len == 127) {
            if (buf_.size() < pos + 8)
                break;
            if ((buf_[pos] & 0x80U) != 0) {
                return result<std::vector<ws_frame>>::err(error_code::protocol_violation,
                                                          "MSB set on 64-bit WebSocket length");
            }
            payload_len = 0;
            for (int i = 0; i < 8; ++i) {
                payload_len = (payload_len << 8) | buf_[pos + i];
            }
            if (payload_len <= 0xFFFF) {
                return result<std::vector<ws_frame>>::err(error_code::protocol_violation,
                                                          "non-canonical 64-bit WebSocket length");
            }
            pos += 8;
        }

        if (is_control_opcode(op)) {
            if (!fin || payload_len > 125) {
                return result<std::vector<ws_frame>>::err(
                    error_code::protocol_violation,
                    "fragmented or oversized WebSocket control frame");
            }
        }
        if (payload_len > limits_.max_frame_payload) {
            return result<std::vector<ws_frame>>::err(
                error_code::protocol_violation, "WebSocket payload exceeds max_frame_payload");
        }

        std::array<std::uint8_t, 4> mask_key{};
        if (masked) {
            if (buf_.size() < pos + 4)
                break;
            std::memcpy(mask_key.data(), buf_.data() + pos, 4);
            pos += 4;
        }

        if (buf_.size() < pos + payload_len)
            break;

        ws_frame f{};
        f.fin = fin;
        f.opcode = op;
        f.masked = masked;
        f.rsv1 = rsv1;
        f.payload.resize(static_cast<std::size_t>(payload_len));
        for (std::size_t i = 0; i < payload_len; ++i) {
            f.payload[i] = masked ? (buf_[pos + i] ^ mask_key[i % 4]) : buf_[pos + i];
        }

        if (op == ws_opcode::text && fin && !rsv1 && !is_valid_utf8(f.payload)) {
            return result<std::vector<ws_frame>>::err(error_code::protocol_violation,
                                                      "invalid UTF-8 in WebSocket text frame");
        }
        if (op == ws_opcode::close) {
            if (f.payload.size() == 1) {
                return result<std::vector<ws_frame>>::err(error_code::protocol_violation,
                                                          "invalid 1-byte close payload");
            }
            if (f.payload.size() >= 2) {
                std::uint16_t code = static_cast<std::uint16_t>((f.payload[0] << 8) | f.payload[1]);
                if (!is_valid_close_code(code)) {
                    return result<std::vector<ws_frame>>::err(
                        error_code::protocol_violation, "forbidden WebSocket close status code");
                }
                if (!is_valid_utf8(std::span<const std::uint8_t>(f.payload).subspan(2))) {
                    return result<std::vector<ws_frame>>::err(
                        error_code::protocol_violation, "invalid UTF-8 in WebSocket close reason");
                }
            }
        }

        buf_.erase(buf_.begin(), buf_.begin() + static_cast<std::ptrdiff_t>(pos + payload_len));
        frames.push_back(std::move(f));
    }

    return result<std::vector<ws_frame>>::ok(std::move(frames));
}

}  // namespace kcenon::network::ws_internal
