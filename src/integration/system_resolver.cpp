// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/resolver.h>

#include <utility>

#include "backend/socket_ops.h"

namespace kcenon::network {

void_result system_resolver::resolve(std::string host, std::uint16_t port, resolve_callback_t cb) {
    if (host.empty()) {
        return void_result::err(error_code::invalid_argument, "host must be non-empty");
    }
    if (!cb) {
        return void_result::err(error_code::invalid_argument, "resolve callback required");
    }
    if (env_.is_open()) {
        return env_.post_blocking([h = std::move(host), port, callback = std::move(cb)]() mutable {
            callback(internal::resolve_sync(h, port));
        });
    }
    // Caller-driven / no-env fallback: resolve synchronously and invoke callback.
    cb(internal::resolve_sync(host, port));
    return kcenon::network::ok();
}

}  // namespace kcenon::network
