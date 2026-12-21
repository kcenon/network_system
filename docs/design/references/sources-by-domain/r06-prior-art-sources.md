---
doc_id: "NET-GUID-066"
doc_title: "R6. Prior Art Implementation Sources (Asio, libuv, Tokio, Netty, Envoy, etc.)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# R6. Prior Art Implementation Sources (Asio, libuv, Tokio, Netty, Envoy, etc.)

> **Source Research Document**: [`research/r06-prior-art.md`](../../research/r06-prior-art.md)  
> **First Cross-Verification**: [`reviews/v1-research/v1-r06.md`](../../reviews/v1-research/v1-r06.md)  
> **Scope**: 50 unique source IDs (`S-01` ~ `S-50`), 59 external URLs  
> **Canonical Notice**: This file is a catalog extracted verbatim from the `Sources` section of the source research document. Source IDs (`S-nn`) are numbered independently per research document ([`meta/namespaces.md`](../../meta/namespaces.md) Table 2).

---

## 5. Sources

All URLs were opened and read directly on 2026-12-06. Repository sources were fetched via `raw.githubusercontent.com/<repo>/<SHA or branch>/<path>`.

| ID | Title / URL | Publisher | Verified Date |
|----|-------------|-----------|---------------|
| S-01 | chriskohlhoff/asio @18358e8d8161f7f998f8c495b1c32976f035bc81 (2026-12-02): https://github.com/chriskohlhoff/asio | Christopher Kohlhoff | 2026-12-06 |
| S-02 | Boost.Asio documentation: https://www.boost.org/doc/libs/release/doc/html/boost_asio/overview/core/strands.html, .../threads.html, .../async.html, .../cancellation.html | Boost / C. Kohlhoff | 2026-12-06 |
| S-03 | libuv documentation (v1.x): https://docs.libuv.org/en/v1.x/design.html, /threadpool.html, /async.html, /handle.html, /stream.html | libuv project | 2026-12-06 |
| S-04 | libuv/libuv v1.x (latest commit 38a2ba80088ef38d968cfbf05455adcedd35919f, 2026-12-01): https://github.com/libuv/libuv | libuv project | 2026-12-06 |
| S-05 | mio 1.2.5 documentation: https://docs.rs/mio/latest/mio/ , https://docs.rs/mio/latest/mio/struct.Poll.html ; tokio-rs/mio @101e5b7c92b1b5f8abc0ba3eb81b264943e13e37: https://github.com/tokio-rs/mio | Tokio Project | 2026-12-06 |
| S-06 | tokio 1.54.1 documentation: https://docs.rs/tokio/latest/tokio/runtime/index.html , https://docs.rs/tokio/latest/tokio/sync/mpsc/index.html , https://docs.rs/tokio/latest/tokio/sync/mpsc/fn.unbounded_channel.html | Tokio Project | 2026-12-06 |
| S-07 | tokio-rs/tokio @d64421a1fcd56d17b6a6347935246fbd22052b74 (2026-12-02): https://github.com/tokio-rs/tokio | Tokio Project | 2026-12-06 |
| S-08 | "Making the Tokio scheduler 10x faster" (2019-10-13): https://tokio.rs/blog/2019-10-scheduler | Tokio Project Official Blog | 2026-12-06 |
| S-09 | "Reducing tail latencies with automatic cooperative task yielding" (2020-04-01): https://tokio.rs/blog/2020-04-preemption | Tokio Project Official Blog | 2026-12-06 |
| S-10 | scylladb/seastar @555109def2d09c80a09814494238a65a8fde74b1 (2026-11-07), doc/tutorial.md, LICENSE: https://github.com/scylladb/seastar | ScyllaDB | 2026-12-06 |
| S-11 | golang/go @0ef6ddc5c60e2bf2c5fdd01610d67263419df5aa (2026-12-04), src/runtime/netpoll.go, netpoll_epoll.go, proc.go, LICENSE: https://github.com/golang/go | The Go Authors | 2026-12-06 |
| S-12 | Netty User guide for 4.x: https://netty.io/wiki/user-guide-for-4.x.html ; netty/netty @1781208e027d56bb6a376d438960c07b40c2c40e (4.2 branch, 2026-12-04): https://github.com/netty/netty | Netty Project | 2026-12-06 |
| S-13 | dotnet/runtime tag v10.0.0 `SocketAsyncEngine.Unix.cs`, main @6d574553e558082e62acb45eec182efb57f44762 (2026-12-04): https://github.com/dotnet/runtime | .NET Foundation | 2026-12-06 |
| S-14 | chenshuo/muduo @f1fc77e0c13b80e5086ff457362c8a86d1b609d4 (2025-02-28): https://github.com/chenshuo/muduo | Shuo Chen | 2026-12-06 |
| S-15 | an-tao/trantor @792d5f314b3d9853dd3f41780fc8a4fbd2bc7655 (2026-12-04): https://github.com/an-tao/trantor | Tao An | 2026-12-06 |
| S-16 | userver-framework/userver @c6ed28334595444447bf0c96bafab906e918a6cf (2026-12-04): https://github.com/userver-framework/userver ; documentation "userver: I/O-bound Applications and Coroutines": https://userver.tech/d7/d08/md_en_2userver_2intro__io__bound__coro.html | Yandex / userver | 2026-12-06 |
| S-17 | apache/brpc @abdaec8ccdee5c54bff6c74d9cb62d2a4ed31a6b (2026-12-05), docs/en/io.md: https://github.com/apache/brpc | Apache brpc | 2026-12-06 |
| S-18 | sogou/workflow @dd877e249d6b865edd055acfd087627cfc9f4c42 (2026-12-04): https://github.com/sogou/workflow | Sogou | 2026-12-06 |
| S-19 | meta/folly (formerly facebook/folly) @e19fa130b6806cdd23b3c1ba25e3ec3ae678321e (2026-12-05): https://github.com/facebook/folly | Meta | 2026-12-06 |
| S-20 | uNetworking/uSockets @166a04810c9fa970fc22096a7b35b792378364fb (2026-11-07): https://github.com/uNetworking/uSockets | uNetworking | 2026-12-06 |
| S-21 | pocoproject/poco @81338a563c9621e5507a773cdbb1bfcabb2c8185 (2026-12-04): https://github.com/pocoproject/poco | POCO Project | 2026-12-06 |
| S-22 | actor-framework/actor-framework @e06a5b0d1a3e421f15c2508eb0be67288fbaed72 (2026-11-23): https://github.com/actor-framework/actor-framework | CAF Project | 2026-12-06 |
| S-23 | libevent/libevent @d82464a277d0f42703702c4dfd9af6af38595a83 (2026-08-29): https://github.com/libevent/libevent | libevent Project | 2026-12-06 |
| S-24 | libev documentation (ev.pod): http://pod.tst.eu/http://cvs.schmorp.de/libev/ev.pod ; libev LICENSE: http://cvs.schmorp.de/libev/LICENSE | Marc Lehmann | 2026-12-06 |
| S-25 | alibaba/PhotonLibOS @d020b7019d8866467886d1165c5013e669931622 (2026-11-30): https://github.com/alibaba/PhotonLibOS | Alibaba | 2026-12-06 |
| S-26 | D. Schmidt, "Reactor: An Object Behavioral Pattern for Demultiplexing and Dispatching Handles for Synchronous Events": https://www.dre.vanderbilt.edu/~schmidt/PDF/reactor-siemens.pdf | Author (Vanderbilt DRE) | 2026-12-06 |
| S-27 | Pyarali, Harrison, Schmidt, Jordan, "Proactor: An Object Behavioral Pattern for Demultiplexing and Dispatching Handlers for Asynchronous Events": https://www.dre.vanderbilt.edu/~schmidt/PDF/proactor.pdf | Authors | 2026-12-06 |
| S-28 | D. Schmidt et al., "Half-Sync/Half-Async" (POSA2 chapter draft, 1999): https://www.dre.vanderbilt.edu/~schmidt/PDF/HS-HA.pdf | Authors | 2026-12-06 |
| S-29 | Schmidt, O'Ryan, Kircher, Pyarali, Buschmann, "Leader/Followers": https://www.dre.vanderbilt.edu/~schmidt/PDF/lf.pdf | Authors | 2026-12-06 |
| S-30 | `socket(7)`: https://man7.org/linux/man-pages/man7/socket.7.html | Linux man-pages Project | 2026-12-06 |
| S-31 | `epoll(7)`: https://man7.org/linux/man-pages/man7/epoll.7.html | Linux man-pages Project | 2026-12-06 |
| S-32 | `epoll_ctl(2)`, `epoll_wait(2)`: https://man7.org/linux/man-pages/man2/epoll_ctl.2.html , .../epoll_wait.2.html | Linux man-pages Project | 2026-12-06 |
| S-33 | H. Sutter, "C++26 is done! Trip report: March 2026 ISO C++ standards meeting": https://herbsutter.com/2026/03/29/c26-is-done-trip-report-march-2026-iso-c-standards-meeting-london-croydon-uk/ | Personal blog (former WG21 Chair) | 2026-12-06 |
| S-34 | H. Sutter, "C++26 is done (again)! Trip report: November 2026 ISO C++ standards meeting": https://herbsutter.com/2026/11/21/c26-is-done-again-trip-report-november-2026-iso-c-standards-meeting-buzios-brazil/ | Personal blog | 2026-12-06 |
| S-35 | Working Draft, Standard for Programming Language C++ (generated 2026-12-02, "not an ISO publication"): https://eel.is/c++draft/ , https://eel.is/c++draft/exec | cplusplus/draft rendering (cxxdraft-htmlgen) | 2026-12-06 |
| S-36 | cppreference, C++26 compiler support: https://en.cppreference.com/w/cpp/compiler_support/26.html | cppreference (wiki) | 2026-12-06 |
| S-37 | libc++ C++26 Status: https://libcxx.llvm.org/Status/Cxx26.html | LLVM Project | 2026-12-06 |
| S-38 | GCC 16 Release Series Changes: https://gcc.gnu.org/gcc-16/changes.html | GNU Project | 2026-12-06 |
| S-39 | NVIDIA/stdexec @3234ff3b742fd09c6013aca5b7342cf292ca7c65 (2026-12-05): https://github.com/NVIDIA/stdexec | NVIDIA | 2026-12-06 |
| S-40 | facebookexperimental/libunifex @bb5c9123be1f7fe5ad301df4492a47c19a412c95 (2026-12-05): https://github.com/facebookexperimental/libunifex | Meta | 2026-12-06 |
| S-41 | P4048R0 "Networking for C++29: A Call to Action" (2026-05-01): https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p4048r0.pdf | WG21 paper (author V. Falco) | 2026-12-06 |
| S-42 | cppreference, Experimental C++ Features: https://en.cppreference.com/w/cpp/experimental.html | cppreference (wiki) | 2026-12-06 |
| S-43 | Boost tickets #7611, #11851: https://trac.cpp.al/trac10/ticket/7611 , https://trac.cpp.al/trac10/ticket/11851 | Boost Project Issue Tracker | 2026-12-06 |
| S-44 | "io_uring and networking in 2023": https://github.com/axboe/liburing/wiki/io_uring-and-networking-in-2023 | liburing Project Wiki | 2026-12-06 |
| S-45 | isocpp.org, The Standard: https://isocpp.org/std/the-standard | ISO C++ Foundation page (secondary) | 2026-12-06 |
| S-46 | GCC 17 Release Series Changes: https://gcc.gnu.org/gcc-17/changes.html | GCC Project | 2026-12-06 |
| S-47 | Boost mailing list, "Porting Boost.Redis to Corosio and Capy" (2026-02-17, Ruben Perez), thread FSX5H3MDQSLO3VZFEOUINUZPYQFCIASB: https://lists.boost.org/archives/list/boost@lists.boost.org/thread/FSX5H3MDQSLO3VZFEOUINUZPYQFCIASB | Mailing list post (author states affiliation with C++ Alliance) | 2026-12-06 |
| S-48 | P4100R0 (2026-04-17): https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p4100r0.pdf | WG21 paper (proposal from Capy/Corosio developers) | 2026-12-06 |
| S-49 | P4125R0 "Coroutine-Native I/O at a Derivatives Exchange" (2026-04-17): https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p4125r0.pdf | WG21 paper (C++ Alliance Proposal Team) | 2026-12-06 |
| S-50 | Boost.Asio Revision History, "Asio 1.10.10 / Boost 1.65" entry: https://www.boost.org/doc/libs/release/doc/html/boost_asio/history.html | Official documentation | 2026-12-06 |
