// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/version.h>

namespace kcenon::network::detail {
int integration_anchor() noexcept {
    return KCENON_NETWORK_GENERATION;
}
}  // namespace kcenon::network::detail
