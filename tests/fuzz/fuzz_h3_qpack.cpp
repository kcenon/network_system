// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// libFuzzer / ClusterFuzzLite target for HTTP/3 (RFC 9114) & QPACK (RFC 9204) codec
#include <kcenon/network/http3/http3_types.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace kcenon::network::fuzz {

void fuzz_h3_input(const std::uint8_t* data, std::size_t size) {
    using namespace kcenon::network::http3;

    const std::span<const std::uint8_t> buf(data, size);

    // 1. Fuzz QUIC/HTTP3 varint decoder across the entire buffer
    {
        std::size_t pos = 0;
        std::uint64_t val = 0;
        while (pos < buf.size() && decode_varint(buf, pos, val)) {
            // Continue until end or truncated
        }
    }

    // 2. Fuzz static QPACK field section decoder
    {
        (void)decode_qpack_fields(buf, 8192);
    }

    // 3. Fuzz QPACK dynamic table encoder stream + dynamic header decoding
    {
        qpack_dynamic_table tbl(1024);
        const std::size_t split = size > 0 ? (data[0] % (size + 1)) : 0;
        (void)tbl.apply_encoder_stream(buf.subspan(0, split));
        (void)tbl.decode_field_section(buf.subspan(split), 8192);
    }

    // 4. Fuzz full HTTP/3 message decoder (HEADERS + DATA + trailing HEADERS)
    {
        h3_limits limits{};
        limits.max_field_section_size = 8192;
        limits.max_body_bytes = 64 * 1024;
        (void)decode_h3_message(buf, limits);
    }
}

}  // namespace kcenon::network::fuzz

#ifndef KCENON_FUZZ_STANDALONE
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    kcenon::network::fuzz::fuzz_h3_input(data, size);
    return 0;
}
#endif
