---
doc_id: "NET-GUID-065"
doc_title: "R5. OS Asynchronous I/O API Sources (Linux · macOS/BSD · Windows)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# R5. OS Asynchronous I/O API Sources (Linux · macOS/BSD · Windows)

> **Source Research Document**: [`research/r05-os-io-apis.md`](../../research/r05-os-io-apis.md)  
> **First-Pass Cross-Verification**: [`reviews/v1-research/v1-r05.md`](../../reviews/v1-research/v1-r05.md)  
> **Volume**: 80 unique source IDs (`S-01` ~ `S-80`), 82 external URLs  
> **Canonical Notice**: This file is a catalog extracted verbatim from the `Sources` section of the source research document. Source IDs (`S-nn`) are numbered independently per research document ([`meta/namespaces.md`](../../meta/namespaces.md) Table 2).

---

## 5. Sources

All entries were verified on 2026-12-06. Parentheses after the publisher denote the edition or branch.

| ID | Title | URL | Publisher |
|----|-------|-----|-----------|
| S-01 | epoll(7) | https://man7.org/linux/man-pages/man7/epoll.7.html | Linux man-pages (6.19) |
| S-02 | epoll_ctl(2) | https://man7.org/linux/man-pages/man2/epoll_ctl.2.html | Linux man-pages (6.19) |
| S-03 | epoll_wait(2) | https://man7.org/linux/man-pages/man2/epoll_wait.2.html | Linux man-pages (6.19) |
| S-04 | eventfd(2) | https://man7.org/linux/man-pages/man2/eventfd.2.html | Linux man-pages (6.19) |
| S-05 | timerfd_create(2) | https://man7.org/linux/man-pages/man2/timerfd_create.2.html | Linux man-pages (6.19) |
| S-06 | accept(2) (including accept4) | https://man7.org/linux/man-pages/man2/accept.2.html | Linux man-pages (6.19) |
| S-07 | socket(7) | https://man7.org/linux/man-pages/man7/socket.7.html | Linux man-pages (6.19) |
| S-08 | connect(2) | https://man7.org/linux/man-pages/man2/connect.2.html | Linux man-pages (6.19) |
| S-09 | send(2) | https://man7.org/linux/man-pages/man2/send.2.html | Linux man-pages (6.19) |
| S-10 | udp(7) | https://man7.org/linux/man-pages/man7/udp.7.html | Linux man-pages (6.19) |
| S-11 | recvmmsg(2) | https://man7.org/linux/man-pages/man2/recvmmsg.2.html | Linux man-pages (6.19) |
| S-12 | MSG_ZEROCOPY | https://docs.kernel.org/networking/msg_zerocopy.html | Linux kernel documentation |
| S-13 | io_uring(7) | https://man7.org/linux/man-pages/man7/io_uring.7.html | liburing project (hosted on man7.org) |
| S-14 | io_uring_enter(2) | https://man7.org/linux/man-pages/man2/io_uring_enter.2.html | liburing project (hosted on man7.org) |
| S-15 | io_uring_prep_accept(3) (man source) | https://raw.githubusercontent.com/axboe/liburing/master/man/io_uring_prep_accept.3 | liburing (master) |
| S-16 | io_uring_prep_recv(3) (man source) | https://raw.githubusercontent.com/axboe/liburing/master/man/io_uring_prep_recv.3 | liburing (master) |
| S-17 | io_uring_setup_buf_ring(3) (man source) | https://raw.githubusercontent.com/axboe/liburing/master/man/io_uring_setup_buf_ring.3 | liburing (master) |
| S-18 | The Linux kernel's sysctl: kernel (io_uring_disabled) | https://docs.kernel.org/admin-guide/sysctl/kernel.html | Linux kernel documentation |
| S-19 | Seccomp security profiles for Docker | https://docs.docker.com/engine/security/seccomp/ | Docker Inc. |
| S-20 | seccomp/default.json | https://raw.githubusercontent.com/moby/profiles/main/seccomp/default.json | moby/profiles (main) |
| S-21 | Learnings from kCTF VRP's 42 Linux kernel exploits submissions | https://security.googleblog.com/2023/06/learnings-from-kctf-vrps-42-linux.html | Google Security Blog (2023-06-14) |
| S-22 | liburing README, LICENSE | https://raw.githubusercontent.com/axboe/liburing/master/README, https://raw.githubusercontent.com/axboe/liburing/master/LICENSE | liburing (master) |
| S-23 | kqueue(2) | https://man.freebsd.org/cgi/man.cgi?query=kqueue&sektion=2&format=ascii | FreeBSD |
| S-24 | accept(2) | https://man.freebsd.org/cgi/man.cgi?query=accept&sektion=2&format=ascii | FreeBSD |
| S-25 | getsockopt(2) | https://man.freebsd.org/cgi/man.cgi?query=getsockopt&sektion=2&format=ascii | FreeBSD |
| S-26 | socket(2) | https://man.freebsd.org/cgi/man.cgi?query=socket&sektion=2&format=ascii | FreeBSD |
| S-27 | send(2) | https://man.freebsd.org/cgi/man.cgi?query=send&sektion=2&format=ascii | FreeBSD |
| S-28 | xnu bsd/sys/socket.h | https://raw.githubusercontent.com/apple-oss-distributions/xnu/main/bsd/sys/socket.h | Apple (apple-oss-distributions/xnu, main) |
| S-29 | xnu bsd/sys/event.h | https://raw.githubusercontent.com/apple-oss-distributions/xnu/main/bsd/sys/event.h | Apple (xnu, main) |
| S-30 | xnu bsd/kern/uipc_syscalls.c | https://raw.githubusercontent.com/apple-oss-distributions/xnu/main/bsd/kern/uipc_syscalls.c | Apple (xnu, main) |
| S-31 | I/O completion ports | https://learn.microsoft.com/en-us/windows/win32/fileio/i-o-completion-ports | Microsoft Learn |
| S-32 | GetQueuedCompletionStatusEx | https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatusex | Microsoft Learn |
| S-33 | CreateIoCompletionPort | https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-createiocompletionport | Microsoft Learn |
| S-34 | CancelIoEx | https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-cancelioex | Microsoft Learn |
| S-35 | SetFileCompletionNotificationModes | https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setfilecompletionnotificationmodes | Microsoft Learn |
| S-36 | AcceptEx | https://learn.microsoft.com/en-us/windows/win32/api/mswsock/nf-mswsock-acceptex | Microsoft Learn |
| S-37 | LPFN_CONNECTEX (ConnectEx) | https://learn.microsoft.com/en-us/windows/win32/api/mswsock/nc-mswsock-lpfn_connectex | Microsoft Learn |
| S-38 | WSARecv | https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv | Microsoft Learn |
| S-39 | WSASend | https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasend | Microsoft Learn |
| S-40 | closesocket | https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket | Microsoft Learn |
| S-41 | WSAPoll | https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsapoll | Microsoft Learn |
| S-42 | GetAddrInfoExW | https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-getaddrinfoexw | Microsoft Learn |
| S-43 | OVERLAPPED | https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-overlapped | Microsoft Learn |
| S-44 | LPFN_RIOCREATECOMPLETIONQUEUE | https://learn.microsoft.com/en-us/windows/win32/api/mswsock/nc-mswsock-lpfn_riocreatecompletionqueue | Microsoft Learn |
| S-45 | RIO_EXTENSION_FUNCTION_TABLE, LPFN_RIOREGISTERBUFFER | https://learn.microsoft.com/en-us/windows/win32/api/mswsock/ns-mswsock-rio_extension_function_table, https://learn.microsoft.com/en-us/windows/win32/api/mswsock/nc-mswsock-lpfn_rioregisterbuffer | Microsoft Learn |
| S-46 | wepoll README | https://raw.githubusercontent.com/piscisaureus/wepoll/master/README.md | wepoll (master) |
| S-47 | libuv src/win/poll.c | https://raw.githubusercontent.com/libuv/libuv/v1.x/src/win/poll.c | libuv (v1.x) |
| S-48 | libuv src/win/tcp.c | https://raw.githubusercontent.com/libuv/libuv/v1.x/src/win/tcp.c | libuv (v1.x) |
| S-49 | libuv src/win/getaddrinfo.c | https://raw.githubusercontent.com/libuv/libuv/v1.x/src/win/getaddrinfo.c | libuv (v1.x) |
| S-50 | libuv src/unix/getaddrinfo.c | https://raw.githubusercontent.com/libuv/libuv/v1.x/src/unix/getaddrinfo.c | libuv (v1.x) |
| S-51 | mio src/poll.rs | https://raw.githubusercontent.com/tokio-rs/mio/master/src/poll.rs | mio (master) |
| S-52 | mio src/sys/windows/afd.rs | https://raw.githubusercontent.com/tokio-rs/mio/master/src/sys/windows/afd.rs | mio (master) |
| S-53 | mio src/sys/windows/selector.rs | https://raw.githubusercontent.com/tokio-rs/mio/master/src/sys/windows/selector.rs | mio (master) |
| S-54 | asio doc: implementation.qbk | https://raw.githubusercontent.com/chriskohlhoff/asio/asio-1-36-0/asio/src/doc/overview/implementation.qbk | asio (asio-1-36-0) |
| S-55 | asio doc: async.qbk (Proactor design) | https://raw.githubusercontent.com/chriskohlhoff/asio/asio-1-36-0/asio/src/doc/overview/async.qbk | asio (asio-1-36-0) |
| S-56 | asio detail/timer_queue.hpp | https://raw.githubusercontent.com/chriskohlhoff/asio/asio-1-36-0/asio/include/asio/detail/timer_queue.hpp | asio (asio-1-36-0) |
| S-57 | asio detail/resolve_query_op.hpp | https://raw.githubusercontent.com/chriskohlhoff/asio/asio-1-36-0/asio/include/asio/detail/resolve_query_op.hpp | asio (asio-1-36-0) |
| S-58 | tokio runtime/time/wheel/mod.rs | https://raw.githubusercontent.com/tokio-rs/tokio/master/tokio/src/runtime/time/wheel/mod.rs | tokio (master) |
| S-59 | Netty HashedWheelTimer.java | https://raw.githubusercontent.com/netty/netty/4.2/common/src/main/java/io/netty/util/HashedWheelTimer.java | Netty (4.2) |
| S-60 | linux kernel/time/timer.c | https://raw.githubusercontent.com/torvalds/linux/master/kernel/time/timer.c | Linux kernel (master) |
| S-61 | hrtimers - subsystem for high-resolution kernel timers | https://docs.kernel.org/timers/hrtimers.html | Linux kernel documentation |
| S-62 | linux kernel/time/hrtimer.c | https://raw.githubusercontent.com/torvalds/linux/master/kernel/time/hrtimer.c | Linux kernel (master) |
| S-63 | RFC 8305, Happy Eyeballs Version 2 | https://www.rfc-editor.org/rfc/rfc8305.txt | IETF |
| S-64 | RFC 1122, Requirements for Internet Hosts | https://www.rfc-editor.org/rfc/rfc1122.txt | IETF |
| S-65 | RFC 9293, Transmission Control Protocol (TCP) | https://www.rfc-editor.org/rfc/rfc9293.txt | IETF |
| S-66 | linux net/ipv4/tcp.c | https://raw.githubusercontent.com/torvalds/linux/master/net/ipv4/tcp.c | Linux kernel (master) |
| S-67 | c-ares README | https://raw.githubusercontent.com/c-ares/c-ares/main/README.md | c-ares (main) |
| S-68 | fork(2) | https://man7.org/linux/man-pages/man2/fork.2.html | Linux man-pages (6.19) |
| S-69 | open(2) | https://man7.org/linux/man-pages/man2/open.2.html | Linux man-pages (6.19) |
| S-70 | signal(7) | https://man7.org/linux/man-pages/man7/signal.7.html | Linux man-pages (6.19) |
| S-71 | getrlimit(2) | https://man7.org/linux/man-pages/man2/getrlimit.2.html | Linux man-pages (6.19) |
| S-72 | close(2) | https://man7.org/linux/man-pages/man2/close.2.html | Linux man-pages (6.19) |
| S-73 | shutdown(2) | https://man7.org/linux/man-pages/man2/shutdown.2.html | Linux man-pages (6.19) |
| S-74 | getaddrinfo_a(3) | https://man7.org/linux/man-pages/man3/getaddrinfo_a.3.html | Linux man-pages (6.19) |
| S-75 | getaddrinfo(3) | https://man7.org/linux/man-pages/man3/getaddrinfo.3.html | Linux man-pages (6.19) |
| S-77 | xnu bsd/man/man2/{kqueue,accept,socket,getsockopt,send}.2 (man source in Apple open source; not guaranteed identical to distributed man pages) | https://raw.githubusercontent.com/apple-oss-distributions/xnu/main/bsd/man/man2/kqueue.2 (same path for accept.2, socket.2, getsockopt.2, send.2) | Apple (xnu, main) |
| S-78 | xnu bsd/kern/syscalls.master | https://raw.githubusercontent.com/apple-oss-distributions/xnu/main/bsd/kern/syscalls.master | Apple (xnu, main) |
| S-79 | wepoll src/afd.c | https://raw.githubusercontent.com/piscisaureus/wepoll/master/src/afd.c | wepoll (master) |
| S-80 | linux net/ipv4/tcp_ipv4.c | https://raw.githubusercontent.com/torvalds/linux/master/net/ipv4/tcp_ipv4.c | Linux kernel (master) |
| S-76 | WSARecvFrom | https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecvfrom | Microsoft Learn |
