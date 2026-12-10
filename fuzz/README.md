# Protocol Fuzzing Corpus & Harnesses

Protocol fuzzing harnesses and deterministic ASan+UBSan corpus runners live under [`tests/fuzz/`](../tests/fuzz/):

- `fuzz_http1_parser.cpp` — HTTP/1.1 request/response parser
- `fuzz_ws_frame.cpp` — RFC 6455 WebSocket framing & masking
- `fuzz_h2_codec.cpp` — RFC 9113 HTTP/2 framing & RFC 7541 HPACK
- `fuzz_h3_qpack.cpp` — RFC 9114 HTTP/3 & RFC 9204 QPACK
- `fuzz_grpc_frame.cpp` — gRPC length-prefixed framing & timeout/gzip parsing

Run locally with:

```bash
make test-fuzz
```
