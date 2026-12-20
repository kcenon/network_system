// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "http2/h2_connection.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>

namespace kcenon::network::http2_internal {

namespace {

constexpr char k_client_preface[] = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
constexpr std::size_t k_client_preface_len = 24;

std::string to_lower_copy(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

void write_u16_be(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
}

void write_u32_be(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
}

void store_u32_be(std::uint8_t* dst, std::uint32_t v) noexcept {
    dst[0] = static_cast<std::uint8_t>((v >> 24) & 0xFF);
    dst[1] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
    dst[2] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
    dst[3] = static_cast<std::uint8_t>(v & 0xFF);
}

std::uint32_t read_u32_be(const std::uint8_t* p) {
    return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
           (static_cast<std::uint32_t>(p[2]) << 8) | static_cast<std::uint32_t>(p[3]);
}

}  // namespace

h2_connection::h2_connection(h2_role role, http2::h2_limits limits)
    : role_(role)
    , limits_(limits)
    , hpack_(limits.header_table_size, limits.max_header_list_size)
    , preface_received_(role == h2_role::client) {}

void h2_connection::start() {
    if (role_ == h2_role::client) {
        tx_buf_.insert(
            tx_buf_.end(), reinterpret_cast<const std::uint8_t*>(k_client_preface),
            reinterpret_cast<const std::uint8_t*>(k_client_preface) + k_client_preface_len);
    }
    emit_settings();
}

void h2_connection::emit_settings() {
    std::vector<std::uint8_t> payload;
    payload.reserve(36);
    // SETTINGS_MAX_CONCURRENT_STREAMS (0x3)
    write_u16_be(payload, 0x0003);
    write_u32_be(payload, limits_.max_concurrent_streams);
    // SETTINGS_INITIAL_WINDOW_SIZE (0x4)
    write_u16_be(payload, 0x0004);
    write_u32_be(payload, limits_.initial_window_size);
    // SETTINGS_MAX_FRAME_SIZE (0x5)
    write_u16_be(payload, 0x0005);
    write_u32_be(payload, limits_.max_frame_size);
    // SETTINGS_MAX_HEADER_LIST_SIZE (0x6)
    write_u16_be(payload, 0x0006);
    write_u32_be(payload, limits_.max_header_list_size);
    if (limits_.enable_connect_protocol) {
        // RFC 8441 SETTINGS_ENABLE_CONNECT_PROTOCOL (0x8)
        write_u16_be(payload, 0x0008);
        write_u32_be(payload, 1);
    }
    if (limits_.no_rfc7540_priorities) {
        // RFC 9218 SETTINGS_NO_RFC7540_PRIORITIES (0x9)
        write_u16_be(payload, 0x0009);
        write_u32_be(payload, 1);
    }
    write_frame(h2_frame_type::settings, 0x00, 0, payload);
}

void h2_connection::write_frame(h2_frame_type type, std::uint8_t flags, std::uint32_t stream_id,
                                std::span<const std::uint8_t> payload) {
    const std::uint32_t len = static_cast<std::uint32_t>(payload.size());
    const std::size_t old_sz = tx_buf_.size();
    tx_buf_.resize(old_sz + 9 + payload.size());
    std::uint8_t* dst = tx_buf_.data() + old_sz;
    dst[0] = static_cast<std::uint8_t>((len >> 16) & 0xFF);
    dst[1] = static_cast<std::uint8_t>((len >> 8) & 0xFF);
    dst[2] = static_cast<std::uint8_t>(len & 0xFF);
    dst[3] = static_cast<std::uint8_t>(type);
    dst[4] = flags;
    store_u32_be(dst + 5, stream_id & 0x7FFFFFFFU);
    if (!payload.empty()) {
        std::memcpy(dst + 9, payload.data(), payload.size());
    }
}

std::vector<std::uint8_t> h2_connection::take_outbound() {
    std::vector<std::uint8_t> out;
    out.swap(tx_buf_);
    return out;
}

void h2_connection::send_ping(std::uint64_t opaque_data) {
    std::array<std::uint8_t, 8> payload{};
    for (int i = 0; i < 8; ++i) {
        payload[static_cast<std::size_t>(i)] =
            static_cast<std::uint8_t>((opaque_data >> ((7 - i) * 8)) & 0xFF);
    }
    write_frame(h2_frame_type::ping, 0x00, 0, payload);
}

void h2_connection::send_goaway(http2::h2_error_code err) {
    if (goaway_sent_)
        return;
    goaway_sent_ = true;
    std::array<std::uint8_t, 8> payload{};
    store_u32_be(payload.data(), last_peer_stream_id_ & 0x7FFFFFFFU);
    store_u32_be(payload.data() + 4, static_cast<std::uint32_t>(err));
    write_frame(h2_frame_type::goaway, 0x00, 0, payload);
}

void h2_connection::submit_priority_update(std::uint32_t stream_id,
                                           const http::http_priority& prio) {
    if (stream_id == 0)
        return;
    const std::string field = http::format_http_priority(prio);
    std::vector<std::uint8_t> payload;
    payload.reserve(4 + field.size());
    write_u32_be(payload, stream_id & 0x7FFFFFFFU);
    payload.insert(payload.end(), field.begin(), field.end());
    write_frame(h2_frame_type::priority_update, 0x00, 0, payload);
    if (auto it = streams_.find(stream_id); it != streams_.end()) {
        it->second.priority = prio;
    } else {
        pending_priorities_[stream_id] = prio;
    }
}

http::http_priority h2_connection::stream_priority(std::uint32_t stream_id) const noexcept {
    if (auto it = streams_.find(stream_id); it != streams_.end()) {
        return it->second.priority;
    }
    if (auto pit = pending_priorities_.find(stream_id); pit != pending_priorities_.end()) {
        return pit->second;
    }
    return http::http_priority{};
}

void h2_connection::write_header_block(std::uint32_t stream_id,
                                       std::span<const std::uint8_t> hblock, bool end_stream) {
    const std::size_t max_sz = std::max<std::size_t>(16384, peer_max_frame_size_);
    if (hblock.size() <= max_sz) {
        const std::uint8_t flags =
            h2_flags::end_headers | (end_stream ? h2_flags::end_stream : std::uint8_t{0});
        write_frame(h2_frame_type::headers, flags, stream_id, hblock);
        return;
    }
    // Fragment oversized header block into HEADERS + CONTINUATION frames (RFC 9113 section 6.10)
    write_frame(h2_frame_type::headers, end_stream ? h2_flags::end_stream : std::uint8_t{0},
                stream_id, hblock.subspan(0, max_sz));
    std::size_t off = max_sz;
    while (off < hblock.size()) {
        const std::size_t chunk = std::min(max_sz, hblock.size() - off);
        const bool last = (off + chunk == hblock.size());
        write_frame(h2_frame_type::continuation, last ? h2_flags::end_headers : std::uint8_t{0},
                    stream_id, hblock.subspan(off, chunk));
        off += chunk;
    }
}

void h2_connection::queue_outbound_body(
    std::uint32_t stream_id, std::span<const std::uint8_t> body,
    const std::vector<std::pair<std::string, std::string>>& trailers, bool erase_after_send) {
    auto [it, inserted] = streams_.try_emplace(stream_id);
    auto& st = it->second;
    if (inserted) {
        st.send_window = static_cast<std::int64_t>(peer_initial_window_size_);
    }
    st.pending_data.assign(body.begin(), body.end());
    st.pending_offset = 0;
    st.pending_trailers.clear();
    for (const auto& [k, v] : trailers) {
        st.pending_trailers.emplace_back(to_lower_copy(k), v);
    }
    if (!st.pending_end_stream) {
        st.pending_end_stream = true;
        ++pending_send_streams_count_;
    }
    st.erase_after_send = erase_after_send;
    flush_flow_controlled_data();
}

void h2_connection::flush_flow_controlled_data() {
    if (pending_send_streams_count_ == 0) {
        return;
    }
    const std::size_t max_df = std::max<std::size_t>(16384, peer_max_frame_size_);
    to_erase_scratch_.clear();
    active_streams_scratch_.clear();
    for (auto& [sid, st] : streams_) {
        if (st.pending_end_stream) {
            active_streams_scratch_.push_back(
                active_stream_ref{sid, st.priority.urgency, st.priority.incremental, &st});
        }
    }
    if (active_streams_scratch_.empty()) {
        return;
    }

    auto finish_if_done = [&](std::uint32_t sid, stream_state& st) {
        if (st.pending_offset == st.pending_data.size()) {
            if (!st.pending_trailers.empty()) {
                auto tblock = hpack_.encode(st.pending_trailers);
                write_header_block(sid, tblock, true);
                st.pending_trailers.clear();
            }
            st.pending_data.clear();
            st.pending_offset = 0;
            st.pending_end_stream = false;
            if (pending_send_streams_count_ > 0) {
                --pending_send_streams_count_;
            }
            if (st.erase_after_send) {
                to_erase_scratch_.push_back(sid);
            }
        }
    };

    auto drain_stream_greedy = [&](std::uint32_t sid, stream_state& st) {
        while (st.pending_offset < st.pending_data.size()) {
            const std::int64_t avail = std::min(conn_send_window_, st.send_window);
            if (avail <= 0)
                break;
            const std::size_t remaining = st.pending_data.size() - st.pending_offset;
            const std::size_t chunk = std::min<std::size_t>(
                max_df, std::min<std::size_t>(remaining, static_cast<std::size_t>(avail)));
            const bool last_data = (st.pending_offset + chunk == st.pending_data.size());
            const bool send_end_stream = last_data && st.pending_trailers.empty();
            write_frame(h2_frame_type::data,
                        send_end_stream ? h2_flags::end_stream : std::uint8_t{0}, sid,
                        std::span<const std::uint8_t>(st.pending_data.data() + st.pending_offset,
                                                      chunk));
            st.pending_offset += chunk;
            conn_send_window_ -= static_cast<std::int64_t>(chunk);
            st.send_window -= static_cast<std::int64_t>(chunk);
        }
        finish_if_done(sid, st);
    };

    if (active_streams_scratch_.size() == 1) {
        auto& entry = active_streams_scratch_[0];
        drain_stream_greedy(entry.sid, *entry.st);
    } else {
        // RFC 9218 Extensible Priority Scheduler:
        // Order streams by urgency (0 = highest .. 7 = lowest), non-incremental before incremental,
        // then stream_id ascending. Incremental streams at the same urgency share bandwidth
        // round-robin.
        std::sort(active_streams_scratch_.begin(), active_streams_scratch_.end(),
                  [](const active_stream_ref& a, const active_stream_ref& b) {
                      if (a.urgency != b.urgency) {
                          return a.urgency < b.urgency;
                      }
                      if (a.incremental != b.incremental) {
                          return !a.incremental;
                      }
                      return a.sid < b.sid;
                  });

        std::size_t idx = 0;
        const std::size_t total = active_streams_scratch_.size();
        while (idx < total) {
            const std::uint8_t u = active_streams_scratch_[idx].urgency;
            while (idx < total && active_streams_scratch_[idx].urgency == u &&
                   !active_streams_scratch_[idx].incremental) {
                drain_stream_greedy(active_streams_scratch_[idx].sid,
                                    *active_streams_scratch_[idx].st);
                ++idx;
            }
            const std::size_t inc_begin = idx;
            while (idx < total && active_streams_scratch_[idx].urgency == u) {
                ++idx;
            }
            const std::size_t inc_end = idx;
            bool progress = (inc_begin < inc_end);
            while (progress) {
                progress = false;
                for (std::size_t k = inc_begin; k < inc_end; ++k) {
                    auto& entry = active_streams_scratch_[k];
                    auto& st = *entry.st;
                    if (!st.pending_end_stream) {
                        continue;
                    }
                    if (st.pending_offset < st.pending_data.size()) {
                        const std::int64_t avail = std::min(conn_send_window_, st.send_window);
                        if (avail <= 0)
                            continue;
                        const std::size_t remaining = st.pending_data.size() - st.pending_offset;
                        const std::size_t chunk = std::min<std::size_t>(
                            max_df,
                            std::min<std::size_t>(remaining, static_cast<std::size_t>(avail)));
                        const bool last_data =
                            (st.pending_offset + chunk == st.pending_data.size());
                        const bool send_end_stream = last_data && st.pending_trailers.empty();
                        write_frame(
                            h2_frame_type::data,
                            send_end_stream ? h2_flags::end_stream : std::uint8_t{0}, entry.sid,
                            std::span<const std::uint8_t>(
                                st.pending_data.data() + st.pending_offset, chunk));
                        st.pending_offset += chunk;
                        conn_send_window_ -= static_cast<std::int64_t>(chunk);
                        st.send_window -= static_cast<std::int64_t>(chunk);
                        progress = true;
                    }
                    finish_if_done(entry.sid, st);
                }
            }
        }
    }

    for (std::uint32_t sid : to_erase_scratch_) {
        streams_.erase(sid);
    }
}

result<std::uint32_t> h2_connection::submit_request(
    const http::http_request& req, const std::string& authority,
    const std::vector<std::pair<std::string, std::string>>& trailers) {
    if (role_ != h2_role::client) {
        return result<std::uint32_t>::err(error_code::invalid_state,
                                          "submit_request only valid on HTTP/2 client");
    }
    if (goaway_received_ || goaway_sent_) {
        return result<std::uint32_t>::err(error_code::connection_closed,
                                          "HTTP/2 connection is draining (GOAWAY)");
    }
    const std::uint32_t sid = next_stream_id_;
    next_stream_id_ += 2;

    header_list_t hdrs;
    hdrs.reserve(4 + req.headers.size());
    hdrs.emplace_back(":method", req.method.empty() ? "GET" : req.method);
    if (!req.protocol.empty()) {
        // RFC 8441 Extended CONNECT (:protocol pseudo-header)
        hdrs.emplace_back(":protocol", req.protocol);
    }
    hdrs.emplace_back(":scheme", "https");
    hdrs.emplace_back(":authority", authority);
    hdrs.emplace_back(":path", req.target.empty() ? "/" : req.target);
    http::http_priority prio{};
    for (const auto& [k, v] : req.headers) {
        const std::string lk = to_lower_copy(k);
        if (lk == "host" || lk == "connection" || lk == "transfer-encoding" || lk == "upgrade") {
            continue;
        }
        if (lk == "priority") {
            prio = http::parse_http_priority(v);
        }
        hdrs.emplace_back(lk, v);
    }

    auto hblock = hpack_.encode(hdrs);
    const bool has_body = !req.body.empty();
    const bool has_trailers = !trailers.empty();
    write_header_block(sid, hblock, !has_body && !has_trailers);

    stream_state st{};
    st.send_window = static_cast<std::int64_t>(peer_initial_window_size_);
    st.priority = prio;
    if (auto pit = pending_priorities_.find(sid); pit != pending_priorities_.end()) {
        st.priority = pit->second;
        pending_priorities_.erase(pit);
    }

    if (has_body || has_trailers) {
        const std::int64_t avail = std::min(conn_send_window_, st.send_window);
        if (pending_send_streams_count_ == 0 &&
            static_cast<std::int64_t>(req.body.size()) <= avail) {
            const std::size_t max_df = std::max<std::size_t>(16384, peer_max_frame_size_);
            std::size_t off = 0;
            while (off < req.body.size()) {
                const std::size_t chunk = std::min(max_df, req.body.size() - off);
                const bool last_data = (off + chunk == req.body.size());
                const bool send_end_stream = last_data && !has_trailers;
                write_frame(h2_frame_type::data,
                            send_end_stream ? h2_flags::end_stream : std::uint8_t{0}, sid,
                            std::span<const std::uint8_t>(req.body.data() + off, chunk));
                off += chunk;
            }
            conn_send_window_ -= static_cast<std::int64_t>(req.body.size());
            st.send_window -= static_cast<std::int64_t>(req.body.size());
            if (has_trailers) {
                header_list_t norm_trailers;
                norm_trailers.reserve(trailers.size());
                for (const auto& [k, v] : trailers) {
                    norm_trailers.emplace_back(to_lower_copy(k), v);
                }
                auto tblock = hpack_.encode(norm_trailers);
                write_header_block(sid, tblock, true);
            }
            streams_.emplace(sid, std::move(st));
        } else {
            streams_.emplace(sid, std::move(st));
            queue_outbound_body(sid, req.body, trailers, false);
        }
    } else {
        streams_.emplace(sid, std::move(st));
    }
    return result<std::uint32_t>::ok(sid);
}

void_result h2_connection::submit_response(std::uint32_t stream_id,
                                           const http2::h2_response& resp) {
    if (role_ != h2_role::server || stream_id == 0) {
        return void_result::err(error_code::invalid_state,
                                "submit_response only valid on HTTP/2 server with non-zero stream");
    }
    header_list_t hdrs;
    hdrs.reserve(1 + resp.resp.headers.size());
    hdrs.emplace_back(":status", std::to_string(resp.resp.status_code));
    for (const auto& [k, v] : resp.resp.headers) {
        const std::string lk = to_lower_copy(k);
        if (lk == "connection" || lk == "transfer-encoding" || lk == "upgrade")
            continue;
        hdrs.emplace_back(lk, v);
    }

    const bool has_body = !resp.resp.body.empty();
    const bool has_trailers = !resp.trailers.empty();
    auto hblock = hpack_.encode(hdrs);
    write_header_block(stream_id, hblock, !has_body && !has_trailers);

    auto sit = streams_.find(stream_id);
    std::int64_t st_window = static_cast<std::int64_t>(peer_initial_window_size_);
    if (sit != streams_.end()) {
        st_window = sit->second.send_window;
    }

    if (has_body || has_trailers) {
        const std::int64_t avail = std::min(conn_send_window_, st_window);
        if (pending_send_streams_count_ == 0 &&
            static_cast<std::int64_t>(resp.resp.body.size()) <= avail) {
            const std::size_t max_df = std::max<std::size_t>(16384, peer_max_frame_size_);
            std::size_t off = 0;
            const auto& body = resp.resp.body;
            while (off < body.size()) {
                const std::size_t chunk = std::min(max_df, body.size() - off);
                const bool last_data = (off + chunk == body.size());
                const bool send_end_stream = last_data && !has_trailers;
                write_frame(h2_frame_type::data,
                            send_end_stream ? h2_flags::end_stream : std::uint8_t{0}, stream_id,
                            std::span<const std::uint8_t>(body.data() + off, chunk));
                off += chunk;
            }
            conn_send_window_ -= static_cast<std::int64_t>(body.size());
            if (has_trailers) {
                header_list_t norm_trailers;
                norm_trailers.reserve(resp.trailers.size());
                for (const auto& [k, v] : resp.trailers) {
                    norm_trailers.emplace_back(to_lower_copy(k), v);
                }
                auto tblock = hpack_.encode(norm_trailers);
                write_header_block(stream_id, tblock, true);
            }
            if (sit != streams_.end()) {
                streams_.erase(sit);
            }
        } else {
            if (sit == streams_.end()) {
                stream_state st{};
                st.send_window = st_window;
                streams_.emplace(stream_id, std::move(st));
            }
            queue_outbound_body(stream_id, resp.resp.body, resp.trailers, true);
        }
    } else if (sit != streams_.end()) {
        streams_.erase(sit);
    }
    return kcenon::network::ok();
}

void_result h2_connection::feed(std::span<const std::uint8_t> data) {
    if (data.empty())
        return kcenon::network::ok();

    const bool using_buf = (rx_offset_ < rx_buf_.size());
    std::span<const std::uint8_t> src = data;
    if (using_buf) {
        rx_buf_.insert(rx_buf_.end(), data.begin(), data.end());
        src = std::span<const std::uint8_t>(rx_buf_.data() + rx_offset_,
                                            rx_buf_.size() - rx_offset_);
    } else {
        rx_buf_.clear();
        rx_offset_ = 0;
    }

    std::size_t off = 0;

    if (!preface_received_) {
        if (src.size() - off < k_client_preface_len) {
            if (!using_buf) {
                rx_buf_.assign(data.begin(), data.end());
                rx_offset_ = 0;
            }
            return kcenon::network::ok();
        }
        if (std::memcmp(src.data() + off, k_client_preface, k_client_preface_len) != 0) {
            send_goaway(http2::h2_error_code::protocol_error);
            return void_result::err(error_code::protocol_violation,
                                    "invalid HTTP/2 client connection preface");
        }
        off += k_client_preface_len;
        preface_received_ = true;
    }

    while (src.size() - off >= 9) {
        const std::uint8_t* hdr = src.data() + off;
        const std::uint32_t len = (static_cast<std::uint32_t>(hdr[0]) << 16) |
                                  (static_cast<std::uint32_t>(hdr[1]) << 8) |
                                  static_cast<std::uint32_t>(hdr[2]);
        if (len > limits_.max_frame_size) {
            send_goaway(http2::h2_error_code::frame_size_error);
            return void_result::err(error_code::protocol_violation,
                                    "HTTP/2 frame exceeds max_frame_size");
        }
        if (src.size() - off < 9 + len) {
            break;
        }

        const auto type = static_cast<h2_frame_type>(hdr[3]);
        const std::uint8_t flags = hdr[4];
        const std::uint32_t stream_id = read_u32_be(hdr + 5) & 0x7FFFFFFFU;
        const auto payload = src.subspan(off + 9, len);
        off += 9 + len;

        if (auto r = process_frame(type, flags, stream_id, payload); r.is_err()) {
            return r;
        }
    }

    if (using_buf) {
        rx_offset_ += off;
        if (rx_offset_ >= rx_buf_.size()) {
            rx_buf_.clear();
            rx_offset_ = 0;
        } else if (rx_offset_ > 0) {
            rx_buf_.erase(rx_buf_.begin(),
                          rx_buf_.begin() + static_cast<std::ptrdiff_t>(rx_offset_));
            rx_offset_ = 0;
        }
    } else if (off < src.size()) {
        rx_buf_.assign(src.begin() + static_cast<std::ptrdiff_t>(off), src.end());
        rx_offset_ = 0;
    }

    return kcenon::network::ok();
}

void_result h2_connection::process_frame(h2_frame_type type, std::uint8_t flags,
                                         std::uint32_t stream_id,
                                         std::span<const std::uint8_t> payload) {
    if (awaiting_continuation_ &&
        (type != h2_frame_type::continuation || stream_id != cont_stream_id_)) {
        send_goaway(http2::h2_error_code::protocol_error);
        return void_result::err(error_code::protocol_violation,
                                "expected HTTP/2 CONTINUATION frame");
    }

    switch (type) {
        case h2_frame_type::settings: {
            if (stream_id != 0) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation,
                                        "SETTINGS frame on non-zero stream");
            }
            if ((flags & h2_flags::ack) != 0) {
                if (!payload.empty()) {
                    send_goaway(http2::h2_error_code::frame_size_error);
                    return void_result::err(error_code::protocol_violation,
                                            "SETTINGS ACK must have empty payload");
                }
                return kcenon::network::ok();
            }
            if (payload.size() % 6 != 0) {
                send_goaway(http2::h2_error_code::frame_size_error);
                return void_result::err(error_code::protocol_violation,
                                        "SETTINGS payload length not a multiple of 6");
            }
            for (std::size_t off = 0; off < payload.size(); off += 6) {
                const std::uint16_t id = static_cast<std::uint16_t>(
                    (static_cast<std::uint16_t>(payload[off]) << 8) | payload[off + 1]);
                const std::uint32_t val = read_u32_be(payload.data() + off + 2);
                if (id == 0x0001) {  // SETTINGS_HEADER_TABLE_SIZE
                    hpack_.set_max_table_size(std::min<std::size_t>(val, 65536));
                } else if (id == 0x0003) {  // SETTINGS_MAX_CONCURRENT_STREAMS
                    peer_max_concurrent_streams_ = val;
                } else if (id == 0x0004) {  // SETTINGS_INITIAL_WINDOW_SIZE (RFC 9113 §6.9.2)
                    if (val > 0x7FFFFFFFU) {
                        send_goaway(http2::h2_error_code::flow_control_error);
                        return void_result::err(error_code::protocol_violation,
                                                "peer SETTINGS_INITIAL_WINDOW_SIZE exceeds 2^31-1");
                    }
                    const std::int64_t delta = static_cast<std::int64_t>(val) -
                                               static_cast<std::int64_t>(peer_initial_window_size_);
                    peer_initial_window_size_ = val;
                    for (auto& [sid, st] : streams_) {
                        (void)sid;
                        st.send_window += delta;
                        if (st.send_window > 0x7FFFFFFFLL) {
                            send_goaway(http2::h2_error_code::flow_control_error);
                            return void_result::err(error_code::protocol_violation,
                                                    "HTTP/2 stream window overflow on SETTINGS");
                        }
                    }
                    flush_flow_controlled_data();
                } else if (id == 0x0005) {  // SETTINGS_MAX_FRAME_SIZE
                    if (val < 16384 || val > 16777215) {
                        send_goaway(http2::h2_error_code::protocol_error);
                        return void_result::err(
                            error_code::protocol_violation,
                            "peer SETTINGS_MAX_FRAME_SIZE out of RFC 9113 range");
                    }
                    peer_max_frame_size_ = val;
                } else if (id == 0x0008) {  // RFC 8441 SETTINGS_ENABLE_CONNECT_PROTOCOL
                    if (val > 1) {
                        send_goaway(http2::h2_error_code::protocol_error);
                        return void_result::err(error_code::protocol_violation,
                                                "invalid SETTINGS_ENABLE_CONNECT_PROTOCOL value");
                    }
                    peer_connect_protocol_enabled_ = (val == 1);
                } else if (id == 0x0009) {  // RFC 9218 SETTINGS_NO_RFC7540_PRIORITIES
                    if (val > 1) {
                        send_goaway(http2::h2_error_code::protocol_error);
                        return void_result::err(error_code::protocol_violation,
                                                "invalid SETTINGS_NO_RFC7540_PRIORITIES value");
                    }
                    peer_no_rfc7540_priorities_ = (val == 1);
                }
            }
            write_frame(h2_frame_type::settings, h2_flags::ack, 0, {});
            return kcenon::network::ok();
        }
        case h2_frame_type::ping: {
            if (stream_id != 0 || payload.size() != 8) {
                send_goaway(http2::h2_error_code::frame_size_error);
                return void_result::err(error_code::protocol_violation, "invalid PING frame");
            }
            if ((flags & h2_flags::ack) == 0) {
                write_frame(h2_frame_type::ping, h2_flags::ack, 0, payload);
            } else if (on_ping_ack_) {
                std::uint64_t opaque = 0;
                for (int i = 0; i < 8; ++i) {
                    opaque = (opaque << 8) | payload[static_cast<std::size_t>(i)];
                }
                on_ping_ack_(opaque);
            }
            return kcenon::network::ok();
        }
        case h2_frame_type::goaway: {
            goaway_received_ = true;
            return kcenon::network::ok();
        }
        case h2_frame_type::window_update: {
            if (payload.size() != 4) {
                send_goaway(http2::h2_error_code::frame_size_error);
                return void_result::err(error_code::protocol_violation, "invalid WINDOW_UPDATE");
            }
            const std::uint32_t inc = read_u32_be(payload.data()) & 0x7FFFFFFFU;
            if (inc == 0) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation, "zero WINDOW_UPDATE");
            }
            if (stream_id == 0) {
                if (conn_send_window_ + static_cast<std::int64_t>(inc) > 0x7FFFFFFFLL) {
                    send_goaway(http2::h2_error_code::flow_control_error);
                    return void_result::err(error_code::protocol_violation,
                                            "HTTP/2 connection flow-control window overflow");
                }
                conn_send_window_ += static_cast<std::int64_t>(inc);
            } else {
                auto it = streams_.find(stream_id);
                if (it != streams_.end()) {
                    if (it->second.send_window + static_cast<std::int64_t>(inc) > 0x7FFFFFFFLL) {
                        std::array<std::uint8_t, 4> rst{};
                        store_u32_be(
                            rst.data(),
                            static_cast<std::uint32_t>(http2::h2_error_code::flow_control_error));
                        write_frame(h2_frame_type::rst_stream, 0, stream_id, rst);
                        if (it->second.pending_end_stream && pending_send_streams_count_ > 0) {
                            --pending_send_streams_count_;
                        }
                        streams_.erase(it);
                        return kcenon::network::ok();
                    }
                    it->second.send_window += static_cast<std::int64_t>(inc);
                }
            }
            flush_flow_controlled_data();
            return kcenon::network::ok();
        }
        case h2_frame_type::rst_stream: {
            if (stream_id == 0 || payload.size() != 4) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation, "invalid RST_STREAM");
            }
            const auto reset_err = static_cast<http2::h2_error_code>(read_u32_be(payload.data()));
            if (auto it = streams_.find(stream_id); it != streams_.end()) {
                if (it->second.pending_end_stream && pending_send_streams_count_ > 0) {
                    --pending_send_streams_count_;
                }
                streams_.erase(it);
            }
            if (on_stream_reset_) {
                on_stream_reset_(stream_id, reset_err);
            }
            ++rst_stream_count_;
            if (rst_stream_count_ > limits_.max_rst_stream_per_conn) {
                // CVE-2023-44487 Rapid Reset defense
                send_goaway(http2::h2_error_code::enhance_your_calm);
                return void_result::err(error_code::protocol_violation,
                                        "HTTP/2 Rapid Reset limit exceeded (ENHANCE_YOUR_CALM)");
            }
            return kcenon::network::ok();
        }
        case h2_frame_type::headers: {
            if (stream_id == 0) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation,
                                        "HEADERS frame on stream 0");
            }
            if (role_ == h2_role::server && streams_.find(stream_id) == streams_.end()) {
                if (streams_.size() >= limits_.max_concurrent_streams) {
                    std::array<std::uint8_t, 4> rst{};
                    store_u32_be(rst.data(),
                                 static_cast<std::uint32_t>(http2::h2_error_code::refused_stream));
                    write_frame(h2_frame_type::rst_stream, 0, stream_id, rst);
                    return kcenon::network::ok();
                }
                last_peer_stream_id_ = std::max(last_peer_stream_id_, stream_id);
            }
            std::size_t off = 0;
            std::size_t pad_len = 0;
            if ((flags & h2_flags::padded) != 0) {
                if (payload.empty()) {
                    send_goaway(http2::h2_error_code::frame_size_error);
                    return void_result::err(error_code::protocol_violation,
                                            "truncated padded HEADERS");
                }
                pad_len = payload[off++];
            }
            if ((flags & h2_flags::priority) != 0) {
                if (off + 5 > payload.size()) {
                    send_goaway(http2::h2_error_code::frame_size_error);
                    return void_result::err(error_code::protocol_violation,
                                            "truncated priority HEADERS");
                }
                off += 5;
            }
            if (off + pad_len > payload.size()) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation,
                                        "HEADERS padding exceeds payload");
            }
            const auto frag = payload.subspan(off, payload.size() - off - pad_len);
            cont_header_block_.assign(frag.begin(), frag.end());
            cont_stream_id_ = stream_id;
            cont_end_stream_ = (flags & h2_flags::end_stream) != 0;
            cont_frame_count_ = 0;
            if ((flags & h2_flags::end_headers) != 0) {
                awaiting_continuation_ = false;
                return finish_header_block(stream_id, cont_end_stream_);
            }
            awaiting_continuation_ = true;
            return kcenon::network::ok();
        }
        case h2_frame_type::continuation: {
            if (!awaiting_continuation_ || stream_id != cont_stream_id_) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation, "unexpected CONTINUATION");
            }
            if (++cont_frame_count_ > limits_.max_continuation_frames) {
                // CONTINUATION flood defense
                send_goaway(http2::h2_error_code::enhance_your_calm);
                return void_result::err(error_code::protocol_violation,
                                        "HTTP/2 CONTINUATION flood limit exceeded");
            }
            if (cont_header_block_.size() + payload.size() > limits_.max_header_list_size) {
                send_goaway(http2::h2_error_code::enhance_your_calm);
                return void_result::err(error_code::message_too_large,
                                        "HTTP/2 header block exceeds limit");
            }
            cont_header_block_.insert(cont_header_block_.end(), payload.begin(), payload.end());
            if ((flags & h2_flags::end_headers) != 0) {
                awaiting_continuation_ = false;
                return finish_header_block(stream_id, cont_end_stream_);
            }
            return kcenon::network::ok();
        }
        case h2_frame_type::data: {
            if (stream_id == 0) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation, "DATA on stream 0");
            }
            std::size_t off = 0;
            std::size_t pad_len = 0;
            if ((flags & h2_flags::padded) != 0) {
                if (payload.empty()) {
                    send_goaway(http2::h2_error_code::frame_size_error);
                    return void_result::err(error_code::protocol_violation,
                                            "truncated padded DATA");
                }
                pad_len = payload[off++];
            }
            if (off + pad_len > payload.size()) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation,
                                        "DATA padding exceeds payload");
            }
            const auto body_chunk = payload.subspan(off, payload.size() - off - pad_len);
            const bool is_end_stream = (flags & h2_flags::end_stream) != 0;
            auto it = streams_.find(stream_id);
            if (it != streams_.end()) {
                auto& dst = (role_ == h2_role::server) ? it->second.req.body : it->second.resp.body;
                if (dst.size() + body_chunk.size() > limits_.max_body_bytes) {
                    send_goaway(http2::h2_error_code::enhance_your_calm);
                    return void_result::err(error_code::message_too_large,
                                            "HTTP/2 body exceeds max_body_bytes");
                }
                dst.insert(dst.end(), body_chunk.begin(), body_chunk.end());
                if (!body_chunk.empty()) {
                    constexpr std::uint32_t k_conn_wu_threshold = 32767U;
                    conn_recv_consumed_ += static_cast<std::uint32_t>(body_chunk.size());
                    if (conn_recv_consumed_ >= k_conn_wu_threshold) {
                        std::array<std::uint8_t, 4> wu{};
                        store_u32_be(wu.data(), conn_recv_consumed_);
                        write_frame(h2_frame_type::window_update, 0, 0, wu);
                        conn_recv_consumed_ = 0;
                    }
                    if (!is_end_stream) {
                        it->second.recv_consumed += static_cast<std::uint32_t>(body_chunk.size());
                        const std::uint32_t stream_thresh =
                            std::max<std::uint32_t>(1U, limits_.initial_window_size / 2U);
                        if (it->second.recv_consumed >= stream_thresh) {
                            std::array<std::uint8_t, 4> wu{};
                            store_u32_be(wu.data(), it->second.recv_consumed);
                            write_frame(h2_frame_type::window_update, 0, stream_id, wu);
                            it->second.recv_consumed = 0;
                        }
                    }
                }
                if (is_end_stream) {
                    if (role_ == h2_role::server) {
                        http2::h2_request req{stream_id, std::move(it->second.req),
                                              std::move(it->second.trailers)};
                        if (on_request_)
                            on_request_(req);
                    } else {
                        http2::h2_response resp{stream_id, std::move(it->second.resp),
                                                std::move(it->second.trailers)};
                        if (it->second.pending_end_stream && pending_send_streams_count_ > 0) {
                            --pending_send_streams_count_;
                        }
                        streams_.erase(it);
                        if (on_response_)
                            on_response_(resp);
                    }
                }
            }
            return kcenon::network::ok();
        }
        case h2_frame_type::priority_update: {
            // RFC 9218 §7.1: PRIORITY_UPDATE MUST be sent on stream 0 with >= 4-byte payload.
            if (stream_id != 0 || payload.size() < 4) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation,
                                        "invalid HTTP/2 PRIORITY_UPDATE frame");
            }
            const std::uint32_t prioritized_sid = read_u32_be(payload.data()) & 0x7FFFFFFFU;
            if (prioritized_sid == 0) {
                send_goaway(http2::h2_error_code::protocol_error);
                return void_result::err(error_code::protocol_violation,
                                        "PRIORITY_UPDATE for stream 0");
            }
            const std::string_view field(reinterpret_cast<const char*>(payload.data() + 4),
                                         payload.size() - 4);
            const auto prio = http::parse_http_priority(field);
            if (auto it = streams_.find(prioritized_sid); it != streams_.end()) {
                it->second.priority = prio;
            } else {
                pending_priorities_[prioritized_sid] = prio;
            }
            return kcenon::network::ok();
        }
        default:
            return kcenon::network::ok();
    }
}

void_result h2_connection::finish_header_block(std::uint32_t stream_id, bool end_stream) {
    auto decoded = hpack_.decode(cont_header_block_);
    cont_header_block_.clear();
    if (decoded.is_err()) {
        send_goaway(http2::h2_error_code::compression_error);
        return void_result::err(decoded.error());
    }

    auto [it, inserted] = streams_.try_emplace(stream_id);
    auto& st = it->second;
    if (inserted) {
        st.send_window = static_cast<std::int64_t>(peer_initial_window_size_);
        if (auto pit = pending_priorities_.find(stream_id); pit != pending_priorities_.end()) {
            st.priority = pit->second;
            pending_priorities_.erase(pit);
        }
    }
    if (!st.headers_received) {
        st.headers_received = true;
        for (const auto& [k, v] : decoded.value()) {
            if (role_ == h2_role::server) {
                if (k == ":method") {
                    st.req.method = v;
                } else if (k == ":protocol") {
                    st.req.protocol = v;
                } else if (k == ":path") {
                    st.req.target = v;
                } else if (k == ":authority") {
                    st.req.headers.emplace_back("host", v);
                } else if (!k.empty() && k[0] != ':') {
                    if (k == "priority") {
                        st.priority = http::parse_http_priority(v);
                    }
                    st.req.headers.emplace_back(k, v);
                }
            } else {
                if (k == ":status") {
                    try {
                        st.resp.status_code = std::stoi(v);
                    } catch (...) {
                        st.resp.status_code = 0;
                    }
                } else if (!k.empty() && k[0] != ':') {
                    st.resp.headers.emplace_back(k, v);
                }
            }
        }
    } else {
        // Trailing HEADERS frame (e.g. grpc-status / grpc-message)
        for (const auto& [k, v] : decoded.value()) {
            st.trailers.emplace_back(k, v);
        }
    }

    if (end_stream) {
        if (role_ == h2_role::server) {
            http2::h2_request req{stream_id, std::move(st.req), std::move(st.trailers)};
            if (on_request_)
                on_request_(req);
        } else {
            http2::h2_response resp{stream_id, std::move(st.resp), std::move(st.trailers)};
            if (st.pending_end_stream && pending_send_streams_count_ > 0) {
                --pending_send_streams_count_;
            }
            streams_.erase(stream_id);
            if (on_response_)
                on_response_(resp);
        }
    }
    return kcenon::network::ok();
}

}  // namespace kcenon::network::http2_internal
