// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Transport-backed HTTP/1.1 Client Adapter (ISS-139 / WBS-3.4)
// Connects http1_parser to internal::stream_conn over event_loop.

#include <kcenon/network/result.h>

#include <functional>
#include <memory>

#include "http/http1_parser.h"
#include "transport/stream_conn.h"

namespace kcenon::network::http_internal {

class KCENON_NETWORK_API http_client_adapter {
public:
    using response_callback_t = std::function<void(result<http_response>)>;

    http_client_adapter(internal::stream_conn* conn, http_limits limits = {});

    [[nodiscard]] void_result send_request(const http_request& req, response_callback_t cb);

private:
    void complete(result<http_response> res);

    internal::stream_conn* conn_;
    http1_response_parser parser_;
    response_callback_t cb_{};
    bool done_{false};
};

}  // namespace kcenon::network::http_internal
