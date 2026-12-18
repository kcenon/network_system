// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "backend/backend_factory.h"

#if defined(__APPLE__)
    #include "backend/kqueue_backend.h"
#elif defined(__linux__)
    #include "backend/epoll_backend.h"
#elif defined(_WIN32)
    #include "backend/iocp_backend.h"
#endif

namespace kcenon::network::internal {

std::unique_ptr<io_backend> create_default_os_backend() {
#if defined(__APPLE__)
    return std::make_unique<kqueue_backend>();
#elif defined(__linux__)
    return std::make_unique<epoll_backend>();
#elif defined(_WIN32)
    return std::make_unique<iocp_backend>();
#else
    return nullptr;
#endif
}

std::string_view default_os_backend_name() noexcept {
#if defined(__APPLE__)
    return "kqueue";
#elif defined(__linux__)
    return "epoll";
#elif defined(_WIN32)
    return "iocp";
#else
    return "unsupported";
#endif
}

}  // namespace kcenon::network::internal
