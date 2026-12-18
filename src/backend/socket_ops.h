// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Internal cross-platform OS socket & DNS helper operations.
// Private header: NEVER installed (REQ-API-04, REQ-TST-09).

#include <kcenon/network/resolver.h>
#include <kcenon/network/result.h>

#include <cstdint>
#include <string>
#include <vector>

#include "core/io_backend.h"

namespace kcenon::network::internal {

struct bound_socket {
    native_socket_t fd{invalid_socket};
    std::uint16_t local_port{0};
};

// Opaque peer address storage for bidirectional UDP server recvfrom/sendto and IOCP ConnectEx.
struct udp_peer_addr {
    alignas(8) std::uint8_t storage[128]{};
    std::uint32_t len{128};
};

struct connect_attempt {
    native_socket_t fd{invalid_socket};
    bool connected_immediately{false};
    udp_peer_addr remote_addr{};
};

// Create non-blocking, CLOEXEC, SO_REUSEADDR TCP listening socket.
// Supports port == 0 (ephemeral) and IPv4/IPv6 bind addresses.
[[nodiscard]] result<bound_socket> create_tcp_listener(const std::string& bind_address,
                                                       std::uint16_t port, int backlog = 128);

// Resolve host:port and initiate a non-blocking TCP connect().
[[nodiscard]] result<connect_attempt> create_tcp_connect(const std::string& host,
                                                         std::uint16_t port);

// Create non-blocking, CLOEXEC, SO_REUSEADDR UDP server socket bound to bind_address:port.
[[nodiscard]] result<bound_socket> create_udp_server_socket(const std::string& bind_address,
                                                            std::uint16_t port);

// Create non-blocking, CLOEXEC UDP client socket connected to host:port.
[[nodiscard]] result<native_socket_t> create_udp_client_socket(const std::string& host,
                                                               std::uint16_t port);

// Synchronous getaddrinfo wrapper (intended to be invoked on blocking worker threads).
[[nodiscard]] result<std::vector<resolved_endpoint>> resolve_sync(const std::string& host,
                                                                  std::uint16_t port);

// Configure accepted or newly created socket (O_NONBLOCK, FD_CLOEXEC, SO_NOSIGPIPE/TCP_NODELAY).
void configure_stream_socket(native_socket_t fd) noexcept;

// Optional socket tuning helpers (SO_KEEPALIVE, SO_RCVBUF/SO_SNDBUF, SO_BROADCAST, multicast).
void set_socket_keepalive(native_socket_t fd, bool enable) noexcept;
void set_socket_buffers(native_socket_t fd, std::size_t recv_bytes,
                        std::size_t send_bytes) noexcept;
void set_socket_broadcast(native_socket_t fd, bool enable) noexcept;
bool join_multicast_group(native_socket_t fd, const std::string& multicast_addr) noexcept;

// Safely close native socket (no-op if invalid_socket).
void close_native_socket(native_socket_t fd) noexcept;

// Half-close write side of stream socket.
void shutdown_write_socket(native_socket_t fd) noexcept;

// Format remote peer address ("ip:port"), or fallback string if unavailable.
[[nodiscard]] std::string peer_endpoint_string(native_socket_t fd);

// Extract remote peer IP only (without port) for per-IP connection limits (SC-02).
[[nodiscard]] std::string peer_ip_string(native_socket_t fd);

// Format a sockaddr_storage populated by recvfrom into "ip:port".
[[nodiscard]] std::string format_udp_peer(const udp_peer_addr& peer);

// Resolve host:port into an opaque udp_peer_addr for unconnected sendto.
[[nodiscard]] result<udp_peer_addr> resolve_udp_peer(const std::string& host, std::uint16_t port);

// Send a datagram to a specific UDP peer address.
[[nodiscard]] void_result send_datagram_to(native_socket_t fd, const std::uint8_t* data,
                                           std::size_t len, const udp_peer_addr& peer);

}  // namespace kcenon::network::internal
