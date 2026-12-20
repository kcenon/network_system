// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "ws/ws_stream_adapter.h"

#include <kcenon/network/grpc/grpc_gzip.h>

#include <algorithm>
#include <cctype>

namespace kcenon::network::ws_internal {

namespace {
std::string to_lower_copy(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string trim_ws(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix(1);
    return std::string(s);
}

std::vector<std::string> split_csv_tokens(std::string_view s) {
    std::vector<std::string> out;
    std::size_t pos = 0;
    while (pos <= s.size()) {
        std::size_t comma = s.find(',', pos);
        std::string_view part =
            (comma == std::string_view::npos) ? s.substr(pos) : s.substr(pos, comma - pos);
        auto tok = trim_ws(part);
        if (!tok.empty()) {
            out.push_back(std::move(tok));
        }
        if (comma == std::string_view::npos) {
            break;
        }
        pos = comma + 1;
    }
    return out;
}

bool has_permessage_deflate_ext(std::string_view ext_hdr) {
    for (const auto& item : split_csv_tokens(ext_hdr)) {
        const auto semi = item.find(';');
        const std::string name = to_lower_copy(trim_ws(std::string_view(item).substr(0, semi)));
        if (name == "permessage-deflate") {
            return true;
        }
    }
    return false;
}

result<std::vector<std::uint8_t>> ws_inflate_payload(std::span<const std::uint8_t> compressed,
                                                     std::size_t max_output_bytes) {
    // RFC 7692 §7.2.2: append 0x00 0x00 0xFF 0xFF tail before inflating.
    std::vector<std::uint8_t> buf;
    buf.reserve(compressed.size() + 4);
    buf.insert(buf.end(), compressed.begin(), compressed.end());
    buf.push_back(0x00);
    buf.push_back(0x00);
    buf.push_back(0xFF);
    buf.push_back(0xFF);
    return grpc::inflate_raw(buf, max_output_bytes, true);
}
}  // namespace

ws_stream_adapter::ws_stream_adapter(internal::stream_conn* conn, ws_role role, ws_limits limits)
    : conn_(conn)
    , role_(role)
    , limits_(limits)
    , decoder_(role == ws_role::server, limits) {
}  // server expects masked; client expects unmasked

ws_stream_adapter::ws_stream_adapter(transport_send_fn send_fn, transport_close_fn close_fn,
                                     ws_role role, ws_limits limits)
    : conn_(nullptr)
    , send_fn_(std::move(send_fn))
    , close_fn_(std::move(close_fn))
    , role_(role)
    , limits_(limits)
    , decoder_(role == ws_role::server, limits) {}

void ws_stream_adapter::on_transport_bytes(const std::uint8_t* data, std::size_t n) {
    if (state_ == ws_state::handshaking) {
        handle_handshake_bytes(data, n);
    } else if (state_ == ws_state::open || state_ == ws_state::closing) {
        handle_frame_bytes(std::span<const std::uint8_t>(data, n));
    }
}

void ws_stream_adapter::on_transport_closed(int err) {
    if (state_ != ws_state::closed) {
        state_ = ws_state::closed;
        if (on_close_) {
            auto cb = std::move(on_close_);
            cb(err);
        }
    }
}

void_result ws_stream_adapter::send_raw(std::vector<std::uint8_t> bytes,
                                        internal::send_priority prio) {
    if (conn_) {
        return conn_->send(std::move(bytes), prio);
    }
    if (send_fn_) {
        return send_fn_(std::move(bytes), prio);
    }
    return void_result::err(error_code::connection_closed, "transport unavailable");
}

void ws_stream_adapter::install_callbacks() {
    if (!conn_)
        return;
    conn_->set_recv_callback(
        [this](const std::uint8_t* data, std::size_t n) { on_transport_bytes(data, n); });
    conn_->set_close_callback([this](int err) { on_transport_closed(err); });
}

void_result ws_stream_adapter::start_client_handshake(const std::string& host,
                                                      const std::string& target,
                                                      const std::string& client_key_b64) {
    if (conn_ && conn_->is_closed()) {
        return void_result::err(error_code::connection_closed, "stream_conn unavailable");
    }
    if (!conn_ && !send_fn_) {
        return void_result::err(error_code::connection_closed, "transport unavailable");
    }
    if (role_ != ws_role::client) {
        return void_result::err(error_code::invalid_state, "not a client adapter");
    }
    expected_accept_ = compute_ws_accept_key(client_key_b64);
    state_ = ws_state::handshaking;
    if (conn_) {
        install_callbacks();
        if (auto r = conn_->start_read(); r.is_err())
            return r;
    }

    std::string req = "GET " + target +
                      " HTTP/1.1\r\n"
                      "Host: " +
                      host +
                      "\r\n"
                      "Upgrade: websocket\r\n"
                      "Connection: Upgrade\r\n"
                      "Sec-WebSocket-Key: " +
                      client_key_b64 +
                      "\r\n"
                      "Sec-WebSocket-Version: 13\r\n";
    if (!subprotocols_.empty()) {
        req += "Sec-WebSocket-Protocol: ";
        for (std::size_t i = 0; i < subprotocols_.size(); ++i) {
            if (i > 0) {
                req += ", ";
            }
            req += subprotocols_[i];
        }
        req += "\r\n";
    }
    if (enable_deflate_) {
        req +=
            "Sec-WebSocket-Extensions: permessage-deflate; client_no_context_takeover; "
            "server_no_context_takeover\r\n";
    }
    req += "\r\n";
    return send_raw(std::vector<std::uint8_t>(req.begin(), req.end()));
}

void_result ws_stream_adapter::start_server_handshake() {
    if (conn_ && conn_->is_closed()) {
        return void_result::err(error_code::connection_closed, "stream_conn unavailable");
    }
    if (!conn_ && !send_fn_) {
        return void_result::err(error_code::connection_closed, "transport unavailable");
    }
    if (role_ != ws_role::server) {
        return void_result::err(error_code::invalid_state, "not a server adapter");
    }
    state_ = ws_state::handshaking;
    if (conn_) {
        install_callbacks();
        return conn_->start_read();
    }
    return kcenon::network::ok();
}

void ws_stream_adapter::handle_handshake_bytes(const std::uint8_t* data, std::size_t n) {
    handshake_buf_.append(reinterpret_cast<const char*>(data), n);
    if (handshake_buf_.size() > 16 * 1024) {
        fail_and_close(error_code::protocol_violation);
        return;
    }
    const auto end_pos = handshake_buf_.find("\r\n\r\n");
    if (end_pos == std::string::npos)
        return;

    const std::string block = handshake_buf_.substr(0, end_pos);
    const std::string leftover = handshake_buf_.substr(end_pos + 4);
    handshake_buf_.clear();

    if (role_ == ws_role::client) {
        // Verify 101 Switching Protocols + Sec-WebSocket-Accept
        if (block.find("101") == std::string::npos ||
            block.find(expected_accept_) == std::string::npos) {
            fail_and_close(error_code::protocol_violation);
            return;
        }
        // Parse optional Sec-WebSocket-Protocol and Sec-WebSocket-Extensions
        std::size_t pos = 0;
        while (pos < block.size()) {
            std::size_t eol = block.find("\r\n", pos);
            if (eol == std::string::npos)
                eol = block.size();
            std::string_view line(block.data() + pos, eol - pos);
            const auto colon = line.find(':');
            if (colon != std::string_view::npos) {
                const std::string key = to_lower_copy(line.substr(0, colon));
                const std::string val = trim_ws(line.substr(colon + 1));
                if (key == "sec-websocket-protocol") {
                    if (std::find(subprotocols_.begin(), subprotocols_.end(), val) ==
                        subprotocols_.end()) {
                        fail_and_close(error_code::protocol_violation);
                        return;
                    }
                    negotiated_subprotocol_ = val;
                } else if (key == "sec-websocket-extensions") {
                    if (enable_deflate_ && has_permessage_deflate_ext(val)) {
                        deflate_negotiated_ = true;
                        decoder_.set_allow_rsv1(true);
                    }
                }
            }
            pos = eol + 2;
        }
        state_ = ws_state::open;
        if (on_open_)
            on_open_();
    } else {
        // Validate request target path (C-32) and parse Sec-WebSocket-Key from HTTP upgrade request
        if (!expected_path_.empty()) {
            const auto first_eol = block.find("\r\n");
            const std::string_view req_line = (first_eol == std::string::npos)
                                                  ? std::string_view(block)
                                                  : std::string_view(block.data(), first_eol);
            const auto sp1 = req_line.find(' ');
            const auto sp2 = (sp1 != std::string_view::npos) ? req_line.find(' ', sp1 + 1)
                                                             : std::string_view::npos;
            std::string_view req_target =
                (sp1 != std::string_view::npos && sp2 != std::string_view::npos && sp2 > sp1 + 1)
                    ? req_line.substr(sp1 + 1, sp2 - sp1 - 1)
                    : std::string_view{};
            const auto qpos = req_target.find('?');
            if (qpos != std::string_view::npos)
                req_target = req_target.substr(0, qpos);
            if (req_target != expected_path_) {
                const std::string resp404 =
                    "HTTP/1.1 404 Not Found\r\n"
                    "Content-Length: 0\r\n"
                    "Connection: close\r\n\r\n";
                (void)send_raw(std::vector<std::uint8_t>(resp404.begin(), resp404.end()));
                fail_and_close(error_code::protocol_violation);
                return;
            }
        }
        std::string client_key;
        std::string client_protocols_hdr;
        std::string client_extensions_hdr;
        std::size_t pos = 0;
        while (pos < block.size()) {
            std::size_t eol = block.find("\r\n", pos);
            if (eol == std::string::npos)
                eol = block.size();
            std::string_view line(block.data() + pos, eol - pos);
            const auto colon = line.find(':');
            if (colon != std::string_view::npos) {
                const std::string key = to_lower_copy(line.substr(0, colon));
                if (key == "sec-websocket-key") {
                    client_key = trim_ws(line.substr(colon + 1));
                } else if (key == "sec-websocket-protocol") {
                    if (!client_protocols_hdr.empty())
                        client_protocols_hdr += ", ";
                    client_protocols_hdr += trim_ws(line.substr(colon + 1));
                } else if (key == "sec-websocket-extensions") {
                    if (!client_extensions_hdr.empty())
                        client_extensions_hdr += ", ";
                    client_extensions_hdr += trim_ws(line.substr(colon + 1));
                }
            }
            pos = eol + 2;
        }
        if (client_key.empty()) {
            fail_and_close(error_code::protocol_violation);
            return;
        }
        if (!subprotocols_.empty() && !client_protocols_hdr.empty()) {
            for (const auto& offered : split_csv_tokens(client_protocols_hdr)) {
                if (std::find(subprotocols_.begin(), subprotocols_.end(), offered) !=
                    subprotocols_.end()) {
                    negotiated_subprotocol_ = offered;
                    break;
                }
            }
        }
        if (enable_deflate_ && !client_extensions_hdr.empty() &&
            has_permessage_deflate_ext(client_extensions_hdr)) {
            deflate_negotiated_ = true;
            decoder_.set_allow_rsv1(true);
        }
        const std::string accept = compute_ws_accept_key(client_key);
        std::string resp =
            "HTTP/1.1 101 Switching Protocols\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Accept: " +
            accept + "\r\n";
        if (!negotiated_subprotocol_.empty()) {
            resp += "Sec-WebSocket-Protocol: " + negotiated_subprotocol_ + "\r\n";
        }
        if (deflate_negotiated_) {
            resp +=
                "Sec-WebSocket-Extensions: permessage-deflate; client_no_context_takeover; "
                "server_no_context_takeover\r\n";
        }
        resp += "\r\n";
        if (send_raw(std::vector<std::uint8_t>(resp.begin(), resp.end())).is_err()) {
            fail_and_close(error_code::io_error);
            return;
        }
        state_ = ws_state::open;
        if (on_open_)
            on_open_();
    }

    if (!leftover.empty() && state_ == ws_state::open) {
        handle_frame_bytes(std::span<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(leftover.data()), leftover.size()));
    }
}

void ws_stream_adapter::handle_frame_bytes(std::span<const std::uint8_t> bytes) {
    auto decoded = decoder_.feed(bytes);
    if (decoded.is_err()) {
        fail_and_close(decoded.error().code);
        return;
    }
    const bool mask_out = (role_ == ws_role::client);
    for (auto& f : decoded.value()) {
        if (f.opcode == ws_opcode::ping) {
            // Auto-reply Pong over control-frame K_max budget (ADR-006)
            if (auto enc = encode_ws_frame_view(true, ws_opcode::pong, false, f.payload, mask_out);
                enc.is_ok()) {
                (void)send_raw(std::move(enc.value()), internal::send_priority::control);
            }
            if (on_message_)
                on_message_(f.opcode, f.payload);
        } else if (f.opcode == ws_opcode::close) {
            if (state_ == ws_state::open) {
                state_ = ws_state::closing;
                if (auto enc =
                        encode_ws_frame_view(true, ws_opcode::close, false, f.payload, mask_out);
                    enc.is_ok()) {
                    (void)send_raw(std::move(enc.value()), internal::send_priority::control);
                }
            }
            if (on_message_)
                on_message_(f.opcode, f.payload);
            fail_and_close(0);
            return;
        } else if (f.opcode == ws_opcode::pong) {
            if (on_message_)
                on_message_(f.opcode, f.payload);
        } else if (f.opcode == ws_opcode::continuation) {
            if (!frag_active_) {
                fail_and_close(error_code::protocol_violation);
                return;
            }
            if (frag_buf_.size() + f.payload.size() > limits_.max_frame_payload) {
                fail_and_close(error_code::message_too_large);
                return;
            }
            frag_buf_.insert(frag_buf_.end(), f.payload.begin(), f.payload.end());
            if (f.fin) {
                const ws_opcode op = frag_opcode_;
                const bool was_compressed = frag_compressed_;
                std::vector<std::uint8_t> msg = std::move(frag_buf_);
                frag_buf_.clear();
                frag_active_ = false;
                frag_compressed_ = false;
                if (was_compressed) {
                    auto inf = ws_inflate_payload(msg, limits_.max_frame_payload);
                    if (inf.is_err()) {
                        fail_and_close(inf.error().code);
                        return;
                    }
                    msg = std::move(inf.value());
                }
                if (op == ws_opcode::text && !is_valid_utf8(msg)) {
                    fail_and_close(error_code::protocol_violation);
                    return;
                }
                if (on_message_)
                    on_message_(op, msg);
            }
        } else {
            // Data frame (text or binary)
            if (frag_active_) {
                fail_and_close(error_code::protocol_violation);
                return;
            }
            if (!f.fin) {
                frag_active_ = true;
                frag_compressed_ = f.rsv1;
                frag_opcode_ = f.opcode;
                frag_buf_ = std::move(f.payload);
            } else {
                if (f.rsv1) {
                    auto inf = ws_inflate_payload(f.payload, limits_.max_frame_payload);
                    if (inf.is_err()) {
                        fail_and_close(inf.error().code);
                        return;
                    }
                    if (f.opcode == ws_opcode::text && !is_valid_utf8(inf.value())) {
                        fail_and_close(error_code::protocol_violation);
                        return;
                    }
                    if (on_message_)
                        on_message_(f.opcode, inf.value());
                } else {
                    if (on_message_)
                        on_message_(f.opcode, f.payload);
                }
            }
        }
    }
}

void_result ws_stream_adapter::send_text(std::string_view text) {
    if (state_ != ws_state::open) {
        return void_result::err(error_code::invalid_state, "WebSocket not open");
    }
    const std::span<const std::uint8_t> raw(
        reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
    const bool mask_out = (role_ == ws_role::client);
    if (deflate_negotiated_ && raw.size() >= deflate_min_bytes_) {
        auto comp = grpc::deflate_raw(raw);
        if (comp.size() < raw.size()) {
            auto enc = encode_ws_frame_view(true, ws_opcode::text, true, comp, mask_out);
            if (enc.is_err())
                return void_result::err(enc.error().code, enc.error().message);
            return send_raw(std::move(enc.value()), internal::send_priority::data);
        }
    }
    auto enc = encode_ws_frame_view(true, ws_opcode::text, false, raw, mask_out);
    if (enc.is_err())
        return void_result::err(enc.error().code, enc.error().message);
    return send_raw(std::move(enc.value()), internal::send_priority::data);
}

void_result ws_stream_adapter::send_binary(std::span<const std::uint8_t> data) {
    if (state_ != ws_state::open) {
        return void_result::err(error_code::invalid_state, "WebSocket not open");
    }
    const bool mask_out = (role_ == ws_role::client);
    if (deflate_negotiated_ && data.size() >= deflate_min_bytes_) {
        auto comp = grpc::deflate_raw(data);
        if (comp.size() < data.size()) {
            auto enc = encode_ws_frame_view(true, ws_opcode::binary, true, comp, mask_out);
            if (enc.is_err())
                return void_result::err(enc.error().code, enc.error().message);
            return send_raw(std::move(enc.value()), internal::send_priority::data);
        }
    }
    auto enc = encode_ws_frame_view(true, ws_opcode::binary, false, data, mask_out);
    if (enc.is_err())
        return void_result::err(enc.error().code, enc.error().message);
    return send_raw(std::move(enc.value()), internal::send_priority::data);
}

void_result ws_stream_adapter::send_ping(std::span<const std::uint8_t> data) {
    if (state_ != ws_state::open) {
        return void_result::err(error_code::invalid_state, "WebSocket not open");
    }
    auto enc = encode_ws_frame_view(true, ws_opcode::ping, false, data, role_ == ws_role::client);
    if (enc.is_err())
        return void_result::err(enc.error().code, enc.error().message);
    return send_raw(std::move(enc.value()), internal::send_priority::control);
}

void_result ws_stream_adapter::send_close(std::uint16_t status_code) {
    if (state_ != ws_state::open) {
        return void_result::err(error_code::invalid_state, "WebSocket not open");
    }
    state_ = ws_state::closing;
    const std::uint8_t payload[2] = {
        static_cast<std::uint8_t>((status_code >> 8) & 0xFF),
        static_cast<std::uint8_t>(status_code & 0xFF),
    };
    auto enc = encode_ws_frame_view(true, ws_opcode::close, false, payload, role_ == ws_role::client);
    if (enc.is_err())
        return void_result::err(enc.error().code, enc.error().message);
    return send_raw(std::move(enc.value()), internal::send_priority::control);
}

void ws_stream_adapter::fail_and_close(int code) {
    if (conn_) {
        conn_->close(code);
    } else if (close_fn_) {
        close_fn_(code);
    }
}

}  // namespace kcenon::network::ws_internal
