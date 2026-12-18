// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "http/http_client_adapter.h"

namespace kcenon::network::http_internal {

http_client_adapter::http_client_adapter(internal::stream_conn* conn, http_limits limits)
    : conn_(conn), parser_(limits) {}

void_result http_client_adapter::send_request(const http_request& req, response_callback_t cb) {
    if (!conn_ || conn_->is_closed()) {
        return void_result::err(error_code::connection_closed, "stream_conn is null or closed");
    }
    auto wire = serialize_http1_request(req);
    if (wire.is_err()) {
        return void_result::err(wire.error().code, wire.error().message);
    }

    cb_ = std::move(cb);
    done_ = false;

    conn_->set_recv_callback([this](const std::uint8_t* data, std::size_t n) {
        if (done_)
            return;
        auto res = parser_.feed(std::span<const std::uint8_t>(data, n));
        if (res.is_err()) {
            complete(result<http_response>::err(res.error().code, res.error().message));
            conn_->close(res.error().code);
            return;
        }
        if (res.value()) {
            complete(result<http_response>::ok(parser_.response()));
        }
    });

    conn_->set_close_callback([this](int err) {
        if (!done_) {
            const int code = (err != 0) ? err : error_code::connection_closed;
            complete(result<http_response>::err(
                code, "connection closed before HTTP response completed"));
        }
    });

    if (auto r = conn_->start_read(); r.is_err()) {
        return r;
    }
    return conn_->send(std::move(wire.value()));
}

void http_client_adapter::complete(result<http_response> res) {
    if (done_)
        return;
    done_ = true;
    if (cb_) {
        auto fn = std::move(cb_);
        fn(std::move(res));
    }
}

}  // namespace kcenon::network::http_internal
