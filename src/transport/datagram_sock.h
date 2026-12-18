// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Async datagram socket over io_backend (ISS-117 / WBS-1.14 / TST-CON-07)

#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "core/io_backend.h"

namespace kcenon::network::internal {

struct datagram_config {
    std::size_t max_datagram_size{65507};  // IPv4 UDP payload max; 0 is invalid (REQ-SEC-12)
};

class datagram_sock {
public:
    using recv_callback_t = std::function<void(const std::uint8_t*, std::size_t)>;

    [[nodiscard]] static result<std::unique_ptr<datagram_sock>> create(io_backend* backend,
                                                                       native_socket_t fd,
                                                                       io_token token,
                                                                       datagram_config cfg = {});

    ~datagram_sock();

    datagram_sock(const datagram_sock&) = delete;
    datagram_sock& operator=(const datagram_sock&) = delete;

    void set_recv_callback(recv_callback_t cb) {
        on_recv_ = std::move(cb);
    }
    [[nodiscard]] void_result start_read();
    [[nodiscard]] void_result send_datagram(std::vector<std::uint8_t> payload);
    void on_completion(const io_completion& c);
    void close();

private:
    datagram_sock(io_backend* backend, native_socket_t fd, io_token token, datagram_config cfg);
    void arm_recv();

    io_backend* backend_;
    native_socket_t fd_;
    io_token token_;
    datagram_config cfg_;
    std::vector<std::uint8_t> recv_buf_;
    std::vector<std::uint8_t> send_buf_;
    std::unique_ptr<io_op> recv_op_;
    std::unique_ptr<io_op> send_op_;
    bool recv_in_flight_{false};
    bool closed_{false};
    recv_callback_t on_recv_{};
};

}  // namespace kcenon::network::internal
