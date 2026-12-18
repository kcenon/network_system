// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/version.h>

namespace kcenon::network::test_support {
int anchor() noexcept {
    return KCENON_NETWORK_GENERATION;
}
}  // namespace kcenon::network::test_support
