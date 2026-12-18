// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// libFuzzer / ClusterFuzzLite target for gRPC Length-Prefixed-Message & timeout parser
#include <kcenon/network/grpc/grpc_types.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace kcenon::network::fuzz {

void fuzz_grpc_input(const std::uint8_t* data, std::size_t size) {
    using namespace kcenon::network::grpc;

    const std::span<const std::uint8_t> buf(data, size);

    // 1. Fuzz single Length-Prefixed-Message frame decoder (identity & gzip)
    (void)decode_grpc_frame(buf, 64 * 1024);
    (void)decode_grpc_frame(buf, 64 * 1024, grpc_compression::gzip);

    // 2. Fuzz streaming multi-frame decoder (identity & gzip)
    (void)decode_grpc_frames(buf, 64 * 1024, 64);
    (void)decode_grpc_frames(buf, 64 * 1024, 64, grpc_compression::gzip);

    // 3. Fuzz RFC 1952 gzip decompressor directly (zip-bomb & malformed bitstream guard)
    (void)gzip_decompress(buf, 64 * 1024);

    // 4. Fuzz grpc-timeout header parser
    if (size > 0) {
        const std::size_t tlen = std::min<std::size_t>(size, 16);
        const std::string_view sv(reinterpret_cast<const char*>(data), tlen);
        (void)parse_grpc_timeout(sv);
    }
}

}  // namespace kcenon::network::fuzz

#ifndef KCENON_FUZZ_STANDALONE
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    kcenon::network::fuzz::fuzz_grpc_input(data, size);
    return 0;
}
#endif
