// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/adopt.h>
#include <kcenon/network/clock.h>
#include <kcenon/network/detail/session/messaging_session.h>

#include "backend/backend_factory.h"
#include "backend/socket_ops.h"
#include "core/event_loop.h"
#include "transport/stream_conn.h"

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
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {

namespace {

#if defined(KCENON_NETWORK_NO_TLS)
constexpr bool k_adopt_tls_enabled = false;
#else
constexpr bool k_adopt_tls_enabled = true;
#endif

template <typename BaseSession>
class adopted_stream_session final
    : public BaseSession,
      public std::enable_shared_from_this<adopted_stream_session<BaseSession>> {
public:
    using receive_callback_t = interfaces::i_session::receive_callback_t;
    using disconnect_callback_t = interfaces::i_session::disconnect_callback_t;
    using error_callback_t = interfaces::i_session::error_callback_t;

    adopted_stream_session(std::string id, internal::native_socket_t fd, transport_security sec,
                           bool is_server_role, adopt_options opts,
                           const execution_env* external_env, runtime_metrics* metrics)
        : id_(std::move(id))
        , fd_(fd)
        , sec_(std::move(sec))
        , is_server_role_(is_server_role)
        , opts_(std::move(opts))
        , external_env_(external_env)
        , metrics_(metrics) {}

    ~adopted_stream_session() override {
        close();
        if (!env_handle_.is_on_env_thread()) {
            std::unique_lock<std::mutex> lk(state_mu_);
            done_cv_.wait(lk, [this]() { return loop_finished_; });
        }
        if (owned_env_) {
            owned_env_->shutdown();
        }
        if (fd_ != internal::invalid_socket) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
        }
    }

    [[nodiscard]] void_result start() {
        internal::configure_stream_socket(fd_);
        backend_ = internal::create_default_os_backend();
        if (!backend_) {
            return void_result::err(error_code::operation_not_supported,
                                    "no OS io_backend available");
        }
        loop_ = std::make_unique<internal::event_loop>(backend_.get(), &clock_);

        internal::stream_conn_config sccfg{};
        sccfg.queue_limits.max_data_bytes = opts_.max_send_bytes;
        sccfg.write_stall_timeout = opts_.write_stall_timeout;
        sccfg.read_idle_timeout = opts_.read_idle_timeout;
        auto sc_res =
            internal::stream_conn::create(backend_.get(), loop_.get(), fd_, tok_, sccfg, metrics_);
        if (sc_res.is_err()) {
            return void_result::err(sc_res.error());
        }

        if (sec_.mode == transport_mode::plaintext) {
            plain_conn_ = std::move(sc_res.value());
            plain_conn_->set_recv_callback(
                [weak = this->weak_from_this()](const std::uint8_t* data, std::size_t n) {
                    if (auto self = weak.lock())
                        self->handle_recv(data, n);
                });
            plain_conn_->set_close_callback([weak = this->weak_from_this()](int reason) {
                if (auto self = weak.lock())
                    self->handle_closed(reason);
            });
            if (auto r = plain_conn_->start_read(); r.is_err()) {
                return r;
            }
            connected_.store(true, std::memory_order_release);
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        else {
            tls_internal::tls_stream_config tcfg{};
            tcfg.role =
                is_server_role_ ? tls_internal::tls_role::server : tls_internal::tls_role::client;
            tcfg.security = sec_;
            auto tc_res = tls_internal::tls_stream_conn::create(std::move(sc_res.value()),
                                                                loop_.get(), tcfg, metrics_);
            if (tc_res.is_err()) {
                return void_result::err(tc_res.error());
            }
            tls_conn_ = std::move(tc_res.value());
            tls_conn_->set_handshake_callback([weak = this->weak_from_this()]() {
                if (auto self = weak.lock()) {
                    self->connected_.store(true, std::memory_order_release);
                }
            });
            tls_conn_->set_recv_callback(
                [weak = this->weak_from_this()](const std::uint8_t* data, std::size_t n) {
                    if (auto self = weak.lock())
                        self->handle_recv(data, n);
                });
            tls_conn_->set_close_callback([weak = this->weak_from_this()](int reason) {
                if (auto self = weak.lock())
                    self->handle_closed(reason);
            });
            if (auto sr = tls_conn_->start(); sr.is_err()) {
                return sr;
            }
        }
#endif

        loop_->set_completion_handler([this](const internal::io_completion& c) {
            if (c.token != tok_)
                return;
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
            owned_env_ = std::make_unique<execution_env>();
            env_handle_ = owned_env_->handle();
        }

        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = false;
        }
        auto keep_alive = this->shared_from_this();
        auto sp = env_handle_.spawn_loop_worker(
            [keep_alive = std::move(keep_alive)]() { keep_alive->run_loop(); });
        if (sp.is_err()) {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            return sp;
        }
        return kcenon::network::ok();
    }

    std::string id() const override {
        return id_;
    }

    bool is_connected() const noexcept override {
        return connected_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "adopted session is closed");
        }
        if (data.empty())
            return kcenon::network::ok();
        if (loop_->is_on_loop_thread()) {
            return do_send(std::move(data));
        }
        auto weak = this->weak_from_this();
        loop_->post([weak, payload = std::move(data)]() mutable {
            if (auto self = weak.lock()) {
                (void)self->do_send(std::move(payload));
            }
        });
        return kcenon::network::ok();
    }

    void close() override {
        connected_.store(false, std::memory_order_release);
        if (loop_) {
            loop_->request_stop();
        }
    }

    void set_receive_callback(receive_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_recv_ = std::move(cb);
    }

    void set_disconnect_callback(disconnect_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_disconn_ = std::move(cb);
    }

    void set_error_callback(error_callback_t cb) override {
        std::lock_guard<std::mutex> lk(cb_mu_);
        on_err_ = std::move(cb);
    }

private:
    void_result do_send(std::vector<std::uint8_t> data) {
        if (plain_conn_)
            return plain_conn_->send(std::move(data));
#if !defined(KCENON_NETWORK_NO_TLS)
        if (tls_conn_)
            return tls_conn_->send_plaintext(data);
#endif
        return void_result::err(error_code::connection_closed, "adopted transport closed");
    }

    void handle_recv(const std::uint8_t* data, std::size_t n) {
        std::vector<std::uint8_t> bytes(data, data + n);
        receive_callback_t cb;
        {
            std::lock_guard<std::mutex> lk(cb_mu_);
            cb = on_recv_;
        }
        if (cb) {
            try {
                cb(bytes);
            } catch (...) {
            }
        }
    }

    void handle_closed(int reason) {
        if (closed_notified_)
            return;
        closed_notified_ = true;
        connected_.store(false, std::memory_order_release);
        error_callback_t err_cb;
        disconnect_callback_t disc_cb;
        {
            std::lock_guard<std::mutex> lk(cb_mu_);
            err_cb = on_err_;
            disc_cb = on_disconn_;
        }
        if (reason != 0 && reason != error_code::connection_closed &&
            reason != error_code::cancelled) {
            if (err_cb) {
                try {
                    err_cb(error_info{reason, "adopted session error", "network_system"});
                } catch (...) {
                }
            }
        }
        if (disc_cb) {
            try {
                disc_cb();
            } catch (...) {
            }
        }
        if (loop_)
            loop_->request_stop();
    }

    void run_loop() {
        while (loop_ && !loop_->stop_requested()) {
            loop_->run_once(std::chrono::milliseconds(10));
        }
        if (plain_conn_) {
            plain_conn_->set_recv_callback({});
            plain_conn_->set_close_callback({});
            plain_conn_->close(error_code::cancelled);
            plain_conn_.reset();
        }
#if !defined(KCENON_NETWORK_NO_TLS)
        if (tls_conn_) {
            tls_conn_->set_recv_callback({});
            tls_conn_->set_close_callback({});
            tls_conn_->close(error_code::cancelled);
            tls_conn_.reset();
        }
#endif
        if (fd_ != internal::invalid_socket) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
        }
        connected_.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
        }
        done_cv_.notify_all();
    }

    static constexpr internal::io_token tok_{1U, 1U};

    std::string id_;
    internal::native_socket_t fd_{internal::invalid_socket};
    transport_security sec_;
    bool is_server_role_{true};
    adopt_options opts_;
    const execution_env* external_env_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};
    runtime_metrics* metrics_{nullptr};

    steady_clock_source clock_{};
    std::unique_ptr<internal::io_backend> backend_;
    std::unique_ptr<internal::event_loop> loop_;
    std::unique_ptr<internal::stream_conn> plain_conn_;
#if !defined(KCENON_NETWORK_NO_TLS)
    std::unique_ptr<tls_internal::tls_stream_conn> tls_conn_;
#endif
    std::atomic<bool> connected_{false};
    bool closed_notified_{false};

    std::mutex state_mu_;
    std::condition_variable done_cv_;
    bool loop_finished_{true};

    std::mutex cb_mu_;
    receive_callback_t on_recv_;
    disconnect_callback_t on_disconn_;
    error_callback_t on_err_;
};

}  // namespace

result<std::shared_ptr<interfaces::i_session>> adopt_stream_socket(
    const execution_env* env, std::intptr_t native_socket, transport_security security,
    bool is_server_role, adopt_options opts, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    const auto fd = static_cast<internal::native_socket_t>(native_socket);
    if (fd == internal::invalid_socket) {
        return result<std::shared_ptr<interfaces::i_session>>::err(
            error_code::invalid_argument, "invalid native socket descriptor");
    }
    if (security.mode != transport_mode::plaintext && !k_adopt_tls_enabled) {
        return result<std::shared_ptr<interfaces::i_session>>::err(
            error_code::operation_not_supported, "TLS disabled in No-TLS build");
    }
    if (security.mode == transport_mode::insecure_no_verification) {
        if (metrics) {
            metrics->insecure_no_verification_used.fetch_add(1, std::memory_order_relaxed);
        }
        if (logger) {
            (void)logger->warn("tls", "adopt_stream_socket with insecure_no_verification (SC-74)");
        }
    }
    std::string sid = opts.session_id.empty() ? ("adopted@" + internal::peer_endpoint_string(fd))
                                              : opts.session_id;
    if (security.mode == transport_mode::plaintext) {
        auto sess = std::make_shared<adopted_stream_session<session::messaging_session>>(
            std::move(sid), fd, std::move(security), is_server_role, std::move(opts), env, metrics);
        if (auto st = sess->start(); st.is_err()) {
            return result<std::shared_ptr<interfaces::i_session>>::err(st.error());
        }
        return result<std::shared_ptr<interfaces::i_session>>::ok(std::move(sess));
    }
    auto sess = std::make_shared<adopted_stream_session<session::secure_session>>(
        std::move(sid), fd, std::move(security), is_server_role, std::move(opts), env, metrics);
    if (auto st = sess->start(); st.is_err()) {
        return result<std::shared_ptr<interfaces::i_session>>::err(st.error());
    }
    return result<std::shared_ptr<interfaces::i_session>>::ok(std::move(sess));
}

}  // namespace abi
}  // namespace kcenon::network
