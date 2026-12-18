// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/clock.h>
#include <kcenon/network/crypto_random.h>
#include <kcenon/network/facade/websocket_facade.h>

#include "backend/backend_factory.h"
#include "backend/socket_ops.h"
#include "core/event_loop.h"
#include "core/slot_table.h"
#include "transport/listener.h"
#include "transport/stream_conn.h"
#include "ws/ws_stream_adapter.h"

#if !defined(KCENON_NETWORK_NO_TLS)
    #include "tls/tls_stream_conn.h"
#endif

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace kcenon::network {
namespace facade {

namespace {

std::string base64_encode_16(const std::uint8_t in[16]) {
    static constexpr char k_tbl[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(24);
    for (std::size_t i = 0; i < 16; i += 3) {
        std::uint32_t v = static_cast<std::uint32_t>(in[i]) << 16;
        if (i + 1 < 16)
            v |= static_cast<std::uint32_t>(in[i + 1]) << 8;
        if (i + 2 < 16)
            v |= static_cast<std::uint32_t>(in[i + 2]);
        out.push_back(k_tbl[(v >> 18) & 0x3F]);
        out.push_back(k_tbl[(v >> 12) & 0x3F]);
        out.push_back((i + 1 < 16) ? k_tbl[(v >> 6) & 0x3F] : '=');
        out.push_back((i + 2 < 16) ? k_tbl[v & 0x3F] : '=');
    }
    return out;
}

class ws_session final : public interfaces::i_session,
                         public std::enable_shared_from_this<ws_session> {
public:
    using open_notify_t = std::function<void(std::shared_ptr<ws_session>)>;
    using recv_notify_t = std::function<void(const std::string&, const std::vector<std::uint8_t>&)>;
    using err_notify_t = std::function<void(const std::string&, const error_info&)>;
    using closed_notify_t = std::function<void(internal::io_token, const std::string&)>;

    ws_session(std::string id, internal::native_socket_t fd, internal::event_loop* loop,
               ws_internal::ws_limits limits, std::string expected_path = {},
               std::vector<std::string> subprotocols = {}, bool enable_deflate = false,
               std::size_t deflate_min_bytes = 128)
        : id_(std::move(id))
        , fd_(fd)
        , loop_(loop)
        , limits_(limits)
        , expected_path_(std::move(expected_path))
        , subprotocols_(std::move(subprotocols))
        , enable_deflate_(enable_deflate)
        , deflate_min_bytes_(deflate_min_bytes) {}

    ~ws_session() override {
        close_fd_now();
    }

    void set_token(internal::io_token tok) noexcept {
        token_ = tok;
    }
    internal::io_token token() const noexcept {
        return token_;
    }

    void_result attach_and_start(std::unique_ptr<internal::stream_conn> conn, open_notify_t on_open,
                                 recv_notify_t on_srv_recv, err_notify_t on_srv_err,
                                 closed_notify_t on_closed) {
        conn_ = std::move(conn);
        adapter_ = std::make_unique<ws_internal::ws_stream_adapter>(
            conn_.get(), ws_internal::ws_role::server, limits_);
        if (!expected_path_.empty()) {
            adapter_->set_expected_path(expected_path_);
        }
        if (!subprotocols_.empty()) {
            adapter_->set_subprotocols(subprotocols_);
        }
        if (enable_deflate_) {
            adapter_->set_enable_permessage_deflate(true, deflate_min_bytes_);
        }
        {
            std::lock_guard<std::mutex> lk(mu_);
            srv_recv_ = std::move(on_srv_recv);
            srv_err_ = std::move(on_srv_err);
            on_closed_ = std::move(on_closed);
        }
        adapter_->set_open_callback([weak = weak_from_this(), open_cb = std::move(on_open)]() {
            if (auto self = weak.lock()) {
                self->connected_.store(true, std::memory_order_release);
                if (open_cb)
                    open_cb(self);
            }
        });
        adapter_->set_message_callback(
            [weak = weak_from_this()](ws_internal::ws_opcode op,
                                      const std::vector<std::uint8_t>& payload) {
                if (op != ws_internal::ws_opcode::text && op != ws_internal::ws_opcode::binary) {
                    return;
                }
                if (auto self = weak.lock()) {
                    self->handle_message(payload);
                }
            });
        adapter_->set_close_callback([weak = weak_from_this()](int reason) {
            if (auto self = weak.lock()) {
                self->handle_closed(reason);
            }
        });
        return adapter_->start_server_handshake();
    }

#if !defined(KCENON_NETWORK_NO_TLS)
    void_result attach_and_start_tls(std::unique_ptr<tls_internal::tls_stream_conn> tls_conn,
                                     open_notify_t on_open, recv_notify_t on_srv_recv,
                                     err_notify_t on_srv_err, closed_notify_t on_closed) {
        tls_conn_ = std::move(tls_conn);
        {
            std::lock_guard<std::mutex> lk(mu_);
            srv_recv_ = std::move(on_srv_recv);
            srv_err_ = std::move(on_srv_err);
            on_closed_ = std::move(on_closed);
        }
        auto weak = weak_from_this();
        adapter_ = std::make_unique<ws_internal::ws_stream_adapter>(
            [weak](std::vector<std::uint8_t> bytes, internal::send_priority prio) -> void_result {
                auto self = weak.lock();
                if (!self || !self->tls_conn_) {
                    return void_result::err(error_code::connection_closed, "WSS transport closed");
                }
                return self->tls_conn_->send_plaintext(bytes, prio);
            },
            [weak](int reason) {
                if (auto self = weak.lock()) {
                    if (self->tls_conn_)
                        self->tls_conn_->close(reason);
                }
            },
            ws_internal::ws_role::server, limits_);
        if (!expected_path_.empty()) {
            adapter_->set_expected_path(expected_path_);
        }
        if (!subprotocols_.empty()) {
            adapter_->set_subprotocols(subprotocols_);
        }
        if (enable_deflate_) {
            adapter_->set_enable_permessage_deflate(true, deflate_min_bytes_);
        }
        adapter_->set_open_callback([weak, open_cb = std::move(on_open)]() {
            if (auto self = weak.lock()) {
                self->connected_.store(true, std::memory_order_release);
                if (open_cb)
                    open_cb(self);
            }
        });
        adapter_->set_message_callback(
            [weak](ws_internal::ws_opcode op, const std::vector<std::uint8_t>& payload) {
                if (op != ws_internal::ws_opcode::text && op != ws_internal::ws_opcode::binary) {
                    return;
                }
                if (auto self = weak.lock()) {
                    self->handle_message(payload);
                }
            });
        adapter_->set_close_callback([weak](int reason) {
            if (auto self = weak.lock()) {
                self->handle_closed(reason);
            }
        });
        tls_conn_->set_handshake_callback([weak]() {
            if (auto self = weak.lock()) {
                if (self->adapter_) {
                    if (auto r = self->adapter_->start_server_handshake(); r.is_err()) {
                        self->force_close_on_loop(r.error().code);
                    }
                }
            }
        });
        tls_conn_->set_recv_callback([weak](const std::uint8_t* data, std::size_t n) {
            if (auto self = weak.lock()) {
                if (self->adapter_)
                    self->adapter_->on_transport_bytes(data, n);
            }
        });
        tls_conn_->set_close_callback([weak](int reason) {
            if (auto self = weak.lock()) {
                if (self->adapter_)
                    self->adapter_->on_transport_closed(reason);
                else
                    self->handle_closed(reason);
            }
        });
        return tls_conn_->start();
    }
#endif

    void on_completion(const internal::io_completion& c) {
        if (conn_)
            conn_->on_completion(c);
#if !defined(KCENON_NETWORK_NO_TLS)
        else if (tls_conn_)
            tls_conn_->on_completion(c);
#endif
    }

    void force_close_on_loop(int reason) {
        if (conn_) {
            conn_->close(reason);
            conn_.reset();
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        if (tls_conn_) {
            tls_conn_->close(reason);
            tls_conn_.reset();
        }
#endif
        adapter_.reset();
        handle_closed(reason);
    }

    std::string id() const override {
        return id_;
    }
    bool is_connected() const noexcept override {
        return connected_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "WebSocket session closed");
        }
        if (data.size() > limits_.max_frame_payload) {
            return void_result::err(error_code::invalid_argument, "WebSocket frame exceeds limit");
        }
        if (loop_->is_on_loop_thread()) {
            return adapter_ ? adapter_->send_binary(data)
                            : void_result::err(error_code::connection_closed, "no WS adapter");
        }
        auto weak = weak_from_this();
        loop_->post([weak, payload = std::move(data)]() mutable {
            if (auto self = weak.lock()) {
                if (self->adapter_ && self->connected_.load(std::memory_order_acquire)) {
                    (void)self->adapter_->send_binary(payload);
                }
            }
        });
        return kcenon::network::ok();
    }

    void close() override {
        if (!connected_.exchange(false, std::memory_order_acq_rel)) {
            return;
        }
        auto weak = weak_from_this();
        if (loop_->is_on_loop_thread()) {
            // Defer destruction to Phase 2 so closing synchronously inside on_receive/on_connection
            // never destroys adapter_/conn_/tls_conn_ while they are on the call stack (R4-C63).
            loop_->defer([weak]() {
                if (auto self = weak.lock()) {
                    if (self->adapter_ && self->adapter_->is_open()) {
                        (void)self->adapter_->send_close(1000);
                    }
                    self->force_close_on_loop(error_code::cancelled);
                }
            });
        } else {
            loop_->post([weak]() {
                if (auto self = weak.lock()) {
                    if (self->adapter_ && self->adapter_->is_open()) {
                        (void)self->adapter_->send_close(1000);
                    }
                    self->force_close_on_loop(error_code::cancelled);
                }
            });
        }
    }

    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_recv_ = std::move(cb);
    }
    void set_disconnect_callback(disconnect_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_disc_ = std::move(cb);
    }
    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_err_ = std::move(cb);
    }

private:
    void handle_message(const std::vector<std::uint8_t>& payload) {
        receive_callback_t sess_cb;
        recv_notify_t srv_cb;
        {
            std::lock_guard<std::mutex> lk(mu_);
            sess_cb = on_recv_;
            srv_cb = srv_recv_;
        }
        // API-Compat section 7.9 (C-16): per-session callback suppresses server callback.
        if (sess_cb) {
            try {
                sess_cb(payload);
            } catch (...) {
            }
        } else if (srv_cb) {
            try {
                srv_cb(id_, payload);
            } catch (...) {
            }
        }
    }

    void handle_closed(int reason) {
        if (closed_notified_)
            return;
        closed_notified_ = true;
        connected_.store(false, std::memory_order_release);
        close_fd_now();

        disconnect_callback_t disc_cb;
        error_callback_t err_cb;
        err_notify_t srv_err;
        closed_notify_t closed_cb;
        {
            std::lock_guard<std::mutex> lk(mu_);
            disc_cb = std::move(on_disc_);
            err_cb = std::move(on_err_);
            srv_err = std::move(srv_err_);
            closed_cb = std::move(on_closed_);
            on_recv_ = {};
            srv_recv_ = {};
        }
        if (reason != 0 && reason != error_code::connection_closed &&
            reason != error_code::cancelled) {
            error_info ei{reason, "WebSocket session error", "network_system"};
            if (err_cb)
                err_cb(ei);
            if (srv_err)
                srv_err(id_, ei);
        }
        if (disc_cb)
            disc_cb();
        if (closed_cb)
            closed_cb(token_, id_);
    }

    void close_fd_now() noexcept {
        if (fd_ != internal::invalid_socket) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
        }
    }

    std::string id_;
    internal::native_socket_t fd_{internal::invalid_socket};
    internal::io_token token_{};
    internal::event_loop* loop_{nullptr};
    ws_internal::ws_limits limits_{};
    std::string expected_path_{};
    std::vector<std::string> subprotocols_{};
    bool enable_deflate_{false};
    std::size_t deflate_min_bytes_{128};
    std::unique_ptr<ws_internal::ws_stream_adapter> adapter_;
    std::unique_ptr<internal::stream_conn> conn_;
#if !defined(KCENON_NETWORK_NO_TLS)
    std::unique_ptr<tls_internal::tls_stream_conn> tls_conn_;
#endif
    std::atomic<bool> connected_{false};
    bool closed_notified_{false};

    mutable std::mutex mu_;
    receive_callback_t on_recv_{};
    disconnect_callback_t on_disc_{};
    error_callback_t on_err_{};
    recv_notify_t srv_recv_{};
    err_notify_t srv_err_{};
    closed_notify_t on_closed_{};
};

class ws_client_impl final : public interfaces::i_protocol_client {
public:
    ws_client_impl(const websocket_facade::client_config& cfg, const execution_env* external_env,
                   runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg), external_env_(external_env), metrics_(metrics), logger_(logger) {
        (void)metrics_;
        (void)logger_;
    }

    ~ws_client_impl() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_) {
            owned_env_->shutdown();
        }
    }

    void_result start(const std::string& host, std::uint16_t port) override {
        if (host.empty() || port == 0) {
            return void_result::err(error_code::invalid_argument, "valid host and port required");
        }
        if (running_.exchange(true, std::memory_order_acq_rel)) {
            return void_result::err(error_code::invalid_state, "WebSocket client already running");
        }
        if (loop_ && loop_->is_on_loop_thread()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::invalid_state,
                                    "cannot restart WebSocket client synchronously on loop thread");
        }
        wait_for_stop();
        host_ = host;
        port_ = port;

        auto attempt = internal::create_tcp_connect(host, port);
        if (attempt.is_err()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(attempt.error());
        }
        fd_ = attempt.value().fd;

        backend_ = internal::create_default_os_backend();
        if (!backend_) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::operation_not_supported,
                                    "no OS io_backend available");
        }
        loop_ = std::make_unique<internal::event_loop>(backend_.get(), &clock_);

        if (attempt.value().connected_immediately) {
            if (auto st = setup_ws_handshake(); st.is_err()) {
                cleanup_on_loop();
                return st;
            }
        } else {
            if (auto ar = backend_->attach(fd_, conn_token_); ar.is_err()) {
                cleanup_on_loop();
                return ar;
            }
            connect_remote_addr_ = attempt.value().remote_addr;
            connect_op_ = std::make_unique<internal::io_op>();
            connect_op_->token = conn_token_;
            connect_op_->kind = internal::io_op_kind::connect;
            connect_op_->fd = fd_;
            connect_op_->peer_addr = connect_remote_addr_.storage;
            connect_op_->peer_addr_len = &connect_remote_addr_.len;
            if (auto sr = backend_->submit(connect_op_.get()); sr.is_err()) {
                cleanup_on_loop();
                return sr;
            }
        }

        loop_->set_completion_handler([this](const internal::io_completion& c) {
            if (c.token != conn_token_)
                return;
            if (c.kind == internal::io_op_kind::connect) {
                connect_op_.reset();
                if (c.err != 0) {
                    notify_error(
                        error_info{c.err, "WebSocket TCP connect failed", "network_system"});
                    loop_->request_stop();
                    return;
                }
                backend_->detach(fd_, conn_token_);
                if (auto st = setup_ws_handshake(); st.is_err()) {
                    notify_error(st.error());
                    loop_->request_stop();
                }
                return;
            }
            if (conn_) {
                conn_->on_completion(c);
            }
#if !defined(KCENON_NETWORK_NO_TLS)
            else if (tls_conn_) {
                tls_conn_->on_completion(c);
            }
#endif
        });

        if (external_env_) {
            env_handle_ = external_env_->handle();
        } else {
            if (!owned_env_) {
                owned_env_ = std::make_unique<execution_env>();
            }
            env_handle_ = owned_env_->handle();
        }

        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = false;
        }
        auto sp = env_handle_.spawn_loop_worker([this]() { run_loop(); });
        if (sp.is_err()) {
            cleanup_on_loop();
            {
                std::lock_guard<std::mutex> lk(state_mu_);
                loop_finished_ = true;
            }
            return sp;
        }
        return kcenon::network::ok();
    }

    void_result stop() override {
        if (!running_.exchange(false, std::memory_order_acq_rel)) {
            return kcenon::network::ok();
        }
        if (loop_) {
            const bool on_loop = loop_->is_on_loop_thread();
            loop_->request_stop();
            if (!on_loop) {
                wait_for_stop();
            }
        }
        return kcenon::network::ok();
    }

    void wait_for_stop() override {
        if (loop_ && loop_->is_on_loop_thread()) {
            return;
        }
        std::unique_lock<std::mutex> lk(state_mu_);
        loop_done_cv_.wait(lk, [this]() { return loop_finished_; });
    }

    void_result try_wait_for_stop() override {
        if (loop_ && loop_->is_on_loop_thread()) {
            return void_result::err(error_code::wait_in_callback_context,
                                    "try_wait_for_stop called on internal event loop thread");
        }
        wait_for_stop();
        return kcenon::network::ok();
    }

    bool try_wait_for_stop(std::chrono::milliseconds timeout) override {
        if (loop_ && loop_->is_on_loop_thread()) {
            return false;
        }
        std::unique_lock<std::mutex> lk(state_mu_);
        return loop_done_cv_.wait_for(lk, timeout, [this]() { return loop_finished_; });
    }

    bool is_connected() const noexcept override {
        return connected_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed,
                                    "WebSocket client not connected");
        }
        if (data.size() > cfg_.max_frame_payload) {
            return void_result::err(error_code::invalid_argument,
                                    "WebSocket frame exceeds max_frame_payload");
        }
        if (loop_->is_on_loop_thread()) {
            return adapter_ ? adapter_->send_binary(data)
                            : void_result::err(error_code::connection_closed, "WS adapter closed");
        }
        loop_->post([this, payload = std::move(data)]() mutable {
            if (adapter_ && connected_.load(std::memory_order_acquire)) {
                (void)adapter_->send_binary(payload);
            }
        });
        return kcenon::network::ok();
    }

    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_recv_ = std::move(cb);
    }
    void set_connected_callback(connected_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_conn_ = std::move(cb);
    }
    void set_disconnected_callback(disconnected_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_disc_ = std::move(cb);
    }
    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_err_ = std::move(cb);
    }

private:
    void_result setup_ws_handshake() {
        auto sc_res = internal::stream_conn::create(backend_.get(), loop_.get(), fd_, conn_token_,
                                                    internal::stream_conn_config{}, metrics_);
        if (sc_res.is_err()) {
            return void_result::err(sc_res.error());
        }

        const bool want_tls = cfg_.explicit_security
                                  ? (cfg_.transport_sec.mode != transport_mode::plaintext)
                                  : (cfg_.use_tls || cfg_.use_ssl);

        std::uint8_t nonce[16]{};
        if (auto rr = crypto_random_bytes(std::span<std::uint8_t>(nonce, sizeof(nonce)));
            rr.is_err()) {
            return rr;
        }
        const std::string key_b64 = base64_encode_16(nonce);
        const std::string target = cfg_.target.empty() ? "/" : cfg_.target;
        ws_internal::ws_limits lim{cfg_.max_frame_payload};

        auto install_adapter_cbs = [this]() {
            adapter_->set_open_callback([this]() {
                connected_.store(true, std::memory_order_release);
                schedule_keepalive_ping();
                connected_callback_t cb;
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    cb = on_conn_;
                }
                if (cb)
                    cb();
            });
            adapter_->set_message_callback([this](ws_internal::ws_opcode op,
                                                  const std::vector<std::uint8_t>& payload) {
                if (op != ws_internal::ws_opcode::text && op != ws_internal::ws_opcode::binary) {
                    return;
                }
                receive_callback_t cb;
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    cb = on_recv_;
                }
                if (cb)
                    cb(payload);
            });
            adapter_->set_close_callback([this](int reason) {
                const bool was_connected = connected_.exchange(false, std::memory_order_acq_rel);
                if (reason != 0 && reason != error_code::connection_closed &&
                    reason != error_code::cancelled) {
                    notify_error(
                        error_info{reason, "WebSocket closed with error", "network_system"});
                }
                if (was_connected) {
                    disconnected_callback_t cb;
                    {
                        std::lock_guard<std::mutex> lk(mu_);
                        cb = on_disc_;
                    }
                    if (cb)
                        cb();
                }
                if (loop_)
                    loop_->request_stop();
            });
        };

        if (!want_tls) {
            conn_ = std::move(sc_res.value());
            adapter_ = std::make_unique<ws_internal::ws_stream_adapter>(
                conn_.get(), ws_internal::ws_role::client, lim);
            if (!cfg_.subprotocols.empty()) {
                adapter_->set_subprotocols(cfg_.subprotocols);
            }
            if (cfg_.enable_permessage_deflate) {
                adapter_->set_enable_permessage_deflate(true, cfg_.deflate_min_bytes);
            }
            install_adapter_cbs();
            return adapter_->start_client_handshake(host_, target, key_b64);
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        tls_internal::tls_stream_config tcfg{};
        tcfg.role = tls_internal::tls_role::client;
        if (cfg_.explicit_security) {
            tcfg.security = cfg_.transport_sec;
            if (tcfg.security.tls.server_name.empty()) {
                tcfg.security.tls.server_name = host_;
            }
        } else {
            tls_policy_config pol{};
            pol.profile = cfg_.security;
            pol.server_name = host_;
            tcfg.security = transport_security::tls_strict(std::move(pol));
        }
        auto tc_res = tls_internal::tls_stream_conn::create(std::move(sc_res.value()), loop_.get(),
                                                            tcfg, metrics_);
        if (tc_res.is_err()) {
            return void_result::err(tc_res.error());
        }
        tls_conn_ = std::move(tc_res.value());
        adapter_ = std::make_unique<ws_internal::ws_stream_adapter>(
            [this](std::vector<std::uint8_t> bytes, internal::send_priority prio) -> void_result {
                if (!tls_conn_) {
                    return void_result::err(error_code::connection_closed, "WSS transport closed");
                }
                return tls_conn_->send_plaintext(bytes, prio);
            },
            [this](int reason) {
                if (tls_conn_)
                    tls_conn_->close(reason);
            },
            ws_internal::ws_role::client, lim);
        if (!cfg_.subprotocols.empty()) {
            adapter_->set_subprotocols(cfg_.subprotocols);
        }
        if (cfg_.enable_permessage_deflate) {
            adapter_->set_enable_permessage_deflate(true, cfg_.deflate_min_bytes);
        }
        install_adapter_cbs();
        tls_conn_->set_handshake_callback([this, target, key_b64]() {
            if (adapter_) {
                if (auto r = adapter_->start_client_handshake(host_, target, key_b64); r.is_err()) {
                    notify_error(r.error());
                    if (loop_)
                        loop_->request_stop();
                }
            }
        });
        tls_conn_->set_recv_callback([this](const std::uint8_t* data, std::size_t n) {
            if (adapter_)
                adapter_->on_transport_bytes(data, n);
        });
        tls_conn_->set_close_callback([this](int reason) {
            if (adapter_)
                adapter_->on_transport_closed(reason);
        });
        return tls_conn_->start();
#else
        return void_result::err(error_code::operation_not_supported,
                                "TLS disabled in No-TLS build (K-20)");
#endif
    }

    void notify_error(const error_info& ei) {
        error_callback_t cb;
        {
            std::lock_guard<std::mutex> lk(mu_);
            cb = on_err_;
        }
        if (cb)
            cb(ei);
    }

    void schedule_keepalive_ping() {
        if (!loop_ || cfg_.ping_interval <= std::chrono::milliseconds{0}) {
            return;
        }
        if (ping_timer_id_.valid()) {
            (void)loop_->cancel_timer(ping_timer_id_);
            ping_timer_id_ = {};
        }
        ping_timer_id_ = loop_->schedule_timer(cfg_.ping_interval, [this]() {
            ping_timer_id_ = {};
            if (!connected_.load(std::memory_order_acquire) || !adapter_ || !adapter_->is_open()) {
                return;
            }
            (void)adapter_->send_ping();
            schedule_keepalive_ping();
        });
    }

    void cleanup_on_loop() {
        if (loop_ && ping_timer_id_.valid()) {
            (void)loop_->cancel_timer(ping_timer_id_);
            ping_timer_id_ = {};
        }
        connect_op_.reset();
        if (adapter_ && adapter_->is_open()) {
            (void)adapter_->send_close(1000);
        }
        if (conn_) {
            conn_->close(error_code::cancelled);
            conn_.reset();
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        if (tls_conn_) {
            tls_conn_->close(error_code::cancelled);
            tls_conn_.reset();
        }
#endif
        adapter_.reset();
        if (fd_ != internal::invalid_socket) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
        }
        running_.store(false, std::memory_order_release);
    }

    void run_loop() {
        while (loop_ && !loop_->stop_requested()) {
            loop_->run_once(std::chrono::milliseconds(10));
        }
        const bool was_connected = connected_.exchange(false, std::memory_order_acq_rel);
        cleanup_on_loop();
        if (was_connected) {
            disconnected_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_disc_;
            }
            if (cb)
                cb();
        }
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            loop_done_cv_.notify_all();
        }
    }

    static constexpr internal::io_token conn_token_{30U, 1U};

    websocket_facade::client_config cfg_;
    const execution_env* external_env_{nullptr};
    runtime_metrics* metrics_{nullptr};
    rate_limited_logger* logger_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};

    std::string host_;
    std::uint16_t port_{0};
    steady_clock_source clock_{};
    std::unique_ptr<internal::io_backend> backend_;
    std::unique_ptr<internal::event_loop> loop_;
    internal::native_socket_t fd_{internal::invalid_socket};
    std::unique_ptr<internal::io_op> connect_op_;
    internal::udp_peer_addr connect_remote_addr_{};
    std::unique_ptr<ws_internal::ws_stream_adapter> adapter_;
    std::unique_ptr<internal::stream_conn> conn_;
#if !defined(KCENON_NETWORK_NO_TLS)
    std::unique_ptr<tls_internal::tls_stream_conn> tls_conn_;
#endif
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    internal::timer_id ping_timer_id_{};

    std::mutex state_mu_;
    std::condition_variable loop_done_cv_;
    bool loop_finished_{true};

    mutable std::mutex mu_;
    receive_callback_t on_recv_{};
    connected_callback_t on_conn_{};
    disconnected_callback_t on_disc_{};
    error_callback_t on_err_{};
};

class ws_server_impl final : public interfaces::i_protocol_server {
public:
    ws_server_impl(const websocket_facade::server_config& cfg, const execution_env* external_env,
                   runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg), external_env_(external_env), metrics_(metrics), logger_(logger) {
        (void)metrics_;
        (void)logger_;
    }

    ~ws_server_impl() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_) {
            owned_env_->shutdown();
        }
    }

    void_result start(std::uint16_t port) override {
        if (running_.exchange(true, std::memory_order_acq_rel)) {
            return void_result::err(error_code::invalid_state, "WebSocket server already running");
        }
        if (loop_ && loop_->is_on_loop_thread()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::invalid_state,
                                    "cannot restart WebSocket server synchronously on loop thread");
        }
        wait_for_stop();
        const std::uint16_t req_port = (port != 0) ? port : cfg_.port;
        auto bound = internal::create_tcp_listener(cfg_.bind_address, req_port);
        if (bound.is_err()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(bound.error());
        }
        listen_fd_ = bound.value().fd;
        bound_port_ = bound.value().local_port;

        backend_ = internal::create_default_os_backend();
        if (!backend_) {
            internal::close_native_socket(listen_fd_);
            listen_fd_ = internal::invalid_socket;
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::operation_not_supported,
                                    "no OS io_backend available");
        }
        loop_ = std::make_unique<internal::event_loop>(backend_.get(), &clock_);

        auto lres =
            internal::listener::create(backend_.get(), listen_fd_, listen_token_,
                                       internal::listener_config{cfg_.max_connections}, metrics_);
        if (lres.is_err()) {
            cleanup_on_loop();
            return void_result::err(lres.error());
        }
        listener_ = std::move(lres.value());
        listener_->set_accept_callback(
            [this](internal::native_socket_t client_fd) { handle_accept(client_fd); });

        loop_->set_completion_handler([this](const internal::io_completion& c) {
            if (c.token == listen_token_) {
                if (listener_)
                    listener_->on_completion(c);
                return;
            }
            if (auto sess = sessions_.lookup(c.token)) {
                sess->on_completion(c);
            }
        });

        if (auto sr = listener_->start(); sr.is_err()) {
            cleanup_on_loop();
            return sr;
        }

        if (external_env_) {
            env_handle_ = external_env_->handle();
        } else {
            if (!owned_env_) {
                owned_env_ = std::make_unique<execution_env>();
            }
            env_handle_ = owned_env_->handle();
        }

        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = false;
        }
        auto sp = env_handle_.spawn_loop_worker([this]() { run_loop(); });
        if (sp.is_err()) {
            cleanup_on_loop();
            {
                std::lock_guard<std::mutex> lk(state_mu_);
                loop_finished_ = true;
            }
            return sp;
        }
        return kcenon::network::ok();
    }

    void_result stop() override {
        if (!running_.exchange(false, std::memory_order_acq_rel)) {
            return kcenon::network::ok();
        }
        if (loop_) {
            const bool on_loop = loop_->is_on_loop_thread();
            loop_->request_stop();
            if (!on_loop) {
                wait_for_stop();
            }
        }
        return kcenon::network::ok();
    }

    void wait_for_stop() override {
        if (loop_ && loop_->is_on_loop_thread()) {
            return;
        }
        std::unique_lock<std::mutex> lk(state_mu_);
        loop_done_cv_.wait(lk, [this]() { return loop_finished_; });
    }

    void_result try_wait_for_stop() override {
        if (loop_ && loop_->is_on_loop_thread()) {
            return void_result::err(error_code::wait_in_callback_context,
                                    "try_wait_for_stop called on internal event loop thread");
        }
        wait_for_stop();
        return kcenon::network::ok();
    }

    bool try_wait_for_stop(std::chrono::milliseconds timeout) override {
        if (loop_ && loop_->is_on_loop_thread()) {
            return false;
        }
        std::unique_lock<std::mutex> lk(state_mu_);
        return loop_done_cv_.wait_for(lk, timeout, [this]() { return loop_finished_; });
    }

    bool is_running() const noexcept override {
        return running_.load(std::memory_order_acquire);
    }

    std::size_t connection_count() const noexcept override {
        return active_count_.load(std::memory_order_acquire);
    }

    std::uint16_t bound_port() const noexcept override {
        return bound_port_;
    }

    result<endpoint_info> bound_endpoint() const override {
        if (!is_running() && bound_port_ == 0) {
            return result<endpoint_info>::err(error_code::server_not_started,
                                              "WebSocket server is not listening");
        }
        return result<endpoint_info>::ok(endpoint_info{cfg_.bind_address, bound_port_});
    }

    void set_connection_callback(connection_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_conn_ = std::move(cb);
    }
    void set_disconnection_callback(disconnection_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_disc_ = std::move(cb);
    }
    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_recv_ = std::move(cb);
    }
    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_err_ = std::move(cb);
    }

private:
    void handle_accept(internal::native_socket_t client_fd) {
        internal::configure_stream_socket(client_fd);
        const std::string sid = "ws-" + std::to_string(++session_seq_) + "@" +
                                internal::peer_endpoint_string(client_fd);
        ws_internal::ws_limits lim{cfg_.max_frame_payload};
        auto sess = std::make_shared<ws_session>(sid, client_fd, loop_.get(), lim, cfg_.path,
                                                 cfg_.subprotocols, cfg_.enable_permessage_deflate,
                                                 cfg_.deflate_min_bytes);
        internal::io_token tok = sessions_.insert(sess);
        sess->set_token(tok);

        auto sc_res = internal::stream_conn::create(backend_.get(), loop_.get(), client_fd, tok,
                                                    internal::stream_conn_config{}, metrics_);
        if (sc_res.is_err()) {
            (void)sessions_.remove(tok);
            internal::close_native_socket(client_fd);
            if (listener_)
                listener_->notify_connection_closed();
            return;
        }

        active_tokens_[tok.pack()] = tok;
        active_count_.fetch_add(1, std::memory_order_acq_rel);
        auto on_open = [this](std::shared_ptr<ws_session> ready_sess) {
            connection_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_conn_;
            }
            if (cb)
                cb(std::move(ready_sess));
        };
        auto on_srv_recv = [this](const std::string& s_id, const std::vector<std::uint8_t>& data) {
            receive_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_recv_;
            }
            if (cb)
                cb(s_id, data);
        };
        auto on_srv_err = [this](const std::string& s_id, const error_info& err) {
            error_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_err_;
            }
            if (cb)
                cb(s_id, err);
        };
        auto on_closed = [this](internal::io_token closed_tok, const std::string& s_id) {
            if (active_tokens_.erase(closed_tok.pack()) > 0) {
                active_count_.fetch_sub(1, std::memory_order_acq_rel);
            }
            (void)sessions_.remove(closed_tok);
            if (listener_)
                listener_->notify_connection_closed();
            disconnection_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_disc_;
            }
            if (cb)
                cb(s_id);
        };

        const bool want_tls = cfg_.explicit_security
                                  ? (cfg_.transport_sec.mode != transport_mode::plaintext)
                                  : (cfg_.use_tls || cfg_.use_ssl);
        void_result st = kcenon::network::ok();
        if (!want_tls) {
            st = sess->attach_and_start(std::move(sc_res.value()), std::move(on_open),
                                        std::move(on_srv_recv), std::move(on_srv_err),
                                        std::move(on_closed));
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        else {
            tls_internal::tls_stream_config tcfg{};
            tcfg.role = tls_internal::tls_role::server;
            if (cfg_.explicit_security) {
                tcfg.security = cfg_.transport_sec;
            } else {
                tls_policy_config pol{};
                pol.profile = cfg_.security;
                tcfg.security = transport_security::tls_strict(std::move(pol));
            }
            auto tc_res = tls_internal::tls_stream_conn::create(std::move(sc_res.value()),
                                                                loop_.get(), tcfg, metrics_);
            if (tc_res.is_err()) {
                active_tokens_.erase(tok.pack());
                (void)sessions_.remove(tok);
                if (listener_)
                    listener_->notify_connection_closed();
                return;
            }
            st = sess->attach_and_start_tls(std::move(tc_res.value()), std::move(on_open),
                                            std::move(on_srv_recv), std::move(on_srv_err),
                                            std::move(on_closed));
        }
#endif
        if (st.is_err()) {
            sess->force_close_on_loop(st.error().code);
        }
    }

    void cleanup_on_loop() {
        auto active_copy = active_tokens_;
        for (const auto& [packed, tok] : active_copy) {
            (void)packed;
            if (auto sess = sessions_.lookup(tok)) {
                sess->force_close_on_loop(error_code::cancelled);
            }
            (void)sessions_.remove(tok);
        }
        active_tokens_.clear();
        sessions_.reclaim_deferred();
        if (listener_) {
            listener_->stop();
            listener_.reset();
        }
        if (listen_fd_ != internal::invalid_socket) {
            internal::close_native_socket(listen_fd_);
            listen_fd_ = internal::invalid_socket;
        }
        running_.store(false, std::memory_order_release);
    }

    void run_loop() {
        while (loop_ && !loop_->stop_requested()) {
            loop_->run_once(std::chrono::milliseconds(10));
            sessions_.reclaim_deferred();
        }
        cleanup_on_loop();
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            loop_done_cv_.notify_all();
        }
    }

    static constexpr internal::io_token listen_token_{0xFFFFFFFDU, 1U};

    websocket_facade::server_config cfg_;
    const execution_env* external_env_{nullptr};
    runtime_metrics* metrics_{nullptr};
    rate_limited_logger* logger_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};

    steady_clock_source clock_{};
    std::unique_ptr<internal::io_backend> backend_;
    std::unique_ptr<internal::event_loop> loop_;
    std::unique_ptr<internal::listener> listener_;
    internal::native_socket_t listen_fd_{internal::invalid_socket};
    std::uint16_t bound_port_{0};
    std::atomic<bool> running_{false};

    internal::slot_table<ws_session> sessions_;
    std::unordered_map<std::uint64_t, internal::io_token> active_tokens_;
    std::atomic<std::size_t> active_count_{0};
    std::uint64_t session_seq_{0};

    std::mutex state_mu_;
    std::condition_variable loop_done_cv_;
    bool loop_finished_{true};

    mutable std::mutex mu_;
    connection_callback_t on_conn_{};
    disconnection_callback_t on_disc_{};
    receive_callback_t on_recv_{};
    error_callback_t on_err_{};
};

}  // namespace

result<std::shared_ptr<interfaces::i_protocol_client>> websocket_facade::create_client(
    const client_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.max_frame_payload == 0) {
        return result<std::shared_ptr<interfaces::i_protocol_client>>::err(
            error_code::invalid_argument, "max_frame_payload must be > 0 (REQ-SEC-12)");
    }
#if defined(KCENON_NETWORK_NO_TLS)
    const bool want_tls = config.explicit_security
                              ? (config.transport_sec.mode != transport_mode::plaintext)
                              : (config.use_tls || config.use_ssl);
    if (want_tls) {
        return result<std::shared_ptr<interfaces::i_protocol_client>>::err(
            error_code::operation_not_supported, "TLS disabled in No-TLS build (K-20)");
    }
#else
    if (config.explicit_security &&
        config.transport_sec.mode == transport_mode::insecure_no_verification &&
        logger != nullptr) {
        (void)logger->warn("tls",
                           "TLS peer verification disabled (insecure_no_verification, SC-74)");
    }
#endif
    return result<std::shared_ptr<interfaces::i_protocol_client>>::ok(
        std::make_shared<ws_client_impl>(config, env, metrics, logger));
}

result<std::shared_ptr<interfaces::i_protocol_server>> websocket_facade::create_server(
    const server_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.max_connections == 0 || config.max_frame_payload == 0) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
            error_code::invalid_argument, "WebSocket server limits must be > 0 (REQ-SEC-12)");
    }
#if defined(KCENON_NETWORK_NO_TLS)
    const bool want_tls = config.explicit_security
                              ? (config.transport_sec.mode != transport_mode::plaintext)
                              : (config.use_tls || config.use_ssl);
    if (want_tls) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
            error_code::operation_not_supported, "TLS disabled in No-TLS build (K-20)");
    }
#else
    if (config.explicit_security &&
        config.transport_sec.mode == transport_mode::insecure_no_verification &&
        logger != nullptr) {
        (void)logger->warn("tls",
                           "TLS peer verification disabled (insecure_no_verification, SC-74)");
    }
#endif
    return result<std::shared_ptr<interfaces::i_protocol_server>>::ok(
        std::make_shared<ws_server_impl>(config, env, metrics, logger));
}

}  // namespace facade
}  // namespace kcenon::network
