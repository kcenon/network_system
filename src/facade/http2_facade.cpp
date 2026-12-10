// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/facade/http2_facade.h>
#include <kcenon/network/facade/tcp_facade.h>
#include <kcenon/network/grpc/grpc_gzip.h>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "http2/h2_connection.h"

namespace kcenon::network {
inline namespace abi {
namespace facade {

namespace {

transport_security ensure_h2_alpn(transport_security sec) {
    bool has_h2 = false;
    for (const auto& p : sec.tls.alpn_protocols) {
        if (p == "h2")
            has_h2 = true;
    }
    if (!has_h2) {
        sec.tls.alpn_protocols.insert(sec.tls.alpn_protocols.begin(), "h2");
    }
    return sec;
}

std::string_view trim_h2_ws(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
        s.remove_suffix(1);
    return s;
}

bool h2_accepts_gzip(std::string_view hdr) noexcept {
    std::size_t start = 0;
    while (start <= hdr.size()) {
        std::size_t comma = hdr.find(',', start);
        std::string_view item = (comma == std::string_view::npos)
                                    ? hdr.substr(start)
                                    : hdr.substr(start, comma - start);
        std::size_t semi = item.find(';');
        std::string_view token = trim_h2_ws(item.substr(0, semi));
        if (http::iequals_ascii(token, "gzip")) {
            return true;
        }
        if (comma == std::string_view::npos)
            break;
        start = comma + 1;
    }
    return false;
}

http::http_request maybe_add_accept_gzip(const http::http_request& req, bool enable_gzip) {
    if (!enable_gzip)
        return req;
    http::http_request out = req;
    for (const auto& [k, v] : out.headers) {
        (void)v;
        if (http::iequals_ascii(k, "accept-encoding"))
            return out;
    }
    out.headers.emplace_back("accept-encoding", "gzip");
    return out;
}

void_result maybe_decompress_h2_response(http2::h2_response& resp, bool enable_gzip,
                                         std::size_t max_body_bytes) {
    if (!enable_gzip)
        return kcenon::network::ok();
    const auto ce = resp.resp.get_header("content-encoding");
    if (ce.has_value() && http::iequals_ascii(trim_h2_ws(*ce), "gzip")) {
        auto dec = grpc::gzip_decompress(resp.resp.body, max_body_bytes);
        if (dec.is_err())
            return void_result::err(dec.error());
        resp.resp.body = std::move(dec.value());
    }
    return kcenon::network::ok();
}

}  // namespace

result<http2::h2_response> http2_facade::send_request(const client_config& config,
                                                      const http::http_request& request,
                                                      const execution_env* env,
                                                      runtime_metrics* metrics,
                                                      rate_limited_logger* logger) {
    if (config.host.empty() || config.port == 0) {
        return result<http2::h2_response>::err(error_code::invalid_argument,
                                               "http2_facade::send_request requires host and port");
    }
    if (config.security.mode == transport_mode::plaintext) {
        return result<http2::h2_response>::err(error_code::tls_policy_rejected,
                                               "plaintext HTTP/2 is excluded by policy (ADR-028)");
    }

    auto sec = ensure_h2_alpn(config.security);
    if (sec.tls.server_name.empty()) {
        sec.tls.server_name = config.host;
    }

    auto cli_res =
        tcp_facade::create_client_secure(config.client_id, std::move(sec), metrics, logger, env);
    if (cli_res.is_err()) {
        return result<http2::h2_response>::err(cli_res.error());
    }
    auto cli = std::move(cli_res.value());

    auto conn = std::make_shared<http2_internal::h2_connection>(http2_internal::h2_role::client,
                                                                config.limits);

    std::mutex mu;
    std::condition_variable cv;
    bool done = false;
    std::optional<http2::h2_response> got_resp;
    std::optional<error_info> got_err;

    conn->set_response_callback([&](const http2::h2_response& resp) {
        std::lock_guard<std::mutex> lk(mu);
        if (!done) {
            got_resp = resp;
            done = true;
            cv.notify_one();
        }
    });

    std::weak_ptr<interfaces::i_protocol_client> weak_cli = cli;
    const std::string authority = config.host + ":" + std::to_string(config.port);
    const http::http_request wire_req = maybe_add_accept_gzip(request, config.enable_gzip);

    cli->set_connected_callback([weak_cli, conn, wire_req, authority, &mu, &cv, &done, &got_err]() {
        auto c = weak_cli.lock();
        if (!c)
            return;
        conn->start();
        auto sr = conn->submit_request(wire_req, authority);
        if (sr.is_err()) {
            std::lock_guard<std::mutex> lk(mu);
            if (!done) {
                got_err = sr.error();
                done = true;
                cv.notify_one();
            }
            return;
        }
        auto out = conn->take_outbound();
        if (!out.empty())
            (void)c->send(std::move(out));
    });

    cli->set_receive_callback(
        [weak_cli, conn, &mu, &cv, &done, &got_err](const std::vector<std::uint8_t>& data) {
            auto fr = conn->feed(std::span<const std::uint8_t>(data.data(), data.size()));
            if (auto c = weak_cli.lock()) {
                auto out = conn->take_outbound();
                if (!out.empty())
                    (void)c->send(std::move(out));
            }
            if (fr.is_err()) {
                std::lock_guard<std::mutex> lk(mu);
                if (!done) {
                    got_err = fr.error();
                    done = true;
                    cv.notify_one();
                }
            }
        });

    cli->set_error_callback([&](const error_info& err) {
        std::lock_guard<std::mutex> lk(mu);
        if (!done) {
            got_err = err;
            done = true;
            cv.notify_one();
        }
    });

    if (auto sr = cli->start(config.host, config.port); sr.is_err()) {
        return result<http2::h2_response>::err(sr.error());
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
        if (auto dr = maybe_decompress_h2_response(*got_resp, config.enable_gzip,
                                                   config.limits.max_body_bytes);
            dr.is_err()) {
            return result<http2::h2_response>::err(dr.error());
        }
        return result<http2::h2_response>::ok(std::move(*got_resp));
    }
    if (got_err.has_value()) {
        return result<http2::h2_response>::err(*got_err);
    }
    return result<http2::h2_response>::err(error_code::timed_out, "HTTP/2 request timed out");
}

}  // namespace facade

namespace core {

struct http2_server::impl {
    facade::http2_facade::server_config cfg;
    const execution_env* env{nullptr};
    runtime_metrics* metrics{nullptr};
    rate_limited_logger* logger{nullptr};
    std::shared_ptr<interfaces::i_protocol_server> tcp_srv;

    mutable std::mutex route_mu;
    std::vector<std::pair<std::pair<std::string, std::string>, http2::h2_handler_t>> routes;
    http2::h2_handler_t default_handler;

    http2::h2_response dispatch(const http2::h2_request& req) const {
        std::string path = req.req.target;
        const auto q = path.find('?');
        if (q != std::string::npos)
            path.resize(q);

        http2::h2_handler_t matched;
        http2::h2_handler_t fallback;
        {
            std::lock_guard<std::mutex> lk(route_mu);
            for (const auto& [key, fn] : routes) {
                if ((key.first == "*" || key.first == req.req.method) && key.second == path) {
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
                http2::h2_response err{};
                err.stream_id = req.stream_id;
                err.resp.status_code = 500;
                err.resp.set_body("Internal Server Error");
                return err;
            }
        }
        if (fallback) {
            try {
                return fallback(req);
            } catch (...) {
            }
        }
        http2::h2_response nf{};
        nf.stream_id = req.stream_id;
        nf.resp = http::http_response::not_found();
        return nf;
    }
};

http2_server::http2_server(config cfg, const execution_env* env, runtime_metrics* metrics,
                           rate_limited_logger* logger)
    : impl_(std::make_unique<impl>()) {
    impl_->cfg = std::move(cfg);
    impl_->env = env;
    impl_->metrics = metrics;
    impl_->logger = logger;
}

http2_server::~http2_server() {
    (void)stop();
    wait_for_stop();
}

void http2_server::route(std::string method, std::string path, handler_t handler) {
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

void http2_server::set_default_handler(handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->route_mu);
    impl_->default_handler = std::move(handler);
}

void_result http2_server::start(std::uint16_t port) {
    if (impl_->cfg.security.mode == transport_mode::plaintext) {
        return void_result::err(error_code::tls_policy_rejected,
                                "plaintext HTTP/2 server is excluded by policy (ADR-028)");
    }
    auto sec = impl_->cfg.security;
    bool has_h2 = false;
    for (const auto& p : sec.tls.alpn_protocols) {
        if (p == "h2")
            has_h2 = true;
    }
    if (!has_h2)
        sec.tls.alpn_protocols.insert(sec.tls.alpn_protocols.begin(), "h2");

    const std::uint16_t p = (port != 0) ? port : impl_->cfg.port;
    auto srv_res = facade::tcp_facade::create_server_secure(
        impl_->cfg.server_id, impl_->cfg.bind_address, p, std::move(sec), impl_->metrics,
        impl_->logger, impl_->env);
    if (srv_res.is_err()) {
        return void_result::err(srv_res.error());
    }
    impl_->tcp_srv = std::move(srv_res.value());

    auto* self_impl = impl_.get();
    const auto limits = impl_->cfg.limits;
    impl_->tcp_srv->set_connection_callback(
        [self_impl, limits](std::shared_ptr<interfaces::i_session> sess) {
            auto conn = std::make_shared<http2_internal::h2_connection>(
                http2_internal::h2_role::server, limits);
            std::weak_ptr<http2_internal::h2_connection> weak_conn = conn;
            conn->set_request_callback([self_impl, sess, weak_conn](const http2::h2_request& req) {
                auto c = weak_conn.lock();
                if (!c)
                    return;
                http2::h2_request eff_req = req;
                if (self_impl->cfg.enable_gzip_compression) {
                    const auto ce = eff_req.req.get_header("content-encoding");
                    if (ce.has_value() && http::iequals_ascii(facade::trim_h2_ws(*ce), "gzip")) {
                        auto dec = grpc::gzip_decompress(eff_req.req.body,
                                                         self_impl->cfg.limits.max_body_bytes);
                        if (dec.is_err()) {
                            http2::h2_response bad{};
                            bad.stream_id = req.stream_id;
                            bad.resp.status_code = 400;
                            bad.resp.reason = "Bad Request";
                            (void)c->submit_response(req.stream_id, bad);
                            auto out = c->take_outbound();
                            if (!out.empty())
                                (void)sess->send(std::move(out));
                            return;
                        }
                        eff_req.req.body = std::move(dec.value());
                    }
                }
                const auto ae = eff_req.req.get_header("accept-encoding");
                const bool client_accepts_gzip = self_impl->cfg.enable_gzip_compression &&
                                                 ae.has_value() && facade::h2_accepts_gzip(*ae);
                auto resp = self_impl->dispatch(eff_req);
                if (client_accepts_gzip && resp.resp.body.size() >= self_impl->cfg.gzip_min_bytes &&
                    !resp.resp.get_header("content-encoding").has_value()) {
                    auto gz = grpc::gzip_compress(resp.resp.body);
                    if (gz.size() < resp.resp.body.size()) {
                        resp.resp.body = std::move(gz);
                        resp.resp.headers.emplace_back("content-encoding", "gzip");
                        if (!resp.resp.get_header("vary").has_value()) {
                            resp.resp.headers.emplace_back("vary", "accept-encoding");
                        }
                    }
                }
                resp.stream_id = req.stream_id;
                (void)c->submit_response(req.stream_id, resp);
                auto out = c->take_outbound();
                if (!out.empty())
                    (void)sess->send(std::move(out));
            });
            conn->start();
            auto init_out = conn->take_outbound();
            if (!init_out.empty())
                (void)sess->send(std::move(init_out));

            sess->set_receive_callback([sess, conn](const std::vector<std::uint8_t>& data) {
                auto fr = conn->feed(std::span<const std::uint8_t>(data.data(), data.size()));
                auto out = conn->take_outbound();
                if (!out.empty())
                    (void)sess->send(std::move(out));
                if (fr.is_err()) {
                    sess->close();
                }
            });
        });

    return impl_->tcp_srv->start(p);
}

void_result http2_server::stop() {
    if (!impl_->tcp_srv)
        return kcenon::network::ok();
    return impl_->tcp_srv->stop();
}

bool http2_server::is_running() const noexcept {
    return impl_->tcp_srv && impl_->tcp_srv->is_running();
}

void http2_server::wait_for_stop() {
    if (impl_->tcp_srv)
        impl_->tcp_srv->wait_for_stop();
}

void_result http2_server::try_wait_for_stop() {
    if (!impl_->tcp_srv)
        return kcenon::network::ok();
    return impl_->tcp_srv->try_wait_for_stop();
}

bool http2_server::try_wait_for_stop(std::chrono::milliseconds timeout) {
    if (!impl_->tcp_srv)
        return true;
    return impl_->tcp_srv->try_wait_for_stop(timeout);
}

std::uint16_t http2_server::bound_port() const noexcept {
    return impl_->tcp_srv ? impl_->tcp_srv->bound_port() : 0;
}

std::size_t http2_server::connection_count() const noexcept {
    return impl_->tcp_srv ? impl_->tcp_srv->connection_count() : 0;
}

struct http2_client::impl {
    struct pending_stream {
        std::mutex mu;
        std::condition_variable cv;
        bool done{false};
        std::optional<http2::h2_response> resp;
        std::optional<error_info> err;
    };

    facade::http2_facade::client_config cfg;
    const execution_env* env{nullptr};
    runtime_metrics* metrics{nullptr};
    rate_limited_logger* logger{nullptr};

    std::mutex mu;
    std::mutex pending_mu;
    std::condition_variable conn_cv;
    bool connected{false};
    bool connect_failed{false};
    error_info connect_err{error_code::ok, ""};
    std::string authority;
    std::shared_ptr<interfaces::i_protocol_client> tcp_cli;
    std::shared_ptr<http2_internal::h2_connection> h2;
    std::unordered_map<std::uint32_t, std::shared_ptr<pending_stream>> pending;

    std::uint64_t next_ping_opaque{0x1000};
    std::unordered_map<std::uint64_t, std::shared_ptr<pending_stream>> pending_pings;

    void fail_all_pending(const error_info& err) {
        std::unordered_map<std::uint32_t, std::shared_ptr<pending_stream>> streams_copy;
        std::unordered_map<std::uint64_t, std::shared_ptr<pending_stream>> pings_copy;
        {
            std::lock_guard<std::mutex> lk(mu);
            connected = false;
        }
        {
            std::lock_guard<std::mutex> lk(pending_mu);
            streams_copy.swap(pending);
            pings_copy.swap(pending_pings);
        }
        for (auto& [sid, ps] : streams_copy) {
            (void)sid;
            std::lock_guard<std::mutex> plk(ps->mu);
            if (!ps->done) {
                ps->err = err;
                ps->done = true;
                ps->cv.notify_one();
            }
        }
        for (auto& [op, pp] : pings_copy) {
            (void)op;
            std::lock_guard<std::mutex> plk(pp->mu);
            if (!pp->done) {
                pp->err = err;
                pp->done = true;
                pp->cv.notify_one();
            }
        }
    }
};

http2_client::http2_client(config cfg, const execution_env* env, runtime_metrics* metrics,
                           rate_limited_logger* logger)
    : impl_(std::make_unique<impl>()) {
    impl_->cfg = std::move(cfg);
    impl_->env = env;
    impl_->metrics = metrics;
    impl_->logger = logger;
}

http2_client::~http2_client() {
    (void)disconnect();
}

void_result http2_client::connect(const std::string& host, std::uint16_t port) {
    if (host.empty() || port == 0) {
        return void_result::err(error_code::invalid_argument,
                                "http2_client requires host and port");
    }
    if (impl_->cfg.security.mode == transport_mode::plaintext) {
        return void_result::err(error_code::tls_policy_rejected,
                                "plaintext HTTP/2 is excluded by policy (ADR-028)");
    }

    (void)disconnect();

    auto sec = facade::ensure_h2_alpn(impl_->cfg.security);
    if (sec.tls.server_name.empty()) {
        sec.tls.server_name = host;
    }

    auto cli_res = facade::tcp_facade::create_client_secure(
        impl_->cfg.client_id, std::move(sec), impl_->metrics, impl_->logger, impl_->env);
    if (cli_res.is_err()) {
        return void_result::err(cli_res.error());
    }

    auto cli = std::move(cli_res.value());
    auto h2 = std::make_shared<http2_internal::h2_connection>(http2_internal::h2_role::client,
                                                              impl_->cfg.limits);
    auto* self_impl = impl_.get();

    {
        std::lock_guard<std::mutex> lk(impl_->mu);
        impl_->connected = false;
        impl_->connect_failed = false;
        impl_->authority = host + ":" + std::to_string(port);
        impl_->tcp_cli = cli;
        impl_->h2 = h2;
    }

    h2->set_response_callback([self_impl](const http2::h2_response& resp) {
        std::shared_ptr<impl::pending_stream> ps;
        {
            std::lock_guard<std::mutex> lk(self_impl->pending_mu);
            auto it = self_impl->pending.find(resp.stream_id);
            if (it != self_impl->pending.end()) {
                ps = std::move(it->second);
                self_impl->pending.erase(it);
            }
        }
        if (ps) {
            std::lock_guard<std::mutex> plk(ps->mu);
            if (!ps->done) {
                ps->resp = resp;
                ps->done = true;
                ps->cv.notify_one();
            }
        }
    });

    h2->set_stream_reset_callback([self_impl](std::uint32_t sid, http2::h2_error_code ec) {
        std::shared_ptr<impl::pending_stream> ps;
        {
            std::lock_guard<std::mutex> lk(self_impl->pending_mu);
            auto it = self_impl->pending.find(sid);
            if (it != self_impl->pending.end()) {
                ps = std::move(it->second);
                self_impl->pending.erase(it);
            }
        }
        if (ps) {
            std::lock_guard<std::mutex> plk(ps->mu);
            if (!ps->done) {
                ps->err = error_info{
                    error_code::connection_closed,
                    "HTTP/2 stream reset (" + std::to_string(static_cast<std::uint32_t>(ec)) + ")",
                    "network_system"};
                ps->done = true;
                ps->cv.notify_one();
            }
        }
    });

    h2->set_ping_ack_callback([self_impl](std::uint64_t opaque) {
        std::shared_ptr<impl::pending_stream> pp;
        {
            std::lock_guard<std::mutex> lk(self_impl->pending_mu);
            auto it = self_impl->pending_pings.find(opaque);
            if (it != self_impl->pending_pings.end()) {
                pp = std::move(it->second);
                self_impl->pending_pings.erase(it);
            }
        }
        if (pp) {
            std::lock_guard<std::mutex> plk(pp->mu);
            pp->done = true;
            pp->cv.notify_one();
        }
    });

    std::weak_ptr<interfaces::i_protocol_client> weak_cli = cli;
    cli->set_connected_callback([self_impl, weak_cli, h2]() {
        std::vector<std::uint8_t> init_out;
        {
            std::lock_guard<std::mutex> lk(self_impl->mu);
            h2->start();
            init_out = h2->take_outbound();
            self_impl->connected = true;
        }
        if (auto c = weak_cli.lock(); c && !init_out.empty()) {
            (void)c->send(std::move(init_out));
        }
        self_impl->conn_cv.notify_all();
    });

    cli->set_receive_callback([self_impl, weak_cli, h2](const std::vector<std::uint8_t>& data) {
        std::vector<std::uint8_t> out;
        void_result fr = kcenon::network::ok();
        {
            std::lock_guard<std::mutex> lk(self_impl->mu);
            fr = h2->feed(std::span<const std::uint8_t>(data.data(), data.size()));
            out = h2->take_outbound();
        }
        if (auto c = weak_cli.lock(); c && !out.empty()) {
            (void)c->send(std::move(out));
        }
        if (fr.is_err()) {
            self_impl->fail_all_pending(fr.error());
        }
    });

    cli->set_error_callback([self_impl](const error_info& err) {
        {
            std::lock_guard<std::mutex> lk(self_impl->mu);
            self_impl->connect_failed = true;
            self_impl->connect_err = err;
        }
        self_impl->conn_cv.notify_all();
        self_impl->fail_all_pending(err);
    });

    cli->set_disconnected_callback([self_impl]() {
        self_impl->fail_all_pending(error_info{error_code::connection_closed,
                                               "HTTP/2 connection closed", "network_system"});
    });

    if (auto sr = cli->start(host, port); sr.is_err()) {
        return sr;
    }

    const auto timeout =
        (impl_->cfg.timeout.count() > 0) ? impl_->cfg.timeout : std::chrono::milliseconds(30000);
    std::unique_lock<std::mutex> lk(impl_->mu);
    const bool ready = impl_->conn_cv.wait_for(
        lk, timeout, [&]() { return impl_->connected || impl_->connect_failed; });
    if (!ready) {
        lk.unlock();
        (void)disconnect();
        return void_result::err(error_code::timed_out, "HTTP/2 connect timed out");
    }
    if (impl_->connect_failed) {
        const auto err = impl_->connect_err;
        lk.unlock();
        (void)disconnect();
        return void_result::err(err);
    }
    return kcenon::network::ok();
}

void_result http2_client::disconnect() {
    std::shared_ptr<interfaces::i_protocol_client> cli;
    {
        std::lock_guard<std::mutex> lk(impl_->mu);
        cli = std::move(impl_->tcp_cli);
        impl_->h2.reset();
        impl_->connected = false;
    }
    if (cli) {
        (void)cli->stop();
        cli->wait_for_stop();
    }
    impl_->fail_all_pending(
        error_info{error_code::cancelled, "HTTP/2 client disconnected", "network_system"});
    return kcenon::network::ok();
}

bool http2_client::is_connected() const noexcept {
    std::lock_guard<std::mutex> lk(impl_->mu);
    return impl_->connected && impl_->tcp_cli && impl_->tcp_cli->is_connected();
}

result<http2::h2_response> http2_client::send(
    const http::http_request& request,
    const std::vector<std::pair<std::string, std::string>>& trailers) {
    auto ps = std::make_shared<impl::pending_stream>();
    std::shared_ptr<interfaces::i_protocol_client> cli;
    std::vector<std::uint8_t> out;
    std::uint32_t sid = 0;

    {
        std::lock_guard<std::mutex> lk(impl_->mu);
        if (!impl_->connected || !impl_->h2 || !impl_->tcp_cli) {
            return result<http2::h2_response>::err(error_code::not_connected,
                                                   "http2_client is not connected");
        }
        const http::http_request wire_req =
            facade::maybe_add_accept_gzip(request, impl_->cfg.enable_gzip);
        auto sr = impl_->h2->submit_request(wire_req, impl_->authority, trailers);
        if (sr.is_err()) {
            return result<http2::h2_response>::err(sr.error());
        }
        sid = sr.value();
        {
            std::lock_guard<std::mutex> plk(impl_->pending_mu);
            impl_->pending[sid] = ps;
        }
        out = impl_->h2->take_outbound();
        cli = impl_->tcp_cli;
    }

    if (!out.empty()) {
        if (auto wr = cli->send(std::move(out)); wr.is_err()) {
            std::lock_guard<std::mutex> lk(impl_->pending_mu);
            impl_->pending.erase(sid);
            return result<http2::h2_response>::err(wr.error());
        }
    }

    const auto timeout =
        (impl_->cfg.timeout.count() > 0) ? impl_->cfg.timeout : std::chrono::milliseconds(30000);
    std::unique_lock<std::mutex> plk(ps->mu);
    const bool got = ps->cv.wait_for(plk, timeout, [&]() { return ps->done; });
    if (!got) {
        plk.unlock();
        std::lock_guard<std::mutex> lk(impl_->pending_mu);
        impl_->pending.erase(sid);
        return result<http2::h2_response>::err(error_code::timed_out, "HTTP/2 stream timed out");
    }
    if (ps->resp.has_value()) {
        if (auto dr = facade::maybe_decompress_h2_response(*ps->resp, impl_->cfg.enable_gzip,
                                                           impl_->cfg.limits.max_body_bytes);
            dr.is_err()) {
            return result<http2::h2_response>::err(dr.error());
        }
        return result<http2::h2_response>::ok(std::move(*ps->resp));
    }
    return result<http2::h2_response>::err(
        ps->err.value_or(error_info{error_code::io_error, "HTTP/2 stream failed"}));
}

result<http2::h2_response> http2_client::get(
    const std::string& target, const std::vector<std::pair<std::string, std::string>>& headers) {
    http::http_request req{};
    req.method = "GET";
    req.target = target;
    req.headers = headers;
    return send(req);
}

result<http2::h2_response> http2_client::post(
    const std::string& target, const std::vector<std::uint8_t>& body,
    const std::vector<std::pair<std::string, std::string>>& headers) {
    http::http_request req{};
    req.method = "POST";
    req.target = target;
    req.headers = headers;
    req.body = body;
    return send(req);
}

void_result http2_client::ping(std::chrono::milliseconds timeout) {
    auto pp = std::make_shared<impl::pending_stream>();
    std::shared_ptr<interfaces::i_protocol_client> cli;
    std::vector<std::uint8_t> out;
    std::uint64_t opaque = 0;

    {
        std::lock_guard<std::mutex> lk(impl_->mu);
        if (!impl_->connected || !impl_->h2 || !impl_->tcp_cli) {
            return void_result::err(error_code::not_connected, "http2_client is not connected");
        }
        opaque = impl_->next_ping_opaque++;
        {
            std::lock_guard<std::mutex> plk(impl_->pending_mu);
            impl_->pending_pings[opaque] = pp;
        }
        impl_->h2->send_ping(opaque);
        out = impl_->h2->take_outbound();
        cli = impl_->tcp_cli;
    }

    if (!out.empty()) {
        if (auto wr = cli->send(std::move(out)); wr.is_err()) {
            std::lock_guard<std::mutex> lk(impl_->pending_mu);
            impl_->pending_pings.erase(opaque);
            return wr;
        }
    }

    std::unique_lock<std::mutex> plk(pp->mu);
    if (!pp->cv.wait_for(plk, timeout, [&]() { return pp->done; })) {
        plk.unlock();
        std::lock_guard<std::mutex> lk(impl_->pending_mu);
        impl_->pending_pings.erase(opaque);
        return void_result::err(error_code::timed_out, "HTTP/2 PING timed out");
    }
    if (pp->err.has_value()) {
        return void_result::err(*pp->err);
    }
    return kcenon::network::ok();
}

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
