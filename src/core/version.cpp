// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/export.h>
#include <kcenon/network/version.h>

namespace kcenon::network {
inline namespace abi {

KCENON_NETWORK_API version_info runtime_version() noexcept {
    return library_version();
}

}  // namespace abi
}  // namespace kcenon::network
