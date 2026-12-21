---
doc_id: "NET-GUID-061"
doc_title: "R8 Raw Data (2): Web Lookup Subagent Reports (Unverified)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# R8 Raw Data (2): Web Lookup Subagent Reports (Unverified)

> Continues from `r08-webfetch-handbacks.md`. The same caveats apply: this is subagent output and is unverified.
> `[Verbatim]` denotes text actually read by the lookup agent, and `[Summary]` denotes sentences from a summary produced by the lookup tool.
> RFC citations are re-verified directly against original copies in `scratchpad/refs/rfc/rfcNNNN.txt`.

---

## Report 5 — UDP & DTLS (RFC 6347, RFC 9147, CISA TA14-017A, RFC 2827, RFC 8085)

### Section Number Corrections

- RFC 9147: Security Considerations is §11 (§7 is ACK Message). Anti-Replay is §4.5.1.
- RFC 8085: Security Considerations is §6 (§5 is Programming Guidelines).
- RFC 6347: §4.1.2.6 Anti-Replay is present in the original text.

### RFC 6347 — https://www.rfc-editor.org/rfc/rfc6347.html (original text read only through mid-§4.2.1)

- §4.2.1 [Verbatim]: "the server MAY respond with a HelloVerifyRequest message."
- §4.2.1 [Verbatim]: "The client MUST retransmit the ClientHello with the cookie added."
- §4.2.1 [Verbatim]: "This mechanism does not provide any defense against DoS attacks mounted from valid IP addresses."
- §4.2.1 [Verbatim]: "An attacker can use the server as an amplifier by sending connection initiation messages"
- §4.1.2.6 [Verbatim]: "Sequence number verification SHOULD be performed using the following sliding window procedure"
- §4.1.2.6 [Verbatim]: "A minimum window size of 32 MUST be supported"
- §4.1.2.6 [Verbatim]: "window size of 64 is preferred and SHOULD be employed as the default."
- §4.2.1 [Summary]: "DTLS servers SHOULD perform a cookie exchange whenever a new handshake is being performed."
- §5 [Summary, truncated]: "DTLS servers SHOULD use the cookie exchange unless there is good reason to believe that amplification is"

### RFC 9147 — https://www.rfc-editor.org/rfc/rfc9147.html (original text read only through mid-§4.3; all items below are based on summary)

- §5.1 [Summary]: The server can respond to the initial ClientHello with a HelloRetryRequest containing a stateless cookie. The client must retransmit with the cookie attached. This does not defend against attacks originating from valid IP addresses.
- §5.1 [Summary, truncated]: "A server SHOULD limit the amount of data it sends toward a client address to three times the amount of data sent by the"
- §4.5.1 [Summary]: Maintains an independent sliding receive window per epoch.
- §11 [Summary, truncated]: "DTLS servers SHOULD use the cookie exchange unless there is good reason to believe that amplification is not a threat"

### CISA TA14-017A — https://www.cisa.gov/news-events/alerts/2014/01/17/udp-based-amplification-attacks (read in full; archived page, Last Revised December 18, 2019)

| Protocol | BAF | Vulnerable Command |
|---|---|---|
| DNS | 28 to 54 | see: TA13-088A |
| NTP | 556.9 | see: TA14-013A |
| SNMPv2 | 6.3 | GetBulk request |
| NetBIOS | 3.8 | Name resolution |
| SSDP | 30.8 | SEARCH request |
| CharGEN | 358.8 | Character generation request |
| QOTD | 140.3 | Quote request |
| BitTorrent | 3.8 | File search |
| Kad | 16.3 | Peer list exchange |
| Quake Network Protocol | 63.9 | Server info exchange |
| Steam Protocol | 5.5 | Server info exchange |
| Multicast DNS (mDNS) | 2 to 10 | Unicast query |
| RIPv1 | 131.24 | Malformed request |
| Portmap (RPCbind) | 7 to 28 | Malformed request |
| LDAP | 46 to 55 | Malformed request |
| CLDAP | 56 to 70 | — |
| TFTP | 60 | — |
| Memcached | 10,000 to 51,000 | — |
| WS-Discovery | 10 to 500 | — |

- BAF definition [Verbatim]: "the number of UDP payload bytes that an amplifier sends to answer a request, compared to the number of UDP payload bytes of the request."
- BCP 38 [Verbatim]: "Use ingress filtering to block spoofed packets" followed by "(See the Spoofer Project ..., and IETF BCP 38 and BCP 84 guidelines)."

### RFC 2827 (BCP 38) — https://www.rfc-editor.org/rfc/rfc2827.html (read in full)

- Abstract [Verbatim]: "using ingress traffic filtering to prohibit DoS attacks which use forged IP addresses"
- §1 [Verbatim]: "does absolutely nothing to protect against flooding attacks which originate from valid prefixes"
- §6 [Verbatim]: "Ingress traffic filtering at the periphery of Internet connected networks will reduce"
- §6 [Verbatim]: "it is recommended that all service providers do so as soon as possible"

### RFC 8085 (BCP 145) — https://www.rfc-editor.org/rfc/rfc8085.html (original text read only up to around §3.1.7)

- §3.1 [Verbatim]: "it SHOULD control the rate at which it sends UDP datagrams to a destination host"
- §3.1.2 [Verbatim]: "Applications that support an uncontrolled or unadaptive transmission behavior SHOULD NOT do so by default"
- §3 [Verbatim]: "applications that may be used on the Internet MUST NOT make assumptions about specific path characteristics."
- §6 [Summary]: "UDP applications SHOULD provide protection from off-path data injection attacks using a randomized source port"
- §6 [Summary]: "SHOULD take steps to minimize their potential for being abused as part of a DoS attack."
- §6 [Summary]: "the source IP address of a request is not a useful authenticator, because it can easily be spoofed."

---

## Report 6 — gRPC Official Documentation

URLs read (all HTTP 200)

- https://github.com/grpc/grpc/blob/master/doc/keepalive.md
- https://grpc.io/docs/guides/keepalive/
- https://github.com/grpc/grpc/blob/master/doc/PROTOCOL-HTTP2.md
- https://github.com/grpc/grpc/blob/master/include/grpc/impl/channel_arg_names.h
- https://github.com/grpc/grpc/blob/master/doc/compression.md
- https://grpc.io/docs/guides/deadlines/
- https://grpc.io/docs/guides/performance/

### keepalive.md

- GRPC_ARG_KEEPALIVE_TIME_MS: "controls the period (in milliseconds) after which a keepalive ping is sent on the transport."
- GRPC_ARG_KEEPALIVE_TIMEOUT_MS: "controls the amount of time (in milliseconds) the sender of the keepalive ping waits for an acknowledgement."
- GRPC_ARG_HTTP2_MAX_PINGS_WITHOUT_DATA: "controls the maximum number of pings that can be sent when there is no data/header frame to be sent."
- GRPC_ARG_KEEPALIVE_PERMIT_WITHOUT_CALLS: "if set to 1 (0 : false; 1 : true), allows keepalive pings to be sent even if there are no calls in flight."
- GRPC_ARG_HTTP2_MIN_RECV_PING_INTERVAL_WITHOUT_DATA_MS (Server): "controls the minimum time (in milliseconds) that gRPC Core would expect between receiving successive pings."
- GRPC_ARG_HTTP2_MAX_PING_STRIKES (Server): "the maximum number of bad pings that the server will tolerate before sending an HTTP2 GOAWAY frame" (excerpt)

Default values table (original "Defaults Values")

| Argument | Client | Server |
|---|---|---|
| GRPC_ARG_KEEPALIVE_TIME_MS | INT_MAX (disabled) | 7200000 (2 hours) |
| GRPC_ARG_KEEPALIVE_TIMEOUT_MS | 20000 (20 seconds) | 20000 (20 seconds) |
| GRPC_ARG_KEEPALIVE_PERMIT_WITHOUT_CALLS | 0 (false) | 0 (false) |
| GRPC_ARG_HTTP2_MAX_PINGS_WITHOUT_DATA | 2 | 2 |
| GRPC_ARG_HTTP2_MIN_RECV_PING_INTERVAL_WITHOUT_DATA_MS | N/A | 300000 (5 minutes) |
| GRPC_ARG_HTTP2_MAX_PING_STRIKES | N/A | 2 |

- too_many_pings (original "IMPORTANT NOTE"): "the connection will be terminated with a GOAWAY frame with "too_many_pings" as the debug data."
- FAQ: "A server sends a GOAWAY with `ENHANCE_YOUR_CALM` if the client sends too many misbehaving pings" (excerpt)

### grpc.io Keepalive Guide

- Argument names are written without the `GRPC_ARG_` prefix.
- PERMIT_KEEPALIVE_TIME (Server) 300000 (5 minutes): "Minimum allowed time between a server receiving successive ping frames without sending any data/header frame."
- MAX_CONNECTION_IDLE, MAX_CONNECTION_AGE, MAX_CONNECTION_AGE_GRACE (Server): INT_MAX (Infinite)
- Background section: "the server will eventually send a `GOAWAY` message with debug data equal to the ASCII code for `too_many_pings`" (excerpt)
- Warning section (summary): Recommends disabling keepalive when there are no calls in flight to prevent DDoS, and advises against setting client keepalive intervals shorter than approximately 1 minute.

### PROTOCOL-HTTP2.md

- "**Length-Prefixed-Message** → Compressed-Flag Message-Length Message"
- "**Compressed-Flag** → 0 / 1 ; encoded as 1 byte unsigned integer"
- "**Message-Length** → {_length of Message_} ; encoded as 4 byte unsigned integer (big endian)"
- "If the **Message-Encoding** header is omitted then the **Compressed-Flag** must be 0."
- "Compression contexts are NOT maintained over message boundaries" (excerpt)
- RST_STREAM to gRPC status code table: "ENHANCE_YOUR_CALM | RESOURCE_EXHAUSTED ...with additional error detail provided by runtime to indicate that the exhausted resource is bandwidth." (excerpt), "COMPRESSION_ERROR | INTERNAL", "REFUSED_STREAM | UNAVAILABLE"
- Header size: "Servers may limit the size of **Request-Headers**, with a default of 8 KiB suggested." (partial)

### channel_arg_names.h

- GRPC_ARG_MAX_RECEIVE_MESSAGE_LENGTH: "Maximum message length that the channel can receive. Int valued, bytes. -1 means unlimited. Defaults to 4MB(4*1024*1024 bytes)."
- GRPC_ARG_MAX_SEND_MESSAGE_LENGTH: "Maximum message length that the channel can send. Int valued, bytes. -1 means unlimited." No default value sentence is present.
- GRPC_ARG_MAX_METADATA_SIZE (soft limit): "Defaults to maximum of 8 KB and `GRPC_ARG_ABSOLUTE_MAX_METADATA_SIZE` * 0.8 (if set)."
- GRPC_ARG_ABSOLUTE_MAX_METADATA_SIZE (hard limit): "Defaults to maximum of 16 KB and `GRPC_ARG_MAX_METADATA_SIZE` * 1.25 (if set)."
- GRPC_ARG_MAX_CONCURRENT_STREAMS: "Maximum number of concurrent incoming streams to allow on a http2 connection. Int valued. Default to -1(indicating no explicit limit)."
- GRPC_ARG_MAX_CONNECTION_IDLE_MS: "Maximum time that a channel may have no outstanding rpcs, after which the server will close the connection. Int valued, milliseconds. INT_MAX means unlimited. Defaults to INT_MAX."
- GRPC_ARG_MAX_CONNECTION_AGE_MS: "Maximum amount of time in milliseconds that a connection may exist before it will be gracefully shut down." followed by "Int valued, defaults to INT_MAX (disabled)."
- GRPC_ARG_HTTP2_MIN_SENT_PING_INTERVAL_WITHOUT_DATA_MS: "(DEPRECATED) Does not have any effect."

### compression.md

- No statements addressing decompression size limits or compression bombs were found in this document.
- "Compression is used to reduce the amount of bandwidth used between peers."
- Client message compressed with an unsupported algorithm: "the message WILL result in an `UNIMPLEMENTED` error status on the server" (partial)
- Server data compressed with an algorithm unsupported by the client: "an `INTERNAL` error status will occur on the client side" (partial)

### grpc.io deadlines

- "A deadline is used to specify a point in time past which a client is unwilling to wait for a response from a server."
- "By default, gRPC does not set a deadline" (partial)
- When the server exceeds the deadline, the client will "fail the RPC with the `DEADLINE_EXCEEDED` status." (partial)
- Once the deadline passes, the server responds by "automatically cancelling a call (`CANCELLED` status)" (partial)

---

## Report 7 — CWE, zlib, LZ4, RFC 1950/1951

### CWE (cwe.mitre.org, all 14 entries opened; some names changed in the 2026-10-28 revision)

| CWE | Name (Page Title) | URL |
|---|---|---|
| CWE-190 | Integer Overflow or Wraparound | https://cwe.mitre.org/data/definitions/190.html |
| CWE-191 | Integer Underflow (Wrap or Wraparound) | https://cwe.mitre.org/data/definitions/191.html |
| CWE-680 | Integer Overflow to Buffer Overflow (chain entry; mapping DISCOURAGED) | https://cwe.mitre.org/data/definitions/680.html |
| CWE-789 | Memory Allocation with Excessive Size Value | https://cwe.mitre.org/data/definitions/789.html |
| CWE-770 | Allocation of Resources Without Limits or Throttling | https://cwe.mitre.org/data/definitions/770.html |
| CWE-400 | Uncontrolled Resource Consumption | https://cwe.mitre.org/data/definitions/400.html |
| CWE-409 | Improper Handling of Highly Compressed Data (Data Amplification) | https://cwe.mitre.org/data/definitions/409.html |
| CWE-444 | Inconsistent Interpretation of HTTP Requests (formerly: HTTP Request/Response Smuggling) | https://cwe.mitre.org/data/definitions/444.html |
| CWE-113 | Improper Neutralization of CRLF Sequences in HTTP Headers | https://cwe.mitre.org/data/definitions/113.html |
| CWE-130 | Improper Handling of Length Parameter Inconsistency | https://cwe.mitre.org/data/definitions/130.html |
| CWE-1284 | Improper Validation of Specified Quantity in Input | https://cwe.mitre.org/data/definitions/1284.html |
| CWE-125 | Out-of-bounds Read | https://cwe.mitre.org/data/definitions/125.html |
| CWE-787 | Out-of-bounds Write | https://cwe.mitre.org/data/definitions/787.html |
| CWE-416 | Use After Free | https://cwe.mitre.org/data/definitions/416.html |

Verbatim descriptions

- CWE-400 (full): "The product does not properly control the allocation and maintenance of a limited resource."
- CWE-125 (full): "The product reads data past the end, or before the beginning, of the intended buffer."
- CWE-787 (full): "The product writes data past the end, or before the beginning, of the intended buffer."
- CWE-416 (first sentence): "The product reuses or references memory after it has been freed."
- CWE-789 (excerpt): "The product allocates memory based on an untrusted, large size value, but it does not ensure that the size is"
- CWE-409 (excerpt): "The product does not handle or incorrectly handles a compressed input with a very high compression ratio"
- CWE-130 (excerpt): "The product parses a formatted message or structure, but it does not handle or incorrectly handles a length field"

### zlib

- https://zlib.net/zlib_how.html (read in full): Contains no statements addressing decompressed output size limits or compression bombs. "Output space is provided to deflate() by setting avail_out to the number of available output bytes"
- https://zlib.net/manual.html (first 39,963 characters read verbatim)
  - [Verbatim]: "inflate decompresses as much data as possible, and stops when the input buffer becomes empty"
  - [Verbatim]: "avail_out must be large enough to hold all of the uncompressed data for the operation to complete."
  - Contains no statements addressing compression bombs (the unread portion is based on the summary).
- https://zlib.net/zlib_faq.html (read in full): Contains no statement giving a maximum compression ratio (e.g., 1032:1).

### LZ4

- https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md (read in full)
  - "Note: this format has a maximum achievable compression ratio of about ~250."
  - "If a decoder receives compressed data from any external source, it is recommended to ensure that the decoder is" (excerpt)
- https://github.com/lz4/lz4/blob/dev/lib/lz4.h (version 1.12.0, first 39,946 characters read verbatim)
  - LZ4_decompress_safe [Verbatim]: "presumed an upper bound of decompressed size." The upper-bound parameter is named `dstCapacity`.
  - [Verbatim]: "This function is protected against malicious data packets :"
  - LZ4_decompress_fast [Summary]: "not protected vs malformed or malicious inputs, making it a security liability."
  - [Verbatim]: "#define LZ4_MAX_INPUT_SIZE 0x7E000000 /* 2 113 929 216 bytes */"

### RFC 1950 / RFC 1951 (read in full)

- Neither document contains a statement giving a maximum compression ratio.
- The closest statement in RFC 1951 concerns worst-case expansion: "the worst case expansion is 5 bytes per 32K- byte block".
