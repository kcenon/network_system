// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/clock.h>
#include <kcenon/network/detail/session/messaging_session.h>
#include <kcenon/network/facade/tcp_facade.h>

#include "backend/backend_factory.h"
#include "backend/socket_ops.h"
#include "core/event_loop.h"
#include "core/slot_table.h"
#include "transport/listener.h"
#include "transport/stream_conn.h"

#if !defined(KCENON_NETWORK_NO_TLS)
    #include "tls/tls_context_store.h"
    #include "tls/tls_stream_conn.h"
#endif

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace kcenon::network {
namespace facade {

namespace {

#if defined(KCENON_NETWORK_NO_TLS)
constexpr bool k_tls_compiled_in = false;
#else
constexpr bool k_tls_compiled_in = true;
#endif

template <typename Fn, typename... Args>
void safe_invoke(const Fn& fn, Args&&... args) noexcept {
    if (!fn)
        return;
    try {
        fn(std::forward<Args>(args)...);
    } catch (...) {
        // ADR-043 section 4: user callback exceptions must not crash the I/O loop.
    }
}

class tcp_server_event_sink {
public:
    virtual ~tcp_server_event_sink() = default;
    virtual void on_session_recv(const std::string& sid,
                                 std::span<const std::uint8_t> data) = 0;
    virtual void on_session_error(const std::string& sid, const error_info& err) = 0;
    virtual void on_session_closed(internal::io_token tok, const std::string& sid,
                                   const std::string& peer_ip, bool suppress_disconnect) = 0;
};

class tcp_span_client_target {
public:
    virtual ~tcp_span_client_target() = default;
    virtual void set_span_receive_callback(tcp_facade::span_receive_callback_t cb) = 0;
};

class tcp_span_server_target {
public:
    virtual ~tcp_span_server_target() = default;
    virtual void set_span_receive_callback(tcp_facade::server_span_receive_callback_t cb) = 0;
};

class tcp_session_ops {
public:
    virtual ~tcp_session_ops() = default;
    virtual void set_server_sink(tcp_server_event_sink* sink) noexcept = 0;
    virtual void set_span_receive_callback(tcp_facade::span_receive_callback_t cb) = 0;
    virtual void mark_connected() noexcept = 0;
    virtual void set_token(internal::io_token tok) noexcept = 0;
    virtual void attach_plain(std::unique_ptr<internal::stream_conn> conn) = 0;
#if !defined(KCENON_NETWORK_NO_TLS)
    virtual void attach_tls(
        std::unique_ptr<tls_internal::tls_stream_conn> conn,
        std::function<void(std::shared_ptr<interfaces::i_session>)> on_ready) = 0;
#endif
    [[nodiscard]] virtual void_result start_plain_read() = 0;
    virtual void on_completion(const internal::io_completion& c) = 0;
    virtual void force_close_on_loop(int reason, bool suppress_disconnect) = 0;
    [[nodiscard]] virtual std::shared_ptr<interfaces::i_session> as_session() = 0;
    [[nodiscard]] virtual bool session_is_connected() const noexcept = 0;
};

template <typename BaseSession>
class tcp_session_impl final : public BaseSession,
                               public tcp_session_ops,
                               public std::enable_shared_from_this<tcp_session_impl<BaseSession>> {
public:
    using receive_callback_t = interfaces::i_session::receive_callback_t;
    using disconnect_callback_t = interfaces::i_session::disconnect_callback_t;
    using error_callback_t = interfaces::i_session::error_callback_t;

    tcp_session_impl(std::string id, std::string peer_ip, internal::native_socket_t fd,
                     internal::io_token token, internal::event_loop* loop)
        : id_(std::move(id)), peer_ip_(std::move(peer_ip)), fd_(fd), token_(token), loop_(loop) {}

    ~tcp_session_impl() override {
        close_fd_now();
    }

    void attach_plain(std::unique_ptr<internal::stream_conn> conn) override {
        plain_conn_ = std::move(conn);
        plain_conn_->set_recv_callback(
            [weak = this->weak_from_this()](const std::uint8_t* data, std::size_t n) {
                if (auto self = weak.lock()) {
                    self->handle_recv(data, n);
                }
            });
        plain_conn_->set_close_callback([weak = this->weak_from_this()](int reason) {
            if (auto self = weak.lock()) {
                self->handle_closed(reason, false);
            }
        });
    }

#if !defined(KCENON_NETWORK_NO_TLS)
    void attach_tls(std::unique_ptr<tls_internal::tls_stream_conn> conn,
                    std::function<void(std::shared_ptr<interfaces::i_session>)> on_ready) override {
        tls_conn_ = std::move(conn);
        tls_conn_->set_handshake_callback(
            [weak = this->weak_from_this(), ready = std::move(on_ready)]() {
                if (auto self = weak.lock()) {
                    self->connected_.store(true, std::memory_order_release);
                    safe_invoke(ready, std::static_pointer_cast<interfaces::i_session>(self));
                }
            });
        tls_conn_->set_recv_callback(
            [weak = this->weak_from_this()](const std::uint8_t* data, std::size_t n) {
                if (auto self = weak.lock()) {
                    self->handle_recv(data, n);
                }
            });
        tls_conn_->set_close_callback([weak = this->weak_from_this()](int reason) {
            if (auto self = weak.lock()) {
                self->handle_closed(reason, false);
            }
        });
    }
#endif

    void set_server_sink(tcp_server_event_sink* sink) noexcept override {
        srv_sink_ = sink;
    }

    void mark_connected() noexcept override {
        connected_.store(true, std::memory_order_release);
    }

    void set_token(internal::io_token tok) noexcept override {
        token_ = tok;
    }

    void_result start_plain_read() override {
        if (!plain_conn_) {
            return void_result::err(error_code::invalid_state, "no plain stream_conn");
        }
        return plain_conn_->start_read();
    }

    void on_completion(const internal::io_completion& c) override {
        if (plain_conn_) {
            plain_conn_->on_completion(c);
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        else if (tls_conn_) {
            tls_conn_->on_completion(c);
        }
#endif
    }

    void force_close_on_loop(int reason, bool suppress_disconnect) override {
        if (plain_conn_) {
            plain_conn_->close(reason);
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        else if (tls_conn_) {
            tls_conn_->close(reason);
        }
#endif
        handle_closed(reason, suppress_disconnect);
    }

    std::shared_ptr<interfaces::i_session> as_session() override {
        return std::static_pointer_cast<interfaces::i_session>(this->shared_from_this());
    }

    bool session_is_connected() const noexcept override {
        return is_connected();
    }

    std::string id() const override {
        return id_;
    }

    bool is_connected() const noexcept override {
        return connected_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "session is closed");
        }
        if (data.empty()) {
            return kcenon::network::ok();
        }
        if (loop_->is_on_loop_thread()) {
            return do_send_on_loop(std::move(data));
        }
        auto weak = this->weak_from_this();
        loop_->post([weak, payload = std::move(data)]() mutable {
            if (auto self = weak.lock()) {
                (void)self->do_send_on_loop(std::move(payload));
            }
        });
        return kcenon::network::ok();
    }

    void close() override {
        if (!connected_.exchange(false, std::memory_order_acq_rel)) {
            return;
        }
        auto weak = this->weak_from_this();
        if (loop_->is_on_loop_thread()) {
            // Defer destruction to Phase 2 so closing synchronously inside callbacks never UAFs.
            loop_->defer([weak]() {
                if (auto self = weak.lock()) {
                    self->force_close_on_loop(error_code::cancelled, false);
                }
            });
        } else {
            loop_->post([weak]() {
                if (auto self = weak.lock()) {
                    self->force_close_on_loop(error_code::cancelled, false);
                }
            });
        }
    }

    void abort() override {
        close();
    }

    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_recv_ = std::move(cb);
        on_span_recv_ = {};
        recv_dirty_.store(true, std::memory_order_release);
    }

    void set_span_receive_callback(tcp_facade::span_receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_span_recv_ = std::move(cb);
        on_recv_ = {};
        recv_dirty_.store(true, std::memory_order_release);
    }

    void set_disconnect_callback(disconnect_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_disconn_ = std::move(cb);
    }

    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(mu_);
        on_err_ = std::move(cb);
    }

private:
    void_result do_send_on_loop(std::vector<std::uint8_t> data) {
        if (closed_notified_) {
            return void_result::err(error_code::connection_closed, "session is closed");
        }
        if (plain_conn_) {
            return plain_conn_->send(std::move(data));
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        if (tls_conn_) {
            return tls_conn_->send_plaintext(data);
        }
#endif
        return void_result::err(error_code::connection_closed, "no active transport");
    }

    void handle_recv(const std::uint8_t* data, std::size_t n) {
        if (recv_dirty_.load(std::memory_order_acquire)) {
            std::lock_guard<std::mutex> lk(mu_);
            loop_recv_ = on_recv_;
            loop_span_recv_ = on_span_recv_;
            recv_dirty_.store(false, std::memory_order_release);
        }
        const std::span<const std::uint8_t> view(data, n);
        // API-Compat section 7.9 (C-16): per-session callback suppresses server callback.
        if (loop_span_recv_) {
            safe_invoke(loop_span_recv_, view);
            return;
        }
        if (loop_recv_) {
            rx_scratch_.assign(data, data + n);
            safe_invoke(loop_recv_, rx_scratch_);
            return;
        }
        if (srv_sink_) {
            srv_sink_->on_session_recv(id_, view);
        }
    }

    void handle_closed(int reason, bool suppress_disconnect) {
        if (closed_notified_)
            return;
        closed_notified_ = true;
        connected_.store(false, std::memory_order_release);
        close_fd_now();

        disconnect_callback_t sess_disc;
        error_callback_t sess_err;
        tcp_server_event_sink* sink = srv_sink_;
        srv_sink_ = nullptr;
        {
            std::lock_guard<std::mutex> lk(mu_);
            sess_disc = std::move(on_disconn_);
            sess_err = std::move(on_err_);
            on_recv_ = {};
            on_span_recv_ = {};
            recv_dirty_.store(false, std::memory_order_relaxed);
        }
        loop_recv_ = {};
        loop_span_recv_ = {};

        if (!suppress_disconnect && reason != 0 && reason != error_code::connection_closed &&
            reason != error_code::cancelled) {
            error_info ei{reason, "session transport error", "network_system"};
            if (sess_err) {
                safe_invoke(sess_err, ei);
            } else if (sink) {
                sink->on_session_error(id_, ei);
            }
        }
        if (!suppress_disconnect) {
            safe_invoke(sess_disc);
        }
        if (sink) {
            sink->on_session_closed(token_, id_, peer_ip_, suppress_disconnect);
        }
    }

    void close_fd_now() noexcept {
        if (fd_ != internal::invalid_socket) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
        }
    }

    std::string id_;
    std::string peer_ip_;
    internal::native_socket_t fd_{internal::invalid_socket};
    internal::io_token token_{};
    internal::event_loop* loop_{nullptr};
    std::unique_ptr<internal::stream_conn> plain_conn_;
#if !defined(KCENON_NETWORK_NO_TLS)
    std::unique_ptr<tls_internal::tls_stream_conn> tls_conn_;
#endif
    std::atomic<bool> connected_{false};
    bool closed_notified_{false};

    std::mutex mu_;
    std::atomic<bool> recv_dirty_{false};
    receive_callback_t on_recv_;
    tcp_facade::span_receive_callback_t on_span_recv_;
    receive_callback_t loop_recv_;
    tcp_facade::span_receive_callback_t loop_span_recv_;
    std::vector<std::uint8_t> rx_scratch_;
    disconnect_callback_t on_disconn_;
    error_callback_t on_err_;
    tcp_server_event_sink* srv_sink_{nullptr};
};

class facade_tcp_server final : public interfaces::i_protocol_server,
                                public tcp_span_server_target,
                                public tcp_server_event_sink {
public:
    struct runtime_options {
        std::size_t max_connections{1024};
        std::size_t max_connections_per_ip{0};
        std::chrono::milliseconds read_idle_timeout{60000};
        std::chrono::milliseconds write_stall_timeout{30000};
        bool keep_alive{false};
        std::size_t recv_buffer_size{0};
        std::size_t send_buffer_size{0};
    };

    facade_tcp_server(std::string id, std::string bind_addr, transport_security sec,
                      runtime_options opts, runtime_metrics* metrics,
                      const execution_env* external_env)
        : id_(std::move(id))
        , bind_addr_(std::move(bind_addr))
        , sec_(std::move(sec))
        , opts_(opts)
        , metrics_(metrics)
        , external_env_(external_env) {}

    ~facade_tcp_server() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_) {
            owned_env_->shutdown();
        }
    }

    void_result start(std::uint16_t port) override {
        bool expected = false;
        if (!running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return void_result::err(error_code::invalid_state, "server already running");
        }
        if (loop_ && loop_->is_on_loop_thread()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::invalid_state,
                                    "cannot restart server synchronously on loop thread");
        }
        wait_for_stop();
        explicit_stop_.store(false, std::memory_order_release);

        auto bound = internal::create_tcp_listener(bind_addr_, port);
        if (bound.is_err()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(bound.error());
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        {
            std::lock_guard<std::mutex> tlk(tls_mu_);
            if (sec_.mode != transport_mode::plaintext) {
                auto store = std::make_shared<tls_internal::tls_context_store>();
                if (auto lr = store->load_initial(sec_, metrics_); lr.is_err()) {
                    internal::close_native_socket(bound.value().fd);
                    running_.store(false, std::memory_order_release);
                    return lr;
                }
                tls_store_ = std::move(store);
            }
        }
#endif
        listen_fd_ = bound.value().fd;
        port_ = bound.value().local_port;

        backend_ = internal::create_default_os_backend();
        if (!backend_) {
            internal::close_native_socket(listen_fd_);
            listen_fd_ = internal::invalid_socket;
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::operation_not_supported,
                                    "no OS io_backend available");
        }
        loop_ = std::make_unique<internal::event_loop>(backend_.get(), &clock_);

        internal::listener_config lcfg{};
        lcfg.max_connections = opts_.max_connections;
        auto lres =
            internal::listener::create(backend_.get(), listen_fd_, listen_token_, lcfg, metrics_);
        if (lres.is_err()) {
            internal::close_native_socket(listen_fd_);
            listen_fd_ = internal::invalid_socket;
            loop_.reset();
            backend_.reset();
            running_.store(false, std::memory_order_release);
            return void_result::err(lres.error());
        }
        listener_ = std::move(lres.value());
        listener_->set_accept_callback(
            [this](internal::native_socket_t client_fd) { handle_accept(client_fd); });

        loop_->set_completion_handler([this](const internal::io_completion& c) {
            if (c.token == listen_token_) {
                if (listener_) {
                    listener_->on_completion(c);
                }
                return;
            }
            if (auto sess = sessions_.lookup(c.token)) {
                sess->on_completion(c);
            }
        });

        if (auto sr = listener_->start(); sr.is_err()) {
            listener_.reset();
            internal::close_native_socket(listen_fd_);
            listen_fd_ = internal::invalid_socket;
            loop_.reset();
            backend_.reset();
            running_.store(false, std::memory_order_release);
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
            listener_->stop();
            listener_.reset();
            internal::close_native_socket(listen_fd_);
            listen_fd_ = internal::invalid_socket;
            loop_.reset();
            backend_.reset();
            running_.store(false, std::memory_order_release);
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
        explicit_stop_.store(true, std::memory_order_release);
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
        // ADR-049 section 2: return immediately if invoked on internal loop thread (no deadlock).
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
        return port_;
    }

    result<endpoint_info> bound_endpoint() const override {
        if (!is_running() && port_ == 0) {
            return result<endpoint_info>::err(error_code::server_not_started,
                                              "server is not listening");
        }
        return result<endpoint_info>::ok(endpoint_info{bind_addr_, port_});
    }

    void_result reload_tls(const tls_policy_config& new_policy) override {
        if (sec_.mode == transport_mode::plaintext) {
            return void_result::err(error_code::operation_not_supported,
                                    "cannot reload TLS on a plaintext server");
        }
#if defined(KCENON_NETWORK_NO_TLS)
        (void)new_policy;
        return void_result::err(error_code::operation_not_supported,
                                "TLS is disabled in this build");
#else
        for (int attempt = 0; attempt < 2; ++attempt) {
            std::shared_ptr<tls_internal::tls_context_store> store;
            {
                std::lock_guard<std::mutex> tlk(tls_mu_);
                store = tls_store_;
            }
            if (!store) {
                return void_result::err(error_code::server_not_started,
                                        "TLS context store is not initialized");
            }
            auto res = store->reload(new_policy, metrics_);
            if (res.is_err()) {
                return res;
            }
            {
                std::lock_guard<std::mutex> tlk(tls_mu_);
                sec_.tls = new_policy;
                // Guard against concurrent stop()/start() replacing tls_store_ mid-reload
                if (tls_store_ == store || !tls_store_) {
                    return res;
                }
            }
        }
        return kcenon::network::ok();
#endif
    }

    void set_connection_callback(connection_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_conn_ = std::move(cb);
    }
    void set_disconnection_callback(disconnection_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_disconn_ = std::move(cb);
    }
    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_recv_ = std::move(cb);
        on_span_recv_ = {};
        recv_dirty_.store(true, std::memory_order_release);
    }
    void set_span_receive_callback(tcp_facade::server_span_receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_span_recv_ = std::move(cb);
        on_recv_ = {};
        recv_dirty_.store(true, std::memory_order_release);
    }
    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_err_ = std::move(cb);
    }

    void on_session_recv(const std::string& sid, std::span<const std::uint8_t> data) override {
        if (recv_dirty_.load(std::memory_order_acquire)) {
            std::lock_guard<std::mutex> lk(cb_mu_);
            loop_on_recv_ = on_recv_;
            loop_on_span_recv_ = on_span_recv_;
            recv_dirty_.store(false, std::memory_order_release);
        }
        if (loop_on_span_recv_) {
            safe_invoke(loop_on_span_recv_, sid, data);
            return;
        }
        if (loop_on_recv_) {
            rx_scratch_.assign(data.begin(), data.end());
            safe_invoke(loop_on_recv_, sid, rx_scratch_);
        }
    }

    void on_session_error(const std::string& sid, const error_info& err) override {
        error_callback_t cb;
        {
            std::lock_guard<std::mutex> lk(cb_mu_);
            cb = on_err_;
        }
        safe_invoke(cb, sid, err);
    }

    void on_session_closed(internal::io_token closed_tok, const std::string& sid,
                           const std::string& peer_ip, bool suppress_disconnect) override {
        if (active_tokens_.erase(closed_tok.pack()) > 0) {
            active_count_.fetch_sub(1, std::memory_order_acq_rel);
            decrement_ip_count(peer_ip);
        }
        (void)sessions_.remove(closed_tok);
        if (listener_)
            listener_->notify_connection_closed();
        if (!suppress_disconnect) {
            disconnection_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(cb_mu_);
                cb = on_disconn_;
            }
            safe_invoke(cb, sid);
        }
    }

private:
    void run_loop() {
        while (loop_ && !loop_->stop_requested()) {
            loop_->run_once(std::chrono::milliseconds(10));
            sessions_.reclaim_deferred();
        }

        const bool suppress = explicit_stop_.load(std::memory_order_acquire);
        auto active_copy = active_tokens_;
        for (const auto& [packed, tok] : active_copy) {
            (void)packed;
            if (auto sess = sessions_.lookup(tok)) {
                sess->force_close_on_loop(error_code::cancelled, suppress);
            }
            (void)sessions_.remove(tok);
        }
        active_tokens_.clear();
        ip_counts_.clear();
        active_count_.store(0, std::memory_order_release);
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
        loop_on_recv_ = {};
        loop_on_span_recv_ = {};
        recv_dirty_.store(true, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            loop_done_cv_.notify_all();
        }
    }

    void handle_accept(internal::native_socket_t client_fd) {
        internal::configure_stream_socket(client_fd);
        if (opts_.keep_alive) {
            internal::set_socket_keepalive(client_fd, true);
        }
        if (opts_.recv_buffer_size > 0 || opts_.send_buffer_size > 0) {
            internal::set_socket_buffers(client_fd, opts_.recv_buffer_size, opts_.send_buffer_size);
        }

        const std::string peer_ip = internal::peer_ip_string(client_fd);
        if (opts_.max_connections_per_ip > 0 && !peer_ip.empty()) {
            auto& cnt = ip_counts_[peer_ip];
            if (cnt >= opts_.max_connections_per_ip) {
                internal::close_native_socket(client_fd);
                if (listener_)
                    listener_->notify_connection_closed();
                return;
            }
            ++cnt;
        }

        const std::uint64_t seq = ++session_seq_;
        const std::string sid =
            id_ + "-" + std::to_string(seq) + "@" + internal::peer_endpoint_string(client_fd);

        std::shared_ptr<tcp_session_ops> sess;
        if (sec_.mode == transport_mode::plaintext) {
            sess = std::make_shared<tcp_session_impl<session::messaging_session>>(
                sid, peer_ip, client_fd, internal::io_token{}, loop_.get());
        } else {
            // TLS sessions dynamically derive from session::secure_session (API-Compat section 4.3)
            sess = std::make_shared<tcp_session_impl<session::secure_session>>(
                sid, peer_ip, client_fd, internal::io_token{}, loop_.get());
        }

        internal::io_token tok = sessions_.insert(sess);
        sess->set_token(tok);

        internal::stream_conn_config sccfg{};
        sccfg.read_idle_timeout = opts_.read_idle_timeout;
        sccfg.write_stall_timeout = opts_.write_stall_timeout;
        auto sc_res = internal::stream_conn::create(backend_.get(), loop_.get(), client_fd, tok,
                                                    sccfg, metrics_);
        if (sc_res.is_err()) {
            decrement_ip_count(peer_ip);
            (void)sessions_.remove(tok);
            internal::close_native_socket(client_fd);
            if (listener_)
                listener_->notify_connection_closed();
            return;
        }

        sess->set_server_sink(this);

        active_tokens_[tok.pack()] = tok;
        active_count_.fetch_add(1, std::memory_order_acq_rel);

        if (sec_.mode == transport_mode::plaintext) {
            sess->attach_plain(std::move(sc_res.value()));
            sess->mark_connected();
            connection_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(cb_mu_);
                cb = on_conn_;
            }
            safe_invoke(cb, sess->as_session());
            if (sess->session_is_connected()) {
                if (auto rr = sess->start_plain_read(); rr.is_err()) {
                    sess->force_close_on_loop(rr.error().code, false);
                }
            }
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        else {
            tls_internal::tls_stream_config tcfg{};
            tcfg.role = tls_internal::tls_role::server;
            {
                std::lock_guard<std::mutex> tlk(tls_mu_);
                if (tls_store_) {
                    tcfg.shared_ctx = tls_store_->current();
                }
                tcfg.security = tcfg.shared_ctx ? tcfg.shared_ctx->security : sec_;
            }
            auto tc_res = tls_internal::tls_stream_conn::create(std::move(sc_res.value()),
                                                                loop_.get(), tcfg, metrics_);
            if (tc_res.is_err()) {
                if (active_tokens_.erase(tok.pack()) > 0) {
                    active_count_.fetch_sub(1, std::memory_order_acq_rel);
                    decrement_ip_count(peer_ip);
                }
                (void)sessions_.remove(tok);
                if (listener_)
                    listener_->notify_connection_closed();
                return;
            }
            auto* raw_tc = tc_res.value().get();
            sess->attach_tls(std::move(tc_res.value()),
                             [this](std::shared_ptr<interfaces::i_session> ready_sess) {
                                 connection_callback_t cb;
                                 {
                                     std::lock_guard<std::mutex> lk(cb_mu_);
                                     cb = on_conn_;
                                 }
                                 safe_invoke(cb, std::move(ready_sess));
                             });
            if (auto sr = raw_tc->start(); sr.is_err()) {
                sess->force_close_on_loop(sr.error().code, false);
            }
            return;
        }
#endif
    }

    void decrement_ip_count(const std::string& peer_ip) {
        if (opts_.max_connections_per_ip == 0 || peer_ip.empty())
            return;
        auto it = ip_counts_.find(peer_ip);
        if (it != ip_counts_.end()) {
            if (it->second <= 1) {
                ip_counts_.erase(it);
            } else {
                --(it->second);
            }
        }
    }

    static constexpr internal::io_token listen_token_{0xFFFFFFFEU, 1U};

    std::string id_;
    std::string bind_addr_;
    transport_security sec_;
    runtime_options opts_{};
    runtime_metrics* metrics_{nullptr};
    const execution_env* external_env_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};

    steady_clock_source clock_{};
    std::unique_ptr<internal::io_backend> backend_;
    std::unique_ptr<internal::event_loop> loop_;
    std::unique_ptr<internal::listener> listener_;
#if !defined(KCENON_NETWORK_NO_TLS)
    mutable std::mutex tls_mu_;
    std::shared_ptr<tls_internal::tls_context_store> tls_store_;
#endif
    internal::native_socket_t listen_fd_{internal::invalid_socket};
    std::uint16_t port_{0};
    std::atomic<bool> running_{false};
    std::atomic<bool> explicit_stop_{false};

    internal::slot_table<tcp_session_ops> sessions_;
    std::unordered_map<std::uint64_t, internal::io_token> active_tokens_;
    std::unordered_map<std::string, std::size_t> ip_counts_;
    std::atomic<std::size_t> active_count_{0};
    std::uint64_t session_seq_{0};

    std::mutex state_mu_;
    std::condition_variable loop_done_cv_;
    bool loop_finished_{true};

    std::mutex cb_mu_;
    std::atomic<bool> recv_dirty_{false};
    connection_callback_t on_conn_;
    disconnection_callback_t on_disconn_;
    receive_callback_t on_recv_;
    tcp_facade::server_span_receive_callback_t on_span_recv_;
    receive_callback_t loop_on_recv_;
    tcp_facade::server_span_receive_callback_t loop_on_span_recv_;
    std::vector<std::uint8_t> rx_scratch_;
    error_callback_t on_err_;
};

class facade_tcp_client final : public interfaces::i_protocol_client,
                                public tcp_span_client_target {
public:
    struct runtime_options {
        std::chrono::milliseconds connect_timeout{30000};
        std::chrono::milliseconds read_idle_timeout{60000};
        std::chrono::milliseconds write_stall_timeout{30000};
        bool keep_alive{false};
        std::size_t recv_buffer_size{0};
        std::size_t send_buffer_size{0};
    };

    facade_tcp_client(std::string id, transport_security sec, runtime_options opts,
                      runtime_metrics* metrics, const execution_env* external_env)
        : id_(std::move(id))
        , sec_(std::move(sec))
        , opts_(opts)
        , metrics_(metrics)
        , external_env_(external_env) {}

    ~facade_tcp_client() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_) {
            owned_env_->shutdown();
        }
    }

    void_result start(const std::string& host, std::uint16_t port) override {
        if (host.empty() || port == 0) {
            return void_result::err(error_code::invalid_argument, "invalid host or port");
        }
        bool expected = false;
        if (!running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            // ADR-042 section 2 (C-04): repeated start() to the same target is idempotent.
            if (host_ == host && port_ == port) {
                return kcenon::network::ok();
            }
            return void_result::err(error_code::invalid_state, "client already running");
        }
        if (loop_ && loop_->is_on_loop_thread()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::invalid_state,
                                    "cannot restart client synchronously on loop thread");
        }
        wait_for_stop();
        explicit_stop_.store(false, std::memory_order_release);

        host_ = host;
        port_ = port;

        auto attempt = internal::create_tcp_connect(host, port);
        if (attempt.is_err()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(attempt.error());
        }
        fd_ = attempt.value().fd;
        if (opts_.keep_alive) {
            internal::set_socket_keepalive(fd_, true);
        }
        if (opts_.recv_buffer_size > 0 || opts_.send_buffer_size > 0) {
            internal::set_socket_buffers(fd_, opts_.recv_buffer_size, opts_.send_buffer_size);
        }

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
            auto st = setup_connected_transport();
            if (st.is_err()) {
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
            if (opts_.connect_timeout.count() > 0) {
                connect_timer_id_ = loop_->schedule_timer(opts_.connect_timeout, [this]() {
                    connect_timer_id_ = internal::timer_id{};
                    if (!connected_.load(std::memory_order_acquire) && connect_op_) {
                        notify_error(error_info{error_code::timed_out, "TCP connect timed out",
                                                "network_system"});
                        if (loop_)
                            loop_->request_stop();
                    }
                });
            }
        }

        loop_->set_completion_handler([this](const internal::io_completion& c) {
            if (c.token != conn_token_)
                return;
            if (c.kind == internal::io_op_kind::connect) {
                if (connect_timer_id_.valid()) {
                    (void)loop_->cancel_timer(connect_timer_id_);
                    connect_timer_id_ = internal::timer_id{};
                }
                connect_op_.reset();
                if (c.err != 0) {
                    notify_error(error_info{c.err, "TCP connect failed", "network_system"});
                    loop_->request_stop();
                    return;
                }
                backend_->detach(fd_, conn_token_);
                if (auto st = setup_connected_transport(); st.is_err()) {
                    notify_error(st.error());
                    loop_->request_stop();
                }
                return;
            }
            if (plain_conn_) {
                plain_conn_->on_completion(c);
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
        explicit_stop_.store(true, std::memory_order_release);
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

    bool is_running() const noexcept override {
        return running_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "client not connected");
        }
        if (data.empty()) {
            return kcenon::network::ok();
        }
        if (loop_->is_on_loop_thread()) {
            return do_send_on_loop(std::move(data));
        }
        loop_->post([this, payload = std::move(data)]() mutable {
            if (connected_.load(std::memory_order_acquire)) {
                auto r = do_send_on_loop(std::move(payload));
                if (r.is_err()) {
                    notify_error(r.error());
                }
            }
        });
        return kcenon::network::ok();
    }

    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_recv_ = std::move(cb);
        on_span_recv_ = {};
        recv_dirty_.store(true, std::memory_order_release);
    }
    void set_span_receive_callback(tcp_facade::span_receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_span_recv_ = std::move(cb);
        on_recv_ = {};
        recv_dirty_.store(true, std::memory_order_release);
    }
    void set_observer(std::shared_ptr<interfaces::connection_observer> observer) override {
        if (!observer) {
            set_span_receive_callback({});
            set_connected_callback({});
            set_disconnected_callback({});
            set_error_callback(error_callback_t{});
            return;
        }
        set_span_receive_callback(
            [observer](std::span<const std::uint8_t> data) { observer->on_receive(data); });
        set_connected_callback([observer]() { observer->on_connected(); });
        set_disconnected_callback([observer]() { observer->on_disconnected(); });
        set_error_callback(error_callback_t{
            [observer](const error_info& info) { observer->on_error(to_std_error_code(info)); }});
    }
    void set_connected_callback(connected_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_conn_ = std::move(cb);
    }
    void set_disconnected_callback(disconnected_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_disconn_ = std::move(cb);
    }
    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_err_ = std::move(cb);
    }

private:
    void handle_transport_recv(const std::uint8_t* data, std::size_t n) {
        if (recv_dirty_.load(std::memory_order_acquire)) {
            std::lock_guard<std::mutex> lk(cb_mu_);
            loop_on_recv_ = on_recv_;
            loop_on_span_recv_ = on_span_recv_;
            recv_dirty_.store(false, std::memory_order_release);
        }
        if (loop_on_span_recv_) {
            safe_invoke(loop_on_span_recv_, std::span<const std::uint8_t>(data, n));
            return;
        }
        if (loop_on_recv_) {
            rx_scratch_.assign(data, data + n);
            safe_invoke(loop_on_recv_, rx_scratch_);
        }
    }

    void_result setup_connected_transport() {
        internal::stream_conn_config sccfg{};
        sccfg.read_idle_timeout = opts_.read_idle_timeout;
        sccfg.write_stall_timeout = opts_.write_stall_timeout;
        auto sc_res = internal::stream_conn::create(backend_.get(), loop_.get(), fd_, conn_token_,
                                                    sccfg, metrics_);
        if (sc_res.is_err()) {
            return void_result::err(sc_res.error());
        }

        if (sec_.mode == transport_mode::plaintext) {
            plain_conn_ = std::move(sc_res.value());
            plain_conn_->set_recv_callback([this](const std::uint8_t* data, std::size_t n) {
                handle_transport_recv(data, n);
            });
            plain_conn_->set_close_callback(
                [this](int reason) { handle_transport_closed(reason); });
            if (auto r = plain_conn_->start_read(); r.is_err()) {
                return r;
            }
            connected_.store(true, std::memory_order_release);
            loop_->defer([this]() {
                connected_callback_t cb;
                {
                    std::lock_guard<std::mutex> lk(cb_mu_);
                    cb = on_conn_;
                }
                safe_invoke(cb);
            });
            return kcenon::network::ok();
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        tls_internal::tls_stream_config tcfg{};
        tcfg.role = tls_internal::tls_role::client;
        tcfg.security = sec_;
        if (tcfg.security.tls.server_name.empty()) {
            tcfg.security.tls.server_name = host_;
        }
        auto tc_res = tls_internal::tls_stream_conn::create(std::move(sc_res.value()), loop_.get(),
                                                            tcfg, metrics_);
        if (tc_res.is_err()) {
            return void_result::err(tc_res.error());
        }
        tls_conn_ = std::move(tc_res.value());
        tls_conn_->set_handshake_callback([this]() {
            connected_.store(true, std::memory_order_release);
            connected_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(cb_mu_);
                cb = on_conn_;
            }
            safe_invoke(cb);
        });
        tls_conn_->set_recv_callback(
            [this](const std::uint8_t* data, std::size_t n) { handle_transport_recv(data, n); });
        tls_conn_->set_close_callback([this](int reason) { handle_transport_closed(reason); });
        return tls_conn_->start();
#else
        return void_result::err(error_code::operation_not_supported,
                                "TLS disabled in No-TLS build");
#endif
    }

    void_result do_send_on_loop(std::vector<std::uint8_t> data) {
        if (plain_conn_) {
            return plain_conn_->send(std::move(data));
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        if (tls_conn_) {
            return tls_conn_->send_plaintext(data);
        }
#endif
        return void_result::err(error_code::connection_closed, "client transport closed");
    }

    void handle_transport_closed(int reason) {
        const bool was_connected = connected_.exchange(false, std::memory_order_acq_rel);
        const bool suppress = explicit_stop_.load(std::memory_order_acquire);
        if (!suppress && reason != 0 && reason != error_code::connection_closed &&
            reason != error_code::cancelled) {
            notify_error(error_info{reason, "client transport error", "network_system"});
        }
        if (!suppress && was_connected) {
            disconnected_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(cb_mu_);
                cb = on_disconn_;
            }
            safe_invoke(cb);
        }
        if (loop_) {
            loop_->request_stop();
        }
    }

    void notify_error(const error_info& ei) {
        error_callback_t cb;
        {
            std::lock_guard<std::mutex> lk(cb_mu_);
            cb = on_err_;
        }
        safe_invoke(cb, ei);
    }

    void cleanup_on_loop() {
        if (connect_timer_id_.valid() && loop_) {
            (void)loop_->cancel_timer(connect_timer_id_);
            connect_timer_id_ = internal::timer_id{};
        }
        connect_op_.reset();
        if (plain_conn_) {
            plain_conn_->close(error_code::cancelled);
            plain_conn_.reset();
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        if (tls_conn_) {
            tls_conn_->close(error_code::cancelled);
            tls_conn_.reset();
        }
#endif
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
        const bool suppress = explicit_stop_.load(std::memory_order_acquire);
        cleanup_on_loop();
        loop_on_recv_ = {};
        loop_on_span_recv_ = {};
        recv_dirty_.store(true, std::memory_order_release);
        if (!suppress && was_connected) {
            disconnected_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(cb_mu_);
                cb = on_disconn_;
            }
            safe_invoke(cb);
        }
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            loop_done_cv_.notify_all();
        }
    }

    static constexpr internal::io_token conn_token_{1U, 1U};

    std::string id_;
    transport_security sec_;
    runtime_options opts_{};
    runtime_metrics* metrics_{nullptr};
    const execution_env* external_env_{nullptr};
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
    internal::timer_id connect_timer_id_{};
    std::unique_ptr<internal::stream_conn> plain_conn_;
#if !defined(KCENON_NETWORK_NO_TLS)
    std::unique_ptr<tls_internal::tls_stream_conn> tls_conn_;
#endif
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    std::atomic<bool> explicit_stop_{false};

    std::mutex state_mu_;
    std::condition_variable loop_done_cv_;
    bool loop_finished_{true};

    std::mutex cb_mu_;
    std::atomic<bool> recv_dirty_{false};
    receive_callback_t on_recv_;
    tcp_facade::span_receive_callback_t on_span_recv_;
    receive_callback_t loop_on_recv_;
    tcp_facade::span_receive_callback_t loop_on_span_recv_;
    std::vector<std::uint8_t> rx_scratch_;
    connected_callback_t on_conn_;
    disconnected_callback_t on_disconn_;
    error_callback_t on_err_;
};

void record_insecure_if_needed(const transport_security& sec, runtime_metrics* metrics,
                               rate_limited_logger* logger) {
    if (sec.mode == transport_mode::insecure_no_verification) {
        if (metrics) {
            metrics->insecure_no_verification_used.fetch_add(1, std::memory_order_relaxed);
        }
        if (logger) {
            (void)logger->warn("tls",
                               "TLS peer verification disabled (insecure_no_verification, SC-74)");
        }
    }
}

void_result validate_tls_available(const transport_security& sec) {
    if (sec.mode != transport_mode::plaintext && !k_tls_compiled_in) {
        return void_result::err(error_code::operation_not_supported,
                                "TLS is disabled in this No-TLS package build (ADR-046)");
    }
    return kcenon::network::ok();
}

transport_security build_server_security(const tcp_server_config& cfg) {
    if (cfg.explicit_security)
        return cfg.security;
    if (!cfg.use_ssl)
        return transport_security::plaintext();
    tls_policy_config prof{};
    prof.cert_chain_path = cfg.cert_path;
    prof.private_key_path = cfg.key_path;
    if (cfg.tls_version.has_value() && *cfg.tls_version == "1.2") {
        prof.profile = tls_profile::standard_tls12;
    } else {
        prof.profile = tls_profile::messaging_tls13;
    }
    return transport_security::tls_strict(std::move(prof));
}

transport_security build_client_security(const tcp_client_config& cfg) {
    if (cfg.explicit_security)
        return cfg.security;
    if (!cfg.use_ssl)
        return transport_security::plaintext();
    tls_policy_config prof{};
    if (cfg.ca_cert_path.has_value()) {
        prof.ca_bundle_path = *cfg.ca_cert_path;
    }
    if (!cfg.verify_certificate) {
        return transport_security::insecure_no_verification(std::move(prof));
    }
    return transport_security::tls_strict(std::move(prof));
}

}  // namespace

result<std::shared_ptr<interfaces::i_protocol_server>> tcp_facade::create_server(
    const tcp_server_config& cfg, runtime_metrics* metrics, rate_limited_logger* logger,
    const execution_env* env) {
    transport_security sec = build_server_security(cfg);
    if (auto st = validate_tls_available(sec); st.is_err()) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(st.error());
    }
    record_insecure_if_needed(sec, metrics, logger);
    facade_tcp_server::runtime_options opts{};
    opts.max_connections = cfg.max_connections;
    opts.max_connections_per_ip = cfg.max_connections_per_ip;
    opts.read_idle_timeout = cfg.read_idle_timeout;
    opts.write_stall_timeout = cfg.write_stall_timeout;
    opts.keep_alive = cfg.keep_alive;
    opts.recv_buffer_size = cfg.recv_buffer_size;
    opts.send_buffer_size = cfg.send_buffer_size;
    return result<std::shared_ptr<interfaces::i_protocol_server>>::ok(
        std::make_shared<facade_tcp_server>(cfg.server_id, cfg.bind_address, std::move(sec), opts,
                                            metrics, env));
}

result<std::shared_ptr<interfaces::i_protocol_client>> tcp_facade::create_client(
    const tcp_client_config& cfg, runtime_metrics* metrics, rate_limited_logger* logger,
    const execution_env* env) {
    transport_security sec = build_client_security(cfg);
    if (auto st = validate_tls_available(sec); st.is_err()) {
        return result<std::shared_ptr<interfaces::i_protocol_client>>::err(st.error());
    }
    record_insecure_if_needed(sec, metrics, logger);
    facade_tcp_client::runtime_options opts{};
    opts.connect_timeout = cfg.timeout;
    opts.read_idle_timeout = cfg.read_idle_timeout;
    opts.write_stall_timeout = cfg.write_stall_timeout;
    opts.keep_alive = cfg.keep_alive;
    opts.recv_buffer_size = cfg.recv_buffer_size;
    opts.send_buffer_size = cfg.send_buffer_size;
    auto cli =
        std::make_shared<facade_tcp_client>(cfg.client_id, std::move(sec), opts, metrics, env);
    if (cfg.auto_start && !cfg.host.empty() && cfg.port != 0) {
        if (auto sr = cli->start(cfg.host, cfg.port); sr.is_err()) {
            return result<std::shared_ptr<interfaces::i_protocol_client>>::err(sr.error());
        }
    }
    return result<std::shared_ptr<interfaces::i_protocol_client>>::ok(std::move(cli));
}

result<std::shared_ptr<core::connection_pool>> tcp_facade::create_connection_pool(
    const pool_config& cfg, runtime_metrics* metrics, rate_limited_logger* logger,
    const execution_env* env) {
    if (cfg.host.empty() || cfg.port == 0 || cfg.pool_size == 0) {
        return result<std::shared_ptr<core::connection_pool>>::err(
            error_code::invalid_argument, "connection_pool requires host, port > 0, pool_size > 0");
    }
    transport_security sec =
        cfg.explicit_security
            ? cfg.security
            : (cfg.use_ssl ? transport_security::tls_strict() : transport_security::plaintext());
    if (auto st = validate_tls_available(sec); st.is_err()) {
        return result<std::shared_ptr<core::connection_pool>>::err(st.error());
    }
    record_insecure_if_needed(sec, metrics, logger);

    auto factory = [cfg, metrics, logger,
                    env]() -> result<std::shared_ptr<interfaces::i_protocol_client>> {
        tcp_client_config ccfg{};
        ccfg.client_id = "pool_client";
        ccfg.host = cfg.host;
        ccfg.port = cfg.port;
        ccfg.use_ssl = cfg.use_ssl;
        ccfg.security = cfg.security;
        ccfg.explicit_security = cfg.explicit_security;
        ccfg.auto_start = false;
        return tcp_facade::create_client(ccfg, metrics, logger, env);
    };
    return result<std::shared_ptr<core::connection_pool>>::ok(
        std::make_shared<core::connection_pool>(cfg, std::move(factory)));
}

result<std::shared_ptr<interfaces::i_protocol_server>> tcp_facade::create_server_secure(
    std::string server_id, std::string bind_address, std::uint16_t port,
    transport_security security, runtime_metrics* metrics, rate_limited_logger* logger,
    const execution_env* env) {
    (void)port;
    if (bind_address.empty()) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
            error_code::invalid_argument, "new API requires explicit bind_address (D10)");
    }
    if (auto st = validate_tls_available(security); st.is_err()) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(st.error());
    }
    record_insecure_if_needed(security, metrics, logger);
    facade_tcp_server::runtime_options opts{};
    return result<std::shared_ptr<interfaces::i_protocol_server>>::ok(
        std::make_shared<facade_tcp_server>(std::move(server_id), std::move(bind_address),
                                            std::move(security), opts, metrics, env));
}

result<std::shared_ptr<interfaces::i_protocol_client>> tcp_facade::create_client_secure(
    std::string client_id, transport_security security, runtime_metrics* metrics,
    rate_limited_logger* logger, const execution_env* env) {
    if (auto st = validate_tls_available(security); st.is_err()) {
        return result<std::shared_ptr<interfaces::i_protocol_client>>::err(st.error());
    }
    record_insecure_if_needed(security, metrics, logger);
    facade_tcp_client::runtime_options opts{};
    return result<std::shared_ptr<interfaces::i_protocol_client>>::ok(
        std::make_shared<facade_tcp_client>(std::move(client_id), std::move(security), opts,
                                            metrics, env));
}

void_result tcp_facade::set_span_receive_callback(
    const std::shared_ptr<interfaces::i_session>& session, span_receive_callback_t cb) {
    if (!session) {
        return void_result::err(error_code::invalid_argument, "null session");
    }
    auto* target = dynamic_cast<tcp_session_ops*>(session.get());
    if (!target) {
        return void_result::err(error_code::operation_not_supported,
                                "session does not support zero-copy span receive callbacks");
    }
    target->set_span_receive_callback(std::move(cb));
    return kcenon::network::ok();
}

void_result tcp_facade::set_span_receive_callback(
    const std::shared_ptr<interfaces::i_protocol_client>& client, span_receive_callback_t cb) {
    if (!client) {
        return void_result::err(error_code::invalid_argument, "null client");
    }
    auto* target = dynamic_cast<tcp_span_client_target*>(client.get());
    if (!target) {
        return void_result::err(error_code::operation_not_supported,
                                "client does not support zero-copy span receive callbacks");
    }
    target->set_span_receive_callback(std::move(cb));
    return kcenon::network::ok();
}

void_result tcp_facade::set_span_receive_callback(
    const std::shared_ptr<interfaces::i_protocol_server>& server,
    server_span_receive_callback_t cb) {
    if (!server) {
        return void_result::err(error_code::invalid_argument, "null server");
    }
    auto* target = dynamic_cast<tcp_span_server_target*>(server.get());
    if (!target) {
        return void_result::err(error_code::operation_not_supported,
                                "server does not support zero-copy span receive callbacks");
    }
    target->set_span_receive_callback(std::move(cb));
    return kcenon::network::ok();
}

}  // namespace facade
}  // namespace kcenon::network
