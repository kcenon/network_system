// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/crypto_random.h>
#include <kcenon/network/facade/dtls_facade.h>

#include "backend/socket_ops.h"

#if !defined(KCENON_NETWORK_NO_TLS)
    #include <openssl/bio.h>
    #include <openssl/crypto.h>
    #include <openssl/err.h>
    #include <openssl/hmac.h>
    #include <openssl/ssl.h>
    #include <openssl/x509v3.h>
#endif

#if !defined(_WIN32)
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <poll.h>
    #include <sys/socket.h>
#else
    #include <winsock2.h>
    #include <ws2tcpip.h>
#endif

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace kcenon::network {
namespace facade {

#if defined(KCENON_NETWORK_NO_TLS)

result<std::shared_ptr<interfaces::i_protocol_server>> dtls_facade::create_server(
    const server_config&, const execution_env*, runtime_metrics*, rate_limited_logger*) {
    return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
        error_code::operation_not_supported, "DTLS requires TLS (disabled in No-TLS build)");
}

result<std::shared_ptr<interfaces::i_protocol_client>> dtls_facade::create_client(
    const client_config&, const execution_env*, runtime_metrics*, rate_limited_logger*) {
    return result<std::shared_ptr<interfaces::i_protocol_client>>::err(
        error_code::operation_not_supported, "DTLS requires TLS (disabled in No-TLS build)");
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

void wait_fd_readable(internal::native_socket_t fd, int timeout_ms) noexcept {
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

// Per-process stateless DTLS cookie HMAC secret initialized via CSPRNG (REQ-TLS-38)
const std::vector<std::uint8_t>& dtls_cookie_secret() {
    static const std::vector<std::uint8_t> secret = []() {
        std::vector<std::uint8_t> s(32, 0);
        (void)crypto_random_bytes(std::span<std::uint8_t>(s.data(), s.size()));
        return s;
    }();
    return secret;
}

int dtls_peer_ex_idx() {
    static const int idx = ::SSL_get_ex_new_index(0, nullptr, nullptr, nullptr, nullptr);
    return idx;
}

std::string format_peer_key(const sockaddr_storage& ss) {
    char ip[INET6_ADDRSTRLEN]{};
    std::uint16_t port = 0;
    if (ss.ss_family == AF_INET) {
        const auto* a = reinterpret_cast<const sockaddr_in*>(&ss);
        ::inet_ntop(AF_INET, &a->sin_addr, ip, sizeof(ip));
        port = ntohs(a->sin_port);
        return std::string(ip) + ":" + std::to_string(port);
    }
    if (ss.ss_family == AF_INET6) {
        const auto* a = reinterpret_cast<const sockaddr_in6*>(&ss);
        ::inet_ntop(AF_INET6, &a->sin6_addr, ip, sizeof(ip));
        port = ntohs(a->sin6_port);
        return "[" + std::string(ip) + "]:" + std::to_string(port);
    }
    return "unknown";
}

bool compute_peer_cookie(SSL* ssl, unsigned char* out, unsigned int* out_len) {
    const auto* peer_key =
        static_cast<const std::string*>(::SSL_get_ex_data(ssl, dtls_peer_ex_idx()));
    const unsigned char* data = nullptr;
    std::size_t data_len = 0;
    unsigned char raw[64]{};

    if (peer_key != nullptr && !peer_key->empty()) {
        data = reinterpret_cast<const unsigned char*>(peer_key->data());
        data_len = peer_key->size();
    } else {
        BIO_ADDR* peer = ::BIO_ADDR_new();
        if (!peer)
            return false;
        (void)BIO_dgram_get_peer(::SSL_get_rbio(ssl), peer);
        std::size_t raw_len = 0;
        if (::BIO_ADDR_rawaddress(peer, nullptr, &raw_len) == 1 && raw_len <= sizeof(raw) - 2) {
            (void)::BIO_ADDR_rawaddress(peer, raw, &raw_len);
            const unsigned short p = ::BIO_ADDR_rawport(peer);
            raw[raw_len++] = static_cast<unsigned char>((p >> 8) & 0xFF);
            raw[raw_len++] = static_cast<unsigned char>(p & 0xFF);
        }
        ::BIO_ADDR_free(peer);
        data = raw;
        data_len = raw_len;
    }

    const auto& key = dtls_cookie_secret();
    unsigned int mac_len = 0;
    if (!::HMAC(::EVP_sha256(), key.data(), static_cast<int>(key.size()), data, data_len, out,
                &mac_len)) {
        return false;
    }
    *out_len = mac_len;
    return true;
}

int dtls_generate_cookie_cb(SSL* ssl, unsigned char* cookie, unsigned int* cookie_len) {
    return compute_peer_cookie(ssl, cookie, cookie_len) ? 1 : 0;
}

int dtls_verify_cookie_cb(SSL* ssl, const unsigned char* cookie, unsigned int cookie_len) {
    unsigned char expected[EVP_MAX_MD_SIZE]{};
    unsigned int expected_len = 0;
    if (!compute_peer_cookie(ssl, expected, &expected_len))
        return 0;
    if (cookie_len != expected_len)
        return 0;
    return ::CRYPTO_memcmp(cookie, expected, expected_len) == 0 ? 1 : 0;
}

class dtls_server_session final : public interfaces::i_session {
public:
    explicit dtls_server_session(std::string id) : id_(std::move(id)) {}

    std::string id() const override {
        return id_;
    }
    bool is_connected() const noexcept override {
        return open_.load(std::memory_order_acquire);
    }

    void_result send(std::vector<std::uint8_t> data) override {
        if (!is_connected()) {
            return void_result::err(error_code::connection_closed, "DTLS session closed");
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

    bool pop_tx(std::vector<std::uint8_t>& out) {
        std::lock_guard<std::mutex> lk(tx_mu_);
        if (tx_queue_.empty())
            return false;
        out = std::move(tx_queue_.front());
        tx_queue_.pop_front();
        return true;
    }

    bool dispatch_recv(const std::vector<std::uint8_t>& bytes) {
        receive_callback_t cb;
        {
            std::lock_guard<std::mutex> lk(cb_mu_);
            cb = on_recv_;
        }
        if (!cb)
            return false;
        safe_invoke(cb, bytes);
        return true;
    }

private:
    std::string id_;
    std::atomic<bool> open_{true};
    std::mutex tx_mu_;
    std::deque<std::vector<std::uint8_t>> tx_queue_;
    std::mutex cb_mu_;
    receive_callback_t on_recv_;
    disconnect_callback_t on_disc_;
    error_callback_t on_err_;
};

class dtls_server_impl final : public interfaces::i_protocol_server {
public:
    dtls_server_impl(const dtls_facade::server_config& cfg, const execution_env* env,
                     runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg), external_env_(env), metrics_(metrics), logger_(logger) {
        (void)logger_;
    }

    ~dtls_server_impl() override {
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
            return void_result::err(error_code::invalid_state, "DTLS server already running");
        }
        wait_for_stop();
        stop_flag_.store(false, std::memory_order_release);

        ctx_ = ::SSL_CTX_new(::DTLS_server_method());
        if (!ctx_) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::tls_handshake_failed,
                                    "SSL_CTX_new(DTLS server) failed");
        }
        // REQ-TLS-37: enforce DTLS 1.2 minimum
        (void)::SSL_CTX_set_min_proto_version(ctx_, DTLS1_2_VERSION);
        if (cfg_.require_cookie_exchange) {
            ::SSL_CTX_set_options(ctx_, SSL_OP_COOKIE_EXCHANGE);
            ::SSL_CTX_set_cookie_generate_cb(ctx_, &dtls_generate_cookie_cb);
            ::SSL_CTX_set_cookie_verify_cb(ctx_, &dtls_verify_cookie_cb);
        }
        if (cfg_.security.tls.cert_chain_path.empty() ||
            cfg_.security.tls.private_key_path.empty() ||
            ::SSL_CTX_use_certificate_chain_file(ctx_, cfg_.security.tls.cert_chain_path.c_str()) !=
                1 ||
            ::SSL_CTX_use_PrivateKey_file(ctx_, cfg_.security.tls.private_key_path.c_str(),
                                          SSL_FILETYPE_PEM) != 1) {
            cleanup();
            running_.store(false, std::memory_order_release);
            return void_result::err(
                error_code::tls_policy_rejected,
                "DTLS server requires valid cert_chain_path and private_key_path");
        }

        const std::uint16_t req_port = (port != 0) ? port : cfg_.port;
        auto bound = internal::create_udp_server_socket(cfg_.bind_address, req_port);
        if (bound.is_err()) {
            cleanup();
            running_.store(false, std::memory_order_release);
            return void_result::err(bound.error());
        }
        fd_ = bound.value().fd;
        bound_port_ = bound.value().local_port;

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
            cleanup();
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
        stop_flag_.store(true, std::memory_order_release);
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
                                    "try_wait_for_stop called on DTLS worker thread");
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
                                              "DTLS server not started");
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
        struct peer_entry {
            SSL* ssl{nullptr};
            BIO* rbio{nullptr};
            BIO* wbio{nullptr};
            sockaddr_storage addr{};
            socklen_t addr_len{0};
            std::string key{};
            bool accepted{false};
            std::shared_ptr<dtls_server_session> sess{};
        };

        std::unordered_map<std::string, std::unique_ptr<peer_entry>> peers;
        std::vector<std::uint8_t> dgram_buf(cfg_.max_datagram_size);
        std::vector<std::uint8_t> rx_buf(cfg_.max_datagram_size);
        std::vector<std::uint8_t> out_buf(cfg_.max_datagram_size);
        std::uint64_t next_id = 1;

        auto flush_wbio = [&](peer_entry& pe) -> bool {
            bool sent_any = false;
            while (::BIO_ctrl_pending(pe.wbio) > 0) {
                const int n = ::BIO_read(pe.wbio, out_buf.data(), static_cast<int>(out_buf.size()));
                if (n <= 0)
                    break;
                const auto w = ::sendto(fd_, reinterpret_cast<const char*>(out_buf.data()),
                                        static_cast<size_t>(n), 0,
                                        reinterpret_cast<const sockaddr*>(&pe.addr), pe.addr_len);
                if (w > 0)
                    sent_any = true;
            }
            return sent_any;
        };

        while (!stop_flag_.load(std::memory_order_acquire)) {
            bool did_work = false;

            // 1. Drain all available UDP datagrams and route to per-peer DTLS memory BIOs
            for (;;) {
                sockaddr_storage src{};
                socklen_t src_len = sizeof(src);
                const auto n =
                    ::recvfrom(fd_, reinterpret_cast<char*>(dgram_buf.data()), dgram_buf.size(), 0,
                               reinterpret_cast<sockaddr*>(&src), &src_len);
                if (n <= 0)
                    break;
                did_work = true;

                const std::string pkey = format_peer_key(src);
                auto it = peers.find(pkey);
                if (it == peers.end()) {
                    if (peers.size() >= cfg_.max_sessions) {
                        continue;
                    }
                    auto pe = std::make_unique<peer_entry>();
                    pe->addr = src;
                    pe->addr_len = src_len;
                    pe->key = pkey;
                    pe->ssl = ::SSL_new(ctx_);
                    pe->rbio = ::BIO_new(::BIO_s_dgram_mem());
                    pe->wbio = ::BIO_new(::BIO_s_dgram_mem());
                    if (!pe->ssl || !pe->rbio || !pe->wbio) {
                        if (pe->rbio)
                            ::BIO_free(pe->rbio);
                        if (pe->wbio)
                            ::BIO_free(pe->wbio);
                        if (pe->ssl)
                            ::SSL_free(pe->ssl);
                        continue;
                    }
                    ::SSL_set_bio(pe->ssl, pe->rbio, pe->wbio);
                    ::SSL_set_ex_data(pe->ssl, dtls_peer_ex_idx(), &pe->key);
                    if (cfg_.require_cookie_exchange) {
                        ::SSL_set_options(pe->ssl, SSL_OP_COOKIE_EXCHANGE);
                    }
                    ::SSL_set_accept_state(pe->ssl);
                    it = peers.emplace(pkey, std::move(pe)).first;
                }
                (void)::BIO_write(it->second->rbio, dgram_buf.data(), static_cast<int>(n));
            }

            // 2. Drive handshake, outbound writes, inbound reads, and timeouts for every peer
            std::vector<std::string> to_remove;
            for (auto& [pkey, pe_ptr] : peers) {
                peer_entry& pe = *pe_ptr;
                if (!pe.accepted) {
                    const int rc = ::SSL_accept(pe.ssl);
                    if (flush_wbio(pe))
                        did_work = true;
                    if (rc == 1) {
                        pe.accepted = true;
                        pe.sess = std::make_shared<dtls_server_session>(cfg_.server_id + "-dtls-" +
                                                                        std::to_string(next_id++));
                        active_count_.fetch_add(1, std::memory_order_relaxed);
                        if (metrics_) {
                            metrics_->connections_accepted.fetch_add(1, std::memory_order_relaxed);
                        }
                        connection_callback_t cb;
                        {
                            std::lock_guard<std::mutex> lk(cb_mu_);
                            cb = on_conn_;
                        }
                        safe_invoke(cb, pe.sess);
                        did_work = true;
                    } else {
                        const int err = ::SSL_get_error(pe.ssl, rc);
                        if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
                            to_remove.push_back(pkey);
                            continue;
                        }
                        (void)::DTLSv1_handle_timeout(pe.ssl);
                        if (flush_wbio(pe))
                            did_work = true;
                    }
                }

                if (pe.accepted) {
                    if (pe.sess && !pe.sess->is_connected()) {
                        to_remove.push_back(pkey);
                        continue;
                    }
                    std::vector<std::uint8_t> tx;
                    while (pe.sess && pe.sess->pop_tx(tx)) {
                        const int w = ::SSL_write(pe.ssl, tx.data(), static_cast<int>(tx.size()));
                        if (w > 0 && metrics_) {
                            metrics_->bytes_sent.fetch_add(static_cast<std::size_t>(w),
                                                           std::memory_order_relaxed);
                        }
                        did_work = true;
                    }
                    if (flush_wbio(pe))
                        did_work = true;

                    for (;;) {
                        const int r =
                            ::SSL_read(pe.ssl, rx_buf.data(), static_cast<int>(rx_buf.size()));
                        if (r > 0) {
                            did_work = true;
                            if (metrics_) {
                                metrics_->bytes_received.fetch_add(static_cast<std::size_t>(r),
                                                                   std::memory_order_relaxed);
                            }
                            std::vector<std::uint8_t> bytes(rx_buf.begin(), rx_buf.begin() + r);
                            if (pe.sess && !pe.sess->dispatch_recv(bytes)) {
                                receive_callback_t cb;
                                {
                                    std::lock_guard<std::mutex> lk(cb_mu_);
                                    cb = on_recv_;
                                }
                                safe_invoke(cb, pe.sess->id(), bytes);
                            }
                        } else {
                            const int err = ::SSL_get_error(pe.ssl, r);
                            if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
                                to_remove.push_back(pkey);
                            }
                            break;
                        }
                    }
                    if (flush_wbio(pe))
                        did_work = true;
                }
            }

            for (const auto& rk : to_remove) {
                auto it = peers.find(rk);
                if (it != peers.end()) {
                    if (it->second->accepted) {
                        if (it->second->sess) {
                            const std::string sid = it->second->sess->id();
                            it->second->sess->close();
                            disconnection_callback_t dcb;
                            {
                                std::lock_guard<std::mutex> lk(cb_mu_);
                                dcb = on_disc_;
                            }
                            safe_invoke(dcb, sid);
                        }
                        active_count_.fetch_sub(1, std::memory_order_relaxed);
                    }
                    if (it->second->ssl) {
                        (void)::SSL_shutdown(it->second->ssl);
                        (void)flush_wbio(*it->second);
                        ::SSL_free(it->second->ssl);
                    }
                    peers.erase(it);
                }
            }

            if (!did_work) {
                wait_fd_readable(fd_, 5);
            }
        }

        for (auto& [pkey, pe_ptr] : peers) {
            (void)pkey;
            if (pe_ptr->sess)
                pe_ptr->sess->close();
            if (pe_ptr->ssl) {
                (void)::SSL_shutdown(pe_ptr->ssl);
                ::SSL_free(pe_ptr->ssl);
            }
        }
        peers.clear();
        active_count_.store(0, std::memory_order_release);
        cleanup();
        running_.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            done_cv_.notify_all();
        }
    }

    void cleanup() noexcept {
        if (ctx_) {
            ::SSL_CTX_free(ctx_);
            ctx_ = nullptr;
        }
        if (fd_ != internal::invalid_socket) {
            internal::close_native_socket(fd_);
            fd_ = internal::invalid_socket;
        }
    }

    dtls_facade::server_config cfg_;
    const execution_env* external_env_{nullptr};
    runtime_metrics* metrics_{nullptr};
    rate_limited_logger* logger_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};

    SSL_CTX* ctx_{nullptr};
    internal::native_socket_t fd_{internal::invalid_socket};
    std::uint16_t bound_port_{0};
    std::atomic<std::size_t> active_count_{0};
    std::atomic<bool> running_{false};
    std::atomic<bool> stop_flag_{false};

    std::mutex state_mu_;
    std::condition_variable done_cv_;
    bool loop_finished_{true};

    std::mutex cb_mu_;
    connection_callback_t on_conn_;
    disconnection_callback_t on_disc_;
    receive_callback_t on_recv_;
    error_callback_t on_err_;
};

class dtls_client_impl final : public interfaces::i_protocol_client {
public:
    dtls_client_impl(const dtls_facade::client_config& cfg, const execution_env* env,
                     runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg), external_env_(env), metrics_(metrics), logger_(logger) {
        (void)logger_;
    }

    ~dtls_client_impl() override {
        (void)stop();
        wait_for_stop();
        if (owned_env_)
            owned_env_->shutdown();
    }

    void_result start(const std::string& host, std::uint16_t port) override {
        if (host.empty() || port == 0) {
            return void_result::err(error_code::invalid_argument,
                                    "DTLS client requires host and port");
        }
        if (cfg_.security.tls.reject_keylog_env && is_keylog_env_set()) {
            return void_result::err(error_code::tls_policy_rejected,
                                    "SSLKEYLOGFILE rejected by policy");
        }
        if (running_.exchange(true, std::memory_order_acq_rel)) {
            return void_result::err(error_code::invalid_state, "DTLS client already running");
        }
        wait_for_stop();
        stop_flag_.store(false, std::memory_order_release);
        connected_.store(false, std::memory_order_release);

        ctx_ = ::SSL_CTX_new(::DTLS_client_method());
        if (!ctx_) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::tls_handshake_failed,
                                    "SSL_CTX_new(DTLS client) failed");
        }
        (void)::SSL_CTX_set_min_proto_version(ctx_, DTLS1_2_VERSION);
        if (cfg_.security.mode == transport_mode::tls_verified) {
            ::SSL_CTX_set_verify(ctx_, SSL_VERIFY_PEER, nullptr);
            if (!cfg_.security.tls.ca_bundle_path.empty()) {
                if (::SSL_CTX_load_verify_locations(ctx_, cfg_.security.tls.ca_bundle_path.c_str(),
                                                    nullptr) != 1) {
                    cleanup();
                    running_.store(false, std::memory_order_release);
                    return void_result::err(error_code::tls_policy_rejected,
                                            "failed to load DTLS CA bundle");
                }
            } else {
                (void)::SSL_CTX_set_default_verify_paths(ctx_);
            }
        } else {
            ::SSL_CTX_set_verify(ctx_, SSL_VERIFY_NONE, nullptr);
        }

        auto fd_res = internal::create_udp_client_socket(host, port);
        if (fd_res.is_err()) {
            cleanup();
            running_.store(false, std::memory_order_release);
            return void_result::err(fd_res.error());
        }
        fd_ = fd_res.value();

        ssl_ = ::SSL_new(ctx_);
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
        BIO* bio = ::BIO_new_dgram(static_cast<int>(fd_), BIO_NOCLOSE);
        ::SSL_set_bio(ssl_, bio, bio);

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
            cleanup();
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
        stop_flag_.store(true, std::memory_order_release);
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
                                    "try_wait_for_stop called on DTLS worker thread");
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
            return void_result::err(error_code::connection_closed, "DTLS client not connected");
        }
        if (data.empty())
            return kcenon::network::ok();
        std::lock_guard<std::mutex> lk(tx_mu_);
        tx_queue_.push_back(std::move(data));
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
        bool hs_done = false;
        std::uint8_t buf[16384];

        while (!stop_flag_.load(std::memory_order_acquire)) {
            if (!hs_done) {
                const int rc = ::SSL_connect(ssl_);
                if (rc == 1) {
                    hs_done = true;
                    connected_.store(true, std::memory_order_release);
                    connected_callback_t cb;
                    {
                        std::lock_guard<std::mutex> lk(cb_mu_);
                        cb = on_conn_;
                    }
                    safe_invoke(cb);
                } else {
                    const int err = ::SSL_get_error(ssl_, rc);
                    if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                        if (cfg_.timeout.count() > 0 &&
                            std::chrono::steady_clock::now() - start_tp >= cfg_.timeout) {
                            break;
                        }
                        wait_fd_readable(fd_, 5);
                        continue;
                    }
                    error_callback_t cb;
                    {
                        std::lock_guard<std::mutex> lk(cb_mu_);
                        cb = on_err_;
                    }
                    safe_invoke(cb, error_info{error_code::tls_handshake_failed,
                                               "DTLS handshake failed", "network_system"});
                    break;
                }
            }

            {
                std::lock_guard<std::mutex> lk(tx_mu_);
                while (!tx_queue_.empty()) {
                    auto& front = tx_queue_.front();
                    const int w = ::SSL_write(ssl_, front.data(), static_cast<int>(front.size()));
                    if (w > 0) {
                        if (metrics_)
                            metrics_->bytes_sent.fetch_add(static_cast<std::size_t>(w),
                                                           std::memory_order_relaxed);
                        tx_queue_.pop_front();
                    } else {
                        break;
                    }
                }
            }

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
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    wait_fd_readable(fd_, 5);
                } else {
                    break;
                }
            }
        }

        connected_.store(false, std::memory_order_release);
        if (ssl_)
            (void)::SSL_shutdown(ssl_);
        cleanup();
        running_.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(state_mu_);
            loop_finished_ = true;
            done_cv_.notify_all();
        }
    }

    void cleanup() noexcept {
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

    dtls_facade::client_config cfg_;
    const execution_env* external_env_{nullptr};
    runtime_metrics* metrics_{nullptr};
    rate_limited_logger* logger_{nullptr};
    std::unique_ptr<execution_env> owned_env_;
    env_handle env_handle_{};

    SSL_CTX* ctx_{nullptr};
    SSL* ssl_{nullptr};
    internal::native_socket_t fd_{internal::invalid_socket};
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    std::atomic<bool> stop_flag_{false};

    std::mutex tx_mu_;
    std::deque<std::vector<std::uint8_t>> tx_queue_;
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

result<std::shared_ptr<interfaces::i_protocol_server>> dtls_facade::create_server(
    const server_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.security.mode == transport_mode::plaintext) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
            error_code::tls_policy_rejected, "DTLS requires TLS security");
    }
    return result<std::shared_ptr<interfaces::i_protocol_server>>::ok(
        std::make_shared<dtls_server_impl>(config, env, metrics, logger));
}

result<std::shared_ptr<interfaces::i_protocol_client>> dtls_facade::create_client(
    const client_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.security.mode == transport_mode::plaintext) {
        return result<std::shared_ptr<interfaces::i_protocol_client>>::err(
            error_code::tls_policy_rejected, "DTLS requires TLS security");
    }
    return result<std::shared_ptr<interfaces::i_protocol_client>>::ok(
        std::make_shared<dtls_client_impl>(config, env, metrics, logger));
}

#endif

}  // namespace facade
}  // namespace kcenon::network
