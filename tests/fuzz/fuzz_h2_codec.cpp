// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// libFuzzer / ClusterFuzzLite target for HTTP/2 HPACK & Connection State Machine (RFC 7541 / 9113)
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "http2/h2_connection.h"
#include "http2/hpack.h"

namespace kcenon::network::fuzz {

void fuzz_h2_input(const std::uint8_t* data, std::size_t size) {
    using namespace kcenon::network::http2_internal;
    using namespace kcenon::network::http2;

    // 1. Fuzz HPACK decoder directly
    {
        hpack_codec dec(4096, 8192);
        (void)dec.decode(std::span<const std::uint8_t>(data, size));
    }

    // 2. Fuzz HTTP/2 server connection state machine (with and without client preface)
    h2_limits limits{};
    limits.max_frame_size = 16384;
    limits.max_concurrent_streams = 16;
    limits.max_header_list_size = 8192;
    limits.max_body_bytes = 64 * 1024;
    limits.max_rst_stream_per_conn = 8;
    limits.max_continuation_frames = 4;

    {
        h2_connection srv(h2_role::server, limits);
        srv.start();
        static constexpr std::uint8_t kPreface[] = {'P',  'R',  'I', ' ', '*',  ' ',  'H',  'T',
                                                    'T',  'P',  '/', '2', '.',  '0',  '\r', '\n',
                                                    '\r', '\n', 'S', 'M', '\r', '\n', '\r', '\n'};
        (void)srv.feed(std::span<const std::uint8_t>(kPreface, sizeof(kPreface)));
        (void)srv.feed(std::span<const std::uint8_t>(data, size));
        (void)srv.take_outbound();
    }

    // 3. Fuzz HTTP/2 client connection incrementally in small chunks
    if (size > 0) {
        h2_connection cli(h2_role::client, limits);
        cli.start();
        const std::size_t step = (data[0] % 9U) + 1U;
        for (std::size_t pos = 0; pos < size; pos += step) {
            const std::size_t n = std::min(step, size - pos);
            auto r = cli.feed(std::span<const std::uint8_t>(data + pos, n));
            if (r.is_err()) {
                break;
            }
        }
        (void)cli.take_outbound();
    }
}

}  // namespace kcenon::network::fuzz

#ifndef KCENON_FUZZ_STANDALONE
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    kcenon::network::fuzz::fuzz_h2_input(data, size);
    return 0;
}
#endif
