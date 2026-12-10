// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "backend/socket_ops.h"

#include <cstring>
#include <string>

#if defined(_WIN32)
    #include <winsock2.h>
    #include <ws2tcpip.h>
#else
    #include <arpa/inet.h>
    #include <fcntl.h>
    #include <netdb.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <sys/socket.h>
    #include <sys/types.h>
    #include <unistd.h>

    #include <cerrno>
#endif

namespace kcenon::network::internal {

namespace {

#if defined(_WIN32)
void ensure_winsock_init() noexcept {
    static const bool inited = []() noexcept {
        WSADATA wsa{};
        return ::WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
    }();
    (void)inited;
}

bool set_nonblocking(native_socket_t fd) noexcept {
    u_long mode = 1;
    return ::ioctlsocket(static_cast<SOCKET>(fd), FIONBIO, &mode) == 0;
}
#else
bool set_nonblocking_and_cloexec(native_socket_t fd) noexcept {
    const int s = static_cast<int>(fd);
    int fl = ::fcntl(s, F_GETFL, 0);
    if (fl < 0 || ::fcntl(s, F_SETFL, fl | O_NONBLOCK) < 0) {
        return false;
    }
    (void)::fcntl(s, F_SETFD, FD_CLOEXEC);
    #if defined(__APPLE__)
    int one = 1;
    (void)::setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
    #endif
    return true;
}
#endif

std::uint16_t query_local_port(native_socket_t fd) noexcept {
    sockaddr_storage ss{};
#if defined(_WIN32)
    int len = sizeof(ss);
    if (::getsockname(static_cast<SOCKET>(fd), reinterpret_cast<sockaddr*>(&ss), &len) != 0) {
        return 0;
    }
#else
    socklen_t len = sizeof(ss);
    if (::getsockname(static_cast<int>(fd), reinterpret_cast<sockaddr*>(&ss), &len) != 0) {
        return 0;
    }
#endif
    if (ss.ss_family == AF_INET) {
        return ntohs(reinterpret_cast<const sockaddr_in*>(&ss)->sin_port);
    }
    if (ss.ss_family == AF_INET6) {
        return ntohs(reinterpret_cast<const sockaddr_in6*>(&ss)->sin6_port);
    }
    return 0;
}

}  // namespace

void configure_stream_socket(native_socket_t fd) noexcept {
    if (fd == invalid_socket)
        return;
#if defined(_WIN32)
    (void)set_nonblocking(fd);
    int one = 1;
    (void)::setsockopt(static_cast<SOCKET>(fd), IPPROTO_TCP, TCP_NODELAY,
                       reinterpret_cast<const char*>(&one), sizeof(one));
#else
    (void)set_nonblocking_and_cloexec(fd);
    int one = 1;
    (void)::setsockopt(static_cast<int>(fd), IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
#endif
}

void close_native_socket(native_socket_t fd) noexcept {
    if (fd == invalid_socket)
        return;
#if defined(_WIN32)
    ::closesocket(static_cast<SOCKET>(fd));
#else
    ::close(static_cast<int>(fd));
#endif
}

void shutdown_write_socket(native_socket_t fd) noexcept {
    if (fd == invalid_socket)
        return;
#if defined(_WIN32)
    ::shutdown(static_cast<SOCKET>(fd), SD_SEND);
#else
    ::shutdown(static_cast<int>(fd), SHUT_WR);
#endif
}

std::string peer_endpoint_string(native_socket_t fd) {
    if (fd == invalid_socket)
        return "invalid";
    sockaddr_storage ss{};
#if defined(_WIN32)
    int len = sizeof(ss);
    if (::getpeername(static_cast<SOCKET>(fd), reinterpret_cast<sockaddr*>(&ss), &len) != 0) {
        return "peer-" + std::to_string(static_cast<long long>(fd));
    }
#else
    socklen_t len = sizeof(ss);
    if (::getpeername(static_cast<int>(fd), reinterpret_cast<sockaddr*>(&ss), &len) != 0) {
        return "peer-" + std::to_string(static_cast<long long>(fd));
    }
#endif
    char host_buf[INET6_ADDRSTRLEN]{};
    std::uint16_t port = 0;
    if (ss.ss_family == AF_INET) {
        const auto* in = reinterpret_cast<const sockaddr_in*>(&ss);
        ::inet_ntop(AF_INET, &in->sin_addr, host_buf, sizeof(host_buf));
        port = ntohs(in->sin_port);
        return std::string(host_buf) + ":" + std::to_string(port);
    }
    if (ss.ss_family == AF_INET6) {
        const auto* in6 = reinterpret_cast<const sockaddr_in6*>(&ss);
        ::inet_ntop(AF_INET6, &in6->sin6_addr, host_buf, sizeof(host_buf));
        port = ntohs(in6->sin6_port);
        return "[" + std::string(host_buf) + "]:" + std::to_string(port);
    }
    return "peer-" + std::to_string(static_cast<long long>(fd));
}

result<std::vector<resolved_endpoint>> resolve_sync(const std::string& host, std::uint16_t port) {
#if defined(_WIN32)
    ensure_winsock_init();
#endif
    if (host.empty()) {
        return result<std::vector<resolved_endpoint>>::err(error_code::invalid_argument,
                                                           "host must be non-empty");
    }
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    const std::string port_str = std::to_string(port);
    addrinfo* res = nullptr;
    const int rc = ::getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res);
    if (rc != 0 || !res) {
        return result<std::vector<resolved_endpoint>>::err(error_code::name_resolution_failed,
                                                           "getaddrinfo failed for host: " + host);
    }

    std::vector<resolved_endpoint> out;
    for (addrinfo* ai = res; ai != nullptr; ai = ai->ai_next) {
        char buf[INET6_ADDRSTRLEN]{};
        if (ai->ai_family == AF_INET) {
            const auto* in = reinterpret_cast<const sockaddr_in*>(ai->ai_addr);
            if (::inet_ntop(AF_INET, &in->sin_addr, buf, sizeof(buf))) {
                out.push_back(resolved_endpoint{std::string(buf), ntohs(in->sin_port), false});
            }
        } else if (ai->ai_family == AF_INET6) {
            const auto* in6 = reinterpret_cast<const sockaddr_in6*>(ai->ai_addr);
            if (::inet_ntop(AF_INET6, &in6->sin6_addr, buf, sizeof(buf))) {
                out.push_back(resolved_endpoint{std::string(buf), ntohs(in6->sin6_port), true});
            }
        }
    }
    ::freeaddrinfo(res);

    if (out.empty()) {
        return result<std::vector<resolved_endpoint>>::err(
            error_code::name_resolution_failed, "no usable addresses resolved for host: " + host);
    }
    return result<std::vector<resolved_endpoint>>::ok(std::move(out));
}

result<bound_socket> create_tcp_listener(const std::string& bind_address, std::uint16_t port,
                                         int backlog) {
#if defined(_WIN32)
    ensure_winsock_init();
#endif
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    const std::string port_str = std::to_string(port);
    const char* node = bind_address.empty() ? nullptr : bind_address.c_str();
    addrinfo* res = nullptr;
    if (::getaddrinfo(node, port_str.c_str(), &hints, &res) != 0 || !res) {
        return result<bound_socket>::err(error_code::invalid_argument,
                                         "invalid bind address: " + bind_address);
    }

    native_socket_t fd = invalid_socket;
    for (addrinfo* ai = res; ai != nullptr; ai = ai->ai_next) {
#if defined(_WIN32)
        SOCKET s = ::WSASocketW(ai->ai_family, ai->ai_socktype, ai->ai_protocol, nullptr, 0,
                                WSA_FLAG_OVERLAPPED);
        if (s == INVALID_SOCKET)
            continue;
        fd = static_cast<native_socket_t>(s);
        int one = 1;
        (void)::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one),
                           sizeof(one));
        if (!set_nonblocking(fd)) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        if (::bind(s, ai->ai_addr, static_cast<int>(ai->ai_addrlen)) != 0 ||
            ::listen(s, backlog) != 0) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        break;
#else
        int s = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (s < 0)
            continue;
        fd = static_cast<native_socket_t>(s);
        int one = 1;
        (void)::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (ai->ai_family == AF_INET6 && (bind_address.empty() || bind_address == "::")) {
            int zero = 0;
            (void)::setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof(zero));
        }
        if (!set_nonblocking_and_cloexec(fd)) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        if (::bind(s, ai->ai_addr, ai->ai_addrlen) != 0 || ::listen(s, backlog) != 0) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        break;
#endif
    }
    ::freeaddrinfo(res);

    if (fd == invalid_socket) {
        return result<bound_socket>::err(
            error_code::io_error,
            "failed to bind/listen TCP socket on " + bind_address + ":" + port_str);
    }

    return result<bound_socket>::ok(bound_socket{fd, query_local_port(fd)});
}

result<connect_attempt> create_tcp_connect(const std::string& host, std::uint16_t port) {
#if defined(_WIN32)
    ensure_winsock_init();
#endif
    if (host.empty() || port == 0) {
        return result<connect_attempt>::err(error_code::invalid_argument,
                                            "host and non-zero port required");
    }

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    const std::string port_str = std::to_string(port);
    addrinfo* res = nullptr;
    if (::getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
        return result<connect_attempt>::err(error_code::name_resolution_failed,
                                            "failed to resolve host: " + host);
    }

    native_socket_t fd = invalid_socket;
    bool immediate = false;
    udp_peer_addr remote_addr{};
    remote_addr.len = 0;
    for (addrinfo* ai = res; ai != nullptr; ai = ai->ai_next) {
#if defined(_WIN32)
        SOCKET s = ::WSASocketW(ai->ai_family, ai->ai_socktype, ai->ai_protocol, nullptr, 0,
                                WSA_FLAG_OVERLAPPED);
        if (s == INVALID_SOCKET)
            continue;
        fd = static_cast<native_socket_t>(s);
        configure_stream_socket(fd);
        // ConnectEx requires the socket to be locally bound to wildcard:0
        sockaddr_storage local_bind{};
        int local_len = 0;
        if (ai->ai_family == AF_INET) {
            auto* in = reinterpret_cast<sockaddr_in*>(&local_bind);
            in->sin_family = AF_INET;
            in->sin_addr.s_addr = INADDR_ANY;
            in->sin_port = 0;
            local_len = sizeof(sockaddr_in);
        } else if (ai->ai_family == AF_INET6) {
            auto* in6 = reinterpret_cast<sockaddr_in6*>(&local_bind);
            in6->sin6_family = AF_INET6;
            in6->sin6_addr = in6addr_any;
            in6->sin6_port = 0;
            local_len = sizeof(sockaddr_in6);
        }
        if (local_len == 0 || ai->ai_addrlen > sizeof(remote_addr.storage) ||
            ::bind(s, reinterpret_cast<const sockaddr*>(&local_bind), local_len) != 0) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        std::memcpy(remote_addr.storage, ai->ai_addr, static_cast<std::size_t>(ai->ai_addrlen));
        remote_addr.len = static_cast<std::uint32_t>(ai->ai_addrlen);
        immediate = false;
        break;
#else
        int s = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (s < 0)
            continue;
        fd = static_cast<native_socket_t>(s);
        configure_stream_socket(fd);
        const int rc = ::connect(s, ai->ai_addr, ai->ai_addrlen);
        if (rc == 0) {
            immediate = true;
            break;
        }
        if (errno == EINPROGRESS) {
            immediate = false;
            if (ai->ai_addrlen <= sizeof(remote_addr.storage)) {
                std::memcpy(remote_addr.storage, ai->ai_addr,
                            static_cast<std::size_t>(ai->ai_addrlen));
                remote_addr.len = static_cast<std::uint32_t>(ai->ai_addrlen);
            }
            break;
        }
        close_native_socket(fd);
        fd = invalid_socket;
#endif
    }
    ::freeaddrinfo(res);

    if (fd == invalid_socket) {
        return result<connect_attempt>::err(error_code::connection_refused,
                                            "TCP connect failed to " + host + ":" + port_str);
    }
    return result<connect_attempt>::ok(connect_attempt{fd, immediate, remote_addr});
}

result<bound_socket> create_udp_server_socket(const std::string& bind_address, std::uint16_t port) {
#if defined(_WIN32)
    ensure_winsock_init();
#endif
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_PASSIVE;

    const std::string port_str = std::to_string(port);
    const char* node = bind_address.empty() ? nullptr : bind_address.c_str();
    addrinfo* res = nullptr;
    if (::getaddrinfo(node, port_str.c_str(), &hints, &res) != 0 || !res) {
        return result<bound_socket>::err(error_code::invalid_argument,
                                         "invalid UDP bind address: " + bind_address);
    }

    native_socket_t fd = invalid_socket;
    for (addrinfo* ai = res; ai != nullptr; ai = ai->ai_next) {
#if defined(_WIN32)
        SOCKET s = ::WSASocketW(ai->ai_family, ai->ai_socktype, ai->ai_protocol, nullptr, 0,
                                WSA_FLAG_OVERLAPPED);
        if (s == INVALID_SOCKET)
            continue;
        fd = static_cast<native_socket_t>(s);
        int one = 1;
        (void)::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one),
                           sizeof(one));
        if (!set_nonblocking(fd) || ::bind(s, ai->ai_addr, static_cast<int>(ai->ai_addrlen)) != 0) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        break;
#else
        int s = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (s < 0)
            continue;
        fd = static_cast<native_socket_t>(s);
        int one = 1;
        (void)::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (ai->ai_family == AF_INET6 && (bind_address.empty() || bind_address == "::")) {
            int zero = 0;
            (void)::setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof(zero));
        }
        if (!set_nonblocking_and_cloexec(fd) || ::bind(s, ai->ai_addr, ai->ai_addrlen) != 0) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        break;
#endif
    }
    ::freeaddrinfo(res);

    if (fd == invalid_socket) {
        return result<bound_socket>::err(
            error_code::io_error, "failed to bind UDP socket on " + bind_address + ":" + port_str);
    }
    return result<bound_socket>::ok(bound_socket{fd, query_local_port(fd)});
}

result<native_socket_t> create_udp_client_socket(const std::string& host, std::uint16_t port) {
#if defined(_WIN32)
    ensure_winsock_init();
#endif
    if (host.empty() || port == 0) {
        return result<native_socket_t>::err(error_code::invalid_argument,
                                            "UDP peer host and non-zero port required");
    }

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;

    const std::string port_str = std::to_string(port);
    addrinfo* res = nullptr;
    if (::getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
        return result<native_socket_t>::err(error_code::name_resolution_failed,
                                            "failed to resolve UDP host: " + host);
    }

    native_socket_t fd = invalid_socket;
    for (addrinfo* ai = res; ai != nullptr; ai = ai->ai_next) {
#if defined(_WIN32)
        SOCKET s = ::WSASocketW(ai->ai_family, ai->ai_socktype, ai->ai_protocol, nullptr, 0,
                                WSA_FLAG_OVERLAPPED);
        if (s == INVALID_SOCKET)
            continue;
        fd = static_cast<native_socket_t>(s);
        if (!set_nonblocking(fd) ||
            ::connect(s, ai->ai_addr, static_cast<int>(ai->ai_addrlen)) != 0) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        break;
#else
        int s = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (s < 0)
            continue;
        fd = static_cast<native_socket_t>(s);
        if (!set_nonblocking_and_cloexec(fd) || ::connect(s, ai->ai_addr, ai->ai_addrlen) != 0) {
            close_native_socket(fd);
            fd = invalid_socket;
            continue;
        }
        break;
#endif
    }
    ::freeaddrinfo(res);

    if (fd == invalid_socket) {
        return result<native_socket_t>::err(
            error_code::io_error, "failed to connect UDP socket to " + host + ":" + port_str);
    }
    return result<native_socket_t>::ok(fd);
}

std::string format_udp_peer(const udp_peer_addr& peer) {
    if (peer.len < sizeof(sockaddr))
        return "udp_peer";
    const auto* ss = reinterpret_cast<const sockaddr_storage*>(peer.storage);
    char host_buf[INET6_ADDRSTRLEN]{};
    if (ss->ss_family == AF_INET) {
        const auto* in = reinterpret_cast<const sockaddr_in*>(ss);
        ::inet_ntop(AF_INET, &in->sin_addr, host_buf, sizeof(host_buf));
        return std::string(host_buf) + ":" + std::to_string(ntohs(in->sin_port));
    }
    if (ss->ss_family == AF_INET6) {
        const auto* in6 = reinterpret_cast<const sockaddr_in6*>(ss);
        ::inet_ntop(AF_INET6, &in6->sin6_addr, host_buf, sizeof(host_buf));
        return "[" + std::string(host_buf) + "]:" + std::to_string(ntohs(in6->sin6_port));
    }
    return "udp_peer";
}

void_result send_datagram_to(native_socket_t fd, const std::uint8_t* data, std::size_t len,
                             const udp_peer_addr& peer) {
    if (fd == invalid_socket || !data || len == 0 || peer.len == 0) {
        return void_result::err(error_code::invalid_argument, "invalid sendto argument");
    }
    const auto* sa = reinterpret_cast<const sockaddr*>(peer.storage);
#if defined(_WIN32)
    int rc = ::sendto(static_cast<SOCKET>(fd), reinterpret_cast<const char*>(data),
                      static_cast<int>(len), 0, sa, static_cast<int>(peer.len));
    if (rc == SOCKET_ERROR) {
        return void_result::err(error_code::io_error, "sendto failed");
    }
#else
    ssize_t rc = ::sendto(static_cast<int>(fd), data, len, 0, sa, static_cast<socklen_t>(peer.len));
    if (rc < 0) {
        return void_result::err(error_code::io_error, "sendto failed");
    }
#endif
    return kcenon::network::ok();
}

void set_socket_keepalive(native_socket_t fd, bool enable) noexcept {
    if (fd == invalid_socket)
        return;
    int flag = enable ? 1 : 0;
#if defined(_WIN32)
    (void)::setsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, SO_KEEPALIVE,
                       reinterpret_cast<const char*>(&flag), sizeof(flag));
#else
    (void)::setsockopt(static_cast<int>(fd), SOL_SOCKET, SO_KEEPALIVE, &flag, sizeof(flag));
#endif
}

void set_socket_buffers(native_socket_t fd, std::size_t recv_bytes,
                        std::size_t send_bytes) noexcept {
    if (fd == invalid_socket)
        return;
    if (recv_bytes > 0) {
        int v = static_cast<int>(recv_bytes);
#if defined(_WIN32)
        (void)::setsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, SO_RCVBUF,
                           reinterpret_cast<const char*>(&v), sizeof(v));
#else
        (void)::setsockopt(static_cast<int>(fd), SOL_SOCKET, SO_RCVBUF, &v, sizeof(v));
#endif
    }
    if (send_bytes > 0) {
        int v = static_cast<int>(send_bytes);
#if defined(_WIN32)
        (void)::setsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, SO_SNDBUF,
                           reinterpret_cast<const char*>(&v), sizeof(v));
#else
        (void)::setsockopt(static_cast<int>(fd), SOL_SOCKET, SO_SNDBUF, &v, sizeof(v));
#endif
    }
}

void set_socket_broadcast(native_socket_t fd, bool enable) noexcept {
    if (fd == invalid_socket)
        return;
    int flag = enable ? 1 : 0;
#if defined(_WIN32)
    (void)::setsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, SO_BROADCAST,
                       reinterpret_cast<const char*>(&flag), sizeof(flag));
#else
    (void)::setsockopt(static_cast<int>(fd), SOL_SOCKET, SO_BROADCAST, &flag, sizeof(flag));
#endif
}

bool join_multicast_group(native_socket_t fd, const std::string& multicast_addr) noexcept {
    if (fd == invalid_socket || multicast_addr.empty())
        return false;
    in_addr v4{};
    if (::inet_pton(AF_INET, multicast_addr.c_str(), &v4) == 1) {
        ip_mreq mreq{};
        mreq.imr_multiaddr = v4;
        mreq.imr_interface.s_addr = htonl(INADDR_ANY);
#if defined(_WIN32)
        return ::setsockopt(static_cast<SOCKET>(fd), IPPROTO_IP, IP_ADD_MEMBERSHIP,
                            reinterpret_cast<const char*>(&mreq), sizeof(mreq)) == 0;
#else
        return ::setsockopt(static_cast<int>(fd), IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq,
                            sizeof(mreq)) == 0;
#endif
    }
    in6_addr v6{};
    if (::inet_pton(AF_INET6, multicast_addr.c_str(), &v6) == 1) {
        ipv6_mreq mreq6{};
        mreq6.ipv6mr_multiaddr = v6;
        mreq6.ipv6mr_interface = 0;
#if defined(_WIN32)
        return ::setsockopt(static_cast<SOCKET>(fd), IPPROTO_IPV6, IPV6_JOIN_GROUP,
                            reinterpret_cast<const char*>(&mreq6), sizeof(mreq6)) == 0;
#else
        return ::setsockopt(static_cast<int>(fd), IPPROTO_IPV6, IPV6_JOIN_GROUP, &mreq6,
                            sizeof(mreq6)) == 0;
#endif
    }
    return false;
}

std::string peer_ip_string(native_socket_t fd) {
    if (fd == invalid_socket)
        return {};
    sockaddr_storage ss{};
#if defined(_WIN32)
    int len = sizeof(ss);
    if (::getpeername(static_cast<SOCKET>(fd), reinterpret_cast<sockaddr*>(&ss), &len) != 0) {
        return {};
    }
#else
    socklen_t len = sizeof(ss);
    if (::getpeername(static_cast<int>(fd), reinterpret_cast<sockaddr*>(&ss), &len) != 0) {
        return {};
    }
#endif
    char host_buf[INET6_ADDRSTRLEN]{};
    if (ss.ss_family == AF_INET) {
        const auto* in = reinterpret_cast<const sockaddr_in*>(&ss);
        ::inet_ntop(AF_INET, &in->sin_addr, host_buf, sizeof(host_buf));
        return std::string(host_buf);
    }
    if (ss.ss_family == AF_INET6) {
        const auto* in6 = reinterpret_cast<const sockaddr_in6*>(&ss);
        ::inet_ntop(AF_INET6, &in6->sin6_addr, host_buf, sizeof(host_buf));
        return std::string(host_buf);
    }
    return {};
}

result<udp_peer_addr> resolve_udp_peer(const std::string& host, std::uint16_t port) {
    if (host.empty() || port == 0) {
        return result<udp_peer_addr>::err(error_code::invalid_argument,
                                          "invalid UDP peer endpoint");
    }
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    const std::string port_str = std::to_string(port);
    addrinfo* res = nullptr;
    if (::getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
        return result<udp_peer_addr>::err(error_code::name_resolution_failed,
                                          "failed to resolve UDP peer: " + host);
    }
    udp_peer_addr out{};
    out.len = static_cast<std::uint32_t>(res->ai_addrlen);
    if (out.len > sizeof(out.storage)) {
        ::freeaddrinfo(res);
        return result<udp_peer_addr>::err(error_code::io_error, "resolved address exceeds storage");
    }
    std::memcpy(out.storage, res->ai_addr, out.len);
    ::freeaddrinfo(res);
    return result<udp_peer_addr>::ok(out);
}

}  // namespace kcenon::network::internal
