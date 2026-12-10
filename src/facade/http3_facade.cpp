// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/facade/http3_facade.h>
#include <kcenon/network/facade/quic_facade.h>
#include <kcenon/network/grpc/grpc_gzip.h>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace facade {

namespace {

void append_qpack_headers_frame(std::vector<std::uint8_t>& wire,
                                const std::vector<std::pair<std::string, std::string>>& fields,
                                http3::qpack_dynamic_table* tx_qpack) {
    if (tx_qpack != nullptr && tx_qpack->capacity() > 0) {
        std::vector<std::uint8_t> enc_stream;
        auto qpack = tx_qpack->encode_field_section(fields, enc_stream);
        if (!enc_stream.empty()) {
            http3::write_h3_frame(wire, http3::h3_frame_type::qpack_encoder, enc_stream);
        }
        http3::write_h3_frame(wire, http3::h3_frame_type::headers, qpack);
    } else {
        auto qpack = http3::encode_qpack_fields(fields);
        http3::write_h3_frame(wire, http3::h3_frame_type::headers, qpack);
    }
}

std::string join_trailer_names(const std::vector<std::pair<std::string, std::string>>& trailers) {
    std::string out;
    for (std::size_t i = 0; i < trailers.size(); ++i) {
        if (i > 0)
            out += ", ";
        out += trailers[i].first;
    }
    return out;
}

std::vector<std::uint8_t> serialize_h3_request(const http::http_request& req,
                                               const std::string& authority,
                                               http3::qpack_dynamic_table* tx_qpack = nullptr) {
    std::vector<std::pair<std::string, std::string>> fields;
    fields.emplace_back(":method", req.method.empty() ? "GET" : req.method);
    if (!req.protocol.empty()) {
        // RFC 9220 Extended CONNECT (:protocol pseudo-header)
        fields.emplace_back(":protocol", req.protocol);
    }
    fields.emplace_back(":scheme", "https");
    fields.emplace_back(":authority", authority);
    fields.emplace_back(":path", req.target.empty() ? "/" : req.target);
    bool has_trailer_decl = false;
    for (const auto& [k, v] : req.headers) {
        if (http::iequals_ascii(k, "trailer"))
            has_trailer_decl = true;
        fields.emplace_back(k, v);
    }
    if (!req.trailers.empty() && !has_trailer_decl) {
        fields.emplace_back("trailer", join_trailer_names(req.trailers));
    }
    std::vector<std::uint8_t> wire;
    append_qpack_headers_frame(wire, fields, tx_qpack);
    http3::write_h3_frame(wire, http3::h3_frame_type::data, req.body);
    if (!req.trailers.empty()) {
        append_qpack_headers_frame(wire, req.trailers, tx_qpack);
    }
    return wire;
}

std::vector<std::uint8_t> serialize_h3_response(const http::http_response& resp,
                                                http3::qpack_dynamic_table* tx_qpack = nullptr) {
    std::vector<std::pair<std::string, std::string>> fields;
    fields.emplace_back(":status", std::to_string(resp.status_code));
    bool has_trailer_decl = false;
    for (const auto& [k, v] : resp.headers) {
        if (http::iequals_ascii(k, "trailer"))
            has_trailer_decl = true;
        fields.emplace_back(k, v);
    }
    if (!resp.trailers.empty() && !has_trailer_decl) {
        fields.emplace_back("trailer", join_trailer_names(resp.trailers));
    }
    std::vector<std::uint8_t> wire;
    append_qpack_headers_frame(wire, fields, tx_qpack);
    http3::write_h3_frame(wire, http3::h3_frame_type::data, resp.body);
    if (!resp.trailers.empty()) {
        append_qpack_headers_frame(wire, resp.trailers, tx_qpack);
    }
    return wire;
}

// Incremental HTTP/3 stream parser supporting SETTINGS, QPACK dynamic table updates,
// HEADERS, DATA, and RFC 9110/9114 trailing HEADERS.
struct h3_stream_parser {
    http3::h3_limits limits{};
    http3::qpack_dynamic_table rx_qpack{4096};
    std::vector<std::uint8_t> buf{};

    bool got_headers{false};
    bool got_data{false};
    bool expect_trailers{false};
    bool peer_connect_protocol_enabled{false};
    bool peer_h3_datagram_enabled{false};
    http::http_priority last_priority_update{};
    std::vector<std::pair<std::string, std::string>> fields{};
    std::vector<std::uint8_t> body{};
    std::vector<std::pair<std::string, std::string>> trailers{};

    explicit h3_stream_parser(http3::h3_limits lim = {})
        : limits(lim), rx_qpack(lim.qpack_max_table_capacity) {}

    void reset_message() {
        got_headers = false;
        got_data = false;
        expect_trailers = false;
        fields.clear();
        body.clear();
        trailers.clear();
    }

    // Feed incoming bytes and pop at most one complete HTTP/3 message.
    // Returns true if a complete message was populated into out_fields/out_body/out_trailers.
    result<bool> feed_and_parse(std::span<const std::uint8_t> chunk,
                                std::vector<std::pair<std::string, std::string>>& out_fields,
                                std::vector<std::uint8_t>& out_body,
                                std::vector<std::pair<std::string, std::string>>& out_trailers) {
        if (!chunk.empty()) {
            buf.insert(buf.end(), chunk.begin(), chunk.end());
        }

        while (!buf.empty()) {
            std::size_t pos = 0;
            std::uint64_t ftype = 0;
            std::uint64_t flen = 0;
            if (!http3::decode_varint(buf, pos, ftype) || !http3::decode_varint(buf, pos, flen)) {
                return result<bool>::ok(false);
            }
            if (flen > limits.max_body_bytes) {
                return result<bool>::err(error_code::message_too_large,
                                         "HTTP/3 frame exceeds limit");
            }
            if (pos + flen > buf.size()) {
                return result<bool>::ok(false);
            }
            const auto payload =
                std::span<const std::uint8_t>(buf.data() + pos, static_cast<std::size_t>(flen));
            const std::size_t frame_end = pos + static_cast<std::size_t>(flen);

            if (ftype == static_cast<std::uint64_t>(http3::h3_frame_type::settings)) {
                std::size_t sp = 0;
                while (sp < payload.size()) {
                    std::uint64_t sid = 0;
                    std::uint64_t sval = 0;
                    if (!http3::decode_varint(payload, sp, sid) ||
                        !http3::decode_varint(payload, sp, sval)) {
                        return result<bool>::err(error_code::protocol_violation,
                                                 "malformed HTTP/3 SETTINGS frame");
                    }
                    if (sid == 0x01) {  // SETTINGS_QPACK_MAX_TABLE_CAPACITY
                        const std::size_t cap = std::min<std::size_t>(
                            static_cast<std::size_t>(sval), limits.qpack_max_table_capacity);
                        rx_qpack.set_capacity(cap);
                    } else if (sid == 0x08) {  // RFC 9220 SETTINGS_ENABLE_CONNECT_PROTOCOL
                        peer_connect_protocol_enabled = (sval == 1);
                    } else if (sid == 0x33) {  // RFC 9297 SETTINGS_H3_DATAGRAM
                        peer_h3_datagram_enabled = (sval == 1);
                    }
                }
                buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(frame_end));
                continue;
            }

            if (ftype == static_cast<std::uint64_t>(http3::h3_frame_type::priority_update)) {
                std::uint64_t prio_sid = 0;
                http::http_priority prio{};
                if (http3::decode_h3_priority_update(payload, prio_sid, prio)) {
                    last_priority_update = prio;
                }
                buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(frame_end));
                continue;
            }

            if (ftype == static_cast<std::uint64_t>(http3::h3_frame_type::qpack_encoder)) {
                auto ar = rx_qpack.apply_encoder_stream(payload);
                buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(frame_end));
                if (ar.is_err())
                    return result<bool>::err(ar.error());
                continue;
            }

            if (ftype == static_cast<std::uint64_t>(http3::h3_frame_type::headers)) {
                auto dec =
                    (rx_qpack.capacity() > 0)
                        ? rx_qpack.decode_field_section(payload, limits.max_field_section_size)
                        : http3::decode_qpack_fields(payload, limits.max_field_section_size);
                buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(frame_end));
                if (dec.is_err())
                    return result<bool>::err(dec.error());

                if (!got_headers) {
                    fields = std::move(dec.value());
                    got_headers = true;
                    expect_trailers = false;
                    for (const auto& [k, v] : fields) {
                        if (http::iequals_ascii(k, "trailer") && !v.empty()) {
                            expect_trailers = true;
                            break;
                        }
                    }
                } else {
                    trailers = std::move(dec.value());
                    out_fields = std::move(fields);
                    out_body = std::move(body);
                    out_trailers = std::move(trailers);
                    reset_message();
                    return result<bool>::ok(true);
                }
                continue;
            }

            if (ftype == static_cast<std::uint64_t>(http3::h3_frame_type::data)) {
                body.assign(payload.begin(), payload.end());
                got_data = true;
                buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(frame_end));
                if (got_headers && got_data && !expect_trailers) {
                    out_fields = std::move(fields);
                    out_body = std::move(body);
                    out_trailers.clear();
                    reset_message();
                    return result<bool>::ok(true);
                }
                continue;
            }

            // Skip unknown/extension frames per RFC 9114 §9
            buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(frame_end));
        }

        return result<bool>::ok(false);
    }
};

}  // namespace

result<http::http_response> http3_facade::send_request(const client_config& config,
                                                       const http::http_request& request,
                                                       const execution_env* env,
                                                       runtime_metrics* metrics,
                                                       rate_limited_logger* logger) {
    if (config.host.empty() || config.port == 0) {
        return result<http::http_response>::err(
            error_code::invalid_argument, "http3_facade::send_request requires host and port");
    }

    quic_facade::client_config qcfg{};
    qcfg.client_id = config.client_id;
    qcfg.host = config.host;
    qcfg.port = config.port;
    qcfg.security = config.security;
    qcfg.alpn_protocols = {"h3"};
    qcfg.timeout = config.timeout;

    auto cli_res = quic_facade::create_client(qcfg, env, metrics, logger);
    if (cli_res.is_err()) {
        return result<http::http_response>::err(cli_res.error());
    }
    auto cli = std::move(cli_res.value());

    std::mutex mu;
    std::condition_variable cv;
    bool done = false;
    h3_stream_parser parser(config.limits);
    http3::qpack_dynamic_table tx_qpack(config.limits.qpack_max_table_capacity);
    std::optional<http::http_response> got_resp;
    std::optional<error_info> got_err;

    std::weak_ptr<interfaces::i_protocol_client> weak_cli = cli;
    const std::string authority = config.host + ":" + std::to_string(config.port);
    http::http_request wire_req = request;
    if (config.enable_gzip && !wire_req.get_header("accept-encoding").has_value()) {
        wire_req.headers.emplace_back("accept-encoding", "gzip");
    }
    auto wire = http3::encode_h3_settings_frame(config.limits);
    auto req_wire = serialize_h3_request(wire_req, authority, &tx_qpack);
    wire.insert(wire.end(), req_wire.begin(), req_wire.end());

    cli->set_connected_callback([weak_cli, payload = std::move(wire)]() mutable {
        if (auto c = weak_cli.lock()) {
            (void)c->send(std::move(payload));
        }
    });

    cli->set_receive_callback([&](const std::vector<std::uint8_t>& chunk) {
        std::lock_guard<std::mutex> lk(mu);
        if (done)
            return;
        std::vector<std::pair<std::string, std::string>> fields;
        std::vector<std::uint8_t> body;
        std::vector<std::pair<std::string, std::string>> trailers;
        auto pr = parser.feed_and_parse(chunk, fields, body, trailers);
        if (pr.is_err()) {
            got_err = pr.error();
            done = true;
            cv.notify_one();
            return;
        }
        if (pr.value()) {
            http::http_response resp{};
            resp.body = std::move(body);
            resp.trailers = std::move(trailers);
            for (const auto& [k, v] : fields) {
                if (k == ":status") {
                    try {
                        resp.status_code = std::stoi(v);
                    } catch (...) {
                        resp.status_code = 0;
                    }
                } else if (!k.empty() && k[0] != ':') {
                    resp.headers.emplace_back(k, v);
                }
            }
            got_resp = std::move(resp);
            done = true;
            cv.notify_one();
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
        if (config.enable_gzip) {
            const auto ce = got_resp->get_header("content-encoding");
            if (ce.has_value() && http::iequals_ascii(*ce, "gzip")) {
                auto dec = grpc::gzip_decompress(got_resp->body, config.limits.max_body_bytes);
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
    return result<http::http_response>::err(error_code::timed_out, "HTTP/3 request timed out");
}

}  // namespace facade

namespace core {

struct http3_server::impl {
    facade::http3_facade::server_config cfg;
    const execution_env* env{nullptr};
    runtime_metrics* metrics{nullptr};
    rate_limited_logger* logger{nullptr};
    std::shared_ptr<interfaces::i_protocol_server> quic_srv;

    mutable std::mutex route_mu;
    std::vector<std::pair<std::pair<std::string, std::string>, http::http_handler_t>> routes;
    std::vector<std::pair<std::pair<std::string, std::string>, http::http_handler_t>>
        protocol_routes;
    http::http_handler_t default_handler;

    http::http_response dispatch(const http::http_request& req) const {
        std::string path = req.target;
        const auto q = path.find('?');
        if (q != std::string::npos)
            path.resize(q);

        http::http_handler_t matched;
        http::http_handler_t fallback;
        {
            std::lock_guard<std::mutex> lk(route_mu);
            if (req.method == "CONNECT" && !req.protocol.empty()) {
                for (const auto& [key, fn] : protocol_routes) {
                    if ((key.first == "*" || http::iequals_ascii(key.first, req.protocol)) &&
                        key.second == path) {
                        matched = fn;
                        break;
                    }
                }
            }
            if (!matched) {
                for (const auto& [key, fn] : routes) {
                    if ((key.first == "*" || key.first == req.method) && key.second == path) {
                        matched = fn;
                        break;
                    }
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

http3_server::http3_server(config cfg, const execution_env* env, runtime_metrics* metrics,
                           rate_limited_logger* logger)
    : impl_(std::make_unique<impl>()) {
    impl_->cfg = std::move(cfg);
    impl_->env = env;
    impl_->metrics = metrics;
    impl_->logger = logger;
}

http3_server::~http3_server() {
    (void)stop();
    wait_for_stop();
}

void http3_server::route(std::string method, std::string path, handler_t handler) {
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

void http3_server::connect_protocol(std::string protocol, std::string path, handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->route_mu);
    for (auto& [key, fn] : impl_->protocol_routes) {
        if (http::iequals_ascii(key.first, protocol) && key.second == path) {
            fn = std::move(handler);
            return;
        }
    }
    impl_->protocol_routes.emplace_back(std::make_pair(std::move(protocol), std::move(path)),
                                        std::move(handler));
}

void http3_server::set_default_handler(handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->route_mu);
    impl_->default_handler = std::move(handler);
}

void_result http3_server::start(std::uint16_t port) {
    facade::quic_facade::server_config qcfg{};
    qcfg.server_id = impl_->cfg.server_id;
    qcfg.bind_address = impl_->cfg.bind_address;
    qcfg.port = (port != 0) ? port : impl_->cfg.port;
    qcfg.security = impl_->cfg.security;
    qcfg.alpn_protocols = {"h3"};
    qcfg.max_connections = impl_->cfg.max_connections;

    auto srv_res =
        facade::quic_facade::create_server(qcfg, impl_->env, impl_->metrics, impl_->logger);
    if (srv_res.is_err()) {
        return void_result::err(srv_res.error());
    }
    impl_->quic_srv = std::move(srv_res.value());

    auto* self_impl = impl_.get();
    const auto limits = impl_->cfg.limits;
    impl_->quic_srv->set_connection_callback(
        [self_impl, limits](std::shared_ptr<interfaces::i_session> sess) {
            struct conn_h3_state {
                facade::h3_stream_parser parser;
                http3::qpack_dynamic_table tx_qpack;
                bool sent_settings{false};
                explicit conn_h3_state(http3::h3_limits lim)
                    : parser(lim), tx_qpack(lim.qpack_max_table_capacity) {}
            };
            auto st = std::make_shared<conn_h3_state>(limits);
            sess->set_receive_callback([self_impl, sess, st,
                                        limits](const std::vector<std::uint8_t>& chunk) {
                std::span<const std::uint8_t> pending(chunk);
                for (;;) {
                    std::vector<std::pair<std::string, std::string>> fields;
                    std::vector<std::uint8_t> body;
                    std::vector<std::pair<std::string, std::string>> trailers;
                    auto pr = st->parser.feed_and_parse(pending, fields, body, trailers);
                    pending = {};
                    if (pr.is_err()) {
                        sess->close();
                        return;
                    }
                    if (!pr.value())
                        return;

                    http::http_request req{};
                    req.version = "HTTP/3";
                    req.body = std::move(body);
                    req.trailers = std::move(trailers);
                    for (const auto& [k, v] : fields) {
                        if (k == ":method")
                            req.method = v;
                        else if (k == ":protocol")
                            req.protocol = v;
                        else if (k == ":path")
                            req.target = v;
                        else if (k == ":authority")
                            req.headers.emplace_back("host", v);
                        else if (!k.empty() && k[0] != ':')
                            req.headers.emplace_back(k, v);
                    }
                    if (self_impl->cfg.enable_gzip_compression) {
                        const auto ce = req.get_header("content-encoding");
                        if (ce.has_value() && http::iequals_ascii(*ce, "gzip")) {
                            auto dec = grpc::gzip_decompress(req.body, limits.max_body_bytes);
                            if (dec.is_err()) {
                                http::http_response bad{};
                                bad.status_code = 400;
                                bad.reason = "Bad Request";
                                std::vector<std::uint8_t> wire;
                                if (!st->sent_settings) {
                                    wire = http3::encode_h3_settings_frame(limits);
                                    st->sent_settings = true;
                                }
                                auto resp_wire = facade::serialize_h3_response(bad, &st->tx_qpack);
                                wire.insert(wire.end(), resp_wire.begin(), resp_wire.end());
                                (void)sess->send(std::move(wire));
                                return;
                            }
                            req.body = std::move(dec.value());
                        }
                    }
                    const auto ae = req.get_header("accept-encoding");
                    const bool client_accepts_gzip = self_impl->cfg.enable_gzip_compression &&
                                                     ae.has_value() &&
                                                     (ae->find("gzip") != std::string::npos ||
                                                      ae->find("GZIP") != std::string::npos);
                    auto resp = self_impl->dispatch(req);
                    if (client_accepts_gzip && resp.body.size() >= self_impl->cfg.gzip_min_bytes &&
                        !resp.get_header("content-encoding").has_value()) {
                        auto gz = grpc::gzip_compress(resp.body);
                        if (gz.size() < resp.body.size()) {
                            resp.body = std::move(gz);
                            resp.headers.emplace_back("content-encoding", "gzip");
                            if (!resp.get_header("vary").has_value()) {
                                resp.headers.emplace_back("vary", "accept-encoding");
                            }
                        }
                    }
                    std::vector<std::uint8_t> wire;
                    if (!st->sent_settings) {
                        wire = http3::encode_h3_settings_frame(limits);
                        st->sent_settings = true;
                    }
                    auto resp_wire = facade::serialize_h3_response(resp, &st->tx_qpack);
                    wire.insert(wire.end(), resp_wire.begin(), resp_wire.end());
                    (void)sess->send(std::move(wire));
                }
            });
        });

    return impl_->quic_srv->start(qcfg.port);
}

void_result http3_server::stop() {
    if (!impl_->quic_srv)
        return kcenon::network::ok();
    return impl_->quic_srv->stop();
}

bool http3_server::is_running() const noexcept {
    return impl_->quic_srv && impl_->quic_srv->is_running();
}

void http3_server::wait_for_stop() {
    if (impl_->quic_srv)
        impl_->quic_srv->wait_for_stop();
}

void_result http3_server::try_wait_for_stop() {
    if (!impl_->quic_srv)
        return kcenon::network::ok();
    return impl_->quic_srv->try_wait_for_stop();
}

bool http3_server::try_wait_for_stop(std::chrono::milliseconds timeout) {
    if (!impl_->quic_srv)
        return true;
    return impl_->quic_srv->try_wait_for_stop(timeout);
}

std::uint16_t http3_server::bound_port() const noexcept {
    return impl_->quic_srv ? impl_->quic_srv->bound_port() : 0;
}

std::size_t http3_server::connection_count() const noexcept {
    return impl_->quic_srv ? impl_->quic_srv->connection_count() : 0;
}

struct http3_client::impl {
    facade::http3_facade::client_config cfg;
    const execution_env* env{nullptr};
    runtime_metrics* metrics{nullptr};
    rate_limited_logger* logger{nullptr};

    std::mutex req_mu;  // Serializes requests on persistent QUIC default stream
    std::mutex state_mu;
    std::condition_variable cv;
    bool connected{false};
    bool connect_failed{false};
    error_info last_err{error_code::ok, ""};
    std::string authority;
    std::shared_ptr<interfaces::i_protocol_client> quic_cli;

    facade::h3_stream_parser parser{};
    http3::qpack_dynamic_table tx_qpack{4096};
    bool sent_settings{false};
    bool resp_ready{false};
    std::optional<http::http_response> resp;
};

http3_client::http3_client(config cfg, const execution_env* env, runtime_metrics* metrics,
                           rate_limited_logger* logger)
    : impl_(std::make_unique<impl>()) {
    impl_->cfg = std::move(cfg);
    impl_->env = env;
    impl_->metrics = metrics;
    impl_->logger = logger;
}

http3_client::~http3_client() {
    (void)disconnect();
}

void_result http3_client::connect(const std::string& host, std::uint16_t port) {
    if (host.empty() || port == 0) {
        return void_result::err(error_code::invalid_argument,
                                "http3_client requires host and port");
    }
    (void)disconnect();

    facade::quic_facade::client_config qcfg{};
    qcfg.client_id = impl_->cfg.client_id;
    qcfg.host = host;
    qcfg.port = port;
    qcfg.security = impl_->cfg.security;
    qcfg.alpn_protocols = {"h3"};
    qcfg.timeout = impl_->cfg.timeout;

    auto cli_res =
        facade::quic_facade::create_client(qcfg, impl_->env, impl_->metrics, impl_->logger);
    if (cli_res.is_err())
        return void_result::err(cli_res.error());

    auto cli = std::move(cli_res.value());
    auto* self_impl = impl_.get();
    {
        std::lock_guard<std::mutex> lk(impl_->state_mu);
        impl_->connected = false;
        impl_->connect_failed = false;
        impl_->authority = host + ":" + std::to_string(port);
        impl_->quic_cli = cli;
        impl_->parser = facade::h3_stream_parser(impl_->cfg.limits);
        impl_->tx_qpack = http3::qpack_dynamic_table(impl_->cfg.limits.qpack_max_table_capacity);
        impl_->sent_settings = false;
        impl_->resp_ready = false;
        impl_->resp.reset();
    }

    cli->set_connected_callback([self_impl]() {
        {
            std::lock_guard<std::mutex> lk(self_impl->state_mu);
            self_impl->connected = true;
        }
        self_impl->cv.notify_all();
    });

    cli->set_receive_callback([self_impl](const std::vector<std::uint8_t>& chunk) {
        std::lock_guard<std::mutex> lk(self_impl->state_mu);
        std::vector<std::pair<std::string, std::string>> fields;
        std::vector<std::uint8_t> body;
        std::vector<std::pair<std::string, std::string>> trailers;
        auto pr = self_impl->parser.feed_and_parse(chunk, fields, body, trailers);
        if (pr.is_err()) {
            self_impl->last_err = pr.error();
            self_impl->resp_ready = true;
            self_impl->cv.notify_all();
            return;
        }
        if (pr.value()) {
            http::http_response r{};
            r.body = std::move(body);
            r.trailers = std::move(trailers);
            for (const auto& [k, v] : fields) {
                if (k == ":status") {
                    try {
                        r.status_code = std::stoi(v);
                    } catch (...) {
                        r.status_code = 0;
                    }
                } else if (!k.empty() && k[0] != ':') {
                    r.headers.emplace_back(k, v);
                }
            }
            self_impl->resp = std::move(r);
            self_impl->resp_ready = true;
            self_impl->cv.notify_all();
        }
    });

    cli->set_error_callback([self_impl](const error_info& err) {
        {
            std::lock_guard<std::mutex> lk(self_impl->state_mu);
            self_impl->connect_failed = true;
            self_impl->last_err = err;
            self_impl->resp_ready = true;
        }
        self_impl->cv.notify_all();
    });

    if (auto sr = cli->start(host, port); sr.is_err())
        return sr;

    const auto timeout =
        (impl_->cfg.timeout.count() > 0) ? impl_->cfg.timeout : std::chrono::milliseconds(30000);
    std::unique_lock<std::mutex> lk(impl_->state_mu);
    const bool ready = impl_->cv.wait_for(
        lk, timeout, [&]() { return impl_->connected || impl_->connect_failed; });
    if (!ready) {
        lk.unlock();
        (void)disconnect();
        return void_result::err(error_code::timed_out, "HTTP/3 connect timed out");
    }
    if (impl_->connect_failed) {
        const auto err = impl_->last_err;
        lk.unlock();
        (void)disconnect();
        return void_result::err(err);
    }
    return kcenon::network::ok();
}

void_result http3_client::disconnect() {
    std::shared_ptr<interfaces::i_protocol_client> cli;
    {
        std::lock_guard<std::mutex> lk(impl_->state_mu);
        cli = std::move(impl_->quic_cli);
        impl_->connected = false;
        impl_->resp_ready = true;
    }
    impl_->cv.notify_all();
    if (cli) {
        (void)cli->stop();
        cli->wait_for_stop();
    }
    return kcenon::network::ok();
}

bool http3_client::is_connected() const noexcept {
    std::lock_guard<std::mutex> lk(impl_->state_mu);
    return impl_->connected && impl_->quic_cli && impl_->quic_cli->is_connected();
}

result<http::http_response> http3_client::send(const http::http_request& request) {
    std::lock_guard<std::mutex> rlk(impl_->req_mu);
    std::shared_ptr<interfaces::i_protocol_client> cli;
    std::string auth;
    {
        std::lock_guard<std::mutex> lk(impl_->state_mu);
        if (!impl_->connected || !impl_->quic_cli) {
            return result<http::http_response>::err(error_code::not_connected,
                                                    "http3_client is not connected");
        }
        impl_->resp_ready = false;
        impl_->resp.reset();
        cli = impl_->quic_cli;
        auth = impl_->authority;
    }

    std::vector<std::uint8_t> wire;
    {
        std::lock_guard<std::mutex> lk(impl_->state_mu);
        if (!impl_->sent_settings) {
            wire = http3::encode_h3_settings_frame(impl_->cfg.limits);
            impl_->sent_settings = true;
        }
        http::http_request wire_req = request;
        if (impl_->cfg.enable_gzip && !wire_req.get_header("accept-encoding").has_value()) {
            wire_req.headers.emplace_back("accept-encoding", "gzip");
        }
        auto req_wire = facade::serialize_h3_request(wire_req, auth, &impl_->tx_qpack);
        wire.insert(wire.end(), req_wire.begin(), req_wire.end());
    }
    if (auto wr = cli->send(std::move(wire)); wr.is_err()) {
        return result<http::http_response>::err(wr.error());
    }

    const auto timeout =
        (impl_->cfg.timeout.count() > 0) ? impl_->cfg.timeout : std::chrono::milliseconds(30000);
    std::unique_lock<std::mutex> lk(impl_->state_mu);
    if (!impl_->cv.wait_for(lk, timeout, [&]() { return impl_->resp_ready; })) {
        return result<http::http_response>::err(error_code::timed_out, "HTTP/3 request timed out");
    }
    if (impl_->resp.has_value()) {
        if (impl_->cfg.enable_gzip) {
            const auto ce = impl_->resp->get_header("content-encoding");
            if (ce.has_value() && http::iequals_ascii(*ce, "gzip")) {
                auto dec =
                    grpc::gzip_decompress(impl_->resp->body, impl_->cfg.limits.max_body_bytes);
                if (dec.is_err()) {
                    return result<http::http_response>::err(dec.error());
                }
                impl_->resp->body = std::move(dec.value());
            }
        }
        return result<http::http_response>::ok(std::move(*impl_->resp));
    }
    return result<http::http_response>::err(impl_->last_err);
}

result<http::http_response> http3_client::get(
    const std::string& target, const std::vector<std::pair<std::string, std::string>>& headers) {
    http::http_request req{};
    req.method = "GET";
    req.target = target;
    req.headers = headers;
    return send(req);
}

result<http::http_response> http3_client::post(
    const std::string& target, const std::vector<std::uint8_t>& body,
    const std::vector<std::pair<std::string, std::string>>& headers) {
    http::http_request req{};
    req.method = "POST";
    req.target = target;
    req.headers = headers;
    req.body = body;
    return send(req);
}

result<http::http_response> http3_client::extended_connect(
    const std::string& protocol, const std::string& target, const std::vector<std::uint8_t>& body,
    const std::vector<std::pair<std::string, std::string>>& headers) {
    http::http_request req{};
    req.method = "CONNECT";
    req.protocol = protocol;
    req.target = target;
    req.headers = headers;
    req.body = body;
    return send(req);
}

std::uint64_t http3_client::qpack_tx_insert_count() const noexcept {
    std::lock_guard<std::mutex> lk(impl_->state_mu);
    return impl_->tx_qpack.insert_count();
}

std::uint64_t http3_client::qpack_rx_insert_count() const noexcept {
    std::lock_guard<std::mutex> lk(impl_->state_mu);
    return impl_->parser.rx_qpack.insert_count();
}

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
