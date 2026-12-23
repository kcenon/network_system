CXX ?= clang++
CXXFLAGS_BASE := -std=c++20 -Wall -Wextra -Wpedantic -Iinclude -Isrc -Itests/support
CXXFLAGS_ASAN := $(CXXFLAGS_BASE) -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
LDFLAGS_ASAN  := -fsanitize=address,undefined

OPENSSL35_PREFIX := /opt/homebrew/opt/openssl@3.5
OPENSSL4_PREFIX  := /opt/homebrew/opt/openssl@4

BUILD_DIR := build/local

CLANG_FORMAT ?= $(shell command -v clang-format 2>/dev/null || xcrun --find clang-format 2>/dev/null)

.PHONY: all format check-format check-headers check-ci check-gates check-docs test-pv test-core test-transport test-tls test-protocol test-api test-e2e test-fuzz build-libfuzzer test-fault test-resilience test-install bench clean

all: check-headers check-ci check-gates test-pv test-core test-transport test-tls test-protocol test-api test-e2e test-fuzz test-fault test-resilience check-docs

bench:
	@mkdir -p $(BUILD_DIR)/bench
	$(CXX) $(CXXFLAGS_BASE) -O3 -DNDEBUG -fno-lto src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/transport/stream_conn.cpp src/http/http1_parser.cpp src/ws/ws_frame.cpp tests/bench/bench_runtime.cpp -o $(BUILD_DIR)/bench/bench_runtime
	$(CXX) $(CXXFLAGS_BASE) -O3 -DNDEBUG -fno-lto src/http2/hpack.cpp src/http2/h2_connection.cpp tests/bench/bench_protocols.cpp -o $(BUILD_DIR)/bench/bench_protocols
	$(BUILD_DIR)/bench/bench_runtime
	$(BUILD_DIR)/bench/bench_protocols

test-transport:
	@mkdir -p $(BUILD_DIR)/transport
	$(CXX) $(CXXFLAGS_ASAN) src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/transport/datagram_sock.cpp src/facade/udp_facade.cpp tests/transport/test_transport_layer.cpp -o $(BUILD_DIR)/transport/test_transport_layer $(LDFLAGS_ASAN)
	$(BUILD_DIR)/transport/test_transport_layer

test-api:
	@mkdir -p $(BUILD_DIR)/api
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL35_PREFIX)/include src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp src/facade/tcp_facade.cpp tests/api/test_api_compat.cpp -L$(OPENSSL35_PREFIX)/lib -Wl,-rpath,$(OPENSSL35_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/api/test_api_compat_tls $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -DKCENON_NETWORK_NO_TLS src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/facade/tcp_facade.cpp tests/api/test_api_compat.cpp -o $(BUILD_DIR)/api/test_api_compat_notls $(LDFLAGS_ASAN)
	$(BUILD_DIR)/api/test_api_compat_tls
	$(BUILD_DIR)/api/test_api_compat_notls

test-e2e:
	@mkdir -p $(BUILD_DIR)/e2e
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL35_PREFIX)/include src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/transport/datagram_sock.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp src/http/http1_parser.cpp src/http/http_client_adapter.cpp src/ws/ws_frame.cpp src/ws/ws_stream_adapter.cpp src/facade/tcp_facade.cpp src/facade/adopt.cpp src/facade/udp_facade.cpp src/facade/http_facade.cpp src/facade/websocket_facade.cpp tests/e2e/test_facade_e2e.cpp -L$(OPENSSL35_PREFIX)/lib -Wl,-rpath,$(OPENSSL35_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/e2e/test_facade_e2e_ossl35 $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL4_PREFIX)/include src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/transport/datagram_sock.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp src/http/http1_parser.cpp src/http/http_client_adapter.cpp src/ws/ws_frame.cpp src/ws/ws_stream_adapter.cpp src/facade/tcp_facade.cpp src/facade/adopt.cpp src/facade/udp_facade.cpp src/facade/http_facade.cpp src/facade/websocket_facade.cpp tests/e2e/test_facade_e2e.cpp -L$(OPENSSL4_PREFIX)/lib -Wl,-rpath,$(OPENSSL4_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/e2e/test_facade_e2e_ossl4 $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -DKCENON_NETWORK_NO_TLS src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/transport/datagram_sock.cpp src/http/http1_parser.cpp src/http/http_client_adapter.cpp src/ws/ws_frame.cpp src/ws/ws_stream_adapter.cpp src/facade/tcp_facade.cpp src/facade/adopt.cpp src/facade/udp_facade.cpp src/facade/http_facade.cpp src/facade/websocket_facade.cpp tests/e2e/test_facade_e2e.cpp -o $(BUILD_DIR)/e2e/test_facade_e2e_notls $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL35_PREFIX)/include src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/transport/datagram_sock.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp src/http/http1_parser.cpp src/http/http_client_adapter.cpp src/ws/ws_frame.cpp src/ws/ws_stream_adapter.cpp src/facade/tcp_facade.cpp src/facade/adopt.cpp src/facade/udp_facade.cpp src/facade/http_facade.cpp src/facade/websocket_facade.cpp tests/e2e/test_parity_1to1.cpp -L$(OPENSSL35_PREFIX)/lib -Wl,-rpath,$(OPENSSL35_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/e2e/test_parity_1to1_ossl35 $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -DKCENON_NETWORK_NO_TLS src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/transport/datagram_sock.cpp src/http/http1_parser.cpp src/http/http_client_adapter.cpp src/ws/ws_frame.cpp src/ws/ws_stream_adapter.cpp src/facade/tcp_facade.cpp src/facade/adopt.cpp src/facade/udp_facade.cpp src/facade/http_facade.cpp src/facade/websocket_facade.cpp tests/e2e/test_parity_1to1.cpp -o $(BUILD_DIR)/e2e/test_parity_1to1_notls $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL35_PREFIX)/include src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/transport/datagram_sock.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp src/http/http1_parser.cpp src/http/http_client_adapter.cpp src/ws/ws_frame.cpp src/ws/ws_stream_adapter.cpp src/http2/hpack.cpp src/http2/h2_connection.cpp src/facade/tcp_facade.cpp src/facade/adopt.cpp src/facade/udp_facade.cpp src/facade/http_facade.cpp src/facade/websocket_facade.cpp src/facade/http2_facade.cpp src/facade/grpc_facade.cpp src/facade/quic_facade.cpp src/facade/http3_facade.cpp src/facade/dtls_facade.cpp tests/e2e/test_protocols_v2.cpp -L$(OPENSSL35_PREFIX)/lib -Wl,-rpath,$(OPENSSL35_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/e2e/test_protocols_v2_ossl35 $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -DKCENON_NETWORK_NO_TLS src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/transport/datagram_sock.cpp src/http/http1_parser.cpp src/http/http_client_adapter.cpp src/ws/ws_frame.cpp src/ws/ws_stream_adapter.cpp src/http2/hpack.cpp src/http2/h2_connection.cpp src/facade/tcp_facade.cpp src/facade/adopt.cpp src/facade/udp_facade.cpp src/facade/http_facade.cpp src/facade/websocket_facade.cpp src/facade/http2_facade.cpp src/facade/grpc_facade.cpp src/facade/quic_facade.cpp src/facade/http3_facade.cpp src/facade/dtls_facade.cpp tests/e2e/test_protocols_v2.cpp -o $(BUILD_DIR)/e2e/test_protocols_v2_notls $(LDFLAGS_ASAN)
	$(BUILD_DIR)/e2e/test_facade_e2e_ossl35
	$(BUILD_DIR)/e2e/test_facade_e2e_ossl4
	$(BUILD_DIR)/e2e/test_facade_e2e_notls
	$(BUILD_DIR)/e2e/test_parity_1to1_ossl35
	$(BUILD_DIR)/e2e/test_parity_1to1_notls
	$(BUILD_DIR)/e2e/test_protocols_v2_ossl35
	$(BUILD_DIR)/e2e/test_protocols_v2_notls

test-protocol:
	@mkdir -p $(BUILD_DIR)/protocol
	$(CXX) $(CXXFLAGS_ASAN) src/core/crypto_random.cpp src/http/http1_parser.cpp src/ws/ws_frame.cpp tests/protocol/test_http_ws_cores.cpp -o $(BUILD_DIR)/protocol/test_http_ws_cores $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL35_PREFIX)/include src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp src/http/http1_parser.cpp src/http/http_client_adapter.cpp src/ws/ws_frame.cpp src/ws/ws_stream_adapter.cpp src/facade/tcp_facade.cpp src/facade/http_facade.cpp src/facade/websocket_facade.cpp tests/protocol/test_http_ws_adapters.cpp -L$(OPENSSL35_PREFIX)/lib -Wl,-rpath,$(OPENSSL35_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/protocol/test_http_ws_adapters $(LDFLAGS_ASAN)
	$(BUILD_DIR)/protocol/test_http_ws_cores
	$(BUILD_DIR)/protocol/test_http_ws_adapters

test-tls:
	@mkdir -p $(BUILD_DIR)/tls
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL35_PREFIX)/include src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp tests/tls/test_tls_bio_layer.cpp -L$(OPENSSL35_PREFIX)/lib -Wl,-rpath,$(OPENSSL35_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/tls/test_tls_ossl35 $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL4_PREFIX)/include src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp tests/tls/test_tls_bio_layer.cpp -L$(OPENSSL4_PREFIX)/lib -Wl,-rpath,$(OPENSSL4_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/tls/test_tls_ossl4 $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL35_PREFIX)/include src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/transport/stream_conn.cpp src/http/http1_parser.cpp src/ws/ws_frame.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp tests/tls/test_tls_stream_integration.cpp -L$(OPENSSL35_PREFIX)/lib -Wl,-rpath,$(OPENSSL35_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/tls/test_tls_stream_ossl35 $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL4_PREFIX)/include src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/transport/stream_conn.cpp src/http/http1_parser.cpp src/ws/ws_frame.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp tests/tls/test_tls_stream_integration.cpp -L$(OPENSSL4_PREFIX)/lib -Wl,-rpath,$(OPENSSL4_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/tls/test_tls_stream_ossl4 $(LDFLAGS_ASAN)
	$(BUILD_DIR)/tls/test_tls_ossl35
	$(BUILD_DIR)/tls/test_tls_ossl4
	$(BUILD_DIR)/tls/test_tls_stream_ossl35
	$(BUILD_DIR)/tls/test_tls_stream_ossl4
	$(CXX) $(CXXFLAGS_ASAN) -I$(OPENSSL35_PREFIX)/include src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/tls/tls_bio_engine.cpp src/tls/tls_context_store.cpp src/tls/tls_stream_conn.cpp src/facade/tcp_facade.cpp tests/tls/test_tls_cert_rotation.cpp -L$(OPENSSL35_PREFIX)/lib -Wl,-rpath,$(OPENSSL35_PREFIX)/lib -lssl -lcrypto -o $(BUILD_DIR)/tls/test_tls_cert_rotation_ossl35 $(LDFLAGS_ASAN)
	$(BUILD_DIR)/tls/test_tls_cert_rotation_ossl35

test-core:
	@mkdir -p $(BUILD_DIR)/core
	$(CXX) $(CXXFLAGS_ASAN) src/core/crypto_random.cpp tests/unit/test_core_primitives.cpp -o $(BUILD_DIR)/core/test_core_primitives $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp tests/contract/test_backend_contract.cpp -o $(BUILD_DIR)/core/test_backend_contract $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) src/integration/execution_env.cpp tests/sim/test_event_loop_sim.cpp -o $(BUILD_DIR)/core/test_event_loop_sim $(LDFLAGS_ASAN)
	$(BUILD_DIR)/core/test_core_primitives
	$(BUILD_DIR)/core/test_backend_contract
	$(BUILD_DIR)/core/test_event_loop_sim

test-pv:
	@mkdir -p $(BUILD_DIR)/pv
	$(CXX) $(CXXFLAGS_ASAN) tests/pv/pv10_clock_test.cpp -o $(BUILD_DIR)/pv/pv10_clock_test $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) tests/pv/pv06_test_seams.cpp -o $(BUILD_DIR)/pv/pv06_test_seams $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) tests/pv/pv01_backend_proto.cpp -o $(BUILD_DIR)/pv/pv01_backend_proto $(LDFLAGS_ASAN)
	$(CXX) $(CXXFLAGS_ASAN) tests/pv/pv02_03_loop_and_gate.cpp -o $(BUILD_DIR)/pv/pv02_03_loop_and_gate $(LDFLAGS_ASAN)
	$(BUILD_DIR)/pv/pv10_clock_test
	$(BUILD_DIR)/pv/pv06_test_seams
	$(BUILD_DIR)/pv/pv01_backend_proto
	$(BUILD_DIR)/pv/pv02_03_loop_and_gate

test-fuzz:
	@mkdir -p $(BUILD_DIR)/fuzz
	$(CXX) $(CXXFLAGS_ASAN) -DKCENON_FUZZ_STANDALONE src/core/crypto_random.cpp src/http/http1_parser.cpp src/ws/ws_frame.cpp src/http2/hpack.cpp src/http2/h2_connection.cpp tests/fuzz/fuzz_http1_parser.cpp tests/fuzz/fuzz_http1_request_parser.cpp tests/fuzz/fuzz_ws_frame.cpp tests/fuzz/fuzz_h2_codec.cpp tests/fuzz/fuzz_h3_qpack.cpp tests/fuzz/fuzz_grpc_frame.cpp tests/fuzz/fuzz_corpus_runner.cpp -o $(BUILD_DIR)/fuzz/fuzz_corpus_runner $(LDFLAGS_ASAN)
	$(BUILD_DIR)/fuzz/fuzz_corpus_runner

CXXFLAGS_LIBFUZZER := $(CXXFLAGS_BASE) -O1 -g -fno-omit-frame-pointer -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all

build-libfuzzer:
	@mkdir -p $(BUILD_DIR)/libfuzzer
	$(CXX) $(CXXFLAGS_LIBFUZZER) src/http/http1_parser.cpp tests/fuzz/fuzz_http1_parser.cpp -o $(BUILD_DIR)/libfuzzer/fuzz_http1_parser
	$(CXX) $(CXXFLAGS_LIBFUZZER) src/http/http1_parser.cpp tests/fuzz/fuzz_http1_request_parser.cpp -o $(BUILD_DIR)/libfuzzer/fuzz_http1_request_parser
	$(CXX) $(CXXFLAGS_LIBFUZZER) src/core/crypto_random.cpp src/ws/ws_frame.cpp tests/fuzz/fuzz_ws_frame.cpp -o $(BUILD_DIR)/libfuzzer/fuzz_ws_frame
	$(CXX) $(CXXFLAGS_LIBFUZZER) src/http2/hpack.cpp src/http2/h2_connection.cpp tests/fuzz/fuzz_h2_codec.cpp -o $(BUILD_DIR)/libfuzzer/fuzz_h2_codec
	$(CXX) $(CXXFLAGS_LIBFUZZER) tests/fuzz/fuzz_h3_qpack.cpp -o $(BUILD_DIR)/libfuzzer/fuzz_h3_qpack
	$(CXX) $(CXXFLAGS_LIBFUZZER) tests/fuzz/fuzz_grpc_frame.cpp -o $(BUILD_DIR)/libfuzzer/fuzz_grpc_frame

test-fault:
	@mkdir -p $(BUILD_DIR)/fault
	$(CXX) $(CXXFLAGS_ASAN) src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/transport/stream_conn.cpp src/http/http1_parser.cpp src/ws/ws_frame.cpp tests/fault/test_alloc_and_soak.cpp -o $(BUILD_DIR)/fault/test_alloc_and_soak $(LDFLAGS_ASAN)
	$(BUILD_DIR)/fault/test_alloc_and_soak

test-resilience:
	@mkdir -p $(BUILD_DIR)/resilience
	$(CXX) $(CXXFLAGS_ASAN) -DKCENON_NETWORK_NO_TLS src/core/crypto_random.cpp src/backend/backend_factory.cpp src/backend/kqueue_backend.cpp src/backend/epoll_backend.cpp src/backend/iocp_backend.cpp src/backend/socket_ops.cpp src/integration/execution_env.cpp src/integration/system_resolver.cpp src/transport/stream_conn.cpp src/transport/listener.cpp src/facade/tcp_facade.cpp tests/resilience/test_resilience.cpp -o $(BUILD_DIR)/resilience/test_resilience $(LDFLAGS_ASAN)
	$(BUILD_DIR)/resilience/test_resilience

format:
	@test -n "$(CLANG_FORMAT)" || (echo "clang-format not found" && exit 1)
	@find include src tests examples -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.cpp' \) -exec $(CLANG_FORMAT) -i --style=file {} +

check-format:
	@test -n "$(CLANG_FORMAT)" || (echo "clang-format not found" && exit 1)
	@find include src tests examples -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.cpp' \) -exec $(CLANG_FORMAT) --dry-run --Werror --style=file {} +

check-headers:
	python3 -I tools/check_standalone_headers.py

check-ci:
	python3 -I tools/check_ci_gates.py

check-gates:
	python3 -I tools/check_gates.py

check-docs:
	python3 -I tools/build_req_index.py docs/design/plan/requirements
	python3 -I tools/build_issues.py
	python3 -I tools/build_trace.py
	python3 -I tools/v2c_recount.py .

test-install:
	@rm -rf build/install-prefix build/install-consumer
	cmake -S . -B build/install-stage -DCMAKE_INSTALL_PREFIX="$(CURDIR)/build/install-prefix" -DKCENON_NETWORK_STRICT_DEPS=OFF -DKCENON_NETWORK_BUILD_TESTS=OFF -DCMAKE_PREFIX_PATH="$(OPENSSL_PREFIX)"
	cmake --build build/install-stage -j
	cmake --install build/install-stage
	cmake -S tests/install -B build/install-consumer -DCMAKE_PREFIX_PATH="$(CURDIR)/build/install-prefix;$(OPENSSL_PREFIX)"
	cmake --build build/install-consumer -j
	build/install-consumer/kcenon_consumer
	build/install-consumer/legacy_alias_consumer
	@test -f build/install-prefix/lib/pkgconfig/network_system.pc

clean:
	rm -rf build/
