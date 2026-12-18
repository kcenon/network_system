// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/facade/quic_facade.h>
#include <kcenon/network/session/quic_session.h>

#include "backend/socket_ops.h"

#if !defined(KCENON_NETWORK_NO_TLS)
    #include <openssl/bio.h>
    #include <openssl/err.h>
    #include <openssl/quic.h>
    #include <openssl/ssl.h>
    #include <openssl/x509v3.h>
#endif

#if !defined(_WIN32)
    #include <poll.h>
#endif

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace kcenon::network {
namespace facade {

#if defined(KCENON_NETWORK_NO_TLS)

result<std::shared_ptr<interfaces::i_protocol_server>> quic_facade::create_server(
    const server_config&, const execution_env*, runtime_metrics*, rate_limited_logger*) {
    return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
        error_code::operation_not_supported, "QUIC requires TLS (disabled in No-TLS build)");
}

result<std::shared_ptr<interfaces::i_protocol_client>> quic_facade::create_client(
    const client_config&, const execution_env*, runtime_metrics*, rate_limited_logger*) {
    return result<std::shared_ptr<interfaces::i_protocol_client>>::err(
        error_code::operation_not_supported, "QUIC requires TLS (disabled in No-TLS build)");
}

result<std::vector<std::vector<std::uint8_t>>> quic_facade::exchange_multi_stream(
    const client_config&, const std::vector<std::vector<std::uint8_t>>&, const execution_env*) {
    return result<std::vector<std::vector<std::uint8_t>>>::err(
        error_code::operation_not_supported, "QUIC requires TLS (disabled in No-TLS build)");
}

void_result quic_facade::send_unidirectional(const client_config&,
                                             const std::vector<std::vector<std::uint8_t>>&,
                                             const execution_env*) {
    return void_result::err(error_code::operation_not_supported,
                            "QUIC requires TLS (disabled in No-TLS build)");
}

#else

namespace {

template <typename Fn, typename... Args>
void safe_invoke(const Fn& fn, Args&&... args) noexcept {
    if (!fn)
        return;
    try {
        fn(std::forward<Args>(args)...);
    } catch (...) {
    }
}

std::vector<std::uint8_t> encode_alpn_wire(const std::vector<std::string>& protos) {
    std::vector<std::uint8_t> wire;
    for (const auto& p : protos) {
        if (p.empty() || p.size() > 255)
            continue;
        wire.push_back(static_cast<std::uint8_t>(p.size()));
        wire.insert(wire.end(), p.begin(), p.end());
    }
    return wire;
}

int quic_alpn_select_cb(SSL*, const unsigned char** out, unsigned char* outlen,
                        const unsigned char* in, unsigned int inlen, void* arg) {
    const auto* wire = static_cast<const std::vector<std::uint8_t>*>(arg);
    if (!wire || wire->empty())
        return SSL_TLSEXT_ERR_NOACK;
    unsigned char* sel = nullptr;
    unsigned char sel_len = 0;
    if (::SSL_select_next_proto(&sel, &sel_len, wire->data(),
                                static_cast<unsigned int>(wire->size()), in,
                                inlen) == OPENSSL_NPN_NEGOTIATED) {
        *out = sel;
        *outlen = sel_len;
        return SSL_TLSEXT_ERR_OK;
    }
    return SSL_TLSEXT_ERR_NOACK;
}

int compute_quic_poll_ms(SSL* ssl, int fallback_ms = 10) noexcept {
    if (!ssl)
        return fallback_ms;
    timeval tv{};
    int is_inf = 0;
    if (::SSL_get_event_timeout(ssl, &tv, &is_inf) == 1 && !is_inf) {
        const long ms = tv.tv_sec * 1000L + (tv.tv_usec + 999L) / 1000L;
        if (ms <= 0)
            return 0;
        return static_cast<int>(ms < fallback_ms ? ms : fallback_ms);
    }
    return fallback_ms;
}

void wait_udp_readable_or_timeout(internal::native_socket_t fd, int timeout_ms) noexcept {
    if (timeout_ms <= 0 || fd == internal::invalid_socket)
        return;
    #if !defined(_WIN32)
    pollfd pfd{};
    pfd.fd = static_cast<int>(fd);
    pfd.events = POLLIN;
    (void)::poll(&pfd, 1, timeout_ms);
    #else
    (void)fd;
    (void)timeout_ms;
    #endif
}

int quic_ticket_cb_ex_idx() {
    static const int idx = ::SSL_get_ex_new_index(0, nullptr, nullptr, nullptr, nullptr);
    return idx;
}

int quic_new_session_cb(SSL* ssl, SSL_SESSION* session) {
    auto* cb = static_cast<std::function<void(std::vector<std::uint8_t>)>*>(
        ::SSL_get_ex_data(ssl, quic_ticket_cb_ex_idx()));
    if (!cb || !(*cb) || !session)
        return 0;
    const int len = ::i2d_SSL_SESSION(session, nullptr);
    if (len <= 0)
        return 0;
    std::vector<std::uint8_t> der(static_cast<std::size_t>(len));
    unsigned char* p = der.data();
    if (::i2d_SSL_SESSION(session, &p) == len) {
        try {
            (*cb)(std::move(der));
        } catch (...) {
        }
    }
    return 0;  // 0 = OpenSSL retains ownership and frees session
}

class quic_server_session final : public session::quic_session {
public:
    quic_server_session(std::string id, SSL* conn) : id_(std::move(id)), conn_(conn) {
        if (conn_) {
            (void)::SSL_set_default_stream_mode(conn_, SSL_DEFAULT_STREAM_MODE_NONE);
        }
    }

    ~quic_server_session() override {
        free_ssl();
    }

    std::string id() const override {
        return id_;
    }
    SSL* raw_ssl() const noexcept {
        return conn_;
    }
    bool is_connected() const noexcept override {
        return open_.load(std::memory_order_acquire);
    }
    std::size_t active_stream_count() const noexcept override {
        return (default_stream_ ? 1U : 0U) + extra_stream_count_.load(std::memory_order_acquire);
    }

    void_result reset_stream(std::uint64_t app_error_code = 0) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "QUIC session closed");
        }
        reset_error_code_.store(app_error_code, std::memory_order_release);
        reset_requested_.store(true, std::memory_order_release);
        return kcenon::network::ok();
    }

    void_result request_key_update() override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "QUIC session closed");
        }
        key_update_requested_.store(true, std::memory_order_release);
        return kcenon::network::ok();
    }

    std::uint64_t key_update_count() const noexcept override {
        return key_update_count_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "QUIC session closed");
        }
        if (data.empty())
            return kcenon::network::ok();
        std::lock_guard<std::mutex> lk(tx_mu_);
        tx_queue_.push_back(std::move(data));
        return kcenon::network::ok();
    }

    void clear_callbacks() {
        receive_callback_t r;
        disconnect_callback_t d;
        error_callback_t e;
        {
            std::lock_guard<std::mutex> lk(cb_mu_);
            r = std::move(on_recv_);
            d = std::move(on_disc_);
            e = std::move(on_err_);
        }
        // Destroy callbacks outside cb_mu_ to break shared_ptr self-capture cycles safely
    }

    void close() override {
        open_.store(false, std::memory_order_release);
        clear_callbacks();
    }

    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_recv_ = std::move(cb);
    }
    void set_disconnect_callback(disconnect_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_disc_ = std::move(cb);
    }
    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_err_ = std::move(cb);
    }

    // Drive non-blocking QUIC I/O on server worker thread; returns false when closed.
    bool poll_io(const interfaces::i_protocol_server::receive_callback_t& srv_recv,
                 const std::function<void(const std::string&, std::vector<std::uint8_t>)>& uni_recv,
                 runtime_metrics* metrics) {
        if (!conn_)
            return false;
        ::SSL_handle_events(conn_);

        if (!open_.load(std::memory_order_acquire)) {
            (void)::SSL_shutdown(conn_);
            free_ssl();
            return false;
        }

        // Execute queued RFC 9001 1-RTT key phase rotation on the event-loop thread.
        if (key_update_requested_.exchange(false, std::memory_order_acq_rel)) {
            if (::SSL_key_update(conn_, SSL_KEY_UPDATE_REQUESTED) == 1) {
                key_update_count_.fetch_add(1, std::memory_order_release);
            } else {
                ::ERR_clear_error();
            }
            ::SSL_handle_events(conn_);
        }

        // Execute queued RFC 9000 RESET_STREAM on the active default stream.
        if (default_stream_ && reset_requested_.exchange(false, std::memory_order_acq_rel)) {
            SSL_STREAM_RESET_ARGS args{};
            args.quic_error_code = reset_error_code_.load(std::memory_order_acquire);
            (void)::SSL_stream_reset(default_stream_, &args, sizeof(args));
            ::SSL_handle_events(conn_);
            ::SSL_free(default_stream_);
            default_stream_ = nullptr;
        }

        // Accept all client-initiated streams (first bidi stream binds as default_stream_;
        // additional bidi streams and all unidirectional read streams go to extra_streams_).
        while (SSL* st = ::SSL_accept_stream(conn_, SSL_ACCEPT_STREAM_NO_BLOCK)) {
            (void)::SSL_set_blocking_mode(st, 0);
            if (!default_stream_ && ::SSL_get_stream_type(st) == SSL_STREAM_TYPE_BIDI) {
                default_stream_ = st;
            } else {
                extra_streams_.push_back(st);
                extra_stream_count_.store(extra_streams_.size(), std::memory_order_release);
            }
        }

        // Flush queued writes on default bidirectional stream
        if (default_stream_) {
            std::lock_guard<std::mutex> lk(tx_mu_);
            while (!tx_queue_.empty()) {
                auto& front = tx_queue_.front();
                const int w =
                    ::SSL_write(default_stream_, front.data(), static_cast<int>(front.size()));
                if (w > 0) {
                    if (metrics)
                        metrics->bytes_sent.fetch_add(static_cast<std::size_t>(w),
                                                      std::memory_order_relaxed);
                    if (static_cast<std::size_t>(w) < front.size()) {
                        front.erase(front.begin(), front.begin() + w);
                        break;
                    }
                    tx_queue_.pop_front();
                } else {
                    const int err = ::SSL_get_error(default_stream_, w);
                    if (err == SSL_ERROR_WANT_WRITE || err == SSL_ERROR_WANT_READ)
                        break;
                    open_.store(false, std::memory_order_release);
                    free_ssl();
                    return false;
                }
            }
        }

        // Drain reads on default bidirectional stream
        if (default_stream_) {
            std::uint8_t buf[16384];
            while (true) {
                const int r = ::SSL_read(default_stream_, buf, static_cast<int>(sizeof(buf)));
                if (r > 0) {
                    if (metrics)
                        metrics->bytes_received.fetch_add(static_cast<std::size_t>(r),
                                                          std::memory_order_relaxed);
                    std::vector<std::uint8_t> bytes(buf, buf + r);
                    receive_callback_t sess_cb;
                    {
                        std::lock_guard<std::mutex> lk(cb_mu_);
                        sess_cb = on_recv_;
                    }
                    if (sess_cb) {
                        safe_invoke(sess_cb, bytes);
                    } else {
                        safe_invoke(srv_recv, id_, bytes);
                    }
                } else {
                    const int err = ::SSL_get_error(default_stream_, r);
                    if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE)
                        break;
                    ::SSL_free(default_stream_);
                    default_stream_ = nullptr;
                    if (extra_streams_.empty()) {
                        open_.store(false, std::memory_order_release);
                        free_ssl();
                        return false;
                    }
                    break;
                }
            }
        }

        // Poll extra streams: unidirectional read streams dispatch to uni_recv;
        // bidirectional streams echo/reply directly on the same stream for multi-stream
        // multiplexing.
        for (auto it = extra_streams_.begin(); it != extra_streams_.end();) {
            SSL* st = *it;
            const int stype = ::SSL_get_stream_type(st);
            std::uint8_t sbuf[16384];
            const int sr = ::SSL_read(st, sbuf, static_cast<int>(sizeof(sbuf)));
            if (sr > 0) {
                if (metrics)
                    metrics->bytes_received.fetch_add(static_cast<std::size_t>(sr),
                                                      std::memory_order_relaxed);
                if (stype == SSL_STREAM_TYPE_READ) {
                    std::vector<std::uint8_t> bytes(sbuf, sbuf + sr);
                    if (uni_recv) {
                        safe_invoke(uni_recv, id_, std::move(bytes));
                    } else {
                        safe_invoke(srv_recv, id_, bytes);
                    }
                } else {
                    const int sw = ::SSL_write(st, sbuf, sr);
                    if (sw > 0 && metrics) {
                        metrics->bytes_sent.fetch_add(static_cast<std::size_t>(sw),
                                                      std::memory_order_relaxed);
                    }
                }
                ++it;
            } else {
                const int serr = ::SSL_get_error(st, sr);
                if (serr == SSL_ERROR_WANT_READ || serr == SSL_ERROR_WANT_WRITE) {
                    ++it;
                } else {
                    ::SSL_free(st);
                    it = extra_streams_.erase(it);
                    extra_stream_count_.store(extra_streams_.size(), std::memory_order_release);
                }
            }
        }

        if (!default_stream_ && extra_streams_.empty() && ::SSL_get_shutdown(conn_) != 0) {
            open_.store(false, std::memory_order_release);
            free_ssl();
            return false;
        }
        return true;
    }

    void notify_disconnected() {
        disconnect_callback_t cb;
        {
            std::lock_guard<std::mutex> lk(cb_mu_);
            cb = on_disc_;
        }
        safe_invoke(cb);
    }

    void free_ssl() noexcept {
        if (default_stream_) {
            ::SSL_free(default_stream_);
            default_stream_ = nullptr;
        }
        for (SSL* st : extra_streams_) {
            if (st)
                ::SSL_free(st);
        }
        extra_streams_.clear();
        extra_stream_count_.store(0, std::memory_order_release);
        if (conn_) {
            ::SSL_free(conn_);
            conn_ = nullptr;
        }
    }

private:
    std::string id_;
    SSL* conn_{nullptr};
    SSL* default_stream_{nullptr};
    std::vector<SSL*> extra_streams_;
    std::atomic<std::size_t> extra_stream_count_{0};
    std::atomic<bool> open_{true};
    std::atomic<bool> key_update_requested_{false};
    std::atomic<std::uint64_t> key_update_count_{0};
    std::atomic<bool> reset_requested_{false};
    std::atomic<std::uint64_t> reset_error_code_{0};

    std::mutex tx_mu_;
    std::deque<std::vector<std::uint8_t>> tx_queue_;

    std::mutex cb_mu_;
    receive_callback_t on_recv_;
    disconnect_callback_t on_disc_;
    error_callback_t on_err_;
};

class quic_server_impl final : public interfaces::i_protocol_server {
public:
    quic_server_impl(const quic_facade::server_config& cfg, const execution_env* env,
                     runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg), external_env_(env), metrics_(metrics), logger_(logger) {
        (void)logger_;
    }

    ~quic_server_impl() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_)
            owned_env_->shutdown();
    }

    void_result start(std::uint16_t port) override {
        if (cfg_.security.tls.reject_keylog_env && is_keylog_env_set()) {
            return void_result::err(error_code::tls_policy_rejected,
                                    "SSLKEYLOGFILE rejected by policy");
        }
        if (running_.exchange(true, std::memory_order_acq_rel)) {
            return void_result::err(error_code::invalid_state, "QUIC server already running");
        }
        wait_for_stop();
        stop_flag_.store(false, std::memory_order_release);
        explicit_stop_.store(false, std::memory_order_release);

        ctx_ = ::SSL_CTX_new(::OSSL_QUIC_server_method());
        if (!ctx_) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::tls_handshake_failed,
                                    "SSL_CTX_new(QUIC server) failed");
        }
        if (cfg_.security.tls.cert_chain_path.empty() ||
            cfg_.security.tls.private_key_path.empty() ||
            ::SSL_CTX_use_certificate_chain_file(ctx_, cfg_.security.tls.cert_chain_path.c_str()) !=
                1 ||
            ::SSL_CTX_use_PrivateKey_file(ctx_, cfg_.security.tls.private_key_path.c_str(),
                                          SSL_FILETYPE_PEM) != 1) {
            cleanup_resources();
            running_.store(false, std::memory_order_release);
            return void_result::err(
                error_code::tls_policy_rejected,
                "QUIC server requires valid cert_chain_path and private_key_path");
        }
        alpn_wire_ = encode_alpn_wire(cfg_.alpn_protocols);
        if (!alpn_wire_.empty()) {
            ::SSL_CTX_set_alpn_select_cb(ctx_, &quic_alpn_select_cb, &alpn_wire_);
        }
        (void)::SSL_CTX_set_num_tickets(ctx_, 2);
        // Note: OpenSSL 3.5 QUIC does not yet support server-side 0-RTT early data on
        // OSSL_QUIC_server_method(); client-side early_data gracefully falls back to 1-RTT on the
        // resumed QUIC connection.

        const std::uint16_t req_port = (port != 0) ? port : cfg_.port;
        auto bound = internal::create_udp_server_socket(cfg_.bind_address, req_port);
        if (bound.is_err()) {
            cleanup_resources();
            running_.store(false, std::memory_order_release);
            return void_result::err(bound.error());
        }
        fd_ = bound.value().fd;
        bound_port_ = bound.value().local_port;

        listener_ = ::SSL_new_listener(ctx_, 0);
        if (!listener_) {
            cleanup_resources();
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::tls_handshake_failed, "SSL_new_listener failed");
        }
        BIO* dgram_bio = ::BIO_new_dgram(static_cast<int>(fd_), BIO_NOCLOSE);
        if (!dgram_bio) {
            cleanup_resources();
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::io_error, "BIO_new_dgram failed");
        }
        ::SSL_set_bio(listener_, dgram_bio, dgram_bio);
        (void)::SSL_set_blocking_mode(listener_, 0);
        if (::SSL_listen(listener_) != 1) {
            cleanup_resources();
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::bind_failed, "SSL_listen(QUIC) failed");
        }

        if (external_env_) {
            env_handle_ = external_env_->handle();
        } else {
            if (!owned_env_)
                owned_env_ = std::make_unique<execution_env>();
            env_handle_ = owned_env_->handle();
        }

        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = false;
        }
        auto sp = env_handle_.spawn_loop_worker([this]() { run_loop(); });
        if (sp.is_err()) {
            cleanup_resources();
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
        if (!running_.exchange(false, std::memory_order_acq_rel))
            return kcenon::network::ok();
        explicit_stop_.store(true, std::memory_order_release);
        stop_flag_.store(true, std::memory_order_release);
        wake_cv_.notify_all();
        if (!env_handle_.is_on_env_thread()) {
            wait_for_stop();
        }
        return kcenon::network::ok();
    }

    void wait_for_stop() override {
        if (env_handle_.is_on_env_thread())
            return;
        std::unique_lock<std::mutex> lk(state_mu_);
        done_cv_.wait(lk, [this]() { return loop_finished_; });
    }

    void_result try_wait_for_stop() override {
        if (env_handle_.is_on_env_thread()) {
            return void_result::err(error_code::wait_in_callback_context,
                                    "try_wait_for_stop called on QUIC worker thread");
        }
        wait_for_stop();
        return kcenon::network::ok();
    }

    bool try_wait_for_stop(std::chrono::milliseconds timeout) override {
        if (env_handle_.is_on_env_thread())
            return false;
        std::unique_lock<std::mutex> lk(state_mu_);
        return done_cv_.wait_for(lk, timeout, [this]() { return loop_finished_; });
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
                                              "QUIC server not started");
        }
        return result<endpoint_info>::ok(endpoint_info{cfg_.bind_address, bound_port_});
    }

    void set_connection_callback(connection_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_conn_ = std::move(cb);
    }
    void set_disconnection_callback(disconnection_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_disc_ = std::move(cb);
    }
    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_recv_ = std::move(cb);
    }
    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_err_ = std::move(cb);
    }

private:
    void run_loop() {
        while (!stop_flag_.load(std::memory_order_acquire)) {
            if (listener_) {
                ::SSL_handle_events(listener_);
                while (sessions_.size() < cfg_.max_connections) {
                    SSL* conn = ::SSL_accept_connection(listener_, SSL_ACCEPT_CONNECTION_NO_BLOCK);
                    if (!conn)
                        break;
                    (void)::SSL_set_blocking_mode(conn, 0);
                    (void)::SSL_set_incoming_stream_policy(conn, SSL_INCOMING_STREAM_POLICY_ACCEPT,
                                                           0);
                    const std::string sid = cfg_.server_id + "-q" + std::to_string(++seq_);
                    auto sess = std::make_shared<quic_server_session>(sid, conn);
                    sessions_.push_back(sess);
                    active_count_.store(sessions_.size(), std::memory_order_release);
                    if (metrics_)
                        metrics_->connections_accepted.fetch_add(1, std::memory_order_relaxed);
                    connection_callback_t cb;
                    {
                        std::lock_guard<std::mutex> lk(cb_mu_);
                        cb = on_conn_;
                    }
                    safe_invoke(cb, sess);
                }
            }

            receive_callback_t srv_recv;
            disconnection_callback_t srv_disc;
            {
                std::lock_guard<std::mutex> lk(cb_mu_);
                srv_recv = on_recv_;
                srv_disc = on_disc_;
            }
            for (auto it = sessions_.begin(); it != sessions_.end();) {
                if (!(*it)->poll_io(srv_recv, cfg_.on_unidirectional_data, metrics_)) {
                    const std::string sid = (*it)->id();
                    (*it)->clear_callbacks();
                    (*it)->notify_disconnected();
                    it = sessions_.erase(it);
                    active_count_.store(sessions_.size(), std::memory_order_release);
                    if (metrics_)
                        metrics_->connections_closed.fetch_add(1, std::memory_order_relaxed);
                    safe_invoke(srv_disc, sid);
                } else {
                    ++it;
                }
            }

            int wait_ms = compute_quic_poll_ms(listener_, 5);
            for (const auto& s : sessions_) {
                if (s->raw_ssl()) {
                    wait_ms = std::min(wait_ms, compute_quic_poll_ms(s->raw_ssl(), wait_ms));
                }
            }
            wait_udp_readable_or_timeout(fd_, wait_ms);
        }

        for (auto& s : sessions_) {
            s->close();
            s->free_ssl();
        }
        sessions_.clear();
        active_count_.store(0, std::memory_order_release);
        cleanup_resources();
        running_.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            done_cv_.notify_all();
        }
    }

    void cleanup_resources() noexcept {
        if (listener_) {
            ::SSL_free(listener_);
            listener_ = nullptr;
        }
        if (ctx_) {
            ::SSL_CTX_free(ctx_);
            ctx_ = nullptr;
        }
        if (fd_ != internal::invalid_socket) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
        }
    }

    quic_facade::server_config cfg_;
    const execution_env* external_env_{nullptr};
    runtime_metrics* metrics_{nullptr};
    rate_limited_logger* logger_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};

    SSL_CTX* ctx_{nullptr};
    SSL* listener_{nullptr};
    std::vector<std::uint8_t> alpn_wire_{};
    internal::native_socket_t fd_{internal::invalid_socket};
    std::uint16_t bound_port_{0};
    std::uint64_t seq_{0};
    std::vector<std::shared_ptr<quic_server_session>> sessions_;
    std::atomic<std::size_t> active_count_{0};
    std::atomic<bool> running_{false};
    std::atomic<bool> stop_flag_{false};
    std::atomic<bool> explicit_stop_{false};

    std::mutex wake_mu_;
    std::condition_variable wake_cv_;
    std::mutex state_mu_;
    std::condition_variable done_cv_;
    bool loop_finished_{true};

    std::mutex cb_mu_;
    connection_callback_t on_conn_;
    disconnection_callback_t on_disc_;
    receive_callback_t on_recv_;
    error_callback_t on_err_;
};

class quic_client_impl final : public interfaces::i_protocol_client {
public:
    quic_client_impl(const quic_facade::client_config& cfg, const execution_env* env,
                     runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg), external_env_(env), metrics_(metrics), logger_(logger) {
        (void)logger_;
    }

    ~quic_client_impl() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_)
            owned_env_->shutdown();
    }

    void_result start(const std::string& host, std::uint16_t port) override {
        if (host.empty() || port == 0) {
            return void_result::err(error_code::invalid_argument,
                                    "QUIC client requires host and port");
        }
        if (cfg_.security.tls.reject_keylog_env && is_keylog_env_set()) {
            return void_result::err(error_code::tls_policy_rejected,
                                    "SSLKEYLOGFILE rejected by policy");
        }
        if (running_.exchange(true, std::memory_order_acq_rel)) {
            return void_result::err(error_code::invalid_state, "QUIC client already running");
        }
        wait_for_stop();
        stop_flag_.store(false, std::memory_order_release);
        explicit_stop_.store(false, std::memory_order_release);
        connected_.store(false, std::memory_order_release);

        ctx_ = ::SSL_CTX_new(::OSSL_QUIC_client_method());
        if (!ctx_) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::tls_handshake_failed,
                                    "SSL_CTX_new(QUIC client) failed");
        }

        if (cfg_.security.mode == transport_mode::tls_verified) {
            ::SSL_CTX_set_verify(ctx_, SSL_VERIFY_PEER, nullptr);
            if (!cfg_.security.tls.ca_bundle_path.empty()) {
                if (::SSL_CTX_load_verify_locations(ctx_, cfg_.security.tls.ca_bundle_path.c_str(),
                                                    nullptr) != 1) {
                    cleanup_resources();
                    running_.store(false, std::memory_order_release);
                    return void_result::err(error_code::tls_policy_rejected,
                                            "failed to load QUIC CA bundle");
                }
            } else {
                (void)::SSL_CTX_set_default_verify_paths(ctx_);
            }
        } else {
            ::SSL_CTX_set_verify(ctx_, SSL_VERIFY_NONE, nullptr);
        }

        alpn_wire_ = encode_alpn_wire(cfg_.alpn_protocols);
        if (!alpn_wire_.empty()) {
            (void)::SSL_CTX_set_alpn_protos(ctx_, alpn_wire_.data(),
                                            static_cast<unsigned int>(alpn_wire_.size()));
        }
        if (cfg_.on_session_ticket) {
            ::SSL_CTX_set_session_cache_mode(
                ctx_, SSL_SESS_CACHE_CLIENT | SSL_SESS_CACHE_NO_INTERNAL_STORE);
            ::SSL_CTX_sess_set_new_cb(ctx_, &quic_new_session_cb);
        }

        auto fd_res = internal::create_udp_client_socket(host, port);
        if (fd_res.is_err()) {
            cleanup_resources();
            running_.store(false, std::memory_order_release);
            return void_result::err(fd_res.error());
        }
        fd_ = fd_res.value();

        ssl_ = ::SSL_new(ctx_);
        if (!ssl_) {
            cleanup_resources();
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::tls_handshake_failed,
                                    "SSL_new(QUIC client) failed");
        }
        if (cfg_.on_session_ticket) {
            ::SSL_set_ex_data(ssl_, quic_ticket_cb_ex_idx(), &cfg_.on_session_ticket);
        }
        if (!cfg_.resume_session_ticket.empty()) {
            const unsigned char* p = cfg_.resume_session_ticket.data();
            SSL_SESSION* saved = ::d2i_SSL_SESSION(
                nullptr, &p, static_cast<long>(cfg_.resume_session_ticket.size()));
            if (saved) {
                (void)::SSL_set_session(ssl_, saved);
                ::SSL_SESSION_free(saved);
            }
        }
        const std::string sni =
            cfg_.security.tls.server_name.empty() ? host : cfg_.security.tls.server_name;
        if (cfg_.security.mode == transport_mode::tls_verified) {
            X509_VERIFY_PARAM* param = ::SSL_get0_param(ssl_);
            if (::X509_VERIFY_PARAM_set1_ip_asc(param, sni.c_str()) != 1) {
                ::ERR_clear_error();
                ::SSL_set_tlsext_host_name(ssl_, sni.c_str());
                ::X509_VERIFY_PARAM_set_hostflags(param, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
                (void)::X509_VERIFY_PARAM_set1_host(param, sni.c_str(), sni.size());
            }
        } else {
            ::SSL_set_tlsext_host_name(ssl_, sni.c_str());
        }

        BIO* dgram_bio = ::BIO_new_dgram(static_cast<int>(fd_), BIO_NOCLOSE);
        if (!dgram_bio) {
            cleanup_resources();
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::io_error, "BIO_new_dgram failed");
        }
        ::SSL_set_bio(ssl_, dgram_bio, dgram_bio);
        (void)::SSL_set_blocking_mode(ssl_, 0);

        if (external_env_) {
            env_handle_ = external_env_->handle();
        } else {
            if (!owned_env_)
                owned_env_ = std::make_unique<execution_env>();
            env_handle_ = owned_env_->handle();
        }

        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = false;
        }
        auto sp = env_handle_.spawn_loop_worker([this]() { run_loop(); });
        if (sp.is_err()) {
            cleanup_resources();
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
        if (!running_.exchange(false, std::memory_order_acq_rel))
            return kcenon::network::ok();
        explicit_stop_.store(true, std::memory_order_release);
        stop_flag_.store(true, std::memory_order_release);
        wake_cv_.notify_all();
        if (!env_handle_.is_on_env_thread()) {
            wait_for_stop();
        }
        return kcenon::network::ok();
    }

    void wait_for_stop() override {
        if (env_handle_.is_on_env_thread())
            return;
        std::unique_lock<std::mutex> lk(state_mu_);
        done_cv_.wait(lk, [this]() { return loop_finished_; });
    }

    void_result try_wait_for_stop() override {
        if (env_handle_.is_on_env_thread()) {
            return void_result::err(error_code::wait_in_callback_context,
                                    "try_wait_for_stop called on QUIC worker thread");
        }
        wait_for_stop();
        return kcenon::network::ok();
    }

    bool try_wait_for_stop(std::chrono::milliseconds timeout) override {
        if (env_handle_.is_on_env_thread())
            return false;
        std::unique_lock<std::mutex> lk(state_mu_);
        return done_cv_.wait_for(lk, timeout, [this]() { return loop_finished_; });
    }

    bool is_connected() const noexcept override {
        return connected_.load(std::memory_order_acquire);
    }
    bool is_running() const noexcept override {
        return running_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "QUIC client not connected");
        }
        if (data.empty())
            return kcenon::network::ok();
        {
            std::lock_guard<std::mutex> lk(tx_mu_);
            tx_queue_.push_back(std::move(data));
        }
        wake_cv_.notify_one();
        return kcenon::network::ok();
    }

    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_recv_ = std::move(cb);
    }
    void set_connected_callback(connected_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_conn_ = std::move(cb);
    }
    void set_disconnected_callback(disconnected_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_disc_ = std::move(cb);
    }
    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_err_ = std::move(cb);
    }

private:
    void run_loop() {
        const auto start_tp = std::chrono::steady_clock::now();
        bool handshake_done = false;
        bool early_data_attempted = false;
        bool early_data_sent = false;

        while (!stop_flag_.load(std::memory_order_acquire)) {
            ::SSL_handle_events(ssl_);

            if (!handshake_done) {
                if (!early_data_attempted && !cfg_.early_data.empty() &&
                    !cfg_.resume_session_ticket.empty()) {
                    early_data_attempted = true;
                    std::size_t written = 0;
                    const int erc = ::SSL_write_early_data(ssl_, cfg_.early_data.data(),
                                                           cfg_.early_data.size(), &written);
                    if (erc == 1 && written == cfg_.early_data.size()) {
                        early_data_sent = true;
                    } else {
                        ::ERR_clear_error();
                    }
                }
                const int rc = ::SSL_connect(ssl_);
                if (rc == 1) {
                    handshake_done = true;
                    connected_.store(true, std::memory_order_release);
                    const bool resumed = (::SSL_session_reused(ssl_) == 1);
                    if (!cfg_.early_data.empty()) {
                        const bool ed_accepted =
                            early_data_sent &&
                            (::SSL_get_early_data_status(ssl_) == SSL_EARLY_DATA_ACCEPTED);
                        if (!ed_accepted) {
                            std::lock_guard<std::mutex> lk(tx_mu_);
                            tx_queue_.push_front(cfg_.early_data);
                        }
                        safe_invoke(cfg_.on_early_data_status, ed_accepted);
                    }
                    safe_invoke(cfg_.on_handshake_complete, resumed);
                    connected_callback_t cb;
                    {
                        std::lock_guard<std::mutex> lk(cb_mu_);
                        cb = on_conn_;
                    }
                    safe_invoke(cb);
                } else {
                    const int err = ::SSL_get_error(ssl_, rc);
                    if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
                        notify_error(error_info{error_code::tls_handshake_failed,
                                                "QUIC handshake failed", "network_system"});
                        break;
                    }
                    if (cfg_.timeout.count() > 0 &&
                        std::chrono::steady_clock::now() - start_tp >= cfg_.timeout) {
                        notify_error(error_info{error_code::timed_out, "QUIC handshake timed out",
                                                "network_system"});
                        break;
                    }
                }
            } else {
                // Flush writes
                {
                    std::lock_guard<std::mutex> lk(tx_mu_);
                    while (!tx_queue_.empty()) {
                        auto& front = tx_queue_.front();
                        const int w =
                            ::SSL_write(ssl_, front.data(), static_cast<int>(front.size()));
                        if (w > 0) {
                            if (metrics_)
                                metrics_->bytes_sent.fetch_add(static_cast<std::size_t>(w),
                                                               std::memory_order_relaxed);
                            if (static_cast<std::size_t>(w) < front.size()) {
                                front.erase(front.begin(), front.begin() + w);
                                break;
                            }
                            tx_queue_.pop_front();
                        } else {
                            const int err = ::SSL_get_error(ssl_, w);
                            if (err == SSL_ERROR_WANT_WRITE || err == SSL_ERROR_WANT_READ)
                                break;
                            stop_flag_.store(true, std::memory_order_release);
                            break;
                        }
                    }
                }

                // Drain reads
                std::uint8_t buf[16384];
                while (!stop_flag_.load(std::memory_order_acquire)) {
                    const int r = ::SSL_read(ssl_, buf, static_cast<int>(sizeof(buf)));
                    if (r > 0) {
                        if (metrics_)
                            metrics_->bytes_received.fetch_add(static_cast<std::size_t>(r),
                                                               std::memory_order_relaxed);
                        std::vector<std::uint8_t> bytes(buf, buf + r);
                        receive_callback_t cb;
                        {
                            std::lock_guard<std::mutex> lk(cb_mu_);
                            cb = on_recv_;
                        }
                        safe_invoke(cb, bytes);
                    } else {
                        const int err = ::SSL_get_error(ssl_, r);
                        if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE)
                            break;
                        stop_flag_.store(true, std::memory_order_release);
                        break;
                    }
                }
            }

            const int wait_ms = compute_quic_poll_ms(ssl_, 5);
            bool has_tx = false;
            {
                std::lock_guard<std::mutex> lk(tx_mu_);
                has_tx = !tx_queue_.empty();
            }
            if (!has_tx) {
                wait_udp_readable_or_timeout(fd_, wait_ms);
            }
        }

        const bool was_conn = connected_.exchange(false, std::memory_order_acq_rel);
        const bool suppress = explicit_stop_.load(std::memory_order_acquire);
        if (ssl_)
            (void)::SSL_shutdown(ssl_);
        cleanup_resources();
        running_.store(false, std::memory_order_release);
        if (!suppress && was_conn) {
            disconnected_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(cb_mu_);
                cb = on_disc_;
            }
            safe_invoke(cb);
        }
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            done_cv_.notify_all();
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

    void cleanup_resources() noexcept {
        if (ssl_) {
            ::SSL_free(ssl_);
            ssl_ = nullptr;
        }
        if (ctx_) {
            ::SSL_CTX_free(ctx_);
            ctx_ = nullptr;
        }
        if (fd_ != internal::invalid_socket) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
        }
    }

    quic_facade::client_config cfg_;
    const execution_env* external_env_{nullptr};
    runtime_metrics* metrics_{nullptr};
    rate_limited_logger* logger_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};

    SSL_CTX* ctx_{nullptr};
    SSL* ssl_{nullptr};
    std::vector<std::uint8_t> alpn_wire_{};
    internal::native_socket_t fd_{internal::invalid_socket};
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    std::atomic<bool> stop_flag_{false};
    std::atomic<bool> explicit_stop_{false};

    std::mutex tx_mu_;
    std::deque<std::vector<std::uint8_t>> tx_queue_;
    std::mutex wake_mu_;
    std::condition_variable wake_cv_;
    std::mutex state_mu_;
    std::condition_variable done_cv_;
    bool loop_finished_{true};

    std::mutex cb_mu_;
    receive_callback_t on_recv_;
    connected_callback_t on_conn_;
    disconnected_callback_t on_disc_;
    error_callback_t on_err_;
};

}  // namespace

result<std::shared_ptr<interfaces::i_protocol_server>> quic_facade::create_server(
    const server_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.security.mode == transport_mode::plaintext) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
            error_code::tls_policy_rejected, "QUIC requires TLS 1.3");
    }
    return result<std::shared_ptr<interfaces::i_protocol_server>>::ok(
        std::make_shared<quic_server_impl>(config, env, metrics, logger));
}

result<std::shared_ptr<interfaces::i_protocol_client>> quic_facade::create_client(
    const client_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.security.mode == transport_mode::plaintext) {
        return result<std::shared_ptr<interfaces::i_protocol_client>>::err(
            error_code::tls_policy_rejected, "QUIC requires TLS 1.3");
    }
    return result<std::shared_ptr<interfaces::i_protocol_client>>::ok(
        std::make_shared<quic_client_impl>(config, env, metrics, logger));
}

result<std::vector<std::vector<std::uint8_t>>> quic_facade::exchange_multi_stream(
    const client_config& config, const std::vector<std::vector<std::uint8_t>>& payloads,
    const execution_env*) {
    if (config.host.empty() || config.port == 0 || payloads.empty()) {
        return result<std::vector<std::vector<std::uint8_t>>>::err(
            error_code::invalid_argument,
            "exchange_multi_stream requires host, port, and payloads");
    }
    if (config.security.mode == transport_mode::plaintext) {
        return result<std::vector<std::vector<std::uint8_t>>>::err(error_code::tls_policy_rejected,
                                                                   "QUIC requires TLS 1.3");
    }

    SSL_CTX* ctx = ::SSL_CTX_new(::OSSL_QUIC_client_method());
    if (!ctx) {
        return result<std::vector<std::vector<std::uint8_t>>>::err(error_code::tls_handshake_failed,
                                                                   "SSL_CTX_new(QUIC) failed");
    }
    if (config.security.mode == transport_mode::tls_verified) {
        ::SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
        if (!config.security.tls.ca_bundle_path.empty()) {
            (void)::SSL_CTX_load_verify_locations(ctx, config.security.tls.ca_bundle_path.c_str(),
                                                  nullptr);
        }
    } else {
        ::SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, nullptr);
    }
    auto alpn = encode_alpn_wire(config.alpn_protocols);
    if (!alpn.empty()) {
        (void)::SSL_CTX_set_alpn_protos(ctx, alpn.data(), static_cast<unsigned int>(alpn.size()));
    }

    auto fd_res = internal::create_udp_client_socket(config.host, config.port);
    if (fd_res.is_err()) {
        ::SSL_CTX_free(ctx);
        return result<std::vector<std::vector<std::uint8_t>>>::err(fd_res.error());
    }
    const internal::native_socket_t fd = fd_res.value();

    SSL* conn = ::SSL_new(ctx);
    const std::string sni =
        config.security.tls.server_name.empty() ? config.host : config.security.tls.server_name;
    if (config.security.mode == transport_mode::tls_verified) {
        X509_VERIFY_PARAM* param = ::SSL_get0_param(conn);
        if (::X509_VERIFY_PARAM_set1_ip_asc(param, sni.c_str()) != 1) {
            ::ERR_clear_error();
            ::SSL_set_tlsext_host_name(conn, sni.c_str());
            (void)::X509_VERIFY_PARAM_set1_host(param, sni.c_str(), sni.size());
        }
    }
    BIO* bio = ::BIO_new_dgram(static_cast<int>(fd), BIO_NOCLOSE);
    ::SSL_set_bio(conn, bio, bio);
    (void)::SSL_set_blocking_mode(conn, 0);
    (void)::SSL_set_default_stream_mode(conn, SSL_DEFAULT_STREAM_MODE_NONE);

    const auto deadline =
        std::chrono::steady_clock::now() +
        ((config.timeout.count() > 0) ? config.timeout : std::chrono::milliseconds(5000));
    bool hs_ok = false;
    while (std::chrono::steady_clock::now() < deadline) {
        ::SSL_handle_events(conn);
        const int rc = ::SSL_connect(conn);
        if (rc == 1) {
            hs_ok = true;
            break;
        }
        const int err = ::SSL_get_error(conn, rc);
        if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE)
            break;
        wait_udp_readable_or_timeout(fd, compute_quic_poll_ms(conn, 5));
    }
    if (!hs_ok) {
        ::SSL_free(conn);
        ::SSL_CTX_free(ctx);
        internal::close_native_socket(fd);
        return result<std::vector<std::vector<std::uint8_t>>>::err(
            error_code::tls_handshake_failed, "QUIC multi-stream handshake failed");
    }

    const std::size_t n = payloads.size();
    std::vector<SSL*> streams(n, nullptr);
    std::vector<std::vector<std::uint8_t>> replies(n);
    std::vector<bool> sent(n, false);
    std::vector<bool> done(n, false);
    std::size_t completed = 0;

    for (std::size_t i = 0; i < n; ++i) {
        streams[i] = ::SSL_new_stream(conn, 0);
        if (streams[i])
            (void)::SSL_set_blocking_mode(streams[i], 0);
    }

    while (completed < n && std::chrono::steady_clock::now() < deadline) {
        ::SSL_handle_events(conn);
        for (std::size_t i = 0; i < n; ++i) {
            if (!streams[i] || done[i])
                continue;
            if (!sent[i]) {
                const int w = ::SSL_write(streams[i], payloads[i].data(),
                                          static_cast<int>(payloads[i].size()));
                if (w == static_cast<int>(payloads[i].size())) {
                    sent[i] = true;
                }
            }
            if (sent[i]) {
                std::uint8_t buf[16384];
                const int r = ::SSL_read(streams[i], buf, static_cast<int>(sizeof(buf)));
                if (r > 0) {
                    replies[i].insert(replies[i].end(), buf, buf + r);
                    if (replies[i].size() >= payloads[i].size()) {
                        done[i] = true;
                        ++completed;
                    }
                }
            }
        }
        if (completed < n) {
            wait_udp_readable_or_timeout(fd, compute_quic_poll_ms(conn, 5));
        }
    }

    for (SSL* s : streams) {
        if (s)
            ::SSL_free(s);
    }
    (void)::SSL_shutdown(conn);
    ::SSL_free(conn);
    ::SSL_CTX_free(ctx);
    internal::close_native_socket(fd);

    if (completed < n) {
        return result<std::vector<std::vector<std::uint8_t>>>::err(
            error_code::timed_out, "QUIC multi-stream exchange timed out");
    }
    return result<std::vector<std::vector<std::uint8_t>>>::ok(std::move(replies));
}

void_result quic_facade::send_unidirectional(const client_config& config,
                                             const std::vector<std::vector<std::uint8_t>>& messages,
                                             const execution_env*) {
    if (config.host.empty() || config.port == 0) {
        return void_result::err(error_code::invalid_argument,
                                "QUIC send_unidirectional requires host and port");
    }
    if (messages.empty())
        return kcenon::network::ok();
    if (config.security.tls.reject_keylog_env && is_keylog_env_set()) {
        return void_result::err(error_code::tls_policy_rejected,
                                "SSLKEYLOGFILE rejected by policy");
    }

    SSL_CTX* ctx = ::SSL_CTX_new(::OSSL_QUIC_client_method());
    if (!ctx) {
        return void_result::err(error_code::tls_handshake_failed, "SSL_CTX_new(QUIC) failed");
    }
    if (config.security.mode == transport_mode::tls_verified) {
        ::SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
        if (!config.security.tls.ca_bundle_path.empty()) {
            if (::SSL_CTX_load_verify_locations(ctx, config.security.tls.ca_bundle_path.c_str(),
                                                nullptr) != 1) {
                ::SSL_CTX_free(ctx);
                return void_result::err(error_code::tls_policy_rejected,
                                        "failed to load QUIC CA bundle");
            }
        } else {
            (void)::SSL_CTX_set_default_verify_paths(ctx);
        }
    } else {
        ::SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, nullptr);
    }
    auto alpn_wire = encode_alpn_wire(config.alpn_protocols);
    if (!alpn_wire.empty()) {
        (void)::SSL_CTX_set_alpn_protos(ctx, alpn_wire.data(),
                                        static_cast<unsigned int>(alpn_wire.size()));
    }

    auto fd_res = internal::create_udp_client_socket(config.host, config.port);
    if (fd_res.is_err()) {
        ::SSL_CTX_free(ctx);
        return void_result::err(fd_res.error());
    }
    auto fd = fd_res.value();

    SSL* conn = ::SSL_new(ctx);
    if (!conn) {
        ::SSL_CTX_free(ctx);
        internal::close_native_socket(fd);
        return void_result::err(error_code::tls_handshake_failed, "SSL_new(QUIC) failed");
    }
    const std::string sni =
        config.security.tls.server_name.empty() ? config.host : config.security.tls.server_name;
    if (config.security.mode == transport_mode::tls_verified) {
        X509_VERIFY_PARAM* param = ::SSL_get0_param(conn);
        if (::X509_VERIFY_PARAM_set1_ip_asc(param, sni.c_str()) != 1) {
            ::ERR_clear_error();
            ::SSL_set_tlsext_host_name(conn, sni.c_str());
            ::X509_VERIFY_PARAM_set_hostflags(param, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
            (void)::X509_VERIFY_PARAM_set1_host(param, sni.c_str(), sni.size());
        }
    } else {
        ::SSL_set_tlsext_host_name(conn, sni.c_str());
    }

    BIO* dgram_bio = ::BIO_new_dgram(static_cast<int>(fd), BIO_NOCLOSE);
    ::SSL_set_bio(conn, dgram_bio, dgram_bio);
    (void)::SSL_set_blocking_mode(conn, 0);
    (void)::SSL_set_default_stream_mode(conn, SSL_DEFAULT_STREAM_MODE_NONE);

    const auto timeout =
        (config.timeout.count() > 0) ? config.timeout : std::chrono::milliseconds(10000);
    const auto deadline = std::chrono::steady_clock::now() + timeout;

    bool hs_ok = false;
    while (std::chrono::steady_clock::now() < deadline) {
        ::SSL_handle_events(conn);
        const int rc = ::SSL_connect(conn);
        if (rc == 1) {
            hs_ok = true;
            break;
        }
        const int err = ::SSL_get_error(conn, rc);
        if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE)
            break;
        wait_udp_readable_or_timeout(fd, compute_quic_poll_ms(conn, 5));
    }
    if (!hs_ok) {
        ::SSL_free(conn);
        ::SSL_CTX_free(ctx);
        internal::close_native_socket(fd);
        return void_result::err(error_code::tls_handshake_failed, "QUIC handshake failed");
    }

    std::vector<SSL*> streams;
    streams.reserve(messages.size());
    std::vector<std::size_t> offsets(messages.size(), 0);
    std::vector<bool> concluded(messages.size(), false);
    for (std::size_t i = 0; i < messages.size(); ++i) {
        SSL* st = ::SSL_new_stream(conn, SSL_STREAM_FLAG_UNI);
        if (!st) {
            for (SSL* s : streams)
                ::SSL_free(s);
            ::SSL_free(conn);
            ::SSL_CTX_free(ctx);
            internal::close_native_socket(fd);
            return void_result::err(error_code::io_error,
                                    "SSL_new_stream(SSL_STREAM_FLAG_UNI) failed");
        }
        (void)::SSL_set_blocking_mode(st, 0);
        streams.push_back(st);
    }

    std::size_t done_cnt = 0;
    while (done_cnt < messages.size() && std::chrono::steady_clock::now() < deadline) {
        ::SSL_handle_events(conn);
        for (std::size_t i = 0; i < messages.size(); ++i) {
            if (concluded[i])
                continue;
            if (offsets[i] < messages[i].size()) {
                const int w = ::SSL_write(streams[i], messages[i].data() + offsets[i],
                                          static_cast<int>(messages[i].size() - offsets[i]));
                if (w > 0) {
                    offsets[i] += static_cast<std::size_t>(w);
                }
            }
            if (offsets[i] >= messages[i].size()) {
                (void)::SSL_stream_conclude(streams[i], 0);
                concluded[i] = true;
                ++done_cnt;
            }
        }
        if (done_cnt < messages.size()) {
            wait_udp_readable_or_timeout(fd, compute_quic_poll_ms(conn, 5));
        }
    }

    // Pump QUIC events briefly so the peer receives all unidirectional stream frames & FINs
    // before orderly shutdown.
    const auto flush_end = std::chrono::steady_clock::now() + std::chrono::milliseconds(80);
    while (std::chrono::steady_clock::now() < flush_end) {
        ::SSL_handle_events(conn);
        wait_udp_readable_or_timeout(fd, compute_quic_poll_ms(conn, 5));
    }

    for (SSL* s : streams) {
        if (s)
            ::SSL_free(s);
    }
    (void)::SSL_shutdown(conn);
    ::SSL_free(conn);
    ::SSL_CTX_free(ctx);
    internal::close_native_socket(fd);

    if (done_cnt < messages.size()) {
        return void_result::err(error_code::timed_out, "QUIC unidirectional send timed out");
    }
    return kcenon::network::ok();
}

#endif

}  // namespace facade
}  // namespace kcenon::network
