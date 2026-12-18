// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Deprecated (S2) Legacy Concrete Class Compatibility Adapters
// Confirmed by User Decision D5 & Open Question 1 (2026-12-07).
// Delegates directly to tcp_facade / transport_security; asio-socket constructors remain S3 (not
// provided).

#include <kcenon/network/facade/http_facade.h>
#include <kcenon/network/facade/tcp_facade.h>
#include <kcenon/network/facade/udp_facade.h>
#include <kcenon/network/facade/websocket_facade.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace kcenon::network {
namespace core {

class [[deprecated("Use facade::tcp_facade::create_server_secure() (D5 S2 adapter)")]]
messaging_server {
public:
    explicit messaging_server(std::string server_id, runtime_metrics* metrics = nullptr,
                              rate_limited_logger* logger = nullptr,
                              const execution_env* env = nullptr)
        : server_id_(std::move(server_id)) {
        facade::tcp_server_config cfg{};
        cfg.server_id = server_id_;
        auto r = facade::tcp_facade::create_server(cfg, metrics, logger, env);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        }
    }

    [[nodiscard]] void_result start_server(std::uint16_t port) {
        if (!impl_)
            return void_result::err(error_code::invalid_state, "uninitialized server");
        return impl_->start(port);
    }

    [[nodiscard]] void_result stop_server() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }

    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }

    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }

    [[nodiscard]] bool is_running() const noexcept {
        return impl_ && impl_->is_running();
    }

    [[nodiscard]] std::uint16_t bound_port() const noexcept {
        return impl_ ? impl_->bound_port() : 0;
    }

    void set_connection_callback(interfaces::i_protocol_server::connection_callback_t cb) {
        if (impl_)
            impl_->set_connection_callback(std::move(cb));
    }
    void set_disconnection_callback(interfaces::i_protocol_server::disconnection_callback_t cb) {
        if (impl_)
            impl_->set_disconnection_callback(std::move(cb));
    }
    void set_receive_callback(interfaces::i_protocol_server::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_server::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }

private:
    std::string server_id_;
    std::shared_ptr<interfaces::i_protocol_server> impl_;
};

class [[deprecated("Use facade::tcp_facade::create_client_secure() (D5 S2 adapter)")]]
messaging_client {
public:
    explicit messaging_client(std::string client_id, runtime_metrics* metrics = nullptr,
                              rate_limited_logger* logger = nullptr,
                              const execution_env* env = nullptr)
        : client_id_(std::move(client_id)) {
        facade::tcp_client_config cfg{};
        cfg.client_id = client_id_;
        auto r = facade::tcp_facade::create_client(cfg, metrics, logger, env);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        }
    }

    [[nodiscard]] void_result start_client(const std::string& host, std::uint16_t port) {
        if (!impl_)
            return void_result::err(error_code::invalid_state, "uninitialized client");
        return impl_->start(host, port);
    }

    [[nodiscard]] void_result stop_client() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }

    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }

    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }

    [[nodiscard]] void_result send_packet(std::vector<std::uint8_t> data) {
        if (!impl_)
            return void_result::err(error_code::invalid_state, "uninitialized client");
        return impl_->send(std::move(data));
    }

    [[nodiscard]] bool is_connected() const noexcept {
        return impl_ && impl_->is_connected();
    }
    [[nodiscard]] bool is_running() const noexcept {
        return is_connected();
    }

    void set_receive_callback(interfaces::i_protocol_client::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_connected_callback(interfaces::i_protocol_client::connected_callback_t cb) {
        if (impl_)
            impl_->set_connected_callback(std::move(cb));
    }
    void set_disconnected_callback(interfaces::i_protocol_client::disconnected_callback_t cb) {
        if (impl_)
            impl_->set_disconnected_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_client::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }
    void set_error_callback(std::function<void(std::error_code)> cb) {
        if (impl_) {
            impl_->set_error_callback([f = std::move(cb)](const error_info& err) {
                if (f) {
                    f(to_std_error_code(err));
                }
            });
        }
    }

private:
    std::string client_id_;
    std::shared_ptr<interfaces::i_protocol_client> impl_;
};

// D5 (2026-12-07): verify_cert=false delegates to insecure_no_verification + warn log + SC-74
// counter
class [[deprecated(
    "Use facade::tcp_facade::create_client_secure() with transport_security (D5 S2 adapter)")]]
secure_messaging_client {
public:
    explicit secure_messaging_client(std::string client_id, bool verify_cert = true,
                                     runtime_metrics* metrics = nullptr,
                                     rate_limited_logger* logger = nullptr,
                                     const execution_env* env = nullptr)
        : client_id_(std::move(client_id)), verify_cert_(verify_cert) {
        auto sec = verify_cert ? transport_security::tls_strict()
                               : transport_security::insecure_no_verification();
        auto r = facade::tcp_facade::create_client_secure(client_id_, std::move(sec), metrics,
                                                          logger, env);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    [[nodiscard]] void_result start_client(const std::string& host, std::uint16_t port) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->start(host, port);
    }

    [[nodiscard]] void_result stop_client() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }

    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }

    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }

    [[nodiscard]] void_result send_packet(std::vector<std::uint8_t> data) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->send(std::move(data));
    }

    [[nodiscard]] bool is_connected() const noexcept {
        return impl_ && impl_->is_connected();
    }
    [[nodiscard]] bool is_running() const noexcept {
        return is_connected();
    }

    [[nodiscard]] bool verify_cert_enabled() const noexcept {
        return verify_cert_;
    }

    void set_receive_callback(interfaces::i_protocol_client::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_connected_callback(interfaces::i_protocol_client::connected_callback_t cb) {
        if (impl_)
            impl_->set_connected_callback(std::move(cb));
    }
    void set_disconnected_callback(interfaces::i_protocol_client::disconnected_callback_t cb) {
        if (impl_)
            impl_->set_disconnected_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_client::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }
    void set_error_callback(std::function<void(std::error_code)> cb) {
        if (impl_) {
            impl_->set_error_callback([f = std::move(cb)](const error_info& err) {
                if (f) {
                    f(to_std_error_code(err));
                }
            });
        }
    }

private:
    std::string client_id_;
    bool verify_cert_{true};
    error_info init_error_{error_code::invalid_state, "uninitialized"};
    std::shared_ptr<interfaces::i_protocol_client> impl_;
};

// D5 (2026-12-07): secure_messaging_server concrete adapter
class [[deprecated(
    "Use facade::tcp_facade::create_server_secure() with transport_security (D5 S2 adapter)")]]
secure_messaging_server {
public:
    secure_messaging_server(std::string server_id, std::string cert_chain_path,
                            std::string private_key_path, std::string bind_address = "0.0.0.0",
                            runtime_metrics* metrics = nullptr,
                            rate_limited_logger* logger = nullptr,
                            const execution_env* env = nullptr)
        : server_id_(std::move(server_id)) {
        tls_policy_config pol{};
        pol.cert_chain_path = std::move(cert_chain_path);
        pol.private_key_path = std::move(private_key_path);
        auto sec = transport_security::tls_strict(std::move(pol));
        auto r = facade::tcp_facade::create_server_secure(server_id_, std::move(bind_address), 0,
                                                          std::move(sec), metrics, logger, env);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    [[nodiscard]] void_result start_server(std::uint16_t port) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->start(port);
    }
    [[nodiscard]] void_result stop_server() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }
    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }
    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }
    [[nodiscard]] bool is_running() const noexcept {
        return impl_ && impl_->is_running();
    }
    [[nodiscard]] std::uint16_t bound_port() const noexcept {
        return impl_ ? impl_->bound_port() : 0;
    }

    void set_connection_callback(interfaces::i_protocol_server::connection_callback_t cb) {
        if (impl_)
            impl_->set_connection_callback(std::move(cb));
    }
    void set_disconnection_callback(interfaces::i_protocol_server::disconnection_callback_t cb) {
        if (impl_)
            impl_->set_disconnection_callback(std::move(cb));
    }
    void set_receive_callback(interfaces::i_protocol_server::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_server::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }

private:
    std::string server_id_;
    error_info init_error_{error_code::invalid_state, "uninitialized"};
    std::shared_ptr<interfaces::i_protocol_server> impl_;
};

// D5 (2026-12-07): messaging_udp_server concrete adapter
class [[deprecated("Use facade::udp_facade::create_server() (D5 S2 adapter)")]]
messaging_udp_server {
public:
    explicit messaging_udp_server(std::string server_id, std::string bind_address = "0.0.0.0",
                                  const execution_env* env = nullptr,
                                  runtime_metrics* metrics = nullptr,
                                  rate_limited_logger* logger = nullptr)
        : server_id_(std::move(server_id)) {
        facade::udp_facade::server_config cfg{};
        cfg.server_id = server_id_;
        cfg.bind_address = std::move(bind_address);
        auto r = facade::udp_facade::create_server(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        }
    }

    [[nodiscard]] void_result start_server(std::uint16_t port) {
        if (!impl_)
            return void_result::err(error_code::invalid_state, "uninitialized UDP server");
        return impl_->start(port);
    }
    [[nodiscard]] void_result stop_server() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }
    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }
    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }
    [[nodiscard]] bool is_running() const noexcept {
        return impl_ && impl_->is_running();
    }
    [[nodiscard]] std::uint16_t bound_port() const noexcept {
        return impl_ ? impl_->bound_port() : 0;
    }

    void set_connection_callback(interfaces::i_protocol_server::connection_callback_t cb) {
        if (impl_)
            impl_->set_connection_callback(std::move(cb));
    }
    void set_disconnection_callback(interfaces::i_protocol_server::disconnection_callback_t cb) {
        if (impl_)
            impl_->set_disconnection_callback(std::move(cb));
    }
    void set_receive_callback(interfaces::i_protocol_server::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_server::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }

private:
    std::string server_id_;
    std::shared_ptr<interfaces::i_protocol_server> impl_;
};

// D5 (2026-12-07): messaging_udp_client concrete adapter
class [[deprecated("Use facade::udp_facade::create_client() (D5 S2 adapter)")]]
messaging_udp_client {
public:
    explicit messaging_udp_client(std::string client_id, const execution_env* env = nullptr,
                                  runtime_metrics* metrics = nullptr,
                                  rate_limited_logger* logger = nullptr)
        : client_id_(std::move(client_id)) {
        facade::udp_facade::client_config cfg{};
        cfg.client_id = client_id_;
        auto r = facade::udp_facade::create_client(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        }
    }

    [[nodiscard]] void_result start_client(const std::string& host, std::uint16_t port) {
        if (!impl_)
            return void_result::err(error_code::invalid_state, "uninitialized UDP client");
        return impl_->start(host, port);
    }
    [[nodiscard]] void_result stop_client() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }
    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }
    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }
    [[nodiscard]] void_result send_packet(std::vector<std::uint8_t> data) {
        if (!impl_)
            return void_result::err(error_code::invalid_state, "uninitialized UDP client");
        return impl_->send(std::move(data));
    }
    [[nodiscard]] bool is_connected() const noexcept {
        return impl_ && impl_->is_connected();
    }
    [[nodiscard]] bool is_running() const noexcept {
        return is_connected();
    }

    void set_receive_callback(interfaces::i_protocol_client::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_connected_callback(interfaces::i_protocol_client::connected_callback_t cb) {
        if (impl_)
            impl_->set_connected_callback(std::move(cb));
    }
    void set_disconnected_callback(interfaces::i_protocol_client::disconnected_callback_t cb) {
        if (impl_)
            impl_->set_disconnected_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_client::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }
    void set_error_callback(std::function<void(std::error_code)> cb) {
        if (impl_) {
            impl_->set_error_callback([f = std::move(cb)](const error_info& err) {
                if (f) {
                    f(to_std_error_code(err));
                }
            });
        }
    }

private:
    std::string client_id_;
    std::shared_ptr<interfaces::i_protocol_client> impl_;
};

// D5 (2026-12-07): http_client concrete adapter (file_trans_system, monitoring_system)
class [[deprecated("Use facade::http_facade::create_client() (D5 S2 adapter)")]] http_client {
public:
    explicit http_client(bool use_tls = false, const execution_env* env = nullptr,
                         runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr)
        : env_(env), metrics_(metrics), logger_(logger) {
        facade::http_facade::client_config cfg{};
        cfg.use_tls = use_tls;
        cfg_ = cfg;
        auto r = facade::http_facade::create_client(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    explicit http_client(transport_security sec, const execution_env* env = nullptr,
                         runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr)
        : env_(env), metrics_(metrics), logger_(logger) {
        facade::http_facade::client_config cfg{};
        cfg.explicit_security = true;
        cfg.transport_sec = std::move(sec);
        cfg.use_tls = (cfg.transport_sec.mode != transport_mode::plaintext);
        cfg_ = cfg;
        auto r = facade::http_facade::create_client(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    explicit http_client(std::chrono::milliseconds timeout, const execution_env* env = nullptr,
                         runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr)
        : env_(env), metrics_(metrics), logger_(logger) {
        facade::http_facade::client_config cfg{};
        cfg.timeout = timeout;
        cfg_ = cfg;
        auto r = facade::http_facade::create_client(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    [[nodiscard]] void_result connect(const std::string& host, std::uint16_t port) {
        if (!impl_)
            return void_result::err(init_error_);
        host_ = host;
        return impl_->start(host, port);
    }

    [[nodiscard]] void_result stop() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }

    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }

    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }

    [[nodiscard]] bool is_connected() const noexcept {
        return impl_ && impl_->is_connected();
    }
    [[nodiscard]] bool is_running() const noexcept {
        return is_connected();
    }

    [[nodiscard]] void_result request(
        const std::string& method, const std::string& target,
        const std::vector<std::pair<std::string, std::string>>& headers = {},
        const std::vector<std::uint8_t>& body = {}) {
        if (!impl_)
            return void_result::err(init_error_);
        if (method.find('\r') != std::string::npos || method.find('\n') != std::string::npos ||
            target.find('\r') != std::string::npos || target.find('\n') != std::string::npos) {
            return void_result::err(error_code::invalid_argument,
                                    "CRLF rejected in HTTP request line");
        }
        std::string raw = method + " " + (target.empty() ? "/" : target) + " HTTP/1.1\r\n";
        bool has_host = false;
        bool has_cl = false;
        for (const auto& [k, v] : headers) {
            if (k.find('\r') != std::string::npos || k.find('\n') != std::string::npos ||
                v.find('\r') != std::string::npos || v.find('\n') != std::string::npos) {
                return void_result::err(error_code::invalid_argument,
                                        "CRLF rejected in HTTP header");
            }
            if (k == "Host" || k == "host")
                has_host = true;
            if (k == "Content-Length" || k == "content-length")
                has_cl = true;
            raw += k + ": " + v + "\r\n";
        }
        if (!has_host && !host_.empty()) {
            raw += "Host: " + host_ + "\r\n";
        }
        if (!body.empty() && !has_cl) {
            raw += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        }
        raw += "\r\n";
        std::vector<std::uint8_t> bytes(raw.begin(), raw.end());
        bytes.insert(bytes.end(), body.begin(), body.end());
        return impl_->send(std::move(bytes));
    }

    [[nodiscard]] void_result get(
        const std::string& target,
        const std::vector<std::pair<std::string, std::string>>& headers = {}) {
        return request("GET", target, headers);
    }

    [[nodiscard]] void_result post(
        const std::string& target, const std::vector<std::uint8_t>& body,
        const std::vector<std::pair<std::string, std::string>>& headers = {}) {
        return request("POST", target, headers, body);
    }

    [[nodiscard]] void_result put(
        const std::string& target, const std::vector<std::uint8_t>& body,
        const std::vector<std::pair<std::string, std::string>>& headers = {}) {
        return request("PUT", target, headers, body);
    }

    [[nodiscard]] void_result del(
        const std::string& target,
        const std::vector<std::pair<std::string, std::string>>& headers = {}) {
        return request("DELETE", target, headers);
    }

    [[nodiscard]] void_result head(
        const std::string& target,
        const std::vector<std::pair<std::string, std::string>>& headers = {}) {
        return request("HEAD", target, headers);
    }

    [[nodiscard]] void_result patch(
        const std::string& target, const std::vector<std::uint8_t>& body,
        const std::vector<std::pair<std::string, std::string>>& headers = {}) {
        return request("PATCH", target, headers, body);
    }

    // Full URL structured HTTP/1.1 request returning status code, headers, and body (R2-C39)
    [[nodiscard]] result<http::http_response> request_url(
        const std::string& method, const std::string& url,
        const std::vector<std::uint8_t>& body = {},
        const std::vector<std::pair<std::string, std::string>>& headers = {}) const {
        facade::http_facade::client_config req_cfg = cfg_;
        std::string rest = url;
        bool tls = req_cfg.use_tls || req_cfg.use_ssl;
        std::uint16_t default_port = tls ? 443 : 80;
        if (rest.rfind("https://", 0) == 0) {
            tls = true;
            default_port = 443;
            rest.erase(0, 8);
        } else if (rest.rfind("http://", 0) == 0) {
            tls = false;
            default_port = 80;
            rest.erase(0, 7);
        }
        std::string authority = rest;
        std::string target = "/";
        const auto slash = rest.find('/');
        if (slash != std::string::npos) {
            authority = rest.substr(0, slash);
            target = rest.substr(slash);
        }
        std::string host = authority;
        std::uint16_t port = default_port;
        if (!authority.empty() && authority.front() == '[') {
            const auto rb = authority.find(']');
            if (rb == std::string::npos) {
                return result<http::http_response>::err(error_code::invalid_argument,
                                                        "malformed IPv6 URL authority");
            }
            host = authority.substr(1, rb - 1);
            if (rb + 1 < authority.size() && authority[rb + 1] == ':') {
                port = static_cast<std::uint16_t>(std::stoi(authority.substr(rb + 2)));
            }
        } else {
            const auto colon = authority.rfind(':');
            if (colon != std::string::npos) {
                host = authority.substr(0, colon);
                port = static_cast<std::uint16_t>(std::stoi(authority.substr(colon + 1)));
            }
        }
        req_cfg.host = std::move(host);
        req_cfg.port = port;
        req_cfg.use_tls = tls;
        http::http_request req{};
        req.method = method;
        req.target = std::move(target);
        req.headers = headers;
        req.body = body;
        return facade::http_facade::send_request(req_cfg, req, env_, metrics_, logger_);
    }

    [[nodiscard]] result<http::http_response> get_url(
        const std::string& url,
        const std::vector<std::pair<std::string, std::string>>& headers = {}) const {
        return request_url("GET", url, {}, headers);
    }

    [[nodiscard]] result<http::http_response> post_url(
        const std::string& url, const std::vector<std::uint8_t>& body,
        const std::vector<std::pair<std::string, std::string>>& headers = {}) const {
        return request_url("POST", url, body, headers);
    }

    void set_receive_callback(interfaces::i_protocol_client::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_connected_callback(interfaces::i_protocol_client::connected_callback_t cb) {
        if (impl_)
            impl_->set_connected_callback(std::move(cb));
    }
    void set_disconnected_callback(interfaces::i_protocol_client::disconnected_callback_t cb) {
        if (impl_)
            impl_->set_disconnected_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_client::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }
    void set_error_callback(std::function<void(std::error_code)> cb) {
        if (impl_) {
            impl_->set_error_callback([f = std::move(cb)](const error_info& err) {
                if (f) {
                    f(to_std_error_code(err));
                }
            });
        }
    }
    void set_observer(std::shared_ptr<interfaces::connection_observer> obs) {
        if (impl_)
            impl_->set_observer(std::move(obs));
    }

private:
    facade::http_facade::client_config cfg_{};
    const execution_env* env_{nullptr};
    runtime_metrics* metrics_{nullptr};
    rate_limited_logger* logger_{nullptr};
    std::string host_;
    error_info init_error_{error_code::invalid_state, "uninitialized"};
    std::shared_ptr<interfaces::i_protocol_client> impl_;
};

// D5 (2026-12-07): messaging_ws_server concrete adapter (common_game_server, messaging_system)
class [[deprecated("Use facade::websocket_facade::create_server() (D5 S2 adapter)")]]
messaging_ws_server {
public:
    explicit messaging_ws_server(std::string bind_address = "0.0.0.0", bool use_tls = false,
                                 const execution_env* env = nullptr,
                                 runtime_metrics* metrics = nullptr,
                                 rate_limited_logger* logger = nullptr) {
        facade::websocket_facade::server_config cfg{};
        cfg.bind_address = std::move(bind_address);
        cfg.path.clear();
        cfg.use_tls = use_tls;
        auto r = facade::websocket_facade::create_server(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    messaging_ws_server(std::string bind_address, transport_security sec,
                        const execution_env* env = nullptr, runtime_metrics* metrics = nullptr,
                        rate_limited_logger* logger = nullptr) {
        facade::websocket_facade::server_config cfg{};
        cfg.bind_address = std::move(bind_address);
        cfg.path.clear();
        cfg.explicit_security = true;
        cfg.transport_sec = std::move(sec);
        cfg.use_tls = (cfg.transport_sec.mode != transport_mode::plaintext);
        auto r = facade::websocket_facade::create_server(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    [[nodiscard]] void_result start_server(std::uint16_t port) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->start(port);
    }
    [[nodiscard]] void_result stop_server() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }
    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }
    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }
    [[nodiscard]] bool is_running() const noexcept {
        return impl_ && impl_->is_running();
    }
    [[nodiscard]] std::uint16_t bound_port() const noexcept {
        return impl_ ? impl_->bound_port() : 0;
    }

    void set_connection_callback(interfaces::i_protocol_server::connection_callback_t cb) {
        if (impl_)
            impl_->set_connection_callback(std::move(cb));
    }
    void set_disconnection_callback(interfaces::i_protocol_server::disconnection_callback_t cb) {
        if (impl_)
            impl_->set_disconnection_callback(std::move(cb));
    }
    void set_receive_callback(interfaces::i_protocol_server::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_server::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }

private:
    error_info init_error_{error_code::invalid_state, "uninitialized"};
    std::shared_ptr<interfaces::i_protocol_server> impl_;
};

// D5 (2026-12-07): messaging_ws_client concrete adapter (messaging_system, common_game_server)
class [[deprecated("Use facade::websocket_facade::create_client() (D5 S2 adapter)")]]
messaging_ws_client {
public:
    explicit messaging_ws_client(std::string target = "/", bool use_tls = false,
                                 const execution_env* env = nullptr,
                                 runtime_metrics* metrics = nullptr,
                                 rate_limited_logger* logger = nullptr) {
        facade::websocket_facade::client_config cfg{};
        cfg.target = std::move(target);
        cfg.use_tls = use_tls;
        auto r = facade::websocket_facade::create_client(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    messaging_ws_client(std::string target, transport_security sec,
                        const execution_env* env = nullptr, runtime_metrics* metrics = nullptr,
                        rate_limited_logger* logger = nullptr) {
        facade::websocket_facade::client_config cfg{};
        cfg.target = std::move(target);
        cfg.explicit_security = true;
        cfg.transport_sec = std::move(sec);
        cfg.use_tls = (cfg.transport_sec.mode != transport_mode::plaintext);
        auto r = facade::websocket_facade::create_client(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    [[nodiscard]] void_result start_client(const std::string& host, std::uint16_t port) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->start(host, port);
    }
    [[nodiscard]] void_result stop_client() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }
    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }
    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) {
        return !impl_ || impl_->try_wait_for_stop(timeout);
    }
    [[nodiscard]] void_result send_packet(std::vector<std::uint8_t> data) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->send(std::move(data));
    }
    [[nodiscard]] bool is_connected() const noexcept {
        return impl_ && impl_->is_connected();
    }
    [[nodiscard]] bool is_running() const noexcept {
        return is_connected();
    }

    void set_receive_callback(interfaces::i_protocol_client::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_connected_callback(interfaces::i_protocol_client::connected_callback_t cb) {
        if (impl_)
            impl_->set_connected_callback(std::move(cb));
    }
    void set_disconnected_callback(interfaces::i_protocol_client::disconnected_callback_t cb) {
        if (impl_)
            impl_->set_disconnected_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_client::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }
    void set_error_callback(std::function<void(std::error_code)> cb) {
        if (impl_) {
            impl_->set_error_callback([f = std::move(cb)](const error_info& err) {
                if (f) {
                    f(to_std_error_code(err));
                }
            });
        }
    }

private:
    error_info init_error_{error_code::invalid_state, "uninitialized"};
    std::shared_ptr<interfaces::i_protocol_client> impl_;
};

}  // namespace core
}  // namespace kcenon::network
