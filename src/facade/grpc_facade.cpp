// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/facade/grpc_facade.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {

namespace {

http::http_request build_grpc_http_request(
    const std::string& full_method, std::vector<std::uint8_t> framed_body,
    const std::vector<std::pair<std::string, std::string>>& metadata,
    std::chrono::milliseconds timeout,
    grpc::grpc_compression comp = grpc::grpc_compression::identity) {
    http::http_request req{};
    req.method = "POST";
    req.target = full_method;
    req.headers.emplace_back("content-type", "application/grpc");
    req.headers.emplace_back("te", "trailers");
    req.headers.emplace_back("grpc-accept-encoding", "identity,gzip");
    if (comp == grpc::grpc_compression::gzip) {
        req.headers.emplace_back("grpc-encoding", "gzip");
    }
    bool has_explicit_timeout = false;
    for (const auto& [k, v] : metadata) {
        if (http::iequals_ascii(k, "grpc-timeout")) {
            has_explicit_timeout = true;
        }
        req.headers.emplace_back(k, v);
    }
    if (!has_explicit_timeout && timeout.count() > 0) {
        req.headers.emplace_back("grpc-timeout", grpc::format_grpc_timeout(timeout));
    }
    req.body = std::move(framed_body);
    return req;
}

result<grpc::grpc_compression> extract_grpc_encoding(
    const std::vector<std::pair<std::string, std::string>>& headers) {
    for (const auto& [k, v] : headers) {
        if (http::iequals_ascii(k, "grpc-encoding")) {
            return grpc::parse_grpc_encoding(v);
        }
    }
    return result<grpc::grpc_compression>::ok(grpc::grpc_compression::identity);
}

bool accepts_gzip_encoding(const std::vector<std::pair<std::string, std::string>>& headers) {
    for (const auto& [k, v] : headers) {
        if (http::iequals_ascii(k, "grpc-accept-encoding")) {
            return v.find("gzip") != std::string::npos;
        }
    }
    return false;
}

// Protobuf wire-format helpers for grpc.health.v1.HealthCheckRequest/Response (zero protobuf dep).
// HealthCheckRequest  { string service = 1; }  -> tag 0x0A, varint len, bytes
// HealthCheckResponse { ServingStatus status = 1; } -> tag 0x08, varint enum
std::vector<std::uint8_t> encode_health_request(const std::string& service) {
    std::vector<std::uint8_t> out;
    if (!service.empty()) {
        out.push_back(0x0A);  // field 1, wire type 2 (length-delimited)
        std::size_t n = service.size();
        while (n >= 0x80) {
            out.push_back(static_cast<std::uint8_t>((n & 0x7F) | 0x80));
            n >>= 7;
        }
        out.push_back(static_cast<std::uint8_t>(n));
        out.insert(out.end(), service.begin(), service.end());
    }
    return out;
}

std::string decode_health_request(std::span<const std::uint8_t> data) {
    std::size_t pos = 0;
    if (data.size() >= 2 && data[0] == 0x0A) {
        pos = 1;
        std::size_t len = 0;
        int shift = 0;
        while (pos < data.size() && shift < 28) {
            const std::uint8_t b = data[pos++];
            len |= static_cast<std::size_t>(b & 0x7F) << shift;
            if ((b & 0x80) == 0)
                break;
            shift += 7;
        }
        if (pos + len <= data.size()) {
            return std::string(reinterpret_cast<const char*>(data.data() + pos), len);
        }
    }
    return {};
}

std::vector<std::uint8_t> encode_health_response(grpc::grpc_health_status st) {
    return {0x08, static_cast<std::uint8_t>(st)};
}

grpc::grpc_health_status decode_health_response(std::span<const std::uint8_t> data) {
    if (data.size() >= 2 && data[0] == 0x08 && data[1] <= 3) {
        return static_cast<grpc::grpc_health_status>(data[1]);
    }
    return grpc::grpc_health_status::unknown;
}

// Protobuf wire helpers for grpc.reflection.v1.ServerReflection (zero protobuf dep).
// ServerReflectionRequest  { string list_services = 7; } -> tag (7<<3)|2 = 0x3A
// ServerReflectionResponse { ListServiceResponse list_services_response = 6; } -> tag (6<<3)|2 =
// 0x32 ListServiceResponse      { repeated ServiceResponse service = 1; } -> tag 0x0A
// ServiceResponse          { string name = 1; } -> tag 0x0A
void append_pb_varint(std::vector<std::uint8_t>& out, std::size_t n) {
    while (n >= 0x80) {
        out.push_back(static_cast<std::uint8_t>((n & 0x7F) | 0x80));
        n >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(n));
}

bool read_pb_varint(std::span<const std::uint8_t> in, std::size_t& pos, std::size_t& val) {
    val = 0;
    int shift = 0;
    while (pos < in.size() && shift < 28) {
        const std::uint8_t b = in[pos++];
        val |= static_cast<std::size_t>(b & 0x7F) << shift;
        if ((b & 0x80) == 0)
            return true;
        shift += 7;
    }
    return false;
}

std::vector<std::uint8_t> encode_reflection_list_request() {
    // Field 7 (list_services) = "*" (length 1)
    return {0x3A, 0x01, '*'};
}

bool is_reflection_list_request(std::span<const std::uint8_t> data) {
    std::size_t pos = 0;
    while (pos < data.size()) {
        std::size_t tag = 0;
        if (!read_pb_varint(data, pos, tag))
            return false;
        const std::size_t wire = tag & 0x07;
        const std::size_t field = tag >> 3;
        if (wire == 2) {
            std::size_t len = 0;
            if (!read_pb_varint(data, pos, len) || pos + len > data.size())
                return false;
            pos += len;
            if (field == 7)
                return true;
        } else if (wire == 0) {
            std::size_t dummy = 0;
            if (!read_pb_varint(data, pos, dummy))
                return false;
        } else {
            return false;
        }
    }
    return false;
}

std::vector<std::uint8_t> encode_reflection_list_response(
    const std::vector<std::string>& services) {
    std::vector<std::uint8_t> list_msg;
    for (const auto& svc : services) {
        std::vector<std::uint8_t> svc_msg;
        svc_msg.push_back(0x0A);  // ServiceResponse.name (field 1)
        append_pb_varint(svc_msg, svc.size());
        svc_msg.insert(svc_msg.end(), svc.begin(), svc.end());

        list_msg.push_back(0x0A);  // ListServiceResponse.service (field 1)
        append_pb_varint(list_msg, svc_msg.size());
        list_msg.insert(list_msg.end(), svc_msg.begin(), svc_msg.end());
    }
    std::vector<std::uint8_t> resp;
    resp.push_back(0x32);  // ServerReflectionResponse.list_services_response (field 6)
    append_pb_varint(resp, list_msg.size());
    resp.insert(resp.end(), list_msg.begin(), list_msg.end());
    return resp;
}

std::vector<std::string> decode_reflection_list_response(std::span<const std::uint8_t> data) {
    std::vector<std::string> out;
    std::size_t pos = 0;
    while (pos < data.size()) {
        std::size_t tag = 0;
        if (!read_pb_varint(data, pos, tag))
            break;
        const std::size_t wire = tag & 0x07;
        const std::size_t field = tag >> 3;
        if (wire != 2)
            break;
        std::size_t len = 0;
        if (!read_pb_varint(data, pos, len) || pos + len > data.size())
            break;
        auto sub = data.subspan(pos, len);
        pos += len;
        if (field == 6) {
            std::size_t lp = 0;
            while (lp < sub.size()) {
                std::size_t ltag = 0;
                if (!read_pb_varint(sub, lp, ltag) || (ltag & 0x07) != 2)
                    break;
                std::size_t llen = 0;
                if (!read_pb_varint(sub, lp, llen) || lp + llen > sub.size())
                    break;
                auto ssub = sub.subspan(lp, llen);
                lp += llen;
                if ((ltag >> 3) == 1) {
                    std::size_t sp = 0;
                    std::size_t stag = 0;
                    std::size_t slen = 0;
                    if (read_pb_varint(ssub, sp, stag) && stag == 0x0A &&
                        read_pb_varint(ssub, sp, slen) && sp + slen <= ssub.size()) {
                        out.emplace_back(reinterpret_cast<const char*>(ssub.data() + sp), slen);
                    }
                }
            }
        }
    }
    return out;
}

std::vector<std::uint8_t> encode_reflection_symbol_request(const std::string& symbol) {
    // ServerReflectionRequest { string file_containing_symbol = 4; } -> tag (4<<3)|2 = 0x22
    std::vector<std::uint8_t> out;
    out.push_back(0x22);
    append_pb_varint(out, symbol.size());
    out.insert(out.end(), symbol.begin(), symbol.end());
    return out;
}

std::optional<std::string> extract_reflection_symbol_request(std::span<const std::uint8_t> data) {
    std::size_t pos = 0;
    while (pos < data.size()) {
        std::size_t tag = 0;
        if (!read_pb_varint(data, pos, tag))
            return std::nullopt;
        const std::size_t wire = tag & 0x07;
        const std::size_t field = tag >> 3;
        if (wire == 2) {
            std::size_t len = 0;
            if (!read_pb_varint(data, pos, len) || pos + len > data.size())
                return std::nullopt;
            auto sub = data.subspan(pos, len);
            pos += len;
            if (field == 4) {
                return std::string(reinterpret_cast<const char*>(sub.data()), sub.size());
            }
        } else if (wire == 0) {
            std::size_t dummy = 0;
            if (!read_pb_varint(data, pos, dummy))
                return std::nullopt;
        } else {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

// Minimal google.protobuf.FileDescriptorProto wire encoding for reflection file_containing_symbol:
// FileDescriptorProto { string name = 1; repeated ServiceDescriptorProto service = 6; }
// ServiceDescriptorProto { string name = 1; repeated MethodDescriptorProto method = 2; }
// MethodDescriptorProto { string name = 1; }
// Wrapped in ServerReflectionResponse.file_descriptor_response (field 4, tag 0x22) ->
// FileDescriptorResponse.file_descriptor_proto (field 1, tag 0x0A).
std::vector<std::uint8_t> encode_reflection_descriptor_response(
    const std::string& service_name, const std::vector<std::string>& methods) {
    std::vector<std::uint8_t> svc_proto;
    svc_proto.push_back(0x0A);  // ServiceDescriptorProto.name (field 1)
    append_pb_varint(svc_proto, service_name.size());
    svc_proto.insert(svc_proto.end(), service_name.begin(), service_name.end());
    for (const auto& m : methods) {
        std::vector<std::uint8_t> m_proto;
        m_proto.push_back(0x0A);  // MethodDescriptorProto.name (field 1)
        append_pb_varint(m_proto, m.size());
        m_proto.insert(m_proto.end(), m.begin(), m.end());

        svc_proto.push_back(0x12);  // ServiceDescriptorProto.method (field 2)
        append_pb_varint(svc_proto, m_proto.size());
        svc_proto.insert(svc_proto.end(), m_proto.begin(), m_proto.end());
    }

    std::vector<std::uint8_t> fd_proto;
    const std::string fname = service_name + ".proto";
    fd_proto.push_back(0x0A);  // FileDescriptorProto.name (field 1)
    append_pb_varint(fd_proto, fname.size());
    fd_proto.insert(fd_proto.end(), fname.begin(), fname.end());
    fd_proto.push_back(0x32);  // FileDescriptorProto.service (field 6)
    append_pb_varint(fd_proto, svc_proto.size());
    fd_proto.insert(fd_proto.end(), svc_proto.begin(), svc_proto.end());

    std::vector<std::uint8_t> fdr;
    fdr.push_back(0x0A);  // FileDescriptorResponse.file_descriptor_proto (field 1)
    append_pb_varint(fdr, fd_proto.size());
    fdr.insert(fdr.end(), fd_proto.begin(), fd_proto.end());

    std::vector<std::uint8_t> resp;
    resp.push_back(0x22);  // ServerReflectionResponse.file_descriptor_response (field 4)
    append_pb_varint(resp, fdr.size());
    resp.insert(resp.end(), fdr.begin(), fdr.end());
    return resp;
}

std::vector<std::string> decode_reflection_descriptor_methods(std::span<const std::uint8_t> data) {
    std::vector<std::string> methods;
    auto scan_len_field = [](std::span<const std::uint8_t> buf, std::size_t target_field,
                             const auto& fn) {
        std::size_t pos = 0;
        while (pos < buf.size()) {
            std::size_t tag = 0;
            if (!read_pb_varint(buf, pos, tag))
                break;
            const std::size_t wire = tag & 0x07;
            const std::size_t field = tag >> 3;
            if (wire == 2) {
                std::size_t len = 0;
                if (!read_pb_varint(buf, pos, len) || pos + len > buf.size())
                    break;
                auto sub = buf.subspan(pos, len);
                pos += len;
                if (field == target_field)
                    fn(sub);
            } else if (wire == 0) {
                std::size_t dummy = 0;
                if (!read_pb_varint(buf, pos, dummy))
                    break;
            } else {
                break;
            }
        }
    };
    scan_len_field(data, 4, [&](std::span<const std::uint8_t> fdr) {
        scan_len_field(fdr, 1, [&](std::span<const std::uint8_t> fd_proto) {
            scan_len_field(fd_proto, 6, [&](std::span<const std::uint8_t> svc_proto) {
                scan_len_field(svc_proto, 2, [&](std::span<const std::uint8_t> m_proto) {
                    scan_len_field(m_proto, 1, [&](std::span<const std::uint8_t> m_name) {
                        methods.emplace_back(reinterpret_cast<const char*>(m_name.data()),
                                             m_name.size());
                    });
                });
            });
        });
    });
    return methods;
}

void extract_grpc_status(const http2::h2_response& h2r, grpc::grpc_status& out_status) {
    out_status.code = grpc::grpc_status_code::ok;
    out_status.message.clear();
    auto scan = [&](const std::vector<std::pair<std::string, std::string>>& hdrs) {
        for (const auto& [k, v] : hdrs) {
            if (http::iequals_ascii(k, "grpc-status")) {
                try {
                    out_status.code = static_cast<grpc::grpc_status_code>(std::stoul(v));
                } catch (...) {
                    out_status.code = grpc::grpc_status_code::unknown;
                }
            } else if (http::iequals_ascii(k, "grpc-message")) {
                out_status.message = v;
            }
        }
    };
    scan(h2r.resp.headers);
    scan(h2r.trailers);
}

void append_grpc_trailers(http2::h2_response& h2resp, const grpc::grpc_status& st) {
    h2resp.trailers.emplace_back("grpc-status",
                                 std::to_string(static_cast<std::uint32_t>(st.code)));
    if (!st.message.empty()) {
        h2resp.trailers.emplace_back("grpc-message", st.message);
    }
}

}  // namespace

namespace facade {

result<grpc::grpc_response> grpc_facade::call_unary(
    const client_config& config, const std::string& full_method,
    const std::vector<std::uint8_t>& payload,
    const std::vector<std::pair<std::string, std::string>>& metadata, const execution_env* env,
    runtime_metrics* metrics, rate_limited_logger* logger) {
    if (full_method.empty() || full_method.front() != '/') {
        return result<grpc::grpc_response>::err(error_code::invalid_argument,
                                                "gRPC full_method must start with '/'");
    }
    const bool use_gzip = (config.compression == grpc::grpc_compression::gzip);
    auto framed =
        grpc::encode_grpc_frame(std::span<const std::uint8_t>(payload.data(), payload.size()),
                                config.max_message_bytes, use_gzip);
    if (framed.is_err()) {
        return result<grpc::grpc_response>::err(framed.error());
    }

    http2_facade::client_config h2cfg{};
    h2cfg.client_id = config.client_id;
    h2cfg.host = config.host;
    h2cfg.port = config.port;
    h2cfg.security = config.security;
    h2cfg.timeout = config.timeout;
    h2cfg.limits = config.h2_limits;

    auto req = build_grpc_http_request(full_method, std::move(framed.value()), metadata,
                                       config.timeout, config.compression);
    auto h2res = http2_facade::send_request(h2cfg, req, env, metrics, logger);
    if (h2res.is_err()) {
        return result<grpc::grpc_response>::err(h2res.error());
    }

    const auto& h2r = h2res.value();
    grpc::grpc_response out{};
    out.metadata = h2r.resp.headers;
    out.trailers = h2r.trailers;
    extract_grpc_status(h2r, out.status);

    auto resp_enc = extract_grpc_encoding(h2r.resp.headers);
    if (resp_enc.is_err()) {
        return result<grpc::grpc_response>::err(resp_enc.error());
    }
    if (!h2r.resp.body.empty()) {
        auto dec = grpc::decode_grpc_frame(
            std::span<const std::uint8_t>(h2r.resp.body.data(), h2r.resp.body.size()),
            config.max_message_bytes, resp_enc.value());
        if (dec.is_err()) {
            return result<grpc::grpc_response>::err(dec.error());
        }
        out.payload = std::move(dec.value());
    }
    return result<grpc::grpc_response>::ok(std::move(out));
}

}  // namespace facade

namespace core {

struct grpc_server::impl {
    facade::grpc_facade::server_config cfg;
    std::unique_ptr<http2_server> h2;
    mutable std::mutex mu;
    std::unordered_map<std::string, grpc::unary_handler_t> unary_handlers;
    std::unordered_map<std::string, grpc::server_streaming_handler_t> server_stream_handlers;
    std::unordered_map<std::string, grpc::client_streaming_handler_t> client_stream_handlers;
    std::unordered_map<std::string, grpc::bidi_streaming_handler_t> bidi_stream_handlers;
    std::vector<grpc::interceptor_t> interceptors;
    std::unordered_map<std::string, grpc::grpc_health_status> health_map;
    std::unordered_map<std::string, std::vector<grpc::grpc_health_status>> health_history;
};

grpc_server::grpc_server(config cfg, const execution_env* env, runtime_metrics* metrics,
                         rate_limited_logger* logger)
    : impl_(std::make_unique<impl>()) {
    impl_->cfg = std::move(cfg);
    facade::http2_facade::server_config h2cfg{};
    h2cfg.server_id = impl_->cfg.server_id;
    h2cfg.bind_address = impl_->cfg.bind_address;
    h2cfg.port = impl_->cfg.port;
    h2cfg.security = impl_->cfg.security;
    h2cfg.max_connections = impl_->cfg.max_connections;
    h2cfg.limits = impl_->cfg.h2_limits;
    impl_->h2 = std::make_unique<http2_server>(std::move(h2cfg), env, metrics, logger);
}

grpc_server::~grpc_server() {
    (void)stop();
    wait_for_stop();
}

void grpc_server::register_unary(std::string full_method, grpc::unary_handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->mu);
    impl_->unary_handlers[std::move(full_method)] = std::move(handler);
}

void grpc_server::register_server_streaming(std::string full_method,
                                            grpc::server_streaming_handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->mu);
    impl_->server_stream_handlers[std::move(full_method)] = std::move(handler);
}

void grpc_server::register_client_streaming(std::string full_method,
                                            grpc::client_streaming_handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->mu);
    impl_->client_stream_handlers[std::move(full_method)] = std::move(handler);
}

void grpc_server::register_bidi_streaming(std::string full_method,
                                          grpc::bidi_streaming_handler_t handler) {
    std::lock_guard<std::mutex> lk(impl_->mu);
    impl_->bidi_stream_handlers[std::move(full_method)] = std::move(handler);
}

void grpc_server::add_interceptor(grpc::interceptor_t interceptor) {
    std::lock_guard<std::mutex> lk(impl_->mu);
    impl_->interceptors.push_back(std::move(interceptor));
}

void grpc_server::enable_health_service() {
    auto* self_impl = impl_.get();
    {
        std::lock_guard<std::mutex> lk(self_impl->mu);
        if (self_impl->health_map.find("") == self_impl->health_map.end()) {
            self_impl->health_map[""] = grpc::grpc_health_status::serving;
            self_impl->health_history[""] = {grpc::grpc_health_status::serving};
        }
    }
    register_unary("/grpc.health.v1.Health/Check", [self_impl](const grpc::grpc_request& req) {
        const std::string svc = decode_health_request(
            std::span<const std::uint8_t>(req.payload.data(), req.payload.size()));
        grpc::grpc_response resp{};
        std::lock_guard<std::mutex> lk(self_impl->mu);
        auto it = self_impl->health_map.find(svc);
        if (it == self_impl->health_map.end()) {
            resp.status = {grpc::grpc_status_code::not_found, "unknown service: " + svc};
            resp.payload = encode_health_response(grpc::grpc_health_status::service_unknown);
        } else {
            resp.status = {grpc::grpc_status_code::ok, ""};
            resp.payload = encode_health_response(it->second);
        }
        return resp;
    });
    register_server_streaming(
        "/grpc.health.v1.Health/Watch", [self_impl](const grpc::grpc_request& req) {
            const std::string svc = decode_health_request(
                std::span<const std::uint8_t>(req.payload.data(), req.payload.size()));
            grpc::grpc_stream_response resp{};
            resp.status = {grpc::grpc_status_code::ok, ""};
            std::lock_guard<std::mutex> lk(self_impl->mu);
            auto hit = self_impl->health_history.find(svc);
            if (hit != self_impl->health_history.end() && !hit->second.empty()) {
                for (const auto st : hit->second) {
                    resp.messages.push_back(encode_health_response(st));
                }
            } else {
                auto it = self_impl->health_map.find(svc);
                const auto st = (it == self_impl->health_map.end())
                                    ? grpc::grpc_health_status::service_unknown
                                    : it->second;
                resp.messages.push_back(encode_health_response(st));
            }
            return resp;
        });
}

void grpc_server::set_service_health(std::string service_name, grpc::grpc_health_status status) {
    std::lock_guard<std::mutex> lk(impl_->mu);
    impl_->health_map[service_name] = status;
    auto& hist = impl_->health_history[std::move(service_name)];
    if (hist.empty() || hist.back() != status) {
        hist.push_back(status);
        if (hist.size() > 32)
            hist.erase(hist.begin());
    }
}

std::vector<std::string> grpc_server::list_registered_services() const {
    std::set<std::string> services;
    auto add_method = [&](const std::string& full_method) {
        if (full_method.size() < 3 || full_method.front() != '/')
            return;
        const auto slash = full_method.find('/', 1);
        if (slash != std::string::npos && slash > 1) {
            services.insert(full_method.substr(1, slash - 1));
        }
    };
    std::lock_guard<std::mutex> lk(impl_->mu);
    for (const auto& [m, _] : impl_->unary_handlers)
        add_method(m);
    for (const auto& [m, _] : impl_->server_stream_handlers)
        add_method(m);
    for (const auto& [m, _] : impl_->client_stream_handlers)
        add_method(m);
    for (const auto& [m, _] : impl_->bidi_stream_handlers)
        add_method(m);
    return std::vector<std::string>(services.begin(), services.end());
}

std::vector<std::string> grpc_server::list_service_methods(const std::string& service_name) const {
    std::set<std::string> methods;
    const std::string prefix = "/" + service_name + "/";
    auto add_method = [&](const std::string& full_method) {
        if (full_method.rfind(prefix, 0) == 0 && full_method.size() > prefix.size()) {
            methods.insert(full_method.substr(prefix.size()));
        }
    };
    std::lock_guard<std::mutex> lk(impl_->mu);
    for (const auto& [m, _] : impl_->unary_handlers)
        add_method(m);
    for (const auto& [m, _] : impl_->server_stream_handlers)
        add_method(m);
    for (const auto& [m, _] : impl_->client_stream_handlers)
        add_method(m);
    for (const auto& [m, _] : impl_->bidi_stream_handlers)
        add_method(m);
    return std::vector<std::string>(methods.begin(), methods.end());
}

void grpc_server::enable_reflection_service() {
    auto* self = this;
    auto handler = [self](const grpc::grpc_stream_request& sreq) {
        grpc::grpc_stream_response resp{};
        resp.status = {grpc::grpc_status_code::ok, ""};
        for (const auto& msg : sreq.messages) {
            const auto span = std::span<const std::uint8_t>(msg.data(), msg.size());
            if (is_reflection_list_request(span)) {
                resp.messages.push_back(
                    encode_reflection_list_response(self->list_registered_services()));
            } else if (auto sym = extract_reflection_symbol_request(span); sym.has_value()) {
                auto methods = self->list_service_methods(*sym);
                if (!methods.empty()) {
                    resp.messages.push_back(encode_reflection_descriptor_response(*sym, methods));
                } else {
                    resp.status = {grpc::grpc_status_code::not_found, "symbol not found: " + *sym};
                }
            }
        }
        return resp;
    };
    register_bidi_streaming("/grpc.reflection.v1.ServerReflection/ServerReflectionInfo", handler);
    register_bidi_streaming("/grpc.reflection.v1alpha.ServerReflection/ServerReflectionInfo",
                            std::move(handler));
}

void_result grpc_server::start(std::uint16_t port) {
    auto* self_impl = impl_.get();
    const std::size_t max_msg = impl_->cfg.max_message_bytes;
    const std::size_t max_cnt = impl_->cfg.max_messages_per_stream;

    impl_->h2->set_default_handler([self_impl, max_msg, max_cnt](const http2::h2_request& h2req) {
        http2::h2_response h2resp{};
        h2resp.stream_id = h2req.stream_id;
        h2resp.resp.status_code = 200;
        h2resp.resp.set_header("content-type", "application/grpc");
        h2resp.resp.set_header("grpc-accept-encoding", self_impl->cfg.enable_gzip_compression
                                                           ? "identity,gzip"
                                                           : "identity");

        auto req_enc_res = extract_grpc_encoding(h2req.req.headers);
        if (req_enc_res.is_err() || (req_enc_res.value() == grpc::grpc_compression::gzip &&
                                     !self_impl->cfg.enable_gzip_compression)) {
            append_grpc_trailers(h2resp, grpc::grpc_status{grpc::grpc_status_code::unimplemented,
                                                           "unsupported grpc-encoding"});
            return h2resp;
        }
        const grpc::grpc_compression req_encoding = req_enc_res.value();
        const bool resp_gzip = self_impl->cfg.enable_gzip_compression &&
                               req_encoding == grpc::grpc_compression::gzip &&
                               accepts_gzip_encoding(h2req.req.headers);
        if (resp_gzip) {
            h2resp.resp.set_header("grpc-encoding", "gzip");
        }

        std::vector<grpc::interceptor_t> interceptors;
        grpc::unary_handler_t unary_h;
        grpc::server_streaming_handler_t srv_stream_h;
        grpc::client_streaming_handler_t cli_stream_h;
        grpc::bidi_streaming_handler_t bidi_stream_h;
        {
            std::lock_guard<std::mutex> lk(self_impl->mu);
            interceptors = self_impl->interceptors;
            if (auto it = self_impl->unary_handlers.find(h2req.req.target);
                it != self_impl->unary_handlers.end()) {
                unary_h = it->second;
            } else if (auto it2 = self_impl->server_stream_handlers.find(h2req.req.target);
                       it2 != self_impl->server_stream_handlers.end()) {
                srv_stream_h = it2->second;
            } else if (auto it3 = self_impl->client_stream_handlers.find(h2req.req.target);
                       it3 != self_impl->client_stream_handlers.end()) {
                cli_stream_h = it3->second;
            } else if (auto it4 = self_impl->bidi_stream_handlers.find(h2req.req.target);
                       it4 != self_impl->bidi_stream_handlers.end()) {
                bidi_stream_h = it4->second;
            }
        }

        // Parse & enforce gRPC deadline ("grpc-timeout" header)
        const auto start_tp = std::chrono::steady_clock::now();
        std::optional<std::chrono::nanoseconds> rpc_deadline;
        for (const auto& [k, v] : h2req.req.headers) {
            if (http::iequals_ascii(k, "grpc-timeout")) {
                auto parsed = grpc::parse_grpc_timeout(v);
                if (parsed.is_ok()) {
                    rpc_deadline = parsed.value();
                }
                break;
            }
        }
        if (rpc_deadline.has_value() && rpc_deadline->count() == 0) {
            append_grpc_trailers(
                h2resp,
                grpc::grpc_status{grpc::grpc_status_code::deadline_exceeded, "deadline exceeded"});
            return h2resp;
        }
        auto check_deadline = [&]() -> bool {
            if (!rpc_deadline.has_value())
                return false;
            const auto elapsed = std::chrono::steady_clock::now() - start_tp;
            return elapsed > *rpc_deadline;
        };

        // Run interceptors first (auth / metadata validation)
        for (const auto& ic : interceptors) {
            if (!ic)
                continue;
            try {
                auto st = ic(h2req.req.target, h2req.req.headers);
                if (!st.ok()) {
                    append_grpc_trailers(h2resp, st);
                    return h2resp;
                }
            } catch (...) {
                append_grpc_trailers(h2resp, grpc::grpc_status{grpc::grpc_status_code::internal,
                                                               "interceptor exception"});
                return h2resp;
            }
        }

        if (!unary_h && !srv_stream_h && !cli_stream_h && !bidi_stream_h) {
            append_grpc_trailers(h2resp, grpc::grpc_status{grpc::grpc_status_code::unimplemented,
                                                           "method not registered"});
            return h2resp;
        }

        try {
            if (unary_h || srv_stream_h) {
                grpc::grpc_request greq{};
                greq.full_method = h2req.req.target;
                greq.metadata = h2req.req.headers;
                if (!h2req.req.body.empty()) {
                    auto dec = grpc::decode_grpc_frame(
                        std::span<const std::uint8_t>(h2req.req.body.data(), h2req.req.body.size()),
                        max_msg, req_encoding);
                    if (dec.is_err()) {
                        append_grpc_trailers(
                            h2resp, grpc::grpc_status{grpc::grpc_status_code::invalid_argument,
                                                      dec.error().message});
                        return h2resp;
                    }
                    greq.payload = std::move(dec.value());
                }
                if (unary_h) {
                    auto gresp = unary_h(greq);
                    if (check_deadline()) {
                        append_grpc_trailers(
                            h2resp, grpc::grpc_status{grpc::grpc_status_code::deadline_exceeded,
                                                      "deadline exceeded"});
                        return h2resp;
                    }
                    for (const auto& [k, v] : gresp.metadata)
                        h2resp.resp.headers.emplace_back(k, v);
                    for (const auto& [k, v] : gresp.trailers)
                        h2resp.trailers.emplace_back(k, v);
                    if (gresp.status.ok()) {
                        auto enc =
                            grpc::encode_grpc_frame(std::span<const std::uint8_t>(
                                                        gresp.payload.data(), gresp.payload.size()),
                                                    max_msg, resp_gzip);
                        if (enc.is_ok()) {
                            h2resp.resp.body = std::move(enc.value());
                        } else {
                            gresp.status = {grpc::grpc_status_code::resource_exhausted,
                                            enc.error().message};
                        }
                    }
                    append_grpc_trailers(h2resp, gresp.status);
                    return h2resp;
                }
                auto gsresp = srv_stream_h(greq);
                if (check_deadline()) {
                    append_grpc_trailers(
                        h2resp, grpc::grpc_status{grpc::grpc_status_code::deadline_exceeded,
                                                  "deadline exceeded"});
                    return h2resp;
                }
                for (const auto& [k, v] : gsresp.metadata)
                    h2resp.resp.headers.emplace_back(k, v);
                for (const auto& [k, v] : gsresp.trailers)
                    h2resp.trailers.emplace_back(k, v);
                if (gsresp.status.ok()) {
                    auto enc = grpc::encode_grpc_frames(gsresp.messages, max_msg, resp_gzip);
                    if (enc.is_ok()) {
                        h2resp.resp.body = std::move(enc.value());
                    } else {
                        gsresp.status = {grpc::grpc_status_code::resource_exhausted,
                                         enc.error().message};
                    }
                }
                append_grpc_trailers(h2resp, gsresp.status);
                return h2resp;
            }

            // Client-streaming or Bidi-streaming: decode multiple inbound frames
            grpc::grpc_stream_request sreq{};
            sreq.full_method = h2req.req.target;
            sreq.metadata = h2req.req.headers;
            if (!h2req.req.body.empty()) {
                auto dec = grpc::decode_grpc_frames(
                    std::span<const std::uint8_t>(h2req.req.body.data(), h2req.req.body.size()),
                    max_msg, max_cnt, req_encoding);
                if (dec.is_err()) {
                    append_grpc_trailers(h2resp,
                                         grpc::grpc_status{grpc::grpc_status_code::invalid_argument,
                                                           dec.error().message});
                    return h2resp;
                }
                sreq.messages = std::move(dec.value());
            }

            if (cli_stream_h) {
                auto gresp = cli_stream_h(sreq);
                if (check_deadline()) {
                    append_grpc_trailers(
                        h2resp, grpc::grpc_status{grpc::grpc_status_code::deadline_exceeded,
                                                  "deadline exceeded"});
                    return h2resp;
                }
                for (const auto& [k, v] : gresp.metadata)
                    h2resp.resp.headers.emplace_back(k, v);
                for (const auto& [k, v] : gresp.trailers)
                    h2resp.trailers.emplace_back(k, v);
                if (gresp.status.ok()) {
                    auto enc = grpc::encode_grpc_frame(
                        std::span<const std::uint8_t>(gresp.payload.data(), gresp.payload.size()),
                        max_msg, resp_gzip);
                    if (enc.is_ok()) {
                        h2resp.resp.body = std::move(enc.value());
                    } else {
                        gresp.status = {grpc::grpc_status_code::resource_exhausted,
                                        enc.error().message};
                    }
                }
                append_grpc_trailers(h2resp, gresp.status);
                return h2resp;
            }

            auto gsresp = bidi_stream_h(sreq);
            if (check_deadline()) {
                append_grpc_trailers(h2resp,
                                     grpc::grpc_status{grpc::grpc_status_code::deadline_exceeded,
                                                       "deadline exceeded"});
                return h2resp;
            }
            for (const auto& [k, v] : gsresp.metadata)
                h2resp.resp.headers.emplace_back(k, v);
            for (const auto& [k, v] : gsresp.trailers)
                h2resp.trailers.emplace_back(k, v);
            if (gsresp.status.ok()) {
                auto enc = grpc::encode_grpc_frames(gsresp.messages, max_msg, resp_gzip);
                if (enc.is_ok()) {
                    h2resp.resp.body = std::move(enc.value());
                } else {
                    gsresp.status = {grpc::grpc_status_code::resource_exhausted,
                                     enc.error().message};
                }
            }
            append_grpc_trailers(h2resp, gsresp.status);
            return h2resp;
        } catch (...) {
            append_grpc_trailers(
                h2resp, grpc::grpc_status{grpc::grpc_status_code::internal, "handler exception"});
            return h2resp;
        }
    });

    return impl_->h2->start(port);
}

void_result grpc_server::stop() {
    return impl_->h2->stop();
}
bool grpc_server::is_running() const noexcept {
    return impl_->h2->is_running();
}
void grpc_server::wait_for_stop() {
    impl_->h2->wait_for_stop();
}
void_result grpc_server::try_wait_for_stop() {
    return impl_->h2->try_wait_for_stop();
}
bool grpc_server::try_wait_for_stop(std::chrono::milliseconds timeout) {
    return impl_->h2->try_wait_for_stop(timeout);
}
std::uint16_t grpc_server::bound_port() const noexcept {
    return impl_->h2->bound_port();
}
std::size_t grpc_server::connection_count() const noexcept {
    return impl_->h2->connection_count();
}

struct grpc_client::impl {
    struct channel_slot {
        std::string host;
        std::uint16_t port{0};
        std::shared_ptr<http2_client> h2;
        bool healthy{true};
    };

    facade::grpc_facade::client_config cfg;
    const execution_env* env{nullptr};
    runtime_metrics* metrics{nullptr};
    rate_limited_logger* logger{nullptr};
    mutable std::mutex pool_mu;
    std::vector<channel_slot> channels;
    std::atomic<std::size_t> rr_idx{0};
    std::atomic<grpc::grpc_lb_policy> lb_policy{grpc::grpc_lb_policy::round_robin};

    std::shared_ptr<http2_client> make_h2(const std::string& host, std::uint16_t port) const {
        facade::http2_facade::client_config h2cfg{};
        h2cfg.client_id = cfg.client_id;
        h2cfg.host = host;
        h2cfg.port = port;
        h2cfg.security = cfg.security;
        h2cfg.timeout = cfg.timeout;
        h2cfg.limits = cfg.h2_limits;
        return std::make_shared<http2_client>(std::move(h2cfg), env, metrics, logger);
    }

    result<http2::h2_response> send_rpc(const http::http_request& req) {
        std::vector<channel_slot> snapshot;
        {
            std::lock_guard<std::mutex> lk(pool_mu);
            snapshot = channels;
        }
        if (snapshot.empty()) {
            return result<http2::h2_response>::err(error_code::not_connected,
                                                   "grpc_client is not connected");
        }
        std::vector<std::size_t> order;
        order.reserve(snapshot.size());
        const auto policy = lb_policy.load(std::memory_order_relaxed);
        const std::size_t n = snapshot.size();
        const std::size_t start = (policy == grpc::grpc_lb_policy::pick_first)
                                      ? 0
                                      : (rr_idx.fetch_add(1, std::memory_order_relaxed) % n);
        // Prefer healthy endpoints first; fall back to unhealthy ones if all fail.
        for (std::size_t i = 0; i < n; ++i) {
            const std::size_t idx = (start + i) % n;
            if (snapshot[idx].healthy)
                order.push_back(idx);
        }
        for (std::size_t i = 0; i < n; ++i) {
            const std::size_t idx = (start + i) % n;
            if (!snapshot[idx].healthy)
                order.push_back(idx);
        }

        error_info last_err{error_code::not_connected, "all gRPC endpoints failed"};
        for (std::size_t idx : order) {
            auto& slot = snapshot[idx];
            if (!slot.h2->is_connected() && cfg.auto_reconnect) {
                (void)slot.h2->connect(slot.host, slot.port);
            }
            auto res = slot.h2->send(req);
            if (res.is_ok()) {
                return res;
            }
            last_err = res.error();
            if (cfg.auto_reconnect) {
                if (slot.h2->connect(slot.host, slot.port).is_ok()) {
                    auto retry = slot.h2->send(req);
                    if (retry.is_ok())
                        return retry;
                    last_err = retry.error();
                }
            }
        }
        return result<http2::h2_response>::err(last_err);
    }
};

grpc_client::grpc_client(config cfg, const execution_env* env, runtime_metrics* metrics,
                         rate_limited_logger* logger)
    : impl_(std::make_unique<impl>()) {
    impl_->cfg = std::move(cfg);
    impl_->lb_policy.store(impl_->cfg.lb_policy, std::memory_order_relaxed);
    impl_->env = env;
    impl_->metrics = metrics;
    impl_->logger = logger;
}

grpc_client::~grpc_client() {
    (void)disconnect();
}

void_result grpc_client::connect(const std::string& host, std::uint16_t port) {
    return connect_endpoints({{host, port}});
}

void_result grpc_client::connect_endpoints(
    std::vector<std::pair<std::string, std::uint16_t>> endpoints) {
    if (endpoints.empty()) {
        return void_result::err(error_code::invalid_argument, "grpc_client requires endpoints");
    }
    (void)disconnect();
    std::lock_guard<std::mutex> lk(impl_->pool_mu);
    std::size_t ok_count = 0;
    error_info first_err{error_code::io_error, "failed to connect to any gRPC endpoint"};
    for (auto& [h, p] : endpoints) {
        auto h2 = impl_->make_h2(h, p);
        auto cr = h2->connect(h, p);
        if (cr.is_ok()) {
            ++ok_count;
        } else if (ok_count == 0) {
            first_err = cr.error();
        }
        impl_->channels.push_back({std::move(h), p, std::move(h2)});
    }
    if (ok_count == 0) {
        impl_->channels.clear();
        return void_result::err(first_err);
    }
    return kcenon::network::ok();
}

void_result grpc_client::disconnect() {
    std::lock_guard<std::mutex> lk(impl_->pool_mu);
    for (auto& slot : impl_->channels) {
        if (slot.h2)
            (void)slot.h2->disconnect();
    }
    impl_->channels.clear();
    return kcenon::network::ok();
}

bool grpc_client::is_connected() const noexcept {
    std::lock_guard<std::mutex> lk(impl_->pool_mu);
    for (const auto& slot : impl_->channels) {
        if (slot.h2 && slot.h2->is_connected())
            return true;
    }
    return false;
}

void_result grpc_client::ping(std::chrono::milliseconds timeout) {
    std::lock_guard<std::mutex> lk(impl_->pool_mu);
    if (impl_->channels.empty()) {
        return void_result::err(error_code::not_connected, "grpc_client is not connected");
    }
    return impl_->channels.front().h2->ping(timeout);
}

result<grpc::grpc_response> grpc_client::call_unary(
    const std::string& full_method, const std::vector<std::uint8_t>& payload,
    const std::vector<std::pair<std::string, std::string>>& metadata) {
    if (full_method.empty() || full_method.front() != '/') {
        return result<grpc::grpc_response>::err(error_code::invalid_argument,
                                                "gRPC full_method must start with '/'");
    }
    const bool use_gzip = (impl_->cfg.compression == grpc::grpc_compression::gzip);
    auto framed =
        grpc::encode_grpc_frame(std::span<const std::uint8_t>(payload.data(), payload.size()),
                                impl_->cfg.max_message_bytes, use_gzip);
    if (framed.is_err())
        return result<grpc::grpc_response>::err(framed.error());

    auto req = build_grpc_http_request(full_method, std::move(framed.value()), metadata,
                                       impl_->cfg.timeout, impl_->cfg.compression);
    auto h2res = impl_->send_rpc(req);
    if (h2res.is_err())
        return result<grpc::grpc_response>::err(h2res.error());

    grpc::grpc_response out{};
    out.metadata = h2res.value().resp.headers;
    out.trailers = h2res.value().trailers;
    extract_grpc_status(h2res.value(), out.status);
    auto resp_enc = extract_grpc_encoding(h2res.value().resp.headers);
    if (resp_enc.is_err())
        return result<grpc::grpc_response>::err(resp_enc.error());
    if (!h2res.value().resp.body.empty()) {
        auto dec =
            grpc::decode_grpc_frame(std::span<const std::uint8_t>(h2res.value().resp.body.data(),
                                                                  h2res.value().resp.body.size()),
                                    impl_->cfg.max_message_bytes, resp_enc.value());
        if (dec.is_err())
            return result<grpc::grpc_response>::err(dec.error());
        out.payload = std::move(dec.value());
    }
    return result<grpc::grpc_response>::ok(std::move(out));
}

result<grpc::grpc_stream_response> grpc_client::call_server_streaming(
    const std::string& full_method, const std::vector<std::uint8_t>& payload,
    const std::vector<std::pair<std::string, std::string>>& metadata) {
    if (full_method.empty() || full_method.front() != '/') {
        return result<grpc::grpc_stream_response>::err(error_code::invalid_argument,
                                                       "gRPC full_method must start with '/'");
    }
    const bool use_gzip = (impl_->cfg.compression == grpc::grpc_compression::gzip);
    auto framed =
        grpc::encode_grpc_frame(std::span<const std::uint8_t>(payload.data(), payload.size()),
                                impl_->cfg.max_message_bytes, use_gzip);
    if (framed.is_err())
        return result<grpc::grpc_stream_response>::err(framed.error());

    auto req = build_grpc_http_request(full_method, std::move(framed.value()), metadata,
                                       impl_->cfg.timeout, impl_->cfg.compression);
    auto h2res = impl_->send_rpc(req);
    if (h2res.is_err())
        return result<grpc::grpc_stream_response>::err(h2res.error());

    grpc::grpc_stream_response out{};
    out.metadata = h2res.value().resp.headers;
    out.trailers = h2res.value().trailers;
    extract_grpc_status(h2res.value(), out.status);
    auto resp_enc = extract_grpc_encoding(h2res.value().resp.headers);
    if (resp_enc.is_err())
        return result<grpc::grpc_stream_response>::err(resp_enc.error());
    if (!h2res.value().resp.body.empty()) {
        auto dec = grpc::decode_grpc_frames(
            std::span<const std::uint8_t>(h2res.value().resp.body.data(),
                                          h2res.value().resp.body.size()),
            impl_->cfg.max_message_bytes, impl_->cfg.max_messages_per_stream, resp_enc.value());
        if (dec.is_err())
            return result<grpc::grpc_stream_response>::err(dec.error());
        out.messages = std::move(dec.value());
    }
    return result<grpc::grpc_stream_response>::ok(std::move(out));
}

result<grpc::grpc_response> grpc_client::call_client_streaming(
    const std::string& full_method, const std::vector<std::vector<std::uint8_t>>& messages,
    const std::vector<std::pair<std::string, std::string>>& metadata) {
    if (full_method.empty() || full_method.front() != '/') {
        return result<grpc::grpc_response>::err(error_code::invalid_argument,
                                                "gRPC full_method must start with '/'");
    }
    const bool use_gzip = (impl_->cfg.compression == grpc::grpc_compression::gzip);
    auto framed = grpc::encode_grpc_frames(messages, impl_->cfg.max_message_bytes, use_gzip);
    if (framed.is_err())
        return result<grpc::grpc_response>::err(framed.error());

    auto req = build_grpc_http_request(full_method, std::move(framed.value()), metadata,
                                       impl_->cfg.timeout, impl_->cfg.compression);
    auto h2res = impl_->send_rpc(req);
    if (h2res.is_err())
        return result<grpc::grpc_response>::err(h2res.error());

    grpc::grpc_response out{};
    out.metadata = h2res.value().resp.headers;
    out.trailers = h2res.value().trailers;
    extract_grpc_status(h2res.value(), out.status);
    auto resp_enc = extract_grpc_encoding(h2res.value().resp.headers);
    if (resp_enc.is_err())
        return result<grpc::grpc_response>::err(resp_enc.error());
    if (!h2res.value().resp.body.empty()) {
        auto dec =
            grpc::decode_grpc_frame(std::span<const std::uint8_t>(h2res.value().resp.body.data(),
                                                                  h2res.value().resp.body.size()),
                                    impl_->cfg.max_message_bytes, resp_enc.value());
        if (dec.is_err())
            return result<grpc::grpc_response>::err(dec.error());
        out.payload = std::move(dec.value());
    }
    return result<grpc::grpc_response>::ok(std::move(out));
}

result<grpc::grpc_stream_response> grpc_client::call_bidi_streaming(
    const std::string& full_method, const std::vector<std::vector<std::uint8_t>>& messages,
    const std::vector<std::pair<std::string, std::string>>& metadata) {
    if (full_method.empty() || full_method.front() != '/') {
        return result<grpc::grpc_stream_response>::err(error_code::invalid_argument,
                                                       "gRPC full_method must start with '/'");
    }
    const bool use_gzip = (impl_->cfg.compression == grpc::grpc_compression::gzip);
    auto framed = grpc::encode_grpc_frames(messages, impl_->cfg.max_message_bytes, use_gzip);
    if (framed.is_err())
        return result<grpc::grpc_stream_response>::err(framed.error());

    auto req = build_grpc_http_request(full_method, std::move(framed.value()), metadata,
                                       impl_->cfg.timeout, impl_->cfg.compression);
    auto h2res = impl_->send_rpc(req);
    if (h2res.is_err())
        return result<grpc::grpc_stream_response>::err(h2res.error());

    grpc::grpc_stream_response out{};
    out.metadata = h2res.value().resp.headers;
    out.trailers = h2res.value().trailers;
    extract_grpc_status(h2res.value(), out.status);
    auto resp_enc = extract_grpc_encoding(h2res.value().resp.headers);
    if (resp_enc.is_err())
        return result<grpc::grpc_stream_response>::err(resp_enc.error());
    if (!h2res.value().resp.body.empty()) {
        auto dec = grpc::decode_grpc_frames(
            std::span<const std::uint8_t>(h2res.value().resp.body.data(),
                                          h2res.value().resp.body.size()),
            impl_->cfg.max_message_bytes, impl_->cfg.max_messages_per_stream, resp_enc.value());
        if (dec.is_err())
            return result<grpc::grpc_stream_response>::err(dec.error());
        out.messages = std::move(dec.value());
    }
    return result<grpc::grpc_stream_response>::ok(std::move(out));
}

result<grpc::grpc_health_status> grpc_client::check_health(const std::string& service_name) {
    auto resp = call_unary("/grpc.health.v1.Health/Check", encode_health_request(service_name));
    if (resp.is_err())
        return result<grpc::grpc_health_status>::err(resp.error());
    if (resp.value().status.code == grpc::grpc_status_code::not_found) {
        return result<grpc::grpc_health_status>::ok(grpc::grpc_health_status::service_unknown);
    }
    if (!resp.value().status.ok()) {
        return result<grpc::grpc_health_status>::err(
            error_code::io_error, "gRPC health check failed: " + resp.value().status.message);
    }
    return result<grpc::grpc_health_status>::ok(decode_health_response(
        std::span<const std::uint8_t>(resp.value().payload.data(), resp.value().payload.size())));
}

result<std::vector<grpc::grpc_health_status>> grpc_client::watch_health(
    const std::string& service_name) {
    auto resp =
        call_server_streaming("/grpc.health.v1.Health/Watch", encode_health_request(service_name));
    if (resp.is_err())
        return result<std::vector<grpc::grpc_health_status>>::err(resp.error());
    if (!resp.value().status.ok()) {
        return result<std::vector<grpc::grpc_health_status>>::err(
            error_code::io_error, "gRPC health watch failed: " + resp.value().status.message);
    }
    std::vector<grpc::grpc_health_status> out;
    out.reserve(resp.value().messages.size());
    for (const auto& msg : resp.value().messages) {
        out.push_back(
            decode_health_response(std::span<const std::uint8_t>(msg.data(), msg.size())));
    }
    return result<std::vector<grpc::grpc_health_status>>::ok(std::move(out));
}

result<std::vector<std::string>> grpc_client::list_services() {
    auto resp = call_bidi_streaming("/grpc.reflection.v1.ServerReflection/ServerReflectionInfo",
                                    {encode_reflection_list_request()});
    if (resp.is_err())
        return result<std::vector<std::string>>::err(resp.error());
    if (!resp.value().status.ok()) {
        return result<std::vector<std::string>>::err(
            error_code::io_error, "gRPC reflection failed: " + resp.value().status.message);
    }
    if (resp.value().messages.empty()) {
        return result<std::vector<std::string>>::ok({});
    }
    const auto& msg = resp.value().messages.front();
    return result<std::vector<std::string>>::ok(
        decode_reflection_list_response(std::span<const std::uint8_t>(msg.data(), msg.size())));
}

result<std::vector<std::string>> grpc_client::describe_service_methods(
    const std::string& service_name) {
    auto resp = call_bidi_streaming("/grpc.reflection.v1.ServerReflection/ServerReflectionInfo",
                                    {encode_reflection_symbol_request(service_name)});
    if (resp.is_err())
        return result<std::vector<std::string>>::err(resp.error());
    if (!resp.value().status.ok()) {
        return result<std::vector<std::string>>::err(
            error_code::io_error,
            "gRPC reflection describe failed: " + resp.value().status.message);
    }
    if (resp.value().messages.empty()) {
        return result<std::vector<std::string>>::ok({});
    }
    const auto& msg = resp.value().messages.front();
    return result<std::vector<std::string>>::ok(decode_reflection_descriptor_methods(
        std::span<const std::uint8_t>(msg.data(), msg.size())));
}

void grpc_client::set_lb_policy(grpc::grpc_lb_policy policy) {
    impl_->lb_policy.store(policy, std::memory_order_relaxed);
}

std::size_t grpc_client::refresh_endpoint_health(const std::string& service_name) {
    std::vector<impl::channel_slot> snapshot;
    {
        std::lock_guard<std::mutex> lk(impl_->pool_mu);
        snapshot = impl_->channels;
    }
    auto framed = grpc::encode_grpc_frame(encode_health_request(service_name),
                                          impl_->cfg.max_message_bytes, false);
    if (framed.is_err()) {
        return 0;
    }
    auto req = build_grpc_http_request("/grpc.health.v1.Health/Check", std::move(framed.value()),
                                       {}, impl_->cfg.timeout, grpc::grpc_compression::identity);
    std::vector<bool> states(snapshot.size(), false);
    std::size_t healthy_count = 0;
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        auto& slot = snapshot[i];
        if (!slot.h2 || !slot.h2->is_connected()) {
            continue;
        }
        auto h2res = slot.h2->send(req);
        if (h2res.is_ok()) {
            grpc::grpc_status st{};
            extract_grpc_status(h2res.value(), st);
            if (st.ok() && !h2res.value().resp.body.empty()) {
                auto dec = grpc::decode_grpc_frame(
                    std::span<const std::uint8_t>(h2res.value().resp.body.data(),
                                                  h2res.value().resp.body.size()),
                    impl_->cfg.max_message_bytes, grpc::grpc_compression::identity);
                if (dec.is_ok() &&
                    decode_health_response(dec.value()) == grpc::grpc_health_status::serving) {
                    states[i] = true;
                    ++healthy_count;
                }
            }
        }
    }
    {
        std::lock_guard<std::mutex> lk(impl_->pool_mu);
        for (std::size_t i = 0; i < impl_->channels.size() && i < states.size(); ++i) {
            impl_->channels[i].healthy = states[i];
        }
    }
    return healthy_count;
}

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
