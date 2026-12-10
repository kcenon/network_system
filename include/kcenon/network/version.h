// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public version header (ADR-045, REQ-MIG-02, REQ-MIG-03, REQ-MIG-04)
// Guard against mixing legacy network_system headers in the same translation unit.
#if defined(NETWORK_SYSTEM_VERSION_MAJOR) || defined(KCENON_NETWORK_SYSTEM_LEGACY_H)
    #error \
        "Cannot mix legacy network_system headers with kcenon_network headers in the same translation unit (ADR-045)."
#endif

#define KCENON_NETWORK_VERSION_MAJOR 1
#define KCENON_NETWORK_VERSION_MINOR 0
#define KCENON_NETWORK_VERSION_PATCH 0
#define KCENON_NETWORK_GENERATION    2

namespace kcenon::network {
inline namespace abi {

struct version_info {
    int major;
    int minor;
    int patch;
    int generation;
};

[[nodiscard]] constexpr version_info library_version() noexcept {
    return version_info{
        KCENON_NETWORK_VERSION_MAJOR,
        KCENON_NETWORK_VERSION_MINOR,
        KCENON_NETWORK_VERSION_PATCH,
        KCENON_NETWORK_GENERATION,
    };
}

}  // namespace abi
}  // namespace kcenon::network
