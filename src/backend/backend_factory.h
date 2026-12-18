// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Platform OS backend factory (selects kqueue / epoll / IOCP at compile time).

#include <memory>
#include <string_view>

#include "core/io_backend.h"

namespace kcenon::network::internal {

[[nodiscard]] std::unique_ptr<io_backend> create_default_os_backend();
[[nodiscard]] std::string_view default_os_backend_name() noexcept;

}  // namespace kcenon::network::internal
