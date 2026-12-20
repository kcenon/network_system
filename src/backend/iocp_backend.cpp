// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "backend/iocp_backend.h"

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
// clang-format off
#include <winsock2.h>
#include <mswsock.h>
#include <ws2tcpip.h>
#include <windows.h>
// clang-format on

    #include <algorithm>
    #include <limits>
    #include <memory>

namespace kcenon::network::internal {

namespace {
constexpr ULONG_PTR k_wake_key = 0x57414B45ULL;
constexpr std::size_t k_max_immediate_streak = 4;

// Heap-owned OVERLAPPED packet (REQ-IO-13, REQ-IO-14).
// Always freed ONLY when dequeued from GetQueuedCompletionStatusEx (or if
// WSARecv/WSASend fails synchronously with error != WSA_IO_PENDING).
struct iocp_overlapped {
    OVERLAPPED ov{};
    WSABUF wsabufs[io_op::max_iov]{};
    DWORD wsabuf_count{1};
    io_op* op{nullptr};
    SOCKET accept_sock{INVALID_SOCKET};
    INT peer_len{0};
    char accept_addr_buf[(sizeof(SOCKADDR_STORAGE) + 16) * 2]{};
};

int map_win32_error(DWORD err) noexcept {
    switch (err) {
        case ERROR_SUCCESS:
            return 0;
        case ERROR_OPERATION_ABORTED:
            return error_code::cancelled;
        case WSAECONNRESET:
        case ERROR_NETNAME_DELETED:
            return error_code::connection_closed;
        case WSAECONNREFUSED:
            return error_code::connection_refused;
        case WSAETIMEDOUT:
            return error_code::timed_out;
        default:
            return error_code::io_error;
    }
}
}  // namespace

iocp_backend::iocp_backend() {
    HANDLE h = ::CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 1);
    if (h != nullptr) {
        iocp_ = static_cast<void*>(h);
    }
}

iocp_backend::~iocp_backend() {
    if (iocp_ != nullptr) {
        ::CloseHandle(static_cast<HANDLE>(iocp_));
        iocp_ = nullptr;
    }
}

void_result iocp_backend::attach(native_socket_t fd, io_token token) {
    if (!valid() || fd < 0) {
        return void_result::err(error_code::invalid_argument, "invalid iocp or socket");
    }
    HANDLE associated = ::CreateIoCompletionPort(reinterpret_cast<HANDLE>(static_cast<SOCKET>(fd)),
                                                 static_cast<HANDLE>(iocp_),
                                                 static_cast<ULONG_PTR>(token.pack()), 0);
    // On Windows IOCP, re-attaching a socket already associated with this completion port
    // (e.g., after async connect -> stream_conn handoff) returns ERROR_INVALID_PARAMETER.
    if (associated == nullptr && ::GetLastError() != ERROR_INVALID_PARAMETER) {
        return void_result::err(error_code::io_error, "CreateIoCompletionPort attach failed");
    }
    attached_[fd] = token;
    return kcenon::network::ok();
}

void iocp_backend::detach(native_socket_t fd, io_token) noexcept {
    if (fd >= 0) {
        ::CancelIoEx(reinterpret_cast<HANDLE>(static_cast<SOCKET>(fd)), nullptr);
    }
    attached_.erase(fd);
}

void_result iocp_backend::submit(io_op* op) {
    if (!valid() || !op || op->fd < 0) {
        return void_result::err(error_code::invalid_argument, "invalid op");
    }

    auto pkt = std::make_unique<iocp_overlapped>();
    pkt->op = op;
    if ((op->kind == io_op_kind::send || op->kind == io_op_kind::dgram_send) && op->iov &&
        op->iov_count > 0) {
        const std::size_t cnt = (std::min)(op->iov_count, io_op::max_iov);
        pkt->wsabuf_count = static_cast<DWORD>(cnt);
        for (std::size_t i = 0; i < cnt; ++i) {
            const std::size_t clamped =
                (std::min)(op->iov[i].len, static_cast<std::size_t>((std::numeric_limits<ULONG>::max)()));
            pkt->wsabufs[i].buf = const_cast<CHAR*>(static_cast<const CHAR*>(op->iov[i].buf));
            pkt->wsabufs[i].len = static_cast<ULONG>(clamped);
        }
    } else {
        const std::size_t clamped =
            (std::min)(op->len, static_cast<std::size_t>((std::numeric_limits<ULONG>::max)()));
        pkt->wsabuf_count = 1;
        pkt->wsabufs[0].buf = static_cast<CHAR*>(op->buf);
        pkt->wsabufs[0].len = static_cast<ULONG>(clamped);
    }

    SOCKET sock = static_cast<SOCKET>(op->fd);
    DWORD flags = 0;
    DWORD transferred = 0;
    int rc = SOCKET_ERROR;

    if (op->kind == io_op_kind::dgram_recv && op->peer_addr && op->peer_addr_len) {
        pkt->peer_len = static_cast<INT>(*op->peer_addr_len);
        rc = ::WSARecvFrom(sock, pkt->wsabufs, 1, &transferred, &flags,
                           reinterpret_cast<sockaddr*>(op->peer_addr), &pkt->peer_len, &pkt->ov,
                           nullptr);
    } else if (op->kind == io_op_kind::recv || op->kind == io_op_kind::dgram_recv) {
        rc = ::WSARecv(sock, pkt->wsabufs, 1, &transferred, &flags, &pkt->ov, nullptr);
    } else if (op->kind == io_op_kind::send || op->kind == io_op_kind::dgram_send) {
        rc = ::WSASend(sock, pkt->wsabufs, pkt->wsabuf_count, &transferred, 0, &pkt->ov, nullptr);
    } else if (op->kind == io_op_kind::accept) {
        LPFN_ACCEPTEX accept_ex = nullptr;
        GUID guid = WSAID_ACCEPTEX;
        DWORD bytes = 0;
        if (::WSAIoctl(sock, SIO_GET_EXTENSION_FUNCTION_POINTER, &guid, sizeof(guid), &accept_ex,
                       sizeof(accept_ex), &bytes, nullptr, nullptr) == 0 &&
            accept_ex != nullptr) {
            SOCKADDR_STORAGE local_ss{};
            int local_ss_len = sizeof(local_ss);
            int family = AF_INET;
            if (::getsockname(sock, reinterpret_cast<sockaddr*>(&local_ss), &local_ss_len) == 0 &&
                local_ss.ss_family == AF_INET6) {
                family = AF_INET6;
            }
            pkt->accept_sock =
                ::WSASocketW(family, SOCK_STREAM, IPPROTO_TCP, nullptr, 0, WSA_FLAG_OVERLAPPED);
            if (pkt->accept_sock != INVALID_SOCKET) {
                DWORD recv_bytes = 0;
                BOOL ok = accept_ex(sock, pkt->accept_sock, pkt->accept_addr_buf, 0,
                                    sizeof(SOCKADDR_STORAGE) + 16, sizeof(SOCKADDR_STORAGE) + 16,
                                    &recv_bytes, &pkt->ov);
                if (ok || ::WSAGetLastError() == WSA_IO_PENDING) {
                    (void)pkt.release();
                    return kcenon::network::ok();
                }
                ::closesocket(pkt->accept_sock);
            }
        }
        return void_result::err(error_code::io_error, "AcceptEx submission failed");
    } else if (op->kind == io_op_kind::connect) {
        // Non-blocking ::connect() was already initiated by create_tcp_connect();
        // poll socket writability via select() in wait().
        pending_connects_.push_back(op);
        return kcenon::network::ok();
    } else {
        return void_result::err(error_code::operation_not_supported, "unsupported IOCP op kind");
    }

    if (rc == 0 || ::WSAGetLastError() == WSA_IO_PENDING) {
        // Ownership transfers to IOCP kernel queue until dequeued in wait().
        (void)pkt.release();
        return kcenon::network::ok();
    }

    const int mapped = map_win32_error(static_cast<DWORD>(::WSAGetLastError()));
    if (op->try_finish(op_state::completed)) {
        immediate_ready_.push_back(
            io_completion{op->token, op->kind, mapped, 0, invalid_socket, op});
    }
    return kcenon::network::ok();
}

void iocp_backend::cancel(io_op* op) noexcept {
    if (!op || op->fd < 0)
        return;
    for (auto it = pending_connects_.begin(); it != pending_connects_.end(); ++it) {
        if (*it == op) {
            pending_connects_.erase(it);
            if (op->try_finish(op_state::cancelled)) {
                immediate_ready_.push_back(io_completion{
                    op->token, io_op_kind::connect, error_code::cancelled, 0, invalid_socket, op});
            }
            return;
        }
    }
    // CancelIoEx triggers ERROR_OPERATION_ABORTED completion on the IOCP queue,
    // which safely frees the heap-allocated iocp_overlapped in wait().
    ::CancelIoEx(reinterpret_cast<HANDLE>(static_cast<SOCKET>(op->fd)), nullptr);
}

std::size_t iocp_backend::wait(std::chrono::milliseconds timeout, std::vector<io_completion>& out) {
    const std::size_t before = out.size();
    if (!immediate_ready_.empty()) {
        out.insert(out.end(), immediate_ready_.begin(), immediate_ready_.end());
        immediate_ready_.clear();
        if (++immediate_streak_ < k_max_immediate_streak) {
            return out.size() - before;
        }
        immediate_streak_ = 0;
        timeout = std::chrono::milliseconds(0);
    } else {
        immediate_streak_ = 0;
    }

    if (!pending_connects_.empty()) {
        fd_set wfds;
        fd_set efds;
        FD_ZERO(&wfds);
        FD_ZERO(&efds);
        for (io_op* op : pending_connects_) {
            SOCKET s = static_cast<SOCKET>(op->fd);
            FD_SET(s, &wfds);
            FD_SET(s, &efds);
        }
        timeval tv{};
        tv.tv_sec = 0;
        tv.tv_usec = 1000;  // 1 ms non-blocking poll
        int ready = ::select(0, nullptr, &wfds, &efds, &tv);
        if (ready > 0) {
            std::vector<io_op*> still_pending;
            for (io_op* op : pending_connects_) {
                SOCKET s = static_cast<SOCKET>(op->fd);
                if (FD_ISSET(s, &wfds) || FD_ISSET(s, &efds)) {
                    int so_err = 0;
                    int len = sizeof(so_err);
                    ::getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_err), &len);
                    const int mapped =
                        (so_err == 0) ? 0 : map_win32_error(static_cast<DWORD>(so_err));
                    if (op->try_finish(op_state::completed)) {
                        out.push_back(io_completion{op->token, io_op_kind::connect, mapped, 0,
                                                    invalid_socket, op});
                    }
                } else {
                    still_pending.push_back(op);
                }
            }
            pending_connects_ = std::move(still_pending);
            if (out.size() > before) {
                return out.size() - before;
            }
        }
        if (timeout.count() > 5) {
            timeout = std::chrono::milliseconds(5);
        }
    }

    OVERLAPPED_ENTRY entries[64]{};
    ULONG count = 0;
    BOOL ok = ::GetQueuedCompletionStatusEx(static_cast<HANDLE>(iocp_), entries, 64, &count,
                                            static_cast<DWORD>(timeout.count()), FALSE);
    if (!ok || count == 0) {
        return out.size() - before;
    }

    for (ULONG i = 0; i < count; ++i) {
        if (entries[i].lpCompletionKey == k_wake_key || entries[i].lpOverlapped == nullptr) {
            continue;
        }
        std::unique_ptr<iocp_overlapped> pkt(
            reinterpret_cast<iocp_overlapped*>(entries[i].lpOverlapped));
        io_op* op = pkt->op;
        if (!op)
            continue;

        const DWORD status = static_cast<DWORD>(entries[i].Internal);
        int err = (status == 0) ? 0 : map_win32_error(status);
        std::size_t bytes = static_cast<std::size_t>(entries[i].dwNumberOfBytesTransferred);
        native_socket_t accepted = invalid_socket;

        if (op->kind == io_op_kind::recv && err == 0 && bytes == 0) {
            err = error_code::connection_closed;
        } else if (op->kind == io_op_kind::dgram_recv && err == 0 && op->peer_addr_len) {
            *op->peer_addr_len = static_cast<std::uint32_t>(pkt->peer_len);
        } else if (op->kind == io_op_kind::connect && err == 0) {
            (void)::setsockopt(static_cast<SOCKET>(op->fd), SOL_SOCKET, SO_UPDATE_CONNECT_CONTEXT,
                               nullptr, 0);
        } else if (op->kind == io_op_kind::accept) {
            if (err == 0 && pkt->accept_sock != INVALID_SOCKET) {
                SOCKET listen_sock = static_cast<SOCKET>(op->fd);
                (void)::setsockopt(pkt->accept_sock, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT,
                                   reinterpret_cast<const char*>(&listen_sock),
                                   sizeof(listen_sock));
                accepted = static_cast<native_socket_t>(pkt->accept_sock);
                pkt->accept_sock = INVALID_SOCKET;
            } else if (pkt->accept_sock != INVALID_SOCKET) {
                ::closesocket(pkt->accept_sock);
                pkt->accept_sock = INVALID_SOCKET;
            }
        }

        const op_state target =
            (err == error_code::cancelled) ? op_state::cancelled : op_state::completed;
        if (op->try_finish(target)) {
            out.push_back(io_completion{op->token, op->kind, err, bytes, accepted, op});
        } else if (accepted != invalid_socket) {
            ::closesocket(static_cast<SOCKET>(accepted));
        }
    }
    return out.size() - before;
}

void iocp_backend::wake() noexcept {
    if (iocp_ != nullptr) {
        ::PostQueuedCompletionStatus(static_cast<HANDLE>(iocp_), 0, k_wake_key, nullptr);
    }
}

}  // namespace kcenon::network::internal
#endif
