// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/clock.h>
#include <kcenon/network/facade/udp_facade.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "backend/backend_factory.h"
#include "backend/socket_ops.h"
#include "core/event_loop.h"
#include "transport/datagram_sock.h"

namespace kcenon::network {
namespace facade {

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

class udp_peer_session final : public interfaces::i_session,
                               public std::enable_shared_from_this<udp_peer_session> {
public:
    udp_peer_session(std::string peer_id, internal::udp_peer_addr peer_addr,
                     internal::native_socket_t fd, internal::event_loop* loop,
                     std::size_t max_dgram, runtime_metrics* metrics = nullptr)
        : id_(std::move(peer_id))
        , peer_addr_(peer_addr)
        , fd_(fd)
        , loop_(loop)
        , max_dgram_(max_dgram)
        , metrics_(metrics) {}

    std::string id() const override {
        return id_;
    }
    bool is_connected() const noexcept override {
        return open_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "UDP peer session closed");
        }
        if (data.empty() || data.size() > max_dgram_) {
            return void_result::err(error_code::invalid_argument, "UDP datagram size out of range");
        }
        if (loop_->is_on_loop_thread()) {
            auto r = internal::send_datagram_to(fd_, data.data(), data.size(), peer_addr_);
            if (r.is_ok() && metrics_) {
                metrics_->bytes_sent.fetch_add(data.size(), std::memory_order_relaxed);
            }
            return r;
        }
        auto weak = weak_from_this();
        loop_->post([weak, payload = std::move(data)]() {
            if (auto self = weak.lock()) {
                if (self->open_.load(std::memory_order_acquire)) {
                    auto r = internal::send_datagram_to(self->fd_, payload.data(), payload.size(),
                                                        self->peer_addr_);
                    if (r.is_ok() && self->metrics_) {
                        self->metrics_->bytes_sent.fetch_add(payload.size(),
                                                             std::memory_order_relaxed);
                    }
                }
            }
        });
        return kcenon::network::ok();
    }

    void close() override {
        close_with_notify(true);
    }

    void close_with_notify(bool notify) {
        if (open_.exchange(false, std::memory_order_acq_rel)) {
            disconnect_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = std::move(on_disc_);
                on_recv_ = {};
                on_err_ = {};
            }
            if (notify) {
                safe_invoke(cb);
            }
        }
    }

    // Returns true if session handled the receive callback (suppressing server callback per C-16).
    bool dispatch_recv(const std::vector<std::uint8_t>& bytes) {
        receive_callback_t cb;
        {
            std::lock_guard<std::mutex> lk(mu_);
            cb = on_recv_;
        }
        if (!cb)
            return false;
        safe_invoke(cb, bytes);
        return true;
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
    std::string id_;
    internal::udp_peer_addr peer_addr_;
    internal::native_socket_t fd_{internal::invalid_socket};
    internal::event_loop* loop_{nullptr};
    std::size_t max_dgram_{65507};
    runtime_metrics* metrics_{nullptr};
    std::atomic<bool> open_{true};

    mutable std::mutex mu_;
    receive_callback_t on_recv_{};
    disconnect_callback_t on_disc_{};
    error_callback_t on_err_{};
};

class udp_server_impl final : public interfaces::i_protocol_server {
public:
    udp_server_impl(const udp_facade::server_config& cfg, const execution_env* external_env,
                    runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg)
        , external_env_(external_env)
        , metrics_(metrics)
        , logger_(logger)
        , recv_buf_(cfg.max_datagram_size) {
        (void)logger_;
    }

    ~udp_server_impl() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_) {
            owned_env_->shutdown();
        }
    }

    void_result start(std::uint16_t port) override {
        const std::uint16_t req_port = (port != 0) ? port : cfg_.port;
        if (running_.exchange(true, std::memory_order_acq_rel)) {
            if (req_port != 0 && req_port == bound_port_) {
                return kcenon::network::ok();  // Idempotent start on same port (ADR-042)
            }
            return void_result::err(error_code::invalid_state, "UDP server already running");
        }
        if (loop_ && loop_->is_on_loop_thread()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::invalid_state,
                                    "cannot restart UDP server synchronously on loop thread");
        }
        wait_for_stop();
        explicit_stop_.store(false, std::memory_order_release);

        auto bound = internal::create_udp_server_socket(cfg_.bind_address, req_port);
        if (bound.is_err()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(bound.error());
        }
        fd_ = bound.value().fd;
        bound_port_ = bound.value().local_port;
        if (cfg_.broadcast) {
            internal::set_socket_broadcast(fd_, true);
        }
        if (!cfg_.multicast_group.empty()) {
            (void)internal::join_multicast_group(fd_, cfg_.multicast_group);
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

        if (auto ar = backend_->attach(fd_, sock_token_); ar.is_err()) {
            cleanup_on_loop();
            return ar;
        }

        loop_->set_completion_handler([this](const internal::io_completion& c) {
            if (c.token == sock_token_ && c.kind == internal::io_op_kind::dgram_recv) {
                handle_dgram_completion(c);
            }
        });

        arm_recv();
        arm_peer_reaper();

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

    bool is_running() const noexcept override {
        return running_.load(std::memory_order_acquire);
    }

    std::size_t connection_count() const noexcept override {
        return peer_count_.load(std::memory_order_acquire);
    }

    std::uint16_t bound_port() const noexcept override {
        return bound_port_;
    }

    result<endpoint_info> bound_endpoint() const override {
        if (!is_running() && bound_port_ == 0) {
            return result<endpoint_info>::err(error_code::server_not_started,
                                              "UDP server is not listening");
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
    struct peer_entry {
        std::shared_ptr<udp_peer_session> sess;
        std::chrono::steady_clock::time_point last_seen;
    };

    void arm_recv() {
        if (!backend_ || fd_ == internal::invalid_socket)
            return;
        peer_buf_ = internal::udp_peer_addr{};
        recv_op_ = std::make_unique<internal::io_op>();
        recv_op_->token = sock_token_;
        recv_op_->kind = internal::io_op_kind::dgram_recv;
        recv_op_->fd = fd_;
        recv_op_->buf = recv_buf_.data();
        recv_op_->len = recv_buf_.size();
        recv_op_->peer_addr = peer_buf_.storage;
        recv_op_->peer_addr_len = &peer_buf_.len;
        (void)backend_->submit(recv_op_.get());
    }

    void arm_peer_reaper() {
        if (!loop_ || cfg_.peer_idle_timeout.count() <= 0)
            return;
        const auto interval =
            std::max(std::chrono::milliseconds(50),
                     std::min(std::chrono::milliseconds(1000), cfg_.peer_idle_timeout / 2));
        reaper_timer_id_ = loop_->schedule_timer(interval, [this]() {
            reaper_timer_id_ = internal::timer_id{};
            reap_idle_peers();
            if (running_.load(std::memory_order_acquire)) {
                arm_peer_reaper();
            }
        });
    }

    void reap_idle_peers() {
        if (cfg_.peer_idle_timeout.count() <= 0 || peers_.empty())
            return;
        const auto now = clock_.now();
        disconnection_callback_t disc_cb;
        {
            std::lock_guard<std::mutex> lk(mu_);
            disc_cb = on_disc_;
        }
        for (auto it = peers_.begin(); it != peers_.end();) {
            if (now - it->second.last_seen >= cfg_.peer_idle_timeout) {
                const std::string pid = it->first;
                if (it->second.sess)
                    it->second.sess->close_with_notify(true);
                it = peers_.erase(it);
                peer_count_.store(peers_.size(), std::memory_order_release);
                if (metrics_) {
                    metrics_->connections_closed.fetch_add(1, std::memory_order_relaxed);
                }
                safe_invoke(disc_cb, pid);
            } else {
                ++it;
            }
        }
    }

    void handle_dgram_completion(const internal::io_completion& c) {
        if (c.err != 0)
            return;
        if (metrics_) {
            metrics_->bytes_received.fetch_add(c.bytes, std::memory_order_relaxed);
        }
        const std::vector<std::uint8_t> bytes(recv_buf_.begin(), recv_buf_.begin() + c.bytes);
        const std::string peer_id = internal::format_udp_peer(peer_buf_);
        const internal::udp_peer_addr peer_copy = peer_buf_;
        const auto now = clock_.now();

        std::shared_ptr<udp_peer_session> sess;
        bool is_new = false;
        auto it = peers_.find(peer_id);
        if (it == peers_.end()) {
            if (cfg_.max_peers > 0 && peers_.size() >= cfg_.max_peers) {
                reap_idle_peers();
            }
            if (cfg_.max_peers == 0 || peers_.size() < cfg_.max_peers) {
                sess = std::make_shared<udp_peer_session>(peer_id, peer_copy, fd_, loop_.get(),
                                                          cfg_.max_datagram_size, metrics_);
                peers_[peer_id] = peer_entry{sess, now};
                peer_count_.store(peers_.size(), std::memory_order_release);
                is_new = true;
                if (metrics_) {
                    metrics_->connections_accepted.fetch_add(1, std::memory_order_relaxed);
                }
            }
        } else {
            it->second.last_seen = now;
            sess = it->second.sess;
        }

        if (sess) {
            if (is_new) {
                connection_callback_t conn_cb;
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    conn_cb = on_conn_;
                }
                safe_invoke(conn_cb, sess);
            }

            // API-Compat section 7.9 (C-16): per-session callback suppresses server callback.
            if (!sess->dispatch_recv(bytes)) {
                receive_callback_t recv_cb;
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    recv_cb = on_recv_;
                }
                safe_invoke(recv_cb, peer_id, bytes);
            }
        }

        if (running_.load(std::memory_order_acquire)) {
            arm_recv();
        }
    }

    void cleanup_on_loop() {
        if (reaper_timer_id_.valid() && loop_) {
            (void)loop_->cancel_timer(reaper_timer_id_);
            reaper_timer_id_ = internal::timer_id{};
        }
        const bool suppress = explicit_stop_.load(std::memory_order_acquire);
        disconnection_callback_t disc_cb;
        {
            std::lock_guard<std::mutex> lk(mu_);
            disc_cb = on_disc_;
        }
        for (auto& [pid, entry] : peers_) {
            if (entry.sess)
                entry.sess->close_with_notify(!suppress);
            if (metrics_) {
                metrics_->connections_closed.fetch_add(1, std::memory_order_relaxed);
            }
            if (!suppress) {
                safe_invoke(disc_cb, pid);
            }
        }
        peers_.clear();
        peer_count_.store(0, std::memory_order_release);
        if (backend_ && fd_ != internal::invalid_socket) {
            if (recv_op_) {
                backend_->cancel(recv_op_.get());
                recv_op_.reset();
            }
            backend_->detach(fd_, sock_token_);
        }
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
        cleanup_on_loop();
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            loop_done_cv_.notify_all();
        }
    }

    static constexpr internal::io_token sock_token_{10U, 1U};

    udp_facade::server_config cfg_;
    const execution_env* external_env_{nullptr};
    runtime_metrics* metrics_{nullptr};
    rate_limited_logger* logger_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};

    steady_clock_source clock_{};
    std::unique_ptr<internal::io_backend> backend_;
    std::unique_ptr<internal::event_loop> loop_;
    internal::native_socket_t fd_{internal::invalid_socket};
    std::uint16_t bound_port_{0};
    std::vector<std::uint8_t> recv_buf_;
    internal::udp_peer_addr peer_buf_{};
    std::unique_ptr<internal::io_op> recv_op_;
    internal::timer_id reaper_timer_id_{};
    std::unordered_map<std::string, peer_entry> peers_;
    std::atomic<std::size_t> peer_count_{0};
    std::atomic<bool> running_{false};
    std::atomic<bool> explicit_stop_{false};

    std::mutex state_mu_;
    std::condition_variable loop_done_cv_;
    bool loop_finished_{true};

    mutable std::mutex mu_;
    connection_callback_t on_conn_{};
    disconnection_callback_t on_disc_{};
    receive_callback_t on_recv_{};
    error_callback_t on_err_{};
};

class udp_client_impl final : public interfaces::i_protocol_client {
public:
    udp_client_impl(const udp_facade::client_config& cfg, const execution_env* external_env,
                    runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg), external_env_(external_env), metrics_(metrics), logger_(logger) {
        (void)logger_;
    }

    ~udp_client_impl() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_) {
            owned_env_->shutdown();
        }
    }

    void_result start(const std::string& host, std::uint16_t port) override {
        if (host.empty() || port == 0) {
            return void_result::err(error_code::invalid_argument,
                                    "valid UDP peer host and port required");
        }
        if (running_.exchange(true, std::memory_order_acq_rel)) {
            if (host_ == host && port_ == port) {
                return kcenon::network::ok();  // Idempotent start (ADR-042)
            }
            return void_result::err(error_code::invalid_state, "UDP client already running");
        }
        if (loop_ && loop_->is_on_loop_thread()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::invalid_state,
                                    "cannot restart UDP client synchronously on loop thread");
        }
        wait_for_stop();
        explicit_stop_.store(false, std::memory_order_release);
        host_ = host;
        port_ = port;

        auto fd_res = internal::create_udp_client_socket(host, port);
        if (fd_res.is_err()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(fd_res.error());
        }
        fd_ = fd_res.value();
        if (cfg_.broadcast) {
            internal::set_socket_broadcast(fd_, true);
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

        auto ds_res = internal::datagram_sock::create(
            backend_.get(), fd_, sock_token_, internal::datagram_config{cfg_.max_datagram_size});
        if (ds_res.is_err()) {
            cleanup_on_loop();
            return void_result::err(ds_res.error());
        }
        sock_ = std::move(ds_res.value());
        sock_->set_recv_callback([this](const std::uint8_t* data, std::size_t n) {
            if (metrics_) {
                metrics_->bytes_received.fetch_add(n, std::memory_order_relaxed);
            }
            std::vector<std::uint8_t> bytes(data, data + n);
            receive_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_recv_;
            }
            safe_invoke(cb, bytes);
        });

        loop_->set_completion_handler([this](const internal::io_completion& c) {
            if (c.token == sock_token_ && sock_) {
                sock_->on_completion(c);
            }
        });

        if (auto sr = sock_->start_read(); sr.is_err()) {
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

        loop_->defer([this]() {
            connected_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_conn_;
            }
            safe_invoke(cb);
        });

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
        return running_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "UDP client not started");
        }
        if (data.empty() || data.size() > cfg_.max_datagram_size) {
            return void_result::err(error_code::invalid_argument, "datagram size out of range");
        }
        if (loop_->is_on_loop_thread()) {
            if (!sock_) {
                return void_result::err(error_code::connection_closed, "UDP socket closed");
            }
            const std::size_t n = data.size();
            auto r = sock_->send_datagram(std::move(data));
            if (r.is_ok() && metrics_) {
                metrics_->bytes_sent.fetch_add(n, std::memory_order_relaxed);
            }
            return r;
        }
        loop_->post([this, payload = std::move(data)]() mutable {
            if (sock_ && running_.load(std::memory_order_acquire)) {
                const std::size_t n = payload.size();
                auto r = sock_->send_datagram(std::move(payload));
                if (r.is_ok() && metrics_) {
                    metrics_->bytes_sent.fetch_add(n, std::memory_order_relaxed);
                }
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
    void cleanup_on_loop() {
        if (sock_) {
            sock_->close();
            sock_.reset();
            if (metrics_) {
                metrics_->connections_closed.fetch_add(1, std::memory_order_relaxed);
            }
        }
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
        const bool suppress = explicit_stop_.load(std::memory_order_acquire);
        cleanup_on_loop();
        if (!suppress) {
            disconnected_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_disc_;
            }
            safe_invoke(cb);
        }
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            loop_done_cv_.notify_all();
        }
    }

    static constexpr internal::io_token sock_token_{11U, 1U};

    udp_facade::client_config cfg_;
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
    std::unique_ptr<internal::datagram_sock> sock_;
    internal::native_socket_t fd_{internal::invalid_socket};
    std::atomic<bool> running_{false};
    std::atomic<bool> explicit_stop_{false};

    std::mutex state_mu_;
    std::condition_variable loop_done_cv_;
    bool loop_finished_{true};

    mutable std::mutex mu_;
    receive_callback_t on_recv_{};
    connected_callback_t on_conn_{};
    disconnected_callback_t on_disc_{};
    error_callback_t on_err_{};
};

}  // namespace

result<std::shared_ptr<interfaces::i_protocol_server>> udp_facade::create_server(
    const server_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.max_datagram_size == 0) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
            error_code::invalid_argument, "max_datagram_size must be > 0 (REQ-SEC-12)");
    }
    auto srv = std::make_shared<udp_server_impl>(config, env, metrics, logger);
    if (config.auto_start && config.port != 0) {
        if (auto sr = srv->start(config.port); sr.is_err()) {
            return result<std::shared_ptr<interfaces::i_protocol_server>>::err(sr.error());
        }
    }
    return result<std::shared_ptr<interfaces::i_protocol_server>>::ok(std::move(srv));
}

result<std::shared_ptr<interfaces::i_protocol_client>> udp_facade::create_client(
    const client_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.max_datagram_size == 0) {
        return result<std::shared_ptr<interfaces::i_protocol_client>>::err(
            error_code::invalid_argument, "max_datagram_size must be > 0 (REQ-SEC-12)");
    }
    auto cli = std::make_shared<udp_client_impl>(config, env, metrics, logger);
    if (config.auto_start && !config.host.empty() && config.port != 0) {
        if (auto sr = cli->start(config.host, config.port); sr.is_err()) {
            return result<std::shared_ptr<interfaces::i_protocol_client>>::err(sr.error());
        }
    }
    return result<std::shared_ptr<interfaces::i_protocol_client>>::ok(std::move(cli));
}

}  // namespace facade
}  // namespace kcenon::network
