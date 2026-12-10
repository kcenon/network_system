// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// OS cryptographic random source (ADR-027 section 3-1, ADR-046 section 2 & 4)
// Zero OpenSSL dependency so No-TLS builds (K-20) work identically.
#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace kcenon::network {
inline namespace abi {

KCENON_NETWORK_API void_result crypto_random_bytes(std::span<std::uint8_t> out) noexcept;

}  // namespace abi
}  // namespace kcenon::network
