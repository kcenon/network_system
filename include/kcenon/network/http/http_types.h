// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public HTTP/1.1 Request/Response value types (API-Compat section 4.4, R2-C39)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/export.h>
#include <kcenon/network/version.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace http {

inline bool iequals_ascii(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

// RFC 9218 Extensible Prioritization Scheme for HTTP (u=0..7, i boolean; default u=3, i=false)
struct http_priority {
    std::uint8_t urgency{3};
    bool incremental{false};

    [[nodiscard]] bool operator==(const http_priority& other) const noexcept = default;
};

[[nodiscard]] inline http_priority parse_http_priority(std::string_view value) noexcept {
    http_priority p{};
    std::size_t pos = 0;
    while (pos < value.size()) {
        while (pos < value.size() && (value[pos] == ' ' || value[pos] == '\t' || value[pos] == ','))
            ++pos;
        if (pos >= value.size())
            break;
        const std::size_t comma = value.find(',', pos);
        std::string_view item =
            (comma == std::string_view::npos) ? value.substr(pos) : value.substr(pos, comma - pos);
        pos = (comma == std::string_view::npos) ? value.size() : comma + 1;
        // Strip optional Structured Field parameters (';...')
        if (const std::size_t semi = item.find(';'); semi != std::string_view::npos) {
            item = item.substr(0, semi);
        }
        while (!item.empty() && (item.back() == ' ' || item.back() == '\t'))
            item.remove_suffix(1);
        if (item.empty())
            continue;
        if (item == "i" || item == "i=?1") {
            p.incremental = true;
        } else if (item == "i=?0") {
            p.incremental = false;
        } else if (item.size() == 3 && item[0] == 'u' && item[1] == '=' && item[2] >= '0' &&
                   item[2] <= '7') {
            p.urgency = static_cast<std::uint8_t>(item[2] - '0');
        }
    }
    return p;
}

[[nodiscard]] inline std::string format_http_priority(const http_priority& p) {
    const std::uint8_t u = (p.urgency <= 7) ? p.urgency : std::uint8_t{3};
    std::string out = "u=" + std::to_string(u);
    if (p.incremental) {
        out += ", i";
    }
    return out;
}

struct http_request {
    std::string method{"GET"};
    std::string target{"/"};
    std::string version{"HTTP/1.1"};
    std::string protocol{};  // RFC 8441 / RFC 9220 :protocol pseudo-header (Extended CONNECT)
    std::vector<std::pair<std::string, std::string>> headers{};
    std::vector<std::uint8_t> body{};
    std::vector<std::pair<std::string, std::string>> trailers{};

    [[nodiscard]] std::optional<std::string> get_trailer(std::string_view name) const {
        for (const auto& [k, v] : trailers) {
            if (iequals_ascii(k, name))
                return v;
        }
        return std::nullopt;
    }

    void set_trailer(std::string name, std::string value) {
        for (auto& [k, v] : trailers) {
            if (iequals_ascii(k, name)) {
                v = std::move(value);
                return;
            }
        }
        trailers.emplace_back(std::move(name), std::move(value));
    }

    [[nodiscard]] std::optional<std::string> get_header(std::string_view name) const {
        for (const auto& [k, v] : headers) {
            if (iequals_ascii(k, name))
                return v;
        }
        return std::nullopt;
    }

    void set_header(std::string name, std::string value) {
        for (auto& [k, v] : headers) {
            if (iequals_ascii(k, name)) {
                v = std::move(value);
                return;
            }
        }
        headers.emplace_back(std::move(name), std::move(value));
    }

    [[nodiscard]] std::string body_string() const {
        return std::string(body.begin(), body.end());
    }

    void set_body(std::string_view text) {
        body.assign(text.begin(), text.end());
    }
};

struct http_response {
    int status_code{200};
    std::string reason{"OK"};
    std::vector<std::pair<std::string, std::string>> headers{};
    std::vector<std::uint8_t> body{};
    std::vector<std::pair<std::string, std::string>> trailers{};

    [[nodiscard]] std::optional<std::string> get_trailer(std::string_view name) const {
        for (const auto& [k, v] : trailers) {
            if (iequals_ascii(k, name))
                return v;
        }
        return std::nullopt;
    }

    void set_trailer(std::string name, std::string value) {
        for (auto& [k, v] : trailers) {
            if (iequals_ascii(k, name)) {
                v = std::move(value);
                return;
            }
        }
        trailers.emplace_back(std::move(name), std::move(value));
    }

    [[nodiscard]] std::optional<std::string> get_header(std::string_view name) const {
        for (const auto& [k, v] : headers) {
            if (iequals_ascii(k, name))
                return v;
        }
        return std::nullopt;
    }

    void set_header(std::string name, std::string value) {
        for (auto& [k, v] : headers) {
            if (iequals_ascii(k, name)) {
                v = std::move(value);
                return;
            }
        }
        headers.emplace_back(std::move(name), std::move(value));
    }

    [[nodiscard]] std::string body_string() const {
        return std::string(body.begin(), body.end());
    }

    void set_body(std::string_view text) {
        body.assign(text.begin(), text.end());
    }

    [[nodiscard]] static http_response ok(std::string_view body_text = {},
                                          std::string content_type = "text/plain") {
        http_response r{};
        r.status_code = 200;
        r.reason = "OK";
        r.set_header("Content-Type", std::move(content_type));
        r.set_body(body_text);
        return r;
    }

    [[nodiscard]] static http_response not_found(std::string_view body_text = "Not Found") {
        http_response r{};
        r.status_code = 404;
        r.reason = "Not Found";
        r.set_header("Content-Type", "text/plain");
        r.set_body(body_text);
        return r;
    }

    [[nodiscard]] static http_response bad_request(std::string_view body_text = "Bad Request") {
        http_response r{};
        r.status_code = 400;
        r.reason = "Bad Request";
        r.set_header("Content-Type", "text/plain");
        r.set_body(body_text);
        return r;
    }
};

using http_handler_t = std::function<http_response(const http_request&)>;

}  // namespace http
}  // namespace abi
}  // namespace kcenon::network
