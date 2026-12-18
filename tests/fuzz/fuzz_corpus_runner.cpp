// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Deterministic standalone fuzz corpus & mutation regression driver (ISS-165 / TST-FUZ-08)
// Runs both HTTP/1.1 and WebSocket fuzz targets over seed corpora + 2,000 PRNG mutations each.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <vector>

namespace kcenon::network::fuzz {
void fuzz_http1_input(const std::uint8_t* data, std::size_t size);
void fuzz_http1_request_input(const std::uint8_t* data, std::size_t size);
void fuzz_ws_input(const std::uint8_t* data, std::size_t size);
void fuzz_h2_input(const std::uint8_t* data, std::size_t size);
void fuzz_h3_input(const std::uint8_t* data, std::size_t size);
void fuzz_grpc_input(const std::uint8_t* data, std::size_t size);
}  // namespace kcenon::network::fuzz

namespace {

struct xorshift64 {
    std::uint64_t state{0x9E3779B97F4A7C15ULL};
    std::uint64_t next() noexcept {
        std::uint64_t x = state;
        x ^= x << 13U;
        x ^= x >> 7U;
        x ^= x << 17U;
        state = x;
        return x;
    }
};

std::vector<std::uint8_t> to_bytes(std::string_view sv) {
    return std::vector<std::uint8_t>(sv.begin(), sv.end());
}

void run_mutations(void (*target)(const std::uint8_t*, std::size_t),
                   const std::vector<std::vector<std::uint8_t>>& seeds, std::size_t iterations,
                   std::uint64_t seed_val) {
    xorshift64 rng{seed_val};

    // First run all exact seeds
    for (const auto& s : seeds) {
        target(s.empty() ? nullptr : s.data(), s.size());
    }

    // Mutate seeds deterministically
    std::vector<std::uint8_t> buf;
    for (std::size_t i = 0; i < iterations; ++i) {
        const auto& base = seeds[rng.next() % seeds.size()];
        buf = base;
        const std::size_t mutations = (rng.next() % 4U) + 1U;
        for (std::size_t m = 0; m < mutations; ++m) {
            const std::uint64_t op = rng.next() % 4U;
            if (op == 0 && !buf.empty()) {
                // Bit flip
                const std::size_t idx = rng.next() % buf.size();
                buf[idx] ^= static_cast<std::uint8_t>(1U << (rng.next() % 8U));
            } else if (op == 1 && !buf.empty()) {
                // Byte overwrite
                const std::size_t idx = rng.next() % buf.size();
                buf[idx] = static_cast<std::uint8_t>(rng.next() & 0xFFU);
            } else if (op == 2 && buf.size() < 512) {
                // Insert random byte
                const std::size_t idx = rng.next() % (buf.size() + 1);
                buf.insert(buf.begin() + static_cast<std::ptrdiff_t>(idx),
                           static_cast<std::uint8_t>(rng.next() & 0xFFU));
            } else if (op == 3 && !buf.empty()) {
                // Erase byte
                const std::size_t idx = rng.next() % buf.size();
                buf.erase(buf.begin() + static_cast<std::ptrdiff_t>(idx));
            }
        }
        target(buf.empty() ? nullptr : buf.data(), buf.size());
    }
}

}  // namespace

int main() {
    const std::vector<std::vector<std::uint8_t>> http_seeds = {
        {},
        to_bytes("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello"),
        to_bytes("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\n"),
        to_bytes("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Length: 5\r\n\r\n"),
        to_bytes("HTTP/1.1 404 Not Found\r\nContent-Length: 99999999999999999999\r\n\r\n"),
        to_bytes("HTTP/1.1 200 OK\r\nBadHeaderNoColon\r\n\r\n"),
        to_bytes("HTTP/1.0 200 OK\r\n\r\n"),
        to_bytes("GARBAGE\r\n\r\n"),
        to_bytes("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nFFFFFFFFFFFFFFFF\r\n"),
        to_bytes("HTTP/1.1 204 No Content\r\nX-A: 1\r\nX-B: 2\r\n\r\n"),
    };

    const std::vector<std::vector<std::uint8_t>> ws_seeds = {
        {},
        {0x81, 0x05, 'h', 'e', 'l', 'l', 'o'},
        {0x81, 0x85, 0x37, 0xFA, 0x21, 0x3D, 0x7F, 0x9F, 0x4D, 0x51, 0x58},
        {0x88, 0x02, 0x03, 0xE8},          // Close 1000
        {0x89, 0x04, 'p', 'i', 'n', 'g'},  // Ping
        {0x8A, 0x00},                      // Pong empty
        {0x82, 0x7E, 0x00, 0x80},          // 16-bit extended length truncated
        {0x82, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF},  // 64-bit MSB set
        {0xC1, 0x00},                                                  // RSV1 set
        {0x09, 0x00},                                                  // Fragmented control frame
        {0x81, 0x02, 0xFF, 0xFE},                                      // Invalid UTF-8 text
    };

    const std::vector<std::vector<std::uint8_t>> h2_seeds = {
        {},
        {0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00},  // Empty SETTINGS
        {0x00, 0x00, 0x06, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x64},
        {0x00, 0x00, 0x08, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 1, 2, 3, 4, 5, 6, 7, 8},  // PING
        {0x00, 0x00, 0x04, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x08},  // RST
        {0x00, 0x00, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00},  // WIN_UPD
        {0x00, 0x00, 0x05, 0x01, 0x05, 0x00, 0x00, 0x00, 0x01, 0x82, 0x84, 0x86, 0x41, 0x8a},
        {0x82, 0x86, 0x84, 0x41, 0x0f, 'w', 'w', 'w', '.', 'e',
         'x',  'a',  'm',  'p',  'l',  'e', '.', 'c', 'o', 'm'},  // HPACK literal
        {0x3F, 0xE1, 0x1F},                                       // HPACK dynamic table size update
        {0x00, 0x00, 0x08, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
         0x00, 0x00},  // GOAWAY
    };

    const std::vector<std::vector<std::uint8_t>> h3_seeds = {
        {},
        {0x04, 0x00},                          // Empty H3 SETTINGS
        {0x01, 0x04, 0x00, 0x00, 0xD1, 0xD7},  // H3 HEADERS (:method GET, :scheme https)
        {0x01, 0x04, 0x00, 0x00, 0xD1, 0xD7, 0x00, 0x05, 'h', 'e', 'l', 'l', 'o'},
        {0x00, 0x00, 0xD9, 0x51, 0x04, 't', 'e', 's', 't'},  // QPACK static + literal
        {0x3F, 0x01, 0x40, 0x05, 'x', '-', 'k', 'e', 'y', 0x03, 'v', 'a', 'l'},  // QPACK dyn
        {0xC0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF},                        // 8-byte varint
        {0x80, 0x00, 0x00, 0x01},                                                // 4-byte varint
    };

    const std::vector<std::vector<std::uint8_t>> grpc_seeds = {
        {},
        {0x00, 0x00, 0x00, 0x00, 0x00},  // Empty message
        {0x00, 0x00, 0x00, 0x00, 0x05, 'h', 'e', 'l', 'l', 'o'},
        {0x01, 0x00, 0x00, 0x00, 0x02, 0x1F, 0x8B},  // Compressed flag set
        {0x00, 0xFF, 0xFF, 0xFF, 0xFF},              // Oversized length
        to_bytes("500m"),
        to_bytes("2S"),
        to_bytes("99999999H"),
        to_bytes("invalid"),
    };

    const std::vector<std::vector<std::uint8_t>> http_req_seeds = {
        {},
        to_bytes("GET / HTTP/1.1\r\nHost: localhost\r\n\r\n"),
        to_bytes("POST /api/data HTTP/1.1\r\nHost: example.com\r\nContent-Length: 5\r\n\r\nhello"),
        to_bytes("POST /upload HTTP/1.1\r\nHost: example.com\r\nTransfer-Encoding: chunked\r\n\r\n"
                 "5\r\nhello\r\n0\r\n\r\n"),
        to_bytes(
            "POST /smuggle HTTP/1.1\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n"),
        to_bytes("GET /bad HTTP/1.1\r\nBadHeaderNoColon\r\n\r\n"),
        to_bytes("INVALID_REQUEST_LINE\r\n\r\n"),
        to_bytes("POST / HTTP/1.1\r\nContent-Length: 99999999999999999999\r\n\r\n"),
    };

    constexpr std::size_t kIterations = 2000;
    run_mutations(&kcenon::network::fuzz::fuzz_http1_input, http_seeds, kIterations,
                  0x1122334455667788ULL);
    run_mutations(&kcenon::network::fuzz::fuzz_http1_request_input, http_req_seeds, kIterations,
                  0x2233445566778899ULL);
    run_mutations(&kcenon::network::fuzz::fuzz_ws_input, ws_seeds, kIterations,
                  0x8877665544332211ULL);
    run_mutations(&kcenon::network::fuzz::fuzz_h2_input, h2_seeds, kIterations,
                  0xCAFEBABE12345678ULL);
    run_mutations(&kcenon::network::fuzz::fuzz_h3_input, h3_seeds, kIterations,
                  0xDEADBEEF87654321ULL);
    run_mutations(&kcenon::network::fuzz::fuzz_grpc_input, grpc_seeds, kIterations,
                  0x0F1E2D3C4B5A6978ULL);

    std::printf(
        "[PASS] fuzz_corpus_runner (%zu HTTP/1.1 resp + %zu HTTP/1.1 req + %zu WebSocket + "
        "%zu HTTP/2 + %zu HTTP/3 + %zu gRPC mutations, ASan+UBSan clean)\n",
        kIterations + http_seeds.size(), kIterations + http_req_seeds.size(),
        kIterations + ws_seeds.size(), kIterations + h2_seeds.size(), kIterations + h3_seeds.size(),
        kIterations + grpc_seeds.size());
    return 0;
}
