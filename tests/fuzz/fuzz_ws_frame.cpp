// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// libFuzzer / ClusterFuzzLite target for RFC 6455 WebSocket frame codec (ISS-165 / TST-FUZ-08)
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "ws/ws_frame.h"

namespace kcenon::network::fuzz {

void fuzz_ws_input(const std::uint8_t* data, std::size_t size) {
    using namespace kcenon::network::ws_internal;

    ws_limits limits{};
    limits.max_frame_payload = 64 * 1024;

    // 1. Decode as both server (expect_masked=true) and client (expect_masked=false),
    //    both with and without RFC 7692 RSV1 (permessage-deflate) enabled.
    for (bool allow_rsv1 : {false, true}) {
        limits.allow_rsv1 = allow_rsv1;
        for (bool expect_masked : {false, true}) {
            ws_frame_decoder dec(expect_masked, limits);
            auto res = dec.feed(std::span<const std::uint8_t>(data, size));
            if (res.is_ok()) {
                for (const auto& f : res.value()) {
                    // Round-trip re-encode every decoded valid frame
                    (void)encode_ws_frame(f, !expect_masked);
                }
            }
        }
    }

    // 2. Incremental byte/chunk streaming decode
    if (size > 0) {
        const bool expect_masked = (data[0] & 0x01U) != 0;
        const std::size_t step = ((data[0] >> 1U) % 5U) + 1U;
        ws_frame_decoder dec(expect_masked, limits);
        for (std::size_t pos = 0; pos < size; pos += step) {
            const std::size_t n = std::min(step, size - pos);
            auto res = dec.feed(std::span<const std::uint8_t>(data + pos, n));
            if (res.is_err()) {
                break;
            }
        }
    }

    // 3. Exercise UTF-8 validator and Sec-WebSocket-Accept key computation
    (void)is_valid_utf8(std::span<const std::uint8_t>(data, size));
    if (size > 0 && size <= 128) {
        (void)compute_ws_accept_key(std::string_view(reinterpret_cast<const char*>(data), size));
    }
}

}  // namespace kcenon::network::fuzz

#ifndef KCENON_FUZZ_STANDALONE
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    kcenon::network::fuzz::fuzz_ws_input(data, size);
    return 0;
}
#endif
