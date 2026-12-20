// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "http/http1_parser.h"

#include <algorithm>
#include <cctype>
#include <charconv>

namespace kcenon::network::http_internal {

namespace {

bool contains_crlf_or_nul(std::string_view s) noexcept {
    for (char c : s) {
        if (c == '\r' || c == '\n' || c == '\0')
            return true;
    }
    return false;
}

std::string to_lower_ascii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string_view trim_ows(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
        s.remove_suffix(1);
    return s;
}

bool iequals(std::string_view a, std::string_view b) noexcept {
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

bool parse_dec(std::string_view s, std::size_t& out) noexcept {
    if (s.empty())
        return false;
    std::size_t val = 0;
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), val, 10);
    if (ec != std::errc{} || ptr != s.data() + s.size())
        return false;
    out = val;
    return true;
}

bool parse_hex(std::string_view s, std::size_t& out) noexcept {
    if (s.empty())
        return false;
    std::size_t val = 0;
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), val, 16);
    if (ec != std::errc{} || ptr != s.data() + s.size())
        return false;
    out = val;
    return true;
}

}  // namespace

result<std::vector<std::uint8_t>> serialize_http1_request(const http_request& req) {
    if (req.method.empty() || req.target.empty() || contains_crlf_or_nul(req.method) ||
        contains_crlf_or_nul(req.target)) {
        return result<std::vector<std::uint8_t>>::err(
            error_code::protocol_violation, "invalid HTTP method or target (CRLF injection guard)");
    }

    std::string out;
    out.reserve(256 + req.body.size());
    out += req.method;
    out += ' ';
    out += req.target;
    out += " HTTP/1.1\r\n";

    bool has_content_length = false;
    for (const auto& [k, v] : req.headers) {
        if (k.empty() || contains_crlf_or_nul(k) || contains_crlf_or_nul(v)) {
            return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                          "CRLF or NUL in HTTP header");
        }
        if (to_lower_ascii(k) == "content-length") {
            has_content_length = true;
        }
        out += k;
        out += ": ";
        out += v;
        out += "\r\n";
    }
    if (!req.body.empty() && !has_content_length) {
        out += "Content-Length: " + std::to_string(req.body.size()) + "\r\n";
    }
    out += "\r\n";

    std::vector<std::uint8_t> bytes(out.begin(), out.end());
    bytes.insert(bytes.end(), req.body.begin(), req.body.end());
    return result<std::vector<std::uint8_t>>::ok(std::move(bytes));
}

void_result http1_response_parser::parse_header_block(std::string_view block) {
    std::size_t line_end = block.find("\r\n");
    std::string_view status_line =
        (line_end == std::string_view::npos) ? block : block.substr(0, line_end);

    if (status_line.size() < 12 || !status_line.starts_with("HTTP/1.1 ")) {
        return void_result::err(error_code::protocol_violation, "invalid HTTP/1.1 status line");
    }
    int code = 0;
    auto [ptr, ec] = std::from_chars(status_line.data() + 9, status_line.data() + 12, code);
    if (ec != std::errc{} || ptr != status_line.data() + 12 || code < 100 || code > 599) {
        return void_result::err(error_code::protocol_violation, "invalid HTTP status code");
    }
    resp_.status_code = code;
    if (status_line.size() > 13 && status_line[12] == ' ') {
        resp_.reason = std::string(status_line.substr(13));
    }

    bool has_cl = false;
    bool has_te = false;
    bool is_chunked = false;
    std::size_t pos = (line_end == std::string_view::npos) ? block.size() : (line_end + 2);

    while (pos < block.size()) {
        std::size_t next = block.find("\r\n", pos);
        std::string_view line =
            (next == std::string_view::npos) ? block.substr(pos) : block.substr(pos, next - pos);
        pos = (next == std::string_view::npos) ? block.size() : (next + 2);
        if (line.empty())
            continue;

        if (resp_.headers.size() >= limits_.max_header_count) {
            return void_result::err(error_code::protocol_violation, "max_header_count exceeded");
        }
        std::size_t colon = line.find(':');
        if (colon == std::string_view::npos || colon == 0) {
            return void_result::err(error_code::protocol_violation, "malformed header line");
        }
        std::string_view name = line.substr(0, colon);
        // RFC 9112: no whitespace between field-name and colon
        if (name.back() == ' ' || name.back() == '\t') {
            return void_result::err(error_code::protocol_violation,
                                    "whitespace before header colon");
        }
        std::string_view val = trim_ows(line.substr(colon + 1));
        std::string lower_name = to_lower_ascii(name);

        if (lower_name == "content-length") {
            std::size_t parsed_cl = 0;
            auto [p, e] = std::from_chars(val.data(), val.data() + val.size(), parsed_cl);
            if (e != std::errc{} || p != val.data() + val.size()) {
                return void_result::err(error_code::protocol_violation, "invalid Content-Length");
            }
            if (has_cl && parsed_cl != content_length_) {
                return void_result::err(error_code::protocol_violation,
                                        "conflicting duplicate Content-Length");
            }
            has_cl = true;
            content_length_ = parsed_cl;
        } else if (lower_name == "transfer-encoding") {
            has_te = true;
            if (to_lower_ascii(val) == "chunked") {
                is_chunked = true;
            } else {
                return void_result::err(error_code::protocol_violation,
                                        "unsupported Transfer-Encoding");
            }
        }
        resp_.headers.emplace_back(std::string(name), std::string(val));
    }

    // Request/Response smuggling defense (SC-30, REQ-PRT-05): reject both TE and CL
    if (has_te && has_cl) {
        return void_result::err(error_code::protocol_violation,
                                "both Transfer-Encoding and Content-Length present");
    }

    // RFC 9110 §6.4.1 / §9.3.2: responses to HEAD, as well as 1xx, 204, and 304 responses,
    // never include a message body even when Content-Length or Transfer-Encoding is present.
    const bool bodyless_status = (resp_.status_code >= 100 && resp_.status_code < 200) ||
                                 resp_.status_code == 204 || resp_.status_code == 304;
    if (expect_no_body_ || bodyless_status) {
        state_ = parse_state::complete;
    } else if (is_chunked) {
        state_ = parse_state::body_chunk_size;
    } else if (has_cl) {
        if (content_length_ > limits_.max_body_bytes) {
            return void_result::err(error_code::protocol_violation,
                                    "Content-Length exceeds max_body_bytes");
        }
        state_ = (content_length_ == 0) ? parse_state::complete : parse_state::body_fixed;
    } else {
        state_ = parse_state::complete;
    }
    return kcenon::network::ok();
}

result<bool> http1_response_parser::feed(std::span<const std::uint8_t> data) {
    if (state_ == parse_state::complete) {
        return result<bool>::ok(true);
    }
    if (read_pos_ >= buf_.size()) {
        buf_.clear();
        read_pos_ = 0;
    }

    const bool zero_copy = buf_.empty();
    if (!zero_copy && !data.empty()) {
        buf_.append(reinterpret_cast<const char*>(data.data()), data.size());
    }
    const char* const base =
        zero_copy ? reinterpret_cast<const char*>(data.data()) : buf_.data();
    const std::size_t total = zero_copy ? data.size() : buf_.size();
    std::size_t pos = zero_copy ? 0 : read_pos_;

    auto sync_buf = [&]() {
        if (zero_copy) {
            if (pos < total) {
                buf_.assign(base + pos, total - pos);
            }
        } else {
            if (pos >= buf_.size()) {
                buf_.clear();
            } else if (pos > 0) {
                buf_.erase(0, pos);
            }
        }
        read_pos_ = 0;
    };

    while (state_ != parse_state::complete) {
        const std::size_t avail = total - pos;
        const std::string_view view(avail > 0 ? base + pos : "", avail);

        if (state_ == parse_state::headers) {
            std::size_t sep = view.find("\r\n\r\n");
            if (sep == std::string_view::npos) {
                if (avail > limits_.max_header_bytes) {
                    return result<bool>::err(error_code::protocol_violation,
                                             "header block exceeds limit");
                }
                sync_buf();
                return result<bool>::ok(false);
            }
            if (sep > limits_.max_header_bytes) {
                return result<bool>::err(error_code::protocol_violation,
                                         "header block exceeds limit");
            }
            auto st = parse_header_block(view.substr(0, sep));
            if (st.is_err()) {
                return result<bool>::err(st.error());
            }
            pos += sep + 4;
        } else if (state_ == parse_state::body_fixed) {
            std::size_t need = content_length_ - resp_.body.size();
            std::size_t take = std::min(need, avail);
            if (take > 0) {
                const auto* ptr = reinterpret_cast<const std::uint8_t*>(base + pos);
                resp_.body.insert(resp_.body.end(), ptr, ptr + take);
                pos += take;
            }
            if (resp_.body.size() == content_length_) {
                state_ = parse_state::complete;
            } else {
                sync_buf();
                return result<bool>::ok(false);
            }
        } else if (state_ == parse_state::body_chunk_size) {
            std::size_t crlf = view.find("\r\n");
            if (crlf == std::string_view::npos) {
                if (avail > 64) {
                    return result<bool>::err(error_code::protocol_violation,
                                             "chunk size line too long");
                }
                sync_buf();
                return result<bool>::ok(false);
            }
            std::string_view line = view.substr(0, crlf);
            if (auto semi = line.find(';'); semi != std::string_view::npos) {
                line = line.substr(0, semi);
            }
            line = trim_ows(line);
            std::size_t csz = 0;
            auto [p, e] = std::from_chars(line.data(), line.data() + line.size(), csz, 16);
            if (e != std::errc{} || p != line.data() + line.size()) {
                return result<bool>::err(error_code::protocol_violation, "invalid hex chunk size");
            }
            pos += crlf + 2;
            if (csz == 0) {
                state_ = parse_state::body_chunk_trailers;
            } else {
                if (resp_.body.size() + csz > limits_.max_body_bytes) {
                    return result<bool>::err(error_code::protocol_violation,
                                             "chunked body exceeds max_body_bytes");
                }
                current_chunk_remaining_ = csz;
                state_ = parse_state::body_chunk_data;
            }
        } else if (state_ == parse_state::body_chunk_data) {
            std::size_t take = std::min(current_chunk_remaining_, avail);
            if (take > 0) {
                const auto* ptr = reinterpret_cast<const std::uint8_t*>(base + pos);
                resp_.body.insert(resp_.body.end(), ptr, ptr + take);
                pos += take;
            }
            current_chunk_remaining_ -= take;
            if (current_chunk_remaining_ == 0) {
                state_ = parse_state::body_chunk_crlf;
            } else {
                sync_buf();
                return result<bool>::ok(false);
            }
        } else if (state_ == parse_state::body_chunk_crlf) {
            if (avail < 2) {
                sync_buf();
                return result<bool>::ok(false);
            }
            if (view[0] != '\r' || view[1] != '\n') {
                return result<bool>::err(error_code::protocol_violation,
                                         "missing CRLF after chunk data");
            }
            pos += 2;
            state_ = parse_state::body_chunk_size;
        } else if (state_ == parse_state::body_chunk_trailers) {
            if (avail < 2) {
                sync_buf();
                return result<bool>::ok(false);
            }
            if (view[0] == '\r' && view[1] == '\n') {
                pos += 2;
                state_ = parse_state::complete;
            } else {
                std::size_t end_t = view.find("\r\n\r\n");
                if (end_t == std::string_view::npos) {
                    sync_buf();
                    return result<bool>::ok(false);
                }
                pos += end_t + 4;
                state_ = parse_state::complete;
            }
        }
    }
    sync_buf();
    return result<bool>::ok(true);
}

result<std::vector<std::uint8_t>> serialize_http1_response(const http_response& resp) {
    if (resp.status_code < 100 || resp.status_code > 999) {
        return result<std::vector<std::uint8_t>>::err(error_code::invalid_argument,
                                                      "HTTP status code out of range");
    }
    const std::string reason = resp.reason.empty() ? "OK" : resp.reason;
    if (contains_crlf_or_nul(reason)) {
        return result<std::vector<std::uint8_t>>::err(error_code::protocol_violation,
                                                      "CRLF/NUL injection in HTTP reason phrase");
    }

    std::string out = "HTTP/1.1 " + std::to_string(resp.status_code) + " " + reason + "\r\n";
    bool has_cl = false;
    bool has_te = false;
    for (const auto& [k, v] : resp.headers) {
        if (k.empty() || contains_crlf_or_nul(k) || contains_crlf_or_nul(v)) {
            return result<std::vector<std::uint8_t>>::err(
                error_code::protocol_violation, "CRLF/NUL injection in HTTP response header");
        }
        if (iequals(k, "Content-Length"))
            has_cl = true;
        if (iequals(k, "Transfer-Encoding"))
            has_te = true;
        out += k + ": " + v + "\r\n";
    }
    if (!has_cl && !has_te) {
        out += "Content-Length: " + std::to_string(resp.body.size()) + "\r\n";
    }
    out += "\r\n";
    std::vector<std::uint8_t> bytes(out.begin(), out.end());
    bytes.insert(bytes.end(), resp.body.begin(), resp.body.end());
    return result<std::vector<std::uint8_t>>::ok(std::move(bytes));
}

void_result http1_request_parser::parse_header_block(std::string_view block) {
    std::size_t line_end = block.find("\r\n");
    if (line_end == std::string_view::npos) {
        return void_result::err(error_code::protocol_violation, "missing HTTP request line");
    }
    std::string_view req_line = block.substr(0, line_end);
    std::size_t sp1 = req_line.find(' ');
    if (sp1 == std::string_view::npos || sp1 == 0) {
        return void_result::err(error_code::protocol_violation, "malformed HTTP request line");
    }
    std::size_t sp2 = req_line.find(' ', sp1 + 1);
    if (sp2 == std::string_view::npos || sp2 == sp1 + 1) {
        return void_result::err(error_code::protocol_violation, "malformed HTTP request target");
    }
    std::string_view method = req_line.substr(0, sp1);
    std::string_view target = req_line.substr(sp1 + 1, sp2 - sp1 - 1);
    std::string_view ver = req_line.substr(sp2 + 1);
    if (ver != "HTTP/1.1" && ver != "HTTP/1.0") {
        return void_result::err(error_code::protocol_violation, "unsupported HTTP request version");
    }
    req_.method.assign(method.begin(), method.end());
    req_.target.assign(target.begin(), target.end());

    bool has_cl = false;
    bool has_te = false;
    std::size_t cl_val = 0;
    std::size_t header_count = 0;

    std::size_t pos = line_end + 2;
    while (pos < block.size()) {
        std::size_t next = block.find("\r\n", pos);
        if (next == std::string_view::npos)
            next = block.size();
        std::string_view line = block.substr(pos, next - pos);
        pos = next + 2;
        if (line.empty())
            break;

        if (++header_count > limits_.max_header_count) {
            return void_result::err(error_code::protocol_violation,
                                    "too many HTTP request headers");
        }
        std::size_t colon = line.find(':');
        if (colon == std::string_view::npos || colon == 0) {
            return void_result::err(error_code::protocol_violation,
                                    "malformed HTTP request header");
        }
        std::string_view k = line.substr(0, colon);
        std::string_view v = trim_ows(line.substr(colon + 1));

        if (iequals(k, "Content-Length")) {
            std::size_t parsed = 0;
            if (!parse_dec(v, parsed)) {
                return void_result::err(error_code::protocol_violation, "invalid Content-Length");
            }
            if (has_cl && parsed != cl_val) {
                return void_result::err(error_code::protocol_violation,
                                        "conflicting duplicate Content-Length");
            }
            has_cl = true;
            cl_val = parsed;
        } else if (iequals(k, "Transfer-Encoding")) {
            has_te = true;
            if (!iequals(v, "chunked")) {
                return void_result::err(error_code::protocol_violation,
                                        "unsupported Transfer-Encoding");
            }
        }
        req_.headers.emplace_back(std::string(k), std::string(v));
    }

    if (has_cl && has_te) {
        return void_result::err(error_code::protocol_violation,
                                "smuggling rejected: both Content-Length and Transfer-Encoding");
    }
    if (has_te) {
        state_ = parse_state::body_chunk_size;
    } else if (has_cl) {
        if (cl_val > limits_.max_body_bytes) {
            return void_result::err(error_code::protocol_violation,
                                    "request Content-Length exceeds limit");
        }
        content_length_ = cl_val;
        state_ = (cl_val == 0) ? parse_state::complete : parse_state::body_fixed;
    } else {
        state_ = parse_state::complete;
    }
    return kcenon::network::ok();
}

result<bool> http1_request_parser::feed(std::span<const std::uint8_t> data) {
    if (state_ == parse_state::complete)
        return result<bool>::ok(true);
    if (read_pos_ >= buf_.size()) {
        buf_.clear();
        read_pos_ = 0;
    }

    const bool zero_copy = buf_.empty();
    if (!zero_copy && !data.empty()) {
        buf_.append(reinterpret_cast<const char*>(data.data()), data.size());
    }
    const char* const base =
        zero_copy ? reinterpret_cast<const char*>(data.data()) : buf_.data();
    const std::size_t total = zero_copy ? data.size() : buf_.size();
    std::size_t pos = zero_copy ? 0 : read_pos_;

    auto sync_buf = [&]() {
        if (zero_copy) {
            if (pos < total) {
                buf_.assign(base + pos, total - pos);
            }
        } else {
            if (pos >= buf_.size()) {
                buf_.clear();
            } else if (pos > 0) {
                buf_.erase(0, pos);
            }
        }
        read_pos_ = 0;
    };

    while (state_ != parse_state::complete) {
        const std::size_t avail = total - pos;
        const std::string_view view(avail > 0 ? base + pos : "", avail);

        if (state_ == parse_state::headers) {
            std::size_t hdr_end = view.find("\r\n\r\n");
            if (hdr_end == std::string::npos) {
                if (avail > limits_.max_header_bytes) {
                    return result<bool>::err(error_code::protocol_violation,
                                             "HTTP request header block exceeds limit");
                }
                sync_buf();
                return result<bool>::ok(false);
            }
            if (hdr_end > limits_.max_header_bytes) {
                return result<bool>::err(error_code::protocol_violation,
                                         "HTTP request header block exceeds limit");
            }
            auto r = parse_header_block(view.substr(0, hdr_end));
            pos += hdr_end + 4;
            if (r.is_err()) {
                sync_buf();
                return result<bool>::err(r.error());
            }
        } else if (state_ == parse_state::body_fixed) {
            std::size_t need = content_length_ - req_.body.size();
            std::size_t take = std::min(need, avail);
            if (take > 0) {
                const auto* ptr = reinterpret_cast<const std::uint8_t*>(base + pos);
                req_.body.insert(req_.body.end(), ptr, ptr + take);
                pos += take;
            }
            if (req_.body.size() == content_length_) {
                state_ = parse_state::complete;
            } else {
                sync_buf();
                return result<bool>::ok(false);
            }
        } else if (state_ == parse_state::body_chunk_size) {
            std::size_t line_end = view.find("\r\n");
            if (line_end == std::string::npos) {
                if (avail > 64) {
                    return result<bool>::err(error_code::protocol_violation,
                                             "chunk size line too long");
                }
                sync_buf();
                return result<bool>::ok(false);
            }
            std::string_view sz_str = view.substr(0, line_end);
            std::size_t semi = sz_str.find(';');
            if (semi != std::string_view::npos)
                sz_str = sz_str.substr(0, semi);
            sz_str = trim_ows(sz_str);
            std::size_t chunk_sz = 0;
            if (!parse_hex(sz_str, chunk_sz)) {
                return result<bool>::err(error_code::protocol_violation, "invalid chunk size");
            }
            pos += line_end + 2;
            if (chunk_sz == 0) {
                state_ = parse_state::body_chunk_trailers;
            } else {
                if (req_.body.size() + chunk_sz > limits_.max_body_bytes) {
                    return result<bool>::err(error_code::protocol_violation,
                                             "chunked request body exceeds limit");
                }
                current_chunk_remaining_ = chunk_sz;
                state_ = parse_state::body_chunk_data;
            }
        } else if (state_ == parse_state::body_chunk_data) {
            std::size_t take = std::min(current_chunk_remaining_, avail);
            if (take == 0) {
                sync_buf();
                return result<bool>::ok(false);
            }
            const auto* ptr = reinterpret_cast<const std::uint8_t*>(base + pos);
            req_.body.insert(req_.body.end(), ptr, ptr + take);
            pos += take;
            current_chunk_remaining_ -= take;
            if (current_chunk_remaining_ == 0) {
                state_ = parse_state::body_chunk_crlf;
            }
        } else if (state_ == parse_state::body_chunk_crlf) {
            if (avail < 2) {
                sync_buf();
                return result<bool>::ok(false);
            }
            if (view[0] != '\r' || view[1] != '\n') {
                return result<bool>::err(error_code::protocol_violation,
                                         "missing CRLF after request chunk");
            }
            pos += 2;
            state_ = parse_state::body_chunk_size;
        } else if (state_ == parse_state::body_chunk_trailers) {
            if (avail < 2) {
                sync_buf();
                return result<bool>::ok(false);
            }
            if (view[0] == '\r' && view[1] == '\n') {
                pos += 2;
                state_ = parse_state::complete;
            } else {
                std::size_t end_t = view.find("\r\n\r\n");
                if (end_t == std::string::npos) {
                    sync_buf();
                    return result<bool>::ok(false);
                }
                pos += end_t + 4;
                state_ = parse_state::complete;
            }
        }
    }
    sync_buf();
    return result<bool>::ok(true);
}

}  // namespace kcenon::network::http_internal
