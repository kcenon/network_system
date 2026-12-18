// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// PV-01 (ISS-028 / WBS-0.24): macOS kqueue EV_CLEAR + EVFILT_USER wakeup + nonblocking stream
// EAGAIN drain prototype.
#include <fcntl.h>
#include <sys/event.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cassert>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <thread>

#include "core/io_backend.h"

static void set_nonblocking(int fd) {
    int flags = ::fcntl(fd, F_GETFL, 0);
    assert(flags >= 0);
    assert(::fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0);
}

int main() {
    int kq = ::kqueue();
    assert(kq >= 0);

    // 1. Register EVFILT_USER wake event (ADR-001 section 6)
    constexpr uintptr_t wake_ident = 1;
    struct kevent reg_wake{};
    EV_SET(&reg_wake, wake_ident, EVFILT_USER, EV_ADD | EV_CLEAR, 0, 0, nullptr);
    assert(::kevent(kq, &reg_wake, 1, nullptr, 0, nullptr) == 0);

    // Trigger wake from another thread
    std::thread waker([kq]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        struct kevent trig{};
        EV_SET(&trig, wake_ident, EVFILT_USER, 0, NOTE_TRIGGER, 0, nullptr);
        int rc = ::kevent(kq, &trig, 1, nullptr, 0, nullptr);
        assert(rc == 0);
    });

    struct kevent ev{};
    struct timespec ts{1, 0};
    int n = ::kevent(kq, nullptr, 0, &ev, 1, &ts);
    waker.join();
    assert(n == 1 && ev.filter == EVFILT_USER && ev.ident == wake_ident);

    // 2. Nonblocking stream socketpair with EV_CLEAR (edge-triggered)
    int sv[2]{-1, -1};
    assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    set_nonblocking(sv[0]);
    set_nonblocking(sv[1]);

    struct kevent reg_srv{};
    EV_SET(&reg_srv, sv[1], EVFILT_READ, EV_ADD | EV_CLEAR, 0, 0, nullptr);
    assert(::kevent(kq, &reg_srv, 1, nullptr, 0, nullptr) == 0);

    // Send & receive with zero intermediate copies beyond user buffer
    const char msg[] = "pv01-kqueue-ping";
    ssize_t sent = ::send(sv[0], msg, sizeof(msg) - 1, 0);
    assert(sent == static_cast<ssize_t>(sizeof(msg) - 1));

    n = ::kevent(kq, nullptr, 0, &ev, 1, &ts);
    assert(n == 1 && static_cast<int>(ev.ident) == sv[1]);

    char buf[64]{};
    ssize_t recvd = ::recv(sv[1], buf, sizeof(buf), 0);
    assert(recvd == sent);
    assert(std::memcmp(buf, msg, static_cast<std::size_t>(recvd)) == 0);

    // Edge-triggered EAGAIN drain check (REQ-IO-02)
    ssize_t again = ::recv(sv[1], buf, sizeof(buf), 0);
    assert(again == -1 && (errno == EAGAIN || errno == EWOULDBLOCK));

    // Verify peer EOF detection via EV_EOF
    ::close(sv[0]);
    n = ::kevent(kq, nullptr, 0, &ev, 1, &ts);
    assert(n == 1 && static_cast<int>(ev.ident) == sv[1] && (ev.flags & EV_EOF) != 0);

    ::close(sv[1]);
    ::close(kq);

    std::cout << "PASS PV-01: macOS kqueue EV_CLEAR + EVFILT_USER + nonblocking EAGAIN drain + "
                 "EV_EOF verified\n";
    return 0;
}
