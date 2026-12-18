// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/clock.h>
#include <kcenon/network/core/http_server.h>
#include <kcenon/network/facade/http_facade.h>
#include <kcenon/network/facade/tcp_facade.h>
#include <kcenon/network/grpc/grpc_gzip.h>

#include "backend/backend_factory.h"
#include "backend/socket_ops.h"
#include "core/event_loop.h"
#include "http/http1_parser.h"
#include "transport/stream_conn.h"

#if !defined(KCENON_NETWORK_NO_TLS)
    #include "tls/tls_stream_conn.h"
#endif

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace kcenon::network {
namespace facade {

namespace {

std::string_view trim_ascii_ws(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
        s.remove_suffix(1);
    }
    return s;
}

bool accepts_gzip_encoding(std::string_view hdr) noexcept {
    std::size_t start = 0;
    while (start <= hdr.size()) {
        std::size_t comma = hdr.find(',', start);
        std::string_view item = (comma == std::string_view::npos)
                                    ? hdr.substr(start)
                                    : hdr.substr(start, comma - start);
        std::size_t semi = item.find(';');
        std::string_view token = trim_ascii_ws(item.substr(0, semi));
        if (http::iequals_ascii(token, "gzip")) {
            if (semi != std::string_view::npos) {
                std::string_view params = item.substr(semi + 1);
                // Reject explicit q=0 / q=0.0 / q=0.000
                auto qpos = params.find("q=");
                if (qpos == std::string_view::npos) {
                    qpos = params.find("Q=");
                }
                if (qpos != std::string_view::npos) {
                    std::string_view qval = trim_ascii_ws(params.substr(qpos + 2));
                    bool all_zero = !qval.empty();
                    for (char c : qval) {
                        if (c != '0' && c != '.') {
                            all_zero = false;
                            break;
                        }
                    }
                    if (all_zero) {
                        return false;
                    }
                }
            }
            return true;
        }
        if (comma == std::string_view::npos) {
            break;
        }
        start = comma + 1;
    }
    return false;
}

class http_client_impl final : public interfaces::i_protocol_client {
public:
    http_client_impl(const http_facade::client_config& cfg, const execution_env* external_env,
                     runtime_metrics* metrics, rate_limited_logger* logger)
        : cfg_(cfg), external_env_(external_env), metrics_(metrics), logger_(logger) {
        (void)metrics_;
        (void)logger_;
    }

    ~http_client_impl() override {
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
            return void_result::err(error_code::invalid_state, "HTTP client already running");
        }
        if (loop_ && loop_->is_on_loop_thread()) {
            running_.store(false, std::memory_order_release);
            return void_result::err(error_code::invalid_state,
                                    "cannot restart HTTP client synchronously on loop thread");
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
        reset_parser();

        if (attempt.value().connected_immediately) {
            if (auto st = setup_connected_transport(); st.is_err()) {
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
                    notify_error(error_info{c.err, "HTTP TCP connect failed", "network_system"});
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
            return void_result::err(error_code::connection_closed, "HTTP client not connected");
        }
        if (data.size() > cfg_.max_body_bytes) {
            return void_result::err(error_code::invalid_argument,
                                    "HTTP payload exceeds max_body_bytes");
        }
        if (data.empty()) {
            return kcenon::network::ok();
        }
        if (loop_->is_on_loop_thread()) {
            return do_send_on_loop(std::move(data));
        }
        loop_->post([this, payload = std::move(data)]() mutable {
            if (connected_.load(std::memory_order_acquire)) {
                (void)do_send_on_loop(std::move(payload));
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

    using response_callback_t = std::function<void(const http::http_response&)>;

    void set_response_callback(response_callback_t cb) {
        std::lock_guard<std::mutex> lk(mu_);
        on_response_ = std::move(cb);
    }

    void set_expect_no_body(bool no_body) {
        expect_no_body_ = no_body;
        if (parser_) {
            parser_->set_expect_no_body(no_body);
        }
    }

private:
    void reset_parser() {
        http_internal::http_limits lim{};
        lim.max_header_bytes = cfg_.max_header_bytes;
        lim.max_body_bytes = cfg_.max_body_bytes;
        parser_ = std::make_unique<http_internal::http1_response_parser>(lim);
        parser_->set_expect_no_body(expect_no_body_);
    }

    void_result setup_connected_transport() {
        auto sc_res = internal::stream_conn::create(backend_.get(), loop_.get(), fd_, conn_token_,
                                                    internal::stream_conn_config{}, metrics_);
        if (sc_res.is_err()) {
            return void_result::err(sc_res.error());
        }

        const bool want_tls = cfg_.explicit_security
                                  ? (cfg_.transport_sec.mode != transport_mode::plaintext)
                                  : (cfg_.use_tls || cfg_.use_ssl);
        if (!want_tls) {
            plain_conn_ = std::move(sc_res.value());
            plain_conn_->set_recv_callback(
                [this](const std::uint8_t* data, std::size_t n) { handle_rx_bytes(data, n); });
            plain_conn_->set_close_callback([this](int reason) { handle_closed(reason); });
            if (auto r = plain_conn_->start_read(); r.is_err()) {
                return r;
            }
            connected_.store(true, std::memory_order_release);
            loop_->defer([this]() {
                connected_callback_t cb;
                {
                    std::lock_guard<std::mutex> lk(mu_);
                    cb = on_conn_;
                }
                if (cb)
                    cb();
            });
            return kcenon::network::ok();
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
        tls_conn_->set_handshake_callback([this]() {
            connected_.store(true, std::memory_order_release);
            connected_callback_t cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                cb = on_conn_;
            }
            if (cb)
                cb();
        });
        tls_conn_->set_recv_callback(
            [this](const std::uint8_t* data, std::size_t n) { handle_rx_bytes(data, n); });
        tls_conn_->set_close_callback([this](int reason) { handle_closed(reason); });
        return tls_conn_->start();
#else
        return void_result::err(error_code::operation_not_supported,
                                "TLS disabled in No-TLS build (K-20)");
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
        return void_result::err(error_code::connection_closed, "HTTP transport closed");
    }

    void handle_rx_bytes(const std::uint8_t* data, std::size_t n) {
        if (!parser_)
            reset_parser();
        auto res = parser_->feed(std::span<const std::uint8_t>(data, n));
        if (res.is_err()) {
            notify_error(res.error());
            if (plain_conn_)
                plain_conn_->close(res.error().code);
#if !defined(KCENON_NETWORK_NO_TLS)
            if (tls_conn_)
                tls_conn_->close(res.error().code);
#endif
            return;
        }
        if (res.value()) {
            auto parsed = parser_->response();
            reset_parser();
            response_callback_t resp_cb;
            receive_callback_t recv_cb;
            {
                std::lock_guard<std::mutex> lk(mu_);
                resp_cb = on_response_;
                recv_cb = on_recv_;
            }
            if (resp_cb) {
                http::http_response pub{};
                pub.status_code = parsed.status_code;
                pub.reason = std::move(parsed.reason);
                pub.headers = std::move(parsed.headers);
                pub.body = std::move(parsed.body);
                try {
                    resp_cb(pub);
                } catch (...) {
                }
            } else if (recv_cb) {
                try {
                    recv_cb(parsed.body);
                } catch (...) {
                }
            }
        }
    }

    void handle_closed(int reason) {
        const bool was_connected = connected_.exchange(false, std::memory_order_acq_rel);
        if (reason != 0 && reason != error_code::connection_closed &&
            reason != error_code::cancelled) {
            notify_error(error_info{reason, "HTTP transport closed with error", "network_system"});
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

    void cleanup_on_loop() {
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

    static constexpr internal::io_token conn_token_{20U, 1U};

    http_facade::client_config cfg_;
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
    std::unique_ptr<internal::stream_conn> plain_conn_;
#if !defined(KCENON_NETWORK_NO_TLS)
    std::unique_ptr<tls_internal::tls_stream_conn> tls_conn_;
#endif
    std::unique_ptr<http_internal::http1_response_parser> parser_;
    bool expect_no_body_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};

    std::mutex state_mu_;
    std::condition_variable loop_done_cv_;
    bool loop_finished_{true};

    mutable std::mutex mu_;
    receive_callback_t on_recv_{};
    response_callback_t on_response_{};
    connected_callback_t on_conn_{};
    disconnected_callback_t on_disc_{};
    error_callback_t on_err_{};
};

}  // namespace

result<std::shared_ptr<interfaces::i_protocol_client>> http_facade::create_client(
    const client_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.max_header_bytes == 0 || config.max_body_bytes == 0) {
        return result<std::shared_ptr<interfaces::i_protocol_client>>::err(
            error_code::invalid_argument, "HTTP limits must be > 0 (REQ-SEC-12)");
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
        std::make_shared<http_client_impl>(config, env, metrics, logger));
}

result<std::shared_ptr<interfaces::i_protocol_server>> http_facade::create_server(
    const server_config& config, const execution_env* env, runtime_metrics* metrics,
    rate_limited_logger* logger) {
    if (config.max_header_bytes == 0 || config.max_body_bytes == 0) {
        return result<std::shared_ptr<interfaces::i_protocol_server>>::err(
            error_code::invalid_argument, "HTTP server limits must be > 0 (REQ-SEC-12)");
    }
    tcp_server_config tcfg{};
    tcfg.server_id = config.server_id;
    tcfg.bind_address = config.bind_address;
    tcfg.port = config.port;
    tcfg.max_connections = config.max_connections;
    if (config.explicit_security) {
        tcfg.explicit_security = true;
        tcfg.security = config.transport_sec;
    } else {
        tcfg.use_ssl = (config.use_tls || config.use_ssl);
    }
    return tcp_facade::create_server(tcfg, metrics, logger, env);
}

result<http::http_response> http_facade::send_request(const client_config& config,
                                                      const http::http_request& request,
                                                      const execution_env* env,
                                                      runtime_metrics* metrics,
                                                      rate_limited_logger* logger) {
    if (config.host.empty() || config.port == 0) {
        return result<http::http_response>::err(error_code::invalid_argument,
                                                "http_facade::send_request requires host and port");
    }
    if (config.max_header_bytes == 0 || config.max_body_bytes == 0) {
        return result<http::http_response>::err(error_code::invalid_argument,
                                                "HTTP limits must be > 0");
    }
#if defined(KCENON_NETWORK_NO_TLS)
    const bool want_tls = config.explicit_security
                              ? (config.transport_sec.mode != transport_mode::plaintext)
                              : (config.use_tls || config.use_ssl);
    if (want_tls) {
        return result<http::http_response>::err(error_code::operation_not_supported,
                                                "TLS disabled in No-TLS build (K-20)");
    }
#endif

    http_internal::http_request ireq{};
    ireq.method = request.method.empty() ? "GET" : request.method;
    ireq.target =
        request.target.empty() ? (config.path.empty() ? "/" : config.path) : request.target;
    ireq.headers = request.headers;
    ireq.body = request.body;
    bool has_host = false;
    bool has_conn = false;
    bool has_accept_encoding = false;
    for (const auto& [k, v] : ireq.headers) {
        (void)v;
        if (http::iequals_ascii(k, "Host"))
            has_host = true;
        if (http::iequals_ascii(k, "Connection"))
            has_conn = true;
        if (http::iequals_ascii(k, "Accept-Encoding"))
            has_accept_encoding = true;
    }
    if (!has_host) {
        ireq.headers.emplace_back("Host", config.host + ":" + std::to_string(config.port));
    }
    if (!has_conn) {
        ireq.headers.emplace_back("Connection", "close");
    }
    if (config.enable_gzip && !has_accept_encoding) {
        ireq.headers.emplace_back("Accept-Encoding", "gzip");
    }
    auto wire = http_internal::serialize_http1_request(ireq);
    if (wire.is_err()) {
        return result<http::http_response>::err(wire.error());
    }

    auto cli = std::make_shared<http_client_impl>(config, env, metrics, logger);
    if (http::iequals_ascii(ireq.method, "HEAD")) {
        cli->set_expect_no_body(true);
    }
    std::mutex mu;
    std::condition_variable cv;
    bool done = false;
    std::optional<http::http_response> got_resp;
    std::optional<error_info> got_err;

    cli->set_response_callback([&](const http::http_response& r) {
        std::lock_guard<std::mutex> lk(mu);
        if (!done) {
            got_resp = r;
            done = true;
            cv.notify_one();
        }
    });
    cli->set_error_callback([&](const error_info& e) {
        std::lock_guard<std::mutex> lk(mu);
        if (!done) {
            got_err = e;
            done = true;
            cv.notify_one();
        }
    });
    std::weak_ptr<http_client_impl> weak_cli = cli;
    cli->set_connected_callback([weak_cli, payload = std::move(wire.value())]() mutable {
        if (auto c = weak_cli.lock()) {
            (void)c->send(std::move(payload));
        }
    });

    if (auto sr = cli->start(config.host, config.port); sr.is_err()) {
        return result<http::http_response>::err(sr.error());
    }

    const auto timeout =
        (config.timeout.count() > 0) ? config.timeout : std::chrono::milliseconds(30000);
    {
        std::unique_lock<std::mutex> lk(mu);
        cv.wait_for(lk, timeout, [&]() { return done; });
    }
    (void)cli->stop();
    cli->wait_for_stop();

    if (got_resp.has_value()) {
        if (config.enable_gzip && !got_resp->body.empty()) {
            const auto ce = got_resp->get_header("Content-Encoding");
            if (ce.has_value() && http::iequals_ascii(trim_ascii_ws(*ce), "gzip")) {
                auto dec = grpc::gzip_decompress(got_resp->body, config.max_body_bytes);
                if (dec.is_err()) {
                    return result<http::http_response>::err(dec.error());
                }
                got_resp->body = std::move(dec.value());
            }
        }
        return result<http::http_response>::ok(std::move(*got_resp));
    }
    if (got_err.has_value()) {
        return result<http::http_response>::err(*got_err);
    }
    return result<http::http_response>::err(error_code::timed_out, "HTTP request timed out");
}

}  // namespace facade

namespace core {

struct http_server::impl {
    facade::http_facade::server_config cfg;
    const execution_env* env{nullptr};
    runtime_metrics* metrics{nullptr};
    rate_limited_logger* logger{nullptr};
    std::shared_ptr<interfaces::i_protocol_server> tcp_srv;

    mutable std::mutex route_mu;
    std::vector<std::pair<std::pair<std::string, std::string>, http::http_handler_t>> routes;
    http::http_handler_t default_handler;

    http::http_response dispatch(const http::http_request& req) const {
        // Strip query string for path matching
        std::string path = req.target;
        const auto q = path.find('?');
        if (q != std::string::npos)
            path.resize(q);

        http::http_handler_t matched;
        http::http_handler_t fallback;
        {
            std::lock_guard<std::mutex> lk(route_mu);
            for (const auto& [key, fn] : routes) {
                if ((key.first == "*" || key.first == req.method) && key.second == path) {
                    matched = fn;
                    break;
                }
            }
            fallback = default_handler;
        }
        if (matched) {
            try {
                return matched(req);
            } catch (...) {
                http::http_response err{};
                err.status_code = 500;
                err.reason = "Internal Server Error";
                err.set_body("Internal Server Error");
                return err;
            }
        }
        if (fallback) {
            try {
                return fallback(req);
            } catch (...) {
            }
        }
        return http::http_response::not_found();
    }
};

http_server::http_server(config cfg, const execution_env* env, runtime_metrics* metrics,
                         rate_limited_logger* logger)
    : impl_(std::make_unique<impl>()) {
    impl_->cfg = std::move(cfg);
    impl_->env = env;
    impl_->metrics = metrics;
    impl_->logger = logger;
}

http_server::~http_server() {
    (void)stop();
    wait_for_stop();
}

void http_server::route(std::string method, std::string path, handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->route_mu);
    for (auto& [key, fn] : impl_->routes) {
        if (key.first == method && key.second == path) {
            fn = std::move(handler);
            return;
        }
    }
    impl_->routes.emplace_back(std::make_pair(std::move(method), std::move(path)),
                               std::move(handler));
}

void http_server::set_default_handler(handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->route_mu);
    impl_->default_handler = std::move(handler);
}

void_result http_server::start(std::uint16_t port) {
    const std::uint16_t p = (port != 0) ? port : impl_->cfg.port;
    auto srv_res =
        facade::http_facade::create_server(impl_->cfg, impl_->env, impl_->metrics, impl_->logger);
    if (srv_res.is_err()) {
        return void_result::err(srv_res.error());
    }
    impl_->tcp_srv = std::move(srv_res.value());

    const auto max_hdr = impl_->cfg.max_header_bytes;
    const auto max_body = impl_->cfg.max_body_bytes;
    auto* self_impl = impl_.get();
    impl_->tcp_srv->set_connection_callback([self_impl, max_hdr, max_body](
                                                std::shared_ptr<interfaces::i_session> sess) {
        http_internal::http_limits lim{};
        lim.max_header_bytes = max_hdr;
        lim.max_body_bytes = max_body;
        auto parser = std::make_shared<http_internal::http1_request_parser>(lim);
        sess->set_receive_callback([self_impl, sess, parser,
                                    max_body](const std::vector<std::uint8_t>& data) {
            auto fr = parser->feed(std::span<const std::uint8_t>(data.data(), data.size()));
            if (fr.is_err()) {
                http_internal::http_response bad{};
                bad.status_code = 400;
                bad.reason = "Bad Request";
                bad.headers.emplace_back("Connection", "close");
                auto wire = http_internal::serialize_http1_response(bad);
                if (wire.is_ok())
                    (void)sess->send(std::move(wire.value()));
                sess->close();
                return;
            }
            if (!fr.value())
                return;

            const auto& ireq = parser->request();
            http::http_request pub_req{};
            pub_req.method = ireq.method;
            pub_req.target = ireq.target;
            pub_req.headers = ireq.headers;
            pub_req.body = ireq.body;
            parser->reset();

            const auto conn_hdr = pub_req.get_header("Connection");
            const bool want_close = conn_hdr.has_value() && http::iequals_ascii(*conn_hdr, "close");

            if (self_impl->cfg.enable_gzip_compression) {
                const auto req_ce = pub_req.get_header("Content-Encoding");
                if (req_ce.has_value() &&
                    http::iequals_ascii(facade::trim_ascii_ws(*req_ce), "gzip")) {
                    auto dec = grpc::gzip_decompress(pub_req.body, max_body);
                    if (dec.is_err()) {
                        http_internal::http_response bad{};
                        bad.status_code = 400;
                        bad.reason = "Bad Request";
                        bad.headers.emplace_back("Connection", "close");
                        auto wire = http_internal::serialize_http1_response(bad);
                        if (wire.is_ok())
                            (void)sess->send(std::move(wire.value()));
                        sess->close();
                        return;
                    }
                    pub_req.body = std::move(dec.value());
                }
            }

            const auto ae_hdr = pub_req.get_header("Accept-Encoding");
            const bool client_accepts_gzip = self_impl->cfg.enable_gzip_compression &&
                                             ae_hdr.has_value() &&
                                             facade::accepts_gzip_encoding(*ae_hdr);

            http::http_response pub_resp = self_impl->dispatch(pub_req);
            http_internal::http_response iresp{};
            iresp.status_code = pub_resp.status_code;
            iresp.reason = std::move(pub_resp.reason);
            iresp.headers = std::move(pub_resp.headers);
            iresp.body = std::move(pub_resp.body);

            if (client_accepts_gzip && iresp.body.size() >= self_impl->cfg.gzip_min_bytes) {
                bool has_ce = false;
                bool has_vary = false;
                for (const auto& [hk, hv] : iresp.headers) {
                    (void)hv;
                    if (http::iequals_ascii(hk, "Content-Encoding"))
                        has_ce = true;
                    if (http::iequals_ascii(hk, "Vary"))
                        has_vary = true;
                }
                if (!has_ce) {
                    auto gz = grpc::gzip_compress(iresp.body);
                    if (gz.size() < iresp.body.size()) {
                        iresp.body = std::move(gz);
                        iresp.headers.emplace_back("Content-Encoding", "gzip");
                        if (!has_vary) {
                            iresp.headers.emplace_back("Vary", "Accept-Encoding");
                        }
                    }
                }
            }

            if (want_close) {
                iresp.headers.emplace_back("Connection", "close");
            }
            auto wire = http_internal::serialize_http1_response(iresp);
            if (wire.is_ok()) {
                (void)sess->send(std::move(wire.value()));
            }
            if (want_close) {
                sess->close();
            }
        });
    });

    return impl_->tcp_srv->start(p);
}

void_result http_server::stop() {
    if (!impl_->tcp_srv)
        return kcenon::network::ok();
    return impl_->tcp_srv->stop();
}

bool http_server::is_running() const noexcept {
    return impl_->tcp_srv && impl_->tcp_srv->is_running();
}

void http_server::wait_for_stop() {
    if (impl_->tcp_srv)
        impl_->tcp_srv->wait_for_stop();
}

void_result http_server::try_wait_for_stop() {
    if (!impl_->tcp_srv)
        return kcenon::network::ok();
    return impl_->tcp_srv->try_wait_for_stop();
}

bool http_server::try_wait_for_stop(std::chrono::milliseconds timeout) {
    if (!impl_->tcp_srv)
        return true;
    return impl_->tcp_srv->try_wait_for_stop(timeout);
}

std::uint16_t http_server::bound_port() const noexcept {
    return impl_->tcp_srv ? impl_->tcp_srv->bound_port() : 0;
}

std::size_t http_server::connection_count() const noexcept {
    return impl_->tcp_srv ? impl_->tcp_srv->connection_count() : 0;
}

}  // namespace core
}  // namespace kcenon::network
