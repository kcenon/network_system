---
doc_id: "NET-ARCH-022"
doc_title: "R5 Cross-Verification Correction Log"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# R5 Cross-Verification Correction Log

Target: `research/r05-os-io-apis.md`. Verification report: `reviews/v1-research/v1-r05.md`. Applied date: 2026-12-06.
For each item, record (1) claim ID or section, (2) verifier's verdict, (3) text before correction, (4) text after correction, and (5) directly verified evidence.

## 1. R5-C124 and Latter Part of 3.1-8 (Major 1)

- Verifier's verdict and handling: Partial match / Major. Finding was valid; applied.
- Before (1): `| R5-C124 | Retrying after a 'close' failure is incorrect behavior. Because "the Linux kernel always releases the file descriptor early in the close operation, freeing it for reuse", retrying may close an fd number reused by another thread. Other implementations also close the fd even when reporting an error, unless it is EBADF. | [Verified] | [S-72] "Dealing with error returns from close()" |`
- After (1): `| R5-C124 | On Linux, retrying after a 'close' failure is incorrect behavior. Because "the Linux kernel always releases the file descriptor early in the close operation, freeing it for reuse", retrying may close an fd number reused by another thread. Many other implementations also close the fd even when reporting an error unless it is EBADF ("Many other implementations similarly always close the file descriptor"). However, EINTR is a special case. POSIX.1-2008 left the fd state on EINTR as "unspecified", and depending on the implementation, it may return EINTR while keeping the fd open ("According to its documentation, HP-UX's close() does this."). In that case, the caller must call 'close' again to avoid leaking the fd. The man page states "on many implementations, close() must not be called again after an EINTR error, and on at least one, close() must be called again" and adds "POSIX.1-2024 standardized the behavior of HP-UX, making Linux and many other implementations non-conforming". Linux states that it has no plans to change this behavior. The 'close' EINTR behavior on macOS and FreeBSD could not be verified ("Unverified Items"). | [Verified] | [S-72] "Dealing with error returns from close()" |`
- Before (2): `Do not retry after a 'close' error (R5-C124).`
- After (2): `On Linux, do not retry 'close' even after errors including EINTR because the fd is already closed (R5-C124). However, because some implementations leave the fd open on EINTR and POSIX.1-2024 standardized that behavior (R5-C124), "no retry after error" cannot be used as a cross-platform rule. Since 'close' EINTR behavior on macOS and FreeBSD is unverified, it must be decided per platform.`
- Directly verified evidence: Re-fetched and checked the original `close(2)` text (man-pages 6.19). "Many other implementations similarly always close the file descriptor (except in the case of EBADF ...)". EINTR section: "However, it also permits another possibility: that the implementation returns an EINTR error and keeps the file descriptor open. (According to its documentation, HP-UX's close() does this.)", "on many implementations, close() must not be called again after an EINTR error, and on at least one, close() must be called again.", "POSIX.1-2024 standardized the behavior of HP-UX, making Linux and many other implementations non-conforming. There are no plans to change the behavior on Linux." macOS/FreeBSD close EINTR behavior could not be verified with primary sources, so it was listed under Unverified Items.

## 2. Implication 3.1-10 (Major 2)

- Verifier's verdict and handling: Overgeneralization / Major. Mostly valid; applied. Only the use of C68 was handled differently (see note below).
- Before (1): `'CancelIoEx' and 'closesocket' only initiate cancellation, so clean up only after the completion packet arrives (R5-C69, R5-C71, R5-C76, R5-C77, R5-C79). In io_uring, data buffers follow the same rule (R5-C36). Thus, socket-closing code must wait for the "in-flight operation count == 0" condition.`
- After (1): `'CancelIoEx' and 'closesocket' only initiate cancellation and do not wait for completion, so freeing OVERLAPPED and buffers is deferred until the operation is confirmed "finished" (R5-C69, R5-C71, R5-C76, R5-C77, R5-C79). In io_uring, data buffers follow the same rule (R5-C36). The "finished" signal is not always a completion packet. In the four cases below, no packet arrives, so waiting for a packet would mean cleanup never happens. /    - Initiation failure: If it returns with an error other than 'WSA_IO_PENDING', "no completion indication will occur" (R5-C70). Clean up at the call site. When a request returns synchronously with an error, the status block is immediately valid (R5-C68). /    - Immediate success: On a handle with 'FILE_SKIP_COMPLETION_PORT_ON_SUCCESS' enabled, if a request succeeds immediately without 'ERROR_PENDING', no completion entry is queued (R5-C78). Process the result and clean up at the call site. Once enabled, this mode cannot be reverted, and libuv uses this mode (R5-C78, R5-C85). /    - Cancellation of a synchronous operation: If a synchronous operation is successfully canceled, no packet is queued (R5-C77). /    - Only pending asynchronous operations ('WSA_IO_PENDING') produce a packet on normal completion or cancellation ('ERROR_OPERATION_ABORTED') (R5-C70, R5-C77, R5-C79). /    Order: 'CancelIoEx' and 'closesocket' can be called first even while pending operations remain; in fact, they must be called to terminate waiting receives. What is deferred is only "freeing the operation state (OVERLAPPED, buffers)", which is deferred until "pending operation count == 0". Decrement this count when a pending operation completes via a packet, and in the three cases above, decrement it at the call site or do not increment it at all.`
- Directly verified evidence: S-38 WSARecv: "Any other error code indicates that the overlapped operation was not successfully initiated and no completion indication will occur." S-35 SetFileCompletionNotificationModes: FILE_SKIP_COMPLETION_PORT_ON_SUCCESS means "the I/O Manager does not queue a completion entry to the port, when it would ordinarily do so" (conditions: associated with a port, opened asynchronously, immediate success without ERROR_PENDING). S-34 CancelIoEx: "an I/O completion packet is not queued to the port if a synchronous operation is successfully canceled. For asynchronous operations still pending, the cancel operation will queue an I/O completion packet." S-40 closesocket: "The closesocket function will initiate cancellation on the outstanding I/O operations, but that does not mean that an application will receive I/O completion for these I/O operations by the time the closesocket function returns. Thus, an application should not cleanup any resources (WSAOVERLAPPED structures, for example) referenced by the outstanding I/O requests until the I/O requests are indeed completed." Note: The verifier cited C68 as evidence for "synchronous error return", but the corresponding sentence in S-31 ("The only exception is if the original operation returns synchronously with an error.") is an exception regarding when the status block is updated and does not directly state the absence of a completion packet. Used C70 (S-38) as evidence for packet absence, and cited C68 solely for "the status block is updated immediately". The conclusion (no packet arrives on immediate failure) is the same.

## 3. R5-C12 (and Implication 3.1-2)

- Verifier's verdict and handling: Partial match / Minor. Applied.
- Before (1): `Calling is possible even if the interest list is empty, and it blocks until another thread registers an fd.`
- After (1): `Calling is possible even if the interest list is empty, and it blocks until another thread registers an fd and that fd becomes ready.`
- Before (2): `If ready fds exceed 'maxevents', consecutive calls`
- After (2): `If ready fds exceed 'n' (the parameter name in man-pages 6.19, commonly called 'maxevents'), consecutive calls`
- Before (3): `'epoll_wait' leaves ready fds beyond maxevents`
- After (3): `'epoll_wait' leaves ready fds beyond 'n' (maxevents)`
- Directly verified evidence: S-03 epoll_wait(2) NOTES: "The call will block until some file descriptor is later added to the interest list (in another thread) and that file descriptor becomes ready." Parameter: same man page (6.19) DESCRIPTION "Up to n are returned by epoll_wait()".

## 4. R5-C16

- Verifier's verdict and handling: Partial match / Minor (cross-reference error). Applied.
- Before (1): `EINTR (see R5-C116 for details)`
- After (1): `EINTR (see R5-C112 for details)`
- Directly verified evidence: R5-C116 is FreeBSD kqueue non-inheritance on fork, while the EINTR description is in R5-C112 (verified in this document).

## 5. R5-C32

- Verifier's verdict and handling: Partial match / Minor. Applied.
- Before (1): `Fails with 'ENOBUFS' if it hits the pinnable page limit.`
- After (1): `Fails with 'ENOBUFS' if the socket exceeds its optmem limit or the user exceeds their locked pages ulimit.`
- Directly verified evidence: S-12 MSG_ZEROCOPY: "A zerocopy failure will return -1 with errno ENOBUFS. This happens if the socket exceeds its optmem limit or the user exceeds their ulimit on locked pages."

## 6. R5-C105

- Verifier's verdict and handling: Partial match / Minor. Applied.
- Before (1): `Within the opened scope, the source with a direct statement is RFC 8305 (R5-C106), which writes "if the platform does not offer an asynchronous DNS API, this behavior can be simulated by making two separate synchronous queries on different threads". R5-C100~102 above are evidence that implementations treat it that way.`
- After (1): `Within the opened scope, the statement directly mentioning blocking is the comment in asio source "Perform the blocking host resolution operation." ('resolve_query_op.hpp' line 89, followed on line 90 by calling 'socket_ops::background_getaddrinfo'). RFC 8305 §3 does not mention 'getaddrinfo' and, assuming the platform lacks an asynchronous DNS API, states "this behavior can be simulated by making two separate synchronous queries on different threads". R5-C100~102 above are evidence that implementations treat it that way.`
- Before (2): `| [S-75], [S-63] §3, [S-50], [S-57] |`
- After (2): `| [S-75], [S-57] lines 89-90, [S-63] §3, [S-50] |`
- Directly verified evidence: Directly verified the comment and call in asio-1-36-0 `resolve_query_op.hpp` lines 89-90: "Perform the blocking host resolution operation." followed on the next line by `socket_ops::background_getaddrinfo(`. RFC 8305 §3 does not mention getaddrinfo and uses the conditional "if the platform does not offer an asynchronous DNS API ...".

## 7. R5-C59 (Grade-Upgraded Item 1: Absence of macOS accept4)

- Verifier's verdict and handling: Verifier suggestion (Section 4, item 1). Directly verified and applied; evidence strengthened.
- Before (1): `| R5-C59 | Searching xnu's 'socket.h', 'uipc_syscalls.c', and 'event.h' for 'accept4', 'SOCK_NONBLOCK', and 'SOCK_CLOEXEC' yielded no matches. This is only evidence of absence in those three files and was not cross-checked against other files, SDK headers, or Apple man pages. | [Verified] (limited to absence evidence) | [S-28][S-29][S-30] search results |`
- After (1): `| R5-C59 | xnu 'main' does not have the 'accept4' system call. In 'bsd/kern/syscalls.master', the only accept-family entries are #30 'accept', #99 '{ old accept }', and #404 'accept_nocancel'. Also, searching xnu's 'bsd/sys/socket.h', 'uipc_syscalls.c', 'event.h', and 'bsd/man/man2/' files 'accept.2', 'socket.2', 'kqueue.2', 'getsockopt.2', and 'send.2' for 'accept4', 'SOCK_NONBLOCK', and 'SOCK_CLOEXEC' returned no matches (evidence of "absence" is based on search results; SDK headers or shipped man pages of a specific macOS release could not be opened). | [Verified] (xnu 'main' only) | [S-28][S-29][S-30][S-77][S-78] |`
- Before (2): `Because 'accept4' was not found in macOS source (R5-C59), flag setup may have to be done via separate calls (Apple documentation unverified).`
- After (2): `Because xnu 'main' lacks the 'accept4' system call (R5-C59), setting non-blocking and close-on-exec flags on an accepted socket must be done via separate calls ('fcntl'). In this case, a race where another thread runs 'fork'+'exec' between socket creation and flag setting cannot be prevented (R5-C109). Whether shipped macOS behaves identically is an inference based on xnu source.`
- Before (3): `| Not found in three files (C59) |`
- After (3): `| No 'accept4' (C59) |`
- Directly verified evidence: Fetched xnu `bsd/kern/syscalls.master` directly and ran `grep accept`: only #30 `accept` (line 76), #99 `{ old accept }` (line 162), and #404 `accept_nocancel` (line 599) exist, with no accept4 entry. Case-insensitive search in xnu `bsd/man/man2/{kqueue,accept,socket,getsockopt,send}.2` for `accept4`, `SOCK_NONBLOCK`, `SOCK_CLOEXEC`, and `NOSIGNAL` returned 0 matches. Limitation: this is xnu `main` source, not the shipped binary of a specific macOS release, and SDK headers (`/usr/include`) could not be opened.

## 8. R5-C61 (Grade-Upgraded Item 2: macOS SO_REUSEPORT)

- Verifier's verdict and handling: Verifier suggestion (Section 4, item 2). Directly verified and applied.
- Before (1): `For macOS semantics, only the presence of the constant (0x0200) in the xnu header was verified. | [Verified] (FreeBSD & Linux), macOS semantics in "Unverified Items" | [S-25], [S-07], [S-28] line 139 |`
- After (1): `macOS (xnu 'getsockopt.2' source) also uses the same wording as FreeBSD ("allows completely duplicate bindings by multiple processes if they all set SO_REUSEPORT before binding the port", for multicast/broadcast UDP reception) and has no sentence describing connection load distribution. The constant in 'socket.h' is 0x0200. | [Verified] | [S-25], [S-07], [S-28] line 139, [S-77] |`
- Before (2): `The semantics of 'SO_REUSEPORT' differ between BSD and Linux (R5-C61).`
- After (2): `The semantics of 'SO_REUSEPORT' differ between BSD and Linux (R5-C61). Because macOS uses the same wording as BSD, evidence for distributing connections via "per-thread listener + 'SO_REUSEPORT'" exists only on Linux (R5-C25).`
- Before (3): `| Only constant verified, semantics unverified (C61) |`
- After (3): `| Duplicate binding wording matches FreeBSD; no distribution description (C61) |`
- Directly verified evidence: Directly opened and checked xnu `bsd/man/man2/getsockopt.2` lines 183-189: "SO_REUSEPORT allows completely duplicate bindings by multiple processes if they all set SO_REUSEPORT before binding the port. This option permits multiple instances of a program to each receive UDP/IP multicast or broadcast datagrams destined for the bound port." No sentence mentions connection distribution. Search for `SO_REUSEPORT_LB` in the same file returned 0 matches. Limitation: this is the man source in xnu; actual macOS runtime behavior was not tested.

## 9. R5-C116 and New R5-C130 (Grade-Upgraded Item 3: kqueue Not Inherited on fork)

- Verifier's verdict and handling: Verifier suggestion (Section 4 table). Directly verified and applied.
- Before (1): `| R5-C116 | On FreeBSD, a kqueue descriptor is not inherited by a child across fork (R5-C49). Thus epoll (shared) and kqueue (not inherited) behave differently after fork. | [Verified] | [S-23], [S-01] |`
- After (1): `| R5-C116 | On FreeBSD, a kqueue descriptor is not inherited by a child across fork (R5-C49). macOS xnu man source states the same sentence (R5-C130). Thus epoll (shared) and kqueue (not inherited) behave differently after fork. | [Verified] | [S-23], [S-01], [S-77] |`
- Before (2): `| Not inherited (C49) |`
- After (2): `| Not inherited (C49, C130) |`
- Before (3): `because kqueue disappears (R5-C115, R5-C116)`
- After (3): `because kqueue does not exist in the child (R5-C115, R5-C116, R5-C130)`
- Directly verified evidence: xnu `bsd/man/man2/kqueue.2` lines 118-120: "creates a new kernel event queue and returns a descriptor. The queue is not inherited by a child created with fork(2)." (Same sentence as FreeBSD S-23.)

## 10. R5-C121 (Grade-Upgraded Item 4: Linux SO_LINGER 0 RST)

- Verifier's verdict and handling: Verifier suggestion (Section 4, item 5). Directly verified and applied.
- Before (1): `Whether this code sends an immediate RST was not confirmed within the read scope. | [Verified] (scope-limited) | [S-66] lines 3198-3205 |`
- After (1): `This 'disconnect' is 'tcp_disconnect' ('.disconnect = tcp_disconnect' in 'tcp_ipv4.c'), and if the connection state is one of ESTABLISHED, CLOSE_WAIT, FIN_WAIT1, FIN_WAIT2, or SYN_RECV, it sends an RST via 'tcp_send_active_reset' and sets 'sk_err' to ECONNRESET ('tcp_need_reset'). Thus, even with no unread data, zero linger ends with an RST in these states. Handling of other states (e.g., CLOSING, LAST_ACK) was not read. | [Verified] | [S-66] lines 3198-3205, 3333-3338, 3373-3392, [S-80] line 3363 |`
- Before (2): `'SO_LINGER' 0 is a separate branch that closes immediately via 'disconnect' instead of the FIN path (R5-C121). Whether that branch sends an RST was not read, so follow-up verification is needed.`
- After (2): `'SO_LINGER' 0 is a separate branch that closes immediately via 'disconnect' instead of the FIN path, and sends an RST in states such as ESTABLISHED (R5-C121).`
- Directly verified evidence: Directly verified in the already-fetched linux master `net/ipv4/tcp.c`: in `tcp_close`, `else if (sock_flag(sk, SOCK_LINGER) && !sk->sk_lingertime) { /* Check zero linger _after_ checking for unread data. */ sk->sk_prot->disconnect(sk, 0); }` (lines 3198-3200). `tcp_need_reset` (lines 3333-3338) returns true for ESTABLISHED, CLOSE_WAIT, FIN_WAIT1, FIN_WAIT2, SYN_RECV. In `tcp_disconnect` (lines 3373~), `else if (tcp_need_reset(old_state)) { tcp_send_active_reset(sk, SK_RST_REASON_TCP_STATE); WRITE_ONCE(sk->sk_err, ECONNRESET);` (lines 3390-3392). TCP's disconnect handler binding was verified in `net/ipv4/tcp_ipv4.c` line 3363 `.disconnect = tcp_disconnect`.

## 11. New R5-C125~C130 and Section 2.12

- Verifier's verdict and handling: Verified items 3, 4, 7, 8, 6 and kqueue from Section 4 "Facts Missed by Document" in the primary sources and added them.
- Before (1): `## 3. Design Implications`
- After (1): `### 2.12 Claims Added from Cross-Verification /  / | ID | Claim | Grade | Evidence | / |----|-------|-------|----------| / | R5-C125 | Flag inheritance on accepted sockets is opposite across platforms. FreeBSD 'accept(2)': the new socket "inherits the state of the O_NONBLOCK and O_ASYNC properties". xnu 'accept.2' source: "creates a new socket with the same properties of socket". Linux does not inherit them (R5-C21). | [Verified] | [S-24], [S-77], [S-06] | / | R5-C126 | 'ConnectEx': "The socket s does not enable previously set properties or options until SO_UPDATE_CONNECT_CONTEXT is set on the socket." Thus this option must be set after connection completion for previously configured properties to take effect. This rule pairs with 'SO_UPDATE_ACCEPT_CONTEXT' for 'AcceptEx' (R5-C73). | [Verified] | [S-37] Remarks | / | R5-C127 | 'IORING_OP_SEND_ZC': The first CQE's flags may contain IORING_CQE_F_MORE ("may likely contain"), in which case a second completion notification with the same user_data arrives separately. Quote: "The user must not modify the data buffer until the notification is posted." (Original text contains a line break.) | [Verified] | [S-14] IORING_OP_SEND_ZC | / | R5-C128 | asio uses a separate thread for timers (1.36.0, corresponding implementation section). Quote: "An additional thread per 'io_context' is used to trigger timers. This thread is created on construction of the first 'basic_deadline_timer' or 'basic_waitable_timer' objects." The platform section containing this sentence is the Windows section that was checked. | [Verified] | [S-54] lines 283-285 | / | R5-C129 | xnu's 'send.2' and 'getsockopt.2' man sources do not contain 'MSG_NOSIGNAL' (0 search hits). The documented mechanism for suppressing SIGPIPE is 'SO_NOSIGPIPE' ('getsockopt.2' line 168 "do not generate SIGPIPE, instead return EPIPE", described from line 334 onward). Headers define 'MSG_NOSIGNAL' (R5-C58). | [Verified] | [S-77], [S-28] | / | R5-C130 | xnu 'kqueue.2': "The queue is not inherited by a child created with fork(2)." | [Verified] | [S-77] lines 118-120 | /  / ## 3. Design Implications`
- Directly verified evidence: C125: FreeBSD accept.2 line 26 "inherits the state of the O_NONBLOCK and O_ASYNC", xnu accept.2 lines 61-62. C126: Re-fetched Microsoft Learn ConnectEx doc and verified sentence. C127: Verified "must not modify the data buffer until the notification is posted" near lines 731-734 in the local copy of man io_uring_enter(2) (marked as paraphrase-style quote due to line break). C128: Directly verified in asio 1-36-0 implementation.qbk lines 283-285 (quote above). C129: grep results on xnu send.2, getsockopt.2 and lines 168, 334. C130: xnu kqueue.2 line 119.

## 12. R5-C48

- Verifier's verdict and handling: Notation issue (Match). Applied.
- Before (1): `The filter is executed once at registration time to detect already-satisfied conditions,`
- After (1): `The filter is executed at registration time to detect already-satisfied conditions (and is also re-executed when an event is passed to the filter and when the user attempts to retrieve the event),`
- Directly verified evidence: S-23: "The filter is executed upon the initial registration of a kevent ... and is also executed whenever an event is passed to the filter for evaluation." Followed by "The filter is also run when the user attempts to retrieve the kevent".

## 13. R5-C63

- Verifier's verdict and handling: Notation issue (Match). Applied.
- Before (1): `| [Verified] | [S-31] "Threads and Concurrency", [S-33] |`
- After (1): `| [Verified] | [S-31] "How I/O completion ports work" (LIFO sentence), "Threads and Concurrency", [S-33] |`
- Directly verified evidence: The LIFO quote is in the body of the "How I/O completion ports work" section of S-31 (re-verified in text).

## 14. R5-C69

- Verifier's verdict and handling: Notation issue (Match). Applied.
- Before (1): `| [Verified] | [S-43], [S-38], [S-39] |`
- After (1): `| [Verified] | [S-43], [S-38], [S-39], [S-76] |`
- Directly verified evidence: The `WSARecvFrom` doc (S-76) contains the same sentence "The lpOverlapped parameter must be valid for the duration of the overlapped operation." (verified in S-76 as well as in WSARecv and WSASend docs).

## 15. R5-C87

- Verifier's verdict and handling: Notation issue (Match). Applied.
- Before (1): `Lines 206-209 of the same file in the documentation also write "Windows however needs all I/O operations to go through Mio".`
- After (1): `Lines 206-209 of the same file also write "Windows however needs all I/O operations to go through Mio", while lines 202-204 qualify this description as "not guaranteed, just a description of the current situation" (a caveat that it is a description of the current situation rather than a guarantee, and changing it is not a breaking change; emphasis markup from the original was omitted).`
- Directly verified evidence: mio_poll.rs lines 202-204: "*The following is **not** guaranteed, just a description of the current situation!* Mio is allowed to change the following without it being considered a breaking change, don't depend on this, it's just here to inform the user."

## 16. R5-C89

- Verifier's verdict and handling: Notation issue (Match). Applied.
- Before (1): `| [Verified] | [S-51] lines 99-130 |`
- After (1): `| [Verified] | [S-51] lines 97-130 |`
- Directly verified evidence: The relevant text is at mio_poll.rs lines 97-124.

## 17. R5-C99

- Verifier's verdict and handling: Weak evidence / Minor. Finding was valid; applied (softened conflict marker).
- Before (1): `**Conflict (possible timing difference)**: linux`
- After (1): `**Correspondence between documentation and code unverified** (comment mentions rbtree while function uses 'timerqueue_linked'): linux`
- Before (2): `Whether the rbtree description in the hrtimers documentation matches the current implementation was not verified in this investigation. | [Verified] (marked conflict) |`
- After (2): `A comment on line 1996 of the same file states "A timer is active, when it is enqueued into the rbtree". How the rbtree description in the hrtimers documentation corresponds to the current implementation was not verified in this investigation. | [Verified] (correspondence unverified) |`
- Directly verified evidence: Directly verified linux master `hrtimer.c` line 1996: " * A timer is active, when it is enqueued into the rbtree or the". Lines 563 and 582 of the same file use `timerqueue_linked_first/next`. Correspondence between the two descriptions was not verified.

## 18. Section 1 FreeBSD Edition

- Verifier's verdict and handling: Match (can be supplemented). Applied.
- Before (1): `- FreeBSD man pages are the default edition shown by man.freebsd.org; the release number was not verified.`
- After (1): `- FreeBSD man pages are the edition shown by man.freebsd.org, and each page footer states "FreeBSD 15.1" with a page date (kqueue(2) 2026-01-24, accept(2) 2025-05-17).`
- Directly verified evidence: Verified footer "FreeBSD 15.1 January 24, 2026" in S-23, "FreeBSD 15.1 May 17, 2025" in S-24, and "FreeBSD 15.1" in send.2 in local copies.

## 19. S-13, S-14 Publisher

- Verifier's verdict and handling: Partial match / Minor. Applied.
- Before (1): `| S-13 | io_uring(7) | https://man7.org/linux/man-pages/man7/io_uring.7.html | Linux man-pages (6.19) |`
- After (1): `| S-13 | io_uring(7) | https://man7.org/linux/man-pages/man7/io_uring.7.html | liburing project (hosted on man7.org) |`
- Before (2): `| S-14 | io_uring_enter(2) | https://man7.org/linux/man-pages/man2/io_uring_enter.2.html | Linux man-pages (6.19) |`
- After (2): `| S-14 | io_uring_enter(2) | https://man7.org/linux/man-pages/man2/io_uring_enter.2.html | liburing project (hosted on man7.org) |`
- Before (3): `- Linux man pages are from man7.org's man-pages 6.19 edition (epoll(7) page date 2026-02-08, site rendered 2026-09-09).`
- After (3): `- Linux man pages are from man7.org's man-pages 6.19 edition (epoll(7) page date 2026-02-08, site rendered 2026-09-09). However, io_uring(7) and io_uring_enter(2) are pages from the liburing project hosted by man7.org.`
- Directly verified evidence: COLOPHON of io_uring(7) and io_uring_enter(2): "This page is part of the liburing (A library for io_uring) project." (verified near lines 678 and 1211 of local copies).

## 20. Added Sources S-77~S-80

- Verifier's verdict and handling: Applied Section 4 findings (new sources).
- Before (1): `| S-76 | WSARecvFrom |`
- After (1): `| S-77 | xnu bsd/man/man2/{kqueue,accept,socket,getsockopt,send}.2 (man source from Apple open source; no guarantee of matching shipped release man pages) | https://raw.githubusercontent.com/apple-oss-distributions/xnu/main/bsd/man/man2/kqueue.2 (same path for accept.2, socket.2, getsockopt.2, send.2) | Apple (xnu, main) | / | S-78 | xnu bsd/kern/syscalls.master | https://raw.githubusercontent.com/apple-oss-distributions/xnu/main/bsd/kern/syscalls.master | Apple (xnu, main) | / | S-79 | wepoll src/afd.c | https://raw.githubusercontent.com/piscisaureus/wepoll/master/src/afd.c | wepoll (master) | / | S-80 | linux net/ipv4/tcp_ipv4.c | https://raw.githubusercontent.com/torvalds/linux/master/net/ipv4/tcp_ipv4.c | Linux kernel (master) | / | S-76 | WSARecvFrom |`
- Directly verified evidence: All fetched directly with curl and opened on 2026-12-06.

## 21. Section 4 Unverified Items Cleanup

- Verifier's verdict and handling: Applied minor findings + removed resolved items.
- Before (1): `- Official Apple man pages ('kqueue(2)', 'setsockopt(2)', 'socket(2)') could not be opened. macOS support for 'accept4' and 'SOCK_NONBLOCK' has only absence evidence in three xnu files (R5-C59). Behavioral details of 'EVFILT_USER', 'EV_DISPATCH', etc. on macOS were checked only up to FreeBSD docs and xnu header definitions.`
- After (1): `- Shipped Apple macOS man pages and SDK headers could not be opened. macOS items rely on xnu 'main' source and the man sources inside it (S-77) (R5-C59, R5-C61, R5-C129, R5-C130). Whether specific shipped macOS releases match was not verified. Behavioral details of 'EVFILT_USER', 'EV_DISPATCH', etc. on macOS were checked only up to FreeBSD docs and xnu header definitions. / - 'close(2)' EINTR behavior on macOS and FreeBSD (whether the fd is closed or kept open) was not verified (R5-C124).`
- Before (2): `- The semantics of macOS 'SO_REUSEPORT' (whether last binding wins or load distribution exists) were not verified. / `
- After (2): ``
- Before (3): `'epoll_create1'/'epoll_pwait2', post-fork behavior of 'epoll' and 'io_uring' (end of R5-C114)`
- After (3): `'epoll_create1'/'epoll_pwait2', post-fork behavior of 'io_uring' (end of R5-C114; 'io_uring_ring_dontfork(3)' in the fork(2) see-also list is a starting point)`
- Before (4): `- wepoll's internal implementation (use of AFD) was verified only via references in mio and libuv sources without opening wepoll source (R5-C84, R5-C86).`
- After (4): `- wepoll's use of AFD was verified via 'IOCTL_AFD_POLL' (line 10) and the 'NtDeviceIoControlFile' call (lines 65-70) in wepoll 'src/afd.c' (S-79). mio 'afd.rs' references a wepoll commit in a comment (line 231), and libuv 'poll.c' does not contain the string 'wepoll' (R5-C84, R5-C86). The rest of wepoll's implementation was not read.`
- Directly verified evidence: For resolved items, see the evidence for each item above. Directly verified `#define IOCTL_AFD_POLL 0x00012024` on line 10 and `status = NtDeviceIoControlFile(afd_device_handle, ... IOCTL_AFD_POLL,` on lines 65-70 of wepoll afd.c. libuv poll.c contains no `wepoll` string (grep).

## 22. Implication 3.1-1

- Verifier's verdict and handling: Mostly follows / Minor. Applied.
- Before (1): `When using ET (epoll 'EPOLLET', kqueue 'EV_CLEAR')`
- After (1): `When using ET (epoll 'EPOLLET'; kqueue 'EV_CLEAR' is inferred, R5-C51)`
- Directly verified evidence: S-23 has no description of behavior without EV_CLEAR (re-verified).

## 23. Implication 3.1-5

- Verifier's verdict and handling: Mostly follows / Minor. Applied.
- Before (1): `kqueue delivers socket errors via 'fflags' (R5-C53).`
- After (1): `kqueue delivers socket errors via 'fflags' when the read direction is shut down and 'EV_EOF' is set (R5-C53). The man page does not state whether connection failure meets that condition.`
- Directly verified evidence: S-23 EVFILT_READ: "If the read direction of the socket has shutdown, then the filter also sets EV_EOF in flags, and returns the socket error (if any) in fflags."

## 24. Implication 3.1-6

- Verifier's verdict and handling: Follows, with macOS qualification added. Applied.
- Before (1): `or per-socket 'SO_NOSIGPIPE' (FreeBSD, macOS) must be used (R5-C24, R5-C58, R5-C60, R5-C108).`
- After (1): `or per-socket 'SO_NOSIGPIPE' (FreeBSD, macOS) must be used (R5-C24, R5-C58, R5-C60, R5-C108). For macOS, because the man source does not describe 'MSG_NOSIGNAL', it is safer to assume the documented 'SO_NOSIGPIPE' (R5-C129).`
- Directly verified evidence: No MSG_NOSIGNAL in xnu send.2 or getsockopt.2 (0 search hits); SO_NOSIGPIPE is documented.

## 25. Implication 3.1-7

- Verifier's verdict and handling: Mostly follows / Minor. Applied.
- Before (1): `Use creation-time flags to avoid the 'fork'+'exec' race (R5-C109, R5-C110).`
- After (1): `Use creation-time flags to avoid the 'fork'+'exec' race (R5-C109, R5-C110). However, for macOS sockets, creation-time flags are not verified in xnu source (R5-C59), so this rule cannot be fully upheld.`
- Directly verified evidence: R5-C59 (absence of accept4), no SOCK_CLOEXEC in xnu socket.2.

## 26. Implication 3.2-1

- Verifier's verdict and handling: Causality is interpretation / Minor. Applied.
- Before (1): `mio, because of this,`
- After (1): `mio (the reason stated in the original text is "it is not able to update it's internal state properly and won't generate events", qualified as a description of the current situation rather than a guarantee; the causality below is interpretation), because of this,`
- Directly verified evidence: Original text of mio_poll.rs lines 202-208 (see R5-C87 above): reason is "otherwise it is not able to update it's internal state properly and won't generate events".

## 27. Implication 3.2-2

- Verifier's verdict and handling: Mostly follows / Minor. Applied.
- Before (1): `kqueue defaults to level-triggered reporting and 'EV_CLEAR' provides transition reporting (R5-C51). If the abstraction assumes ET, a separate re-arming rule must be created on the Windows (AFD) path.`
- After (1): `kqueue's 'EV_CLEAR' is for transition reporting while the default behavior is not documented and is an interpretation (R5-C51). If the abstraction assumes ET, the wepoll family (R5-C83) requires a separate re-arming rule. mio provides readiness notifications on top of the same AFD without ET via a "repeat until WouldBlock" contract (R5-C86, R5-C89).`
- Directly verified evidence: R5-C51 explicitly notes it is an interpretation; wepoll README states "Edge-triggered (EPOLLET) mode isn't supported"; mio uses the repeat-until-WouldBlock contract at mio_poll.rs lines 109-115 over the same AFD.

## 28. Implication 3.2-5

- Verifier's verdict and handling: Mostly follows / Minor. Applied.
- Before (1): `Mixes call flags (Linux), socket options (FreeBSD, macOS), and N/A (Windows) (R5-C24, R5-C58, R5-C60).`
- After (1): `Mixes call flags (Linux, FreeBSD), socket options (FreeBSD, macOS), and uninvestigated for Windows (R5-C24, R5-C58, R5-C60, R5-C129).`
- Directly verified evidence: The Section 2.11 table recorded "(not investigated)" in the Windows cell. FreeBSD also supports MSG_NOSIGNAL (R5-C60).

## 29. Implication 3.2-7

- Verifier's verdict and handling: Mostly follows / Minor. Applied (re-verified RFC 8305 §3, §5 original text).
- Before (1): `All prior implementations (libuv, asio) wrap resolution in threads`
- After (1): `Both prior implementations investigated (libuv, asio) wrap resolution in threads`
- Before (2): `To implement Happy Eyeballs, a structure is needed that sends AAAA/A concurrently and starts with whichever arrives first (R5-C106, R5-C107).`
- After (2): `To implement Happy Eyeballs, a structure is needed that sends AAAA/A queries back-to-back, starts connecting immediately if AAAA arrives first or waits for AAAA for Resolution Delay (recommended 50 ms) if A arrives first, and initiates connection attempts one at a time with staggered delays rather than simultaneously (R5-C106, R5-C107; §5's "SHOULD NOT be made simultaneously" sentence was verified in the original text without a claim ID).`
- Directly verified evidence: RFC 8305 §3: start immediately if AAAA arrives first; wait for Resolution Delay if A arrives first. §5: "connection attempts SHOULD NOT be made simultaneously. Instead, one connection attempt to a single address is started first, followed by the others in the list, one at a time."

## 30. Section 2.11 Table Readiness Reporting Cell / EPOLLEXCLUSIVE Row / Timer Cell / SIGPIPE Cell

- Verifier's verdict and handling: Minor findings applied.
- Before (1): `| Default level-triggered, 'EV_CLEAR' for transitions (C51) |`
- After (1): `| 'EV_CLEAR' for transition reporting; default behavior is interpretation (C51) |`
- Before (2): `| ET fd wakes only one thread (C11), 'EPOLLEXCLUSIVE' (C09) |`
- After (2): `| ET fd wakes only one thread (C11) |`
- Before (3): `| Post-fork queue |`
- After (3): `| (Multiple epoll instances monitoring the same fd) | Reduce wakeups via 'EPOLLEXCLUSIVE' (C09) | (N/A) | (Uninvestigated) | (N/A) | (N/A) | / | Post-fork queue |`
- Before (4): `| 'EVFILT_TIMER', implicit 'EV_CLEAR' (C57) | (Not investigated in this document) |`
- After (4): `| 'EVFILT_TIMER', implicit 'EV_CLEAR' (C57) | Not investigated in this document. asio uses an extra timer thread in its Windows section (C128) |`
- Before (5): `| 'SO_NOSIGPIPE', 'MSG_NOSIGNAL' defined (C58) |`
- After (5): `| 'SO_NOSIGPIPE', 'MSG_NOSIGNAL' in headers only (man source describes only 'SO_NOSIGPIPE') (C58, C129) |`
- Directly verified evidence: S-02: EPOLLEXCLUSIVE is a flag for when multiple epoll fds are attached to the same target fd. C51 explicitly notes it is an interpretation. asio implementation section lines 283-285 (R5-C128).

## Unapplied Findings and Reasons

1. **V1 Section 2.3 "Markup was stripped from quotes in R5-C83, C87, C90, C96, C102"**: Kept the main text unchanged and added a single line to Section 1 noting "Original markup characters (backticks, bold, brackets, Javadoc link notation) were stripped from quotes in some places." Words and order match the original (confirmed by verifier).
2. **V1 3.1-2 "'must' is slightly too strong"** and **3.1-13 "'on one thread only' is a design choice"**: Not separately modified because the Section 3 preamble already states "this section is interpretation".
3. **V1 3.2-3, 3.2-4, 3.2-6, 3.2-8, 3.2-9**: Verdict is "Follows", so no revision was required. Text in 3.2-3 and 3.2-4 changed as a result of the macOS `SO_REUSEPORT` and `accept4` updates above.
4. **V1 Section 4 reference-level items 9-12 outside 3.2-4 (`io_uring_ring_dontfork(3)`, automatic `EV_CLEAR`, `rfork`, wepoll's lack of `EPOLLEXCLUSIVE`/`EPOLLWAKEUP`)**: Design impact is small, so they were not added as new claims. Item 9 was noted only as a starting point in Section 4 Unverified Items. Items 10-12 remain only in the verifier's report. This document did not separately re-open those original sources (such as the wepoll README support list).
5. **V1 Section 2.4 use of C68**: As noted in the 3.1-10 entry, C68 (S-31), which the verifier cited as evidence for "no packet arrives on synchronous error return", is a sentence about an exception to status block update timing, so it was not used as evidence for packet absence. C70 (S-38) was used for packet absence. The conclusion matches the verifier's.
6. **V1 Section 4 "Major" proposed replacement wording**: Instead of copying the verifier's proposed wording verbatim, re-opened `close(2)`, `WSARecv`, `SetFileCompletionNotificationModes`, `CancelIoEx`, and `closesocket` originals and rewrote using the verified sentences.

## Post-Re-Verification Fixes (2026-12-06, Main Session)

One item left unresolved in narrow re-verification (`v1-r05.md` Section 6) was directly checked against primary sources and fixed by the main session. Under the protocol, re-verification occurs only once, so it was not sent back to the verifier. This item will be cross-checked again as the basis for IOCP-related decisions during plan verification (08).

| Location | Before | After | Verified Evidence |
|----------|--------|-------|-------------------|
| Implication 3.1-10 line 4 | Only pending async operations produce a packet | Two cases produce a packet: completion/cancellation of pending operations, and immediate success on a handle without skip mode enabled | S-35 original text "If the following three conditions are true, the I/O Manager does not queue a completion entry to the port, when it would ordinarily do so." Third condition: "A request returns success immediately without returning ERROR_PENDING." (fetched via curl 2026-12-06) |
| Implication 3.1-10 opening sentence | the four cases below | the three cases below | Matched count to the list |
| Implication 3.1-10 Order paragraph | Attached to line 4 | Separated by a blank line; split counting rules into the two cases where packets arrive and the three cases where none arrive | Same as above, R5-C68 |
| R5-C78 | Missing original phrase | Added the phrase "when it would ordinarily do so" and its meaning | Same as above |

Root cause: The verifier's proposed replacement wording in main verification ("completion packets arrive only for pending cases") was inaccurate, and the author followed that wording. The verifier added a correction note to `v1-r05.md` Section 3.

Three of the six minor items from re-verification Section 6.3 that could mislead design decisions were also fixed together. No new facts were introduced.

| Location | Before | After |
|----------|--------|-------|
| R5-C128 first sentence | asio uses a separate thread for timers | asio uses a separate thread for timers on Windows (the last sentence of the same claim already restricted it to the Windows section) |
| Implication 3.2-2 | mio ... on top of the same AFD without ET ... | Removed "without ET" (unsubstantiated addition; the contract in R5-C89 is closer to edge-triggered) |
| Section 4 grade caveats, R5-C59 | Because it is absence evidence, must not be read as "not supported" | Based on the kernel syscall table in xnu `main`; shipped libc is unverified (aligned with revised C59) |

The three unfixed items (R5-C99 phrasing in Section 4 conflict list, omission of C116 and C125 in Section 4 xnu evidence list, and ordering of S-76 in the sources table) are internal document organization issues and do not affect claim content.
