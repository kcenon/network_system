// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "tls/tls_stream_conn.h"

#include <utility>
#include <vector>

namespace kcenon::network::tls_internal {

result<std::unique_ptr<tls_stream_conn>> tls_stream_conn::create(
    std::unique_ptr<internal::stream_conn> transport, internal::event_loop* loop,
    tls_stream_config cfg, runtime_metrics* metrics) {
    if (!transport || !loop) {
        return result<std::unique_ptr<tls_stream_conn>>::err(error_code::invalid_argument,
                                                             "null transport or event_loop");
    }
    if (cfg.security.mode == transport_mode::plaintext) {
        return result<std::unique_ptr<tls_stream_conn>>::err(
            error_code::tls_policy_rejected, "tls_stream_conn requires TLS transport_security");
    }
    if (!cfg.disable_handshake_timeout && cfg.handshake_timeout.count() <= 0) {
        return result<std::unique_ptr<tls_stream_conn>>::err(
            error_code::invalid_argument, "handshake_timeout must be > 0 (REQ-SEC-12)");
    }

    std::unique_ptr<tls_stream_conn> conn(
        new tls_stream_conn(std::move(transport), loop, std::move(cfg), metrics));
    void_result init_r =
        conn->cfg_.shared_ctx
            ? conn->engine_.init_from_snapshot(conn->cfg_.shared_ctx)
            : conn->engine_.init(conn->cfg_.role, conn->cfg_.security, conn->metrics_,
                                 conn->cfg_.pem_cert, conn->cfg_.pem_key, conn->cfg_.pem_ca);
    if (!init_r.is_ok()) {
        return result<std::unique_ptr<tls_stream_conn>>::err(init_r.error().code,
                                                             init_r.error().message);
    }

    conn->transport_->set_recv_callback(
        [raw = conn.get()](const std::uint8_t* data, std::size_t len) {
            raw->on_transport_recv(data, len);
        });
    conn->transport_->set_close_callback(
        [raw = conn.get()](int reason) { raw->on_transport_close(reason); });

    return result<std::unique_ptr<tls_stream_conn>>::ok(std::move(conn));
}

tls_stream_conn::tls_stream_conn(std::unique_ptr<internal::stream_conn> transport,
                                 internal::event_loop* loop, tls_stream_config cfg,
                                 runtime_metrics* metrics)
    : transport_(std::move(transport)), loop_(loop), cfg_(std::move(cfg)), metrics_(metrics) {}

tls_stream_conn::~tls_stream_conn() {
    close(0);
}

void_result tls_stream_conn::start() {
    if (closed_) {
        return void_result::err(error_code::connection_closed, "tls_stream_conn closed");
    }
    arm_handshake_timer();
    auto r = transport_->start_read();
    if (!r.is_ok()) {
        cancel_handshake_timer();
        return r;
    }
    if (cfg_.role == tls_role::client) {
        auto step = engine_.drive_handshake();
        if (!step.is_ok()) {
            close(step.error().code);
            return void_result::err(step.error().code, step.error().message);
        }
        if (!step.value().ciphertext_to_send.empty()) {
            auto sr = transport_->send(std::move(step.value().ciphertext_to_send),
                                       internal::send_priority::control);
            if (!sr.is_ok()) {
                close(sr.error().code);
                return sr;
            }
        }
    }
    return kcenon::network::ok();
}

void_result tls_stream_conn::send_plaintext(std::span<const std::uint8_t> data,
                                            internal::send_priority prio) {
    if (closed_) {
        return void_result::err(error_code::connection_closed, "tls_stream_conn closed");
    }
    if (!handshake_notified_) {
        return void_result::err(error_code::invalid_state, "TLS handshake not complete");
    }
    if (data.empty()) {
        return kcenon::network::ok();
    }
    auto enc = engine_.encrypt_plaintext(data);
    if (!enc.is_ok()) {
        close(enc.error().code);
        return void_result::err(enc.error().code, enc.error().message);
    }
    if (!enc.value().empty()) {
        auto sr = transport_->send(std::move(enc.value()), prio);
        if (!sr.is_ok()) {
            return sr;
        }
    }
    return kcenon::network::ok();
}

void_result tls_stream_conn::initiate_shutdown() {
    if (closed_ || shutdown_sent_) {
        return kcenon::network::ok();
    }
    shutdown_sent_ = true;
    auto sd = engine_.initiate_shutdown();
    if (!sd.is_ok()) {
        return void_result::err(sd.error().code, sd.error().message);
    }
    if (!sd.value().empty()) {
        return transport_->send(std::move(sd.value()), internal::send_priority::control);
    }
    return kcenon::network::ok();
}

void tls_stream_conn::on_completion(const internal::io_completion& c) {
    if (transport_) {
        transport_->on_completion(c);
    }
}

void tls_stream_conn::close(int reason) {
    if (closed_) {
        return;
    }
    closed_ = true;
    cancel_handshake_timer();
    if (transport_ && !transport_->is_closed()) {
        transport_->close(reason);
    }
    if (on_close_) {
        auto cb = std::move(on_close_);
        cb(reason);
    }
}

void tls_stream_conn::on_transport_recv(const std::uint8_t* data, std::size_t len) {
    if (closed_) {
        return;
    }
    auto step = engine_.feed_ciphertext(std::span<const std::uint8_t>(data, len));
    if (!step.is_ok()) {
        close(step.error().code);
        return;
    }

    auto& out = step.value();
    if (!out.ciphertext_to_send.empty()) {
        auto prio =
            handshake_notified_ ? internal::send_priority::data : internal::send_priority::control;
        auto sr = transport_->send(std::move(out.ciphertext_to_send), prio);
        if (!sr.is_ok()) {
            close(sr.error().code);
            return;
        }
    }

    if (out.handshake_complete && !handshake_notified_) {
        handshake_notified_ = true;
        cancel_handshake_timer();
        if (on_handshake_) {
            on_handshake_();
        }
    }

    if (!out.plaintext_received.empty() && !closed_ && on_recv_) {
        on_recv_(out.plaintext_received.data(), out.plaintext_received.size());
    }

    if (out.peer_shutdown_received && !closed_) {
        peer_shutdown_received_ = true;
        if (!shutdown_sent_) {
            (void)initiate_shutdown();
        }
    }
}

void tls_stream_conn::on_transport_close(int reason) {
    if (!closed_) {
        closed_ = true;
        cancel_handshake_timer();
        if (on_close_) {
            auto cb = std::move(on_close_);
            cb(reason);
        }
    }
}

void tls_stream_conn::arm_handshake_timer() {
    cancel_handshake_timer();
    if (cfg_.disable_handshake_timeout || closed_) {
        return;
    }
    handshake_tid_ = loop_->schedule_timer(cfg_.handshake_timeout, [this]() {
        if (!closed_ && !handshake_notified_) {
            close(static_cast<int>(error_code::timed_out));
        }
    });
}

void tls_stream_conn::cancel_handshake_timer() {
    if (handshake_tid_.valid()) {
        (void)loop_->cancel_timer(handshake_tid_);
        handshake_tid_ = {};
    }
}

}  // namespace kcenon::network::tls_internal
