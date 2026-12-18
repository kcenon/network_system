// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, kcenon
// See the LICENSE file in the project root for full license information.

// libFuzzer / standalone target for HTTP/1.1 request parser & response serializer
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

#include "http/http1_parser.h"

namespace kcenon::network::fuzz {

void fuzz_http1_request_input(const std::uint8_t* data, std::size_t size) {
    using namespace kcenon::network::http_internal;

    http_limits limits{};
    limits.max_header_bytes = 8 * 1024;
    limits.max_header_count = 64;
    limits.max_body_bytes = 64 * 1024;

    // 1. Feed entire buffer at once
    {
        http1_request_parser parser(limits);
        auto res = parser.feed(std::span<const std::uint8_t>(data, size));
        if (res.is_ok() && parser.is_complete()) {
            const auto& req = parser.request();
            (void)serialize_http1_request(req);
        }
    }

    // 2. Feed in small incremental chunks and exercise reset()
    if (size > 0) {
        http1_request_parser parser(limits);
        const std::size_t step = (data[0] % 7U) + 1U;
        for (std::size_t pos = 0; pos < size; pos += step) {
            const std::size_t n = std::min(step, size - pos);
            auto r = parser.feed(std::span<const std::uint8_t>(data + pos, n));
            if (r.is_err() || r.value()) {
                break;
            }
        }
        parser.reset();
        (void)parser.feed(std::span<const std::uint8_t>(data, size));
    }

    // 3. Exercise response serializer with fuzz-derived status/reason/header/body
    if (size >= 4) {
        http_response resp{};
        resp.status_code = 100 + static_cast<int>(data[0] % 500U);
        const std::size_t rlen = std::min<std::size_t>(data[1] % 24U, size - 2);
        resp.reason.assign(reinterpret_cast<const char*>(data + 2), rlen);
        const std::size_t off = 2 + rlen;
        if (off < size) {
            std::string val(reinterpret_cast<const char*>(data + off),
                            std::min<std::size_t>(size - off, 64));
            resp.headers.emplace_back("X-Fuzz-Resp", val);
            resp.body.assign(data + off, data + size);
        }
        (void)serialize_http1_response(resp);
    }
}

}  // namespace kcenon::network::fuzz

#ifndef KCENON_FUZZ_STANDALONE
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    kcenon::network::fuzz::fuzz_http1_request_input(data, size);
    return 0;
}
#endif
