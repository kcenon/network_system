// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// libFuzzer / ClusterFuzzLite target for HTTP/1.1 parser & serializer (ISS-165 / TST-FUZ-08)
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

#include "http/http1_parser.h"

namespace kcenon::network::fuzz {

void fuzz_http1_input(const std::uint8_t* data, std::size_t size) {
    using namespace kcenon::network::http_internal;

    http_limits limits{};
    limits.max_header_bytes = 8 * 1024;
    limits.max_header_count = 64;
    limits.max_body_bytes = 64 * 1024;

    // 1. Feed entire buffer at once
    {
        http1_response_parser parser(limits);
        (void)parser.feed(std::span<const std::uint8_t>(data, size));
    }

    // 2. Feed in small incremental chunks (tests state machine across arbitrary splits)
    if (size > 0) {
        http1_response_parser parser(limits);
        const std::size_t step = (data[0] % 7U) + 1U;
        for (std::size_t pos = 0; pos < size; pos += step) {
            const std::size_t n = std::min(step, size - pos);
            auto r = parser.feed(std::span<const std::uint8_t>(data + pos, n));
            if (r.is_err() || r.value()) {
                break;
            }
        }
    }

    // 3. Exercise request serializer with fuzz-derived method/target/header/body
    if (size >= 4) {
        http_request req{};
        const std::size_t mlen = std::min<std::size_t>(data[0] % 16U, size - 1);
        req.method.assign(reinterpret_cast<const char*>(data + 1), mlen);
        const std::size_t off = 1 + mlen;
        if (off < size) {
            const std::size_t tlen = std::min<std::size_t>(data[0] % 32U, size - off);
            req.target.assign(reinterpret_cast<const char*>(data + off), tlen);
            const std::size_t rem = off + tlen;
            if (rem < size) {
                std::string val(reinterpret_cast<const char*>(data + rem),
                                std::min<std::size_t>(size - rem, 64));
                req.headers.emplace_back("X-Fuzz", val);
                req.body.assign(data + rem, data + size);
            }
        }
        (void)serialize_http1_request(req);
    }
}

}  // namespace kcenon::network::fuzz

#ifndef KCENON_FUZZ_STANDALONE
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    kcenon::network::fuzz::fuzz_http1_input(data, size);
    return 0;
}
#endif
