cmake_minimum_required(VERSION 3.24)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PROJECT_VERSION_RAW)
string(STRIP "${PROJECT_VERSION_RAW}" PROJECT_VERSION_RAW)
string(REGEX REPLACE "[-+].*$" "" PROJECT_VERSION_CORE "${PROJECT_VERSION_RAW}")

project(network_system
    VERSION ${PROJECT_VERSION_CORE}
    DESCRIPTION "asio-free C++20 asynchronous network library (kcenon/network_system)"
    LANGUAGES CXX
)

# Options (ADR-046)
option(BUILD_SHARED_LIBS "Build shared libraries instead of static (default OFF)" OFF)
option(KCENON_NETWORK_ENABLE_TLS "Build TLS target with OpenSSL 3.5+" ON)
option(KCENON_NETWORK_BUILD_TESTS "Build test targets and test_support (never installed)" ON)
option(KCENON_NETWORK_BUILD_EXAMPLES "Build executable protocol examples (never installed)" OFF)
option(NETWORK_BUILD_BENCHMARKS "Build performance benchmark executables (never installed)" OFF)
option(KCENON_NETWORK_STRICT_DEPS "Require common_system and thread_system packages (REQ-BLD-11)" ON)
option(KCENON_NETWORK_ENABLE_COVERAGE "Enable code coverage instrumentation (gcov/llvm-cov)" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
if(BUILD_SHARED_LIBS)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()
if(KCENON_NETWORK_ENABLE_COVERAGE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(-O0 -g --coverage)
        add_link_options(--coverage)
    else()
        message(WARNING "KCENON_NETWORK_ENABLE_COVERAGE is only supported on GCC and Clang")
    endif()
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(cmake/public_headers.cmake)

# Enforce D8 (Windows 10/11 minimum, _WIN32_WINNT=0x0A00)
if(WIN32)
    add_compile_definitions(_WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

# REQ-BLD-11 / TST-BLD-03: fail hard if mandatory dependencies are missing
if(KCENON_NETWORK_STRICT_DEPS)
    find_package(common_system REQUIRED)
    find_package(thread_system REQUIRED)
endif()

if(KCENON_NETWORK_ENABLE_TLS)
    find_package(OpenSSL 3.5 REQUIRED)
endif()

# Helper: apply ELF shared library hardening (REQ-BLD-06, ADR-046 section 1)
function(kcenon_apply_hardening target_name)
    if(BUILD_SHARED_LIBS AND UNIX AND NOT APPLE)
        target_link_options(${target_name} PRIVATE
            -Wl,-z,relro
            -Wl,-z,now
            -Wl,-z,noexecstack
        )
    endif()
    set_target_properties(${target_name} PROPERTIES
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    )
    if(BUILD_SHARED_LIBS)
        target_compile_definitions(${target_name}
            PUBLIC KCENON_NETWORK_SHARED
            PRIVATE KCENON_NETWORK_BUILDING
        )
    endif()
endfunction()

# ----------------------------------------------------------------------------
# Internal target boundaries (runtime-architecture.md section 2.2)
# 1) Runtime Core: zero dependency on OS backend, thread_system, or OpenSSL
# ----------------------------------------------------------------------------
add_library(kcenon_network_core STATIC
    src/core/version.cpp
    src/core/crypto_random.cpp
    src/transport/stream_conn.cpp
    src/transport/listener.cpp
    src/transport/datagram_sock.cpp
)
target_include_directories(kcenon_network_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
if(TARGET common_system::common_system)
    target_link_libraries(kcenon_network_core PUBLIC common_system::common_system)
endif()
if(WIN32)
    target_link_libraries(kcenon_network_core PUBLIC bcrypt)
endif()

# 2) OS Backend: epoll / kqueue / IOCP + sys_api default implementation
add_library(kcenon_network_backend_os STATIC
    src/backend/os_backend_anchor.cpp
    src/backend/backend_factory.cpp
    src/backend/kqueue_backend.cpp
    src/backend/epoll_backend.cpp
    src/backend/iocp_backend.cpp
    src/backend/socket_ops.cpp
)
target_include_directories(kcenon_network_backend_os PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_backend_os PUBLIC kcenon_network_core)
if(WIN32)
    target_link_libraries(kcenon_network_backend_os PRIVATE ws2_32 mswsock)
endif()

# 3) Integration layer: execution_env (thread_system adapter) & system_resolver
add_library(kcenon_network_integration STATIC
    src/integration/integration_anchor.cpp
    src/integration/execution_env.cpp
    src/integration/system_resolver.cpp
)
target_include_directories(kcenon_network_integration PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_integration PUBLIC kcenon_network_core PRIVATE kcenon_network_backend_os)
if(TARGET thread_system::thread_system)
    target_link_libraries(kcenon_network_integration PUBLIC thread_system::thread_system)
endif()
if(BUILD_SHARED_LIBS)
    target_compile_definitions(kcenon_network_core PRIVATE KCENON_NETWORK_SHARED KCENON_NETWORK_BUILDING)
    target_compile_definitions(kcenon_network_backend_os PRIVATE KCENON_NETWORK_SHARED KCENON_NETWORK_BUILDING)
    target_compile_definitions(kcenon_network_integration PRIVATE KCENON_NETWORK_SHARED KCENON_NETWORK_BUILDING)
endif()

# ----------------------------------------------------------------------------
# Public installed targets (ADR-046 section 2)
# ----------------------------------------------------------------------------
add_library(kcenon_network
    src/core/version.cpp
)
add_library(kcenon::network ALIAS kcenon_network)
set_target_properties(kcenon_network PROPERTIES EXPORT_NAME network)
kcenon_apply_hardening(kcenon_network)
target_include_directories(kcenon_network
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(kcenon_network
    PUBLIC kcenon_network_core kcenon_network_integration
    PRIVATE kcenon_network_backend_os
)

# TLS target (optional by package build option; OpenSSL 3.5+ only here)
if(KCENON_NETWORK_ENABLE_TLS)
    add_library(kcenon_network_tls
        src/tls/tls_anchor.cpp
        src/tls/tls_bio_engine.cpp
        src/tls/tls_context_store.cpp
        src/tls/tls_stream_conn.cpp
    )
    add_library(kcenon::network_tls ALIAS kcenon_network_tls)
    set_target_properties(kcenon_network_tls PROPERTIES EXPORT_NAME network_tls)
    kcenon_apply_hardening(kcenon_network_tls)
    target_include_directories(kcenon_network_tls PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(kcenon_network_tls
        PUBLIC kcenon_network
        PRIVATE OpenSSL::SSL OpenSSL::Crypto
    )
endif()

# HTTP/1.1 & WebSocket targets (no OpenSSL dependency when TLS is disabled)
add_library(kcenon_network_http
    src/http/http_anchor.cpp
    src/http/http1_parser.cpp
    src/http/http_client_adapter.cpp
)
add_library(kcenon::network_http ALIAS kcenon_network_http)
set_target_properties(kcenon_network_http PROPERTIES EXPORT_NAME network_http)
kcenon_apply_hardening(kcenon_network_http)
target_include_directories(kcenon_network_http PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_http PUBLIC kcenon_network)
if(KCENON_NETWORK_ENABLE_TLS)
    target_link_libraries(kcenon_network_http PUBLIC kcenon_network_tls)
endif()

add_library(kcenon_network_ws
    src/ws/ws_anchor.cpp
    src/ws/ws_frame.cpp
    src/ws/ws_stream_adapter.cpp
)
add_library(kcenon::network_ws ALIAS kcenon_network_ws)
set_target_properties(kcenon_network_ws PROPERTIES EXPORT_NAME network_ws)
kcenon_apply_hardening(kcenon_network_ws)
target_include_directories(kcenon_network_ws PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_ws PUBLIC kcenon_network)
if(KCENON_NETWORK_ENABLE_TLS)
    target_link_libraries(kcenon_network_ws PUBLIC kcenon_network_tls)
endif()

# Facade target (ADR-046 rev 2)
add_library(kcenon_network_facade
    src/facade/facade_anchor.cpp
    src/facade/tcp_facade.cpp
    src/facade/adopt.cpp
    src/facade/udp_facade.cpp
    src/facade/http_facade.cpp
    src/facade/websocket_facade.cpp
)
add_library(kcenon::network_facade ALIAS kcenon_network_facade)
set_target_properties(kcenon_network_facade PROPERTIES EXPORT_NAME network_facade)
kcenon_apply_hardening(kcenon_network_facade)
target_include_directories(kcenon_network_facade PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_facade
    PUBLIC kcenon_network
    PRIVATE kcenon_network_backend_os kcenon_network_integration kcenon_network_http kcenon_network_ws
)
if(KCENON_NETWORK_ENABLE_TLS)
    target_include_directories(kcenon_network_facade PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(kcenon_network_facade PUBLIC kcenon_network_tls)
else()
    target_compile_definitions(kcenon_network_facade PRIVATE KCENON_NETWORK_NO_TLS)
endif()

# ADR-028 optional protocol targets (zero additional third-party dependencies)
add_library(kcenon_network_http2
    src/http2/hpack.cpp
    src/http2/h2_connection.cpp
    src/facade/http2_facade.cpp
)
add_library(kcenon::network_http2 ALIAS kcenon_network_http2)
set_target_properties(kcenon_network_http2 PROPERTIES EXPORT_NAME network_http2)
kcenon_apply_hardening(kcenon_network_http2)
target_include_directories(kcenon_network_http2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_http2 PUBLIC kcenon_network_facade)

add_library(kcenon_network_grpc
    src/facade/grpc_facade.cpp
)
add_library(kcenon::network_grpc ALIAS kcenon_network_grpc)
set_target_properties(kcenon_network_grpc PROPERTIES EXPORT_NAME network_grpc)
kcenon_apply_hardening(kcenon_network_grpc)
target_include_directories(kcenon_network_grpc PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_grpc PUBLIC kcenon_network_http2)

add_library(kcenon_network_quic
    src/facade/quic_facade.cpp
)
add_library(kcenon::network_quic ALIAS kcenon_network_quic)
set_target_properties(kcenon_network_quic PROPERTIES EXPORT_NAME network_quic)
kcenon_apply_hardening(kcenon_network_quic)
target_include_directories(kcenon_network_quic PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_quic
    PUBLIC kcenon_network
    PRIVATE kcenon_network_backend_os kcenon_network_integration
)
if(KCENON_NETWORK_ENABLE_TLS)
    target_link_libraries(kcenon_network_quic PUBLIC kcenon_network_tls PRIVATE OpenSSL::SSL OpenSSL::Crypto)
else()
    target_compile_definitions(kcenon_network_quic PRIVATE KCENON_NETWORK_NO_TLS)
endif()

add_library(kcenon_network_http3
    src/facade/http3_facade.cpp
)
add_library(kcenon::network_http3 ALIAS kcenon_network_http3)
set_target_properties(kcenon_network_http3 PROPERTIES EXPORT_NAME network_http3)
kcenon_apply_hardening(kcenon_network_http3)
target_include_directories(kcenon_network_http3 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_http3 PUBLIC kcenon_network_quic)

add_library(kcenon_network_dtls
    src/facade/dtls_facade.cpp
)
add_library(kcenon::network_dtls ALIAS kcenon_network_dtls)
set_target_properties(kcenon_network_dtls PROPERTIES EXPORT_NAME network_dtls)
kcenon_apply_hardening(kcenon_network_dtls)
target_include_directories(kcenon_network_dtls PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(kcenon_network_dtls
    PUBLIC kcenon_network
    PRIVATE kcenon_network_backend_os kcenon_network_integration
)
if(KCENON_NETWORK_ENABLE_TLS)
    target_link_libraries(kcenon_network_dtls PUBLIC kcenon_network_tls PRIVATE OpenSSL::SSL OpenSSL::Crypto)
else()
    target_compile_definitions(kcenon_network_dtls PRIVATE KCENON_NETWORK_NO_TLS)
endif()

# Umbrella INTERFACE target exporting all protocol facades
add_library(kcenon_network_all INTERFACE)
add_library(kcenon::network_all ALIAS kcenon_network_all)
add_library(network_system::network_system ALIAS kcenon_network_all)
add_library(NetworkSystem::network-all ALIAS kcenon_network_all)
set_target_properties(kcenon_network_all PROPERTIES EXPORT_NAME network_all)
target_link_libraries(kcenon_network_all INTERFACE
    kcenon_network_facade
    kcenon_network_http2
    kcenon_network_grpc
    kcenon_network_quic
    kcenon_network_http3
    kcenon_network_dtls
)

# ----------------------------------------------------------------------------
# Install rules (ADR-045 section 2: <prefix>/include/kcenon_network/...)
# ----------------------------------------------------------------------------
set(KCENON_EXPORT_TARGETS
    kcenon_network_core
    kcenon_network_backend_os
    kcenon_network_integration
    kcenon_network
    kcenon_network_facade
    kcenon_network_http
    kcenon_network_ws
    kcenon_network_http2
    kcenon_network_grpc
    kcenon_network_quic
    kcenon_network_http3
    kcenon_network_dtls
    kcenon_network_all
)
if(KCENON_NETWORK_ENABLE_TLS)
    list(APPEND KCENON_EXPORT_TARGETS kcenon_network_tls)
endif()

install(TARGETS ${KCENON_EXPORT_TARGETS}
    EXPORT network_system-targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

foreach(hdr ${KCENON_NETWORK_PUBLIC_HEADERS})
    file(RELATIVE_PATH rel_hdr "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/${hdr}")
    get_filename_component(rel_dir "${rel_hdr}" DIRECTORY)
    install(FILES "${hdr}"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/${rel_dir}"
    )
endforeach()

install(EXPORT network_system-targets
    FILE network_system-targets.cmake
    NAMESPACE kcenon::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/network_system
)

configure_package_config_file(
    cmake/network_system-config.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/network_system-config.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/network_system
    PATH_VARS CMAKE_INSTALL_INCLUDEDIR
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/network_system-config-version.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/network_system-config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/network_system-config-version.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/network_system
)

# pkg-config metadata
if(KCENON_NETWORK_ENABLE_TLS)
    set(KCENON_PC_TLS_LIB "-lkcenon_network_tls")
    set(KCENON_PC_REQUIRES_PRIVATE "openssl >= 3.5")
else()
    set(KCENON_PC_TLS_LIB "")
    set(KCENON_PC_REQUIRES_PRIVATE "")
endif()
if(UNIX)
    set(KCENON_PC_LIBS_PRIVATE "-lpthread")
else()
    set(KCENON_PC_LIBS_PRIVATE "")
endif()
configure_file(
    cmake/network_system.pc.in
    "${CMAKE_CURRENT_BINARY_DIR}/network_system.pc"
    @ONLY
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/network_system.pc"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
)

# ----------------------------------------------------------------------------
# Test Support & Tests (NEVER installed — REQ-TST-09)
# ----------------------------------------------------------------------------
if(KCENON_NETWORK_BUILD_TESTS)
    enable_testing()
    add_library(kcenon_network_test_support STATIC
        tests/support/test_support_anchor.cpp
    )
    target_include_directories(kcenon_network_test_support
        PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/support
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(kcenon_network_test_support PUBLIC kcenon_network_core)

    add_executable(kcenon_test_core_primitives tests/unit/test_core_primitives.cpp)
    target_link_libraries(kcenon_test_core_primitives PRIVATE kcenon_network_test_support kcenon_network)
    add_test(NAME test_core_primitives COMMAND kcenon_test_core_primitives)

    add_executable(kcenon_test_backend_contract tests/contract/test_backend_contract.cpp)
    target_link_libraries(kcenon_test_backend_contract PRIVATE kcenon_network_test_support kcenon_network_backend_os kcenon_network)
    add_test(NAME test_backend_contract COMMAND kcenon_test_backend_contract)

    add_executable(kcenon_test_event_loop_sim tests/sim/test_event_loop_sim.cpp)
    target_link_libraries(kcenon_test_event_loop_sim PRIVATE kcenon_network_test_support kcenon_network_integration kcenon_network)
    add_test(NAME test_event_loop_sim COMMAND kcenon_test_event_loop_sim)

    add_executable(kcenon_test_transport_layer tests/transport/test_transport_layer.cpp)
    target_link_libraries(kcenon_test_transport_layer PRIVATE kcenon_network_test_support kcenon_network_backend_os kcenon_network_facade kcenon_network)
    add_test(NAME test_transport_layer COMMAND kcenon_test_transport_layer)

    add_executable(kcenon_test_http_ws_cores tests/protocol/test_http_ws_cores.cpp)
    target_link_libraries(kcenon_test_http_ws_cores PRIVATE kcenon_network_test_support kcenon_network_http kcenon_network_ws)
    add_test(NAME test_http_ws_cores COMMAND kcenon_test_http_ws_cores)

    add_executable(kcenon_test_http_ws_adapters tests/protocol/test_http_ws_adapters.cpp)
    target_link_libraries(kcenon_test_http_ws_adapters PRIVATE kcenon_network_test_support kcenon_network_backend_os kcenon_network_http kcenon_network_ws kcenon_network_facade)
    add_test(NAME test_http_ws_adapters COMMAND kcenon_test_http_ws_adapters)

    add_executable(kcenon_test_api_compat tests/api/test_api_compat.cpp)
    target_link_libraries(kcenon_test_api_compat PRIVATE kcenon_network_test_support kcenon_network_facade kcenon_network)
    if(NOT KCENON_NETWORK_ENABLE_TLS)
        target_compile_definitions(kcenon_test_api_compat PRIVATE KCENON_NETWORK_NO_TLS)
    endif()
    add_test(NAME test_api_compat COMMAND kcenon_test_api_compat)

    add_executable(kcenon_test_facade_e2e tests/e2e/test_facade_e2e.cpp)
    target_link_libraries(kcenon_test_facade_e2e PRIVATE kcenon_network_facade kcenon_network)
    if(KCENON_NETWORK_ENABLE_TLS)
        target_link_libraries(kcenon_test_facade_e2e PRIVATE kcenon_network_tls OpenSSL::SSL OpenSSL::Crypto)
    else()
        target_compile_definitions(kcenon_test_facade_e2e PRIVATE KCENON_NETWORK_NO_TLS)
    endif()
    if(TARGET thread_system::thread_system)
        target_compile_definitions(kcenon_test_facade_e2e PRIVATE KCENON_NETWORK_HAS_THREAD_SYSTEM=1)
    endif()
    add_test(NAME test_facade_e2e COMMAND kcenon_test_facade_e2e)

    add_executable(kcenon_test_parity_1to1 tests/e2e/test_parity_1to1.cpp)
    target_link_libraries(kcenon_test_parity_1to1 PRIVATE kcenon_network_facade kcenon_network)
    if(KCENON_NETWORK_ENABLE_TLS)
        target_link_libraries(kcenon_test_parity_1to1 PRIVATE kcenon_network_tls OpenSSL::SSL OpenSSL::Crypto)
    else()
        target_compile_definitions(kcenon_test_parity_1to1 PRIVATE KCENON_NETWORK_NO_TLS)
    endif()
    add_test(NAME test_parity_1to1 COMMAND kcenon_test_parity_1to1)

    add_executable(kcenon_test_protocols_v2 tests/e2e/test_protocols_v2.cpp)
    target_include_directories(kcenon_test_protocols_v2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(kcenon_test_protocols_v2 PRIVATE
        kcenon_network_http2 kcenon_network_grpc kcenon_network_quic kcenon_network_http3 kcenon_network_dtls
        kcenon_network_facade kcenon_network
    )
    if(KCENON_NETWORK_ENABLE_TLS)
        target_link_libraries(kcenon_test_protocols_v2 PRIVATE kcenon_network_tls OpenSSL::SSL OpenSSL::Crypto)
    else()
        target_compile_definitions(kcenon_test_protocols_v2 PRIVATE KCENON_NETWORK_NO_TLS)
    endif()
    add_test(NAME test_protocols_v2 COMMAND kcenon_test_protocols_v2)

    if(KCENON_NETWORK_ENABLE_TLS)
        add_executable(kcenon_test_tls_bio_layer tests/tls/test_tls_bio_layer.cpp)
        target_link_libraries(kcenon_test_tls_bio_layer PRIVATE kcenon_network_test_support kcenon_network_tls OpenSSL::SSL OpenSSL::Crypto)
        add_test(NAME test_tls_bio_layer COMMAND kcenon_test_tls_bio_layer)

        add_executable(kcenon_test_tls_stream_integration tests/tls/test_tls_stream_integration.cpp)
        target_link_libraries(kcenon_test_tls_stream_integration PRIVATE kcenon_network_test_support kcenon_network_backend_os kcenon_network_tls kcenon_network_http kcenon_network_ws OpenSSL::SSL OpenSSL::Crypto)
        add_test(NAME test_tls_stream_integration COMMAND kcenon_test_tls_stream_integration)

        add_executable(kcenon_test_tls_cert_rotation tests/tls/test_tls_cert_rotation.cpp)
        target_link_libraries(kcenon_test_tls_cert_rotation PRIVATE kcenon_network_facade kcenon_network_tls kcenon_network OpenSSL::SSL OpenSSL::Crypto)
        add_test(NAME test_tls_cert_rotation COMMAND kcenon_test_tls_cert_rotation)
    endif()

    add_executable(kcenon_fuzz_corpus_runner
        tests/fuzz/fuzz_http1_parser.cpp
        tests/fuzz/fuzz_http1_request_parser.cpp
        tests/fuzz/fuzz_ws_frame.cpp
        tests/fuzz/fuzz_h2_codec.cpp
        tests/fuzz/fuzz_h3_qpack.cpp
        tests/fuzz/fuzz_grpc_frame.cpp
        tests/fuzz/fuzz_corpus_runner.cpp
    )
    target_compile_definitions(kcenon_fuzz_corpus_runner PRIVATE KCENON_FUZZ_STANDALONE)
    target_include_directories(kcenon_fuzz_corpus_runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(kcenon_fuzz_corpus_runner PRIVATE kcenon_network_http kcenon_network_ws kcenon_network_http2)
    add_test(NAME fuzz_corpus_runner COMMAND kcenon_fuzz_corpus_runner)

    add_executable(kcenon_alloc_and_soak
        tests/fault/test_alloc_and_soak.cpp
    )
    target_include_directories(kcenon_alloc_and_soak PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(kcenon_alloc_and_soak PRIVATE kcenon_network_test_support kcenon_network kcenon_network_backend_os kcenon_network_http kcenon_network_ws)
    add_test(NAME alloc_and_soak COMMAND kcenon_alloc_and_soak)

    add_executable(kcenon_test_resilience
        tests/resilience/test_resilience.cpp
    )
    target_link_libraries(kcenon_test_resilience PRIVATE kcenon_network_facade kcenon_network)
    if(KCENON_NETWORK_ENABLE_TLS)
        target_link_libraries(kcenon_test_resilience PRIVATE kcenon_network_tls OpenSSL::SSL OpenSSL::Crypto)
    else()
        target_compile_definitions(kcenon_test_resilience PRIVATE KCENON_NETWORK_NO_TLS)
    endif()
    add_test(NAME test_resilience COMMAND kcenon_test_resilience)

    set(KCENON_TEST_TARGETS
        kcenon_test_core_primitives
        kcenon_test_backend_contract
        kcenon_test_event_loop_sim
        kcenon_test_transport_layer
        kcenon_test_http_ws_cores
        kcenon_test_http_ws_adapters
        kcenon_test_api_compat
        kcenon_test_facade_e2e
        kcenon_test_parity_1to1
        kcenon_test_protocols_v2
        kcenon_fuzz_corpus_runner
        kcenon_alloc_and_soak
        kcenon_test_resilience
    )
    if(KCENON_NETWORK_ENABLE_TLS)
        list(APPEND KCENON_TEST_TARGETS
            kcenon_test_tls_bio_layer
            kcenon_test_tls_stream_integration
            kcenon_test_tls_cert_rotation
        )
    endif()
    foreach(_test_target ${KCENON_TEST_TARGETS})
        target_compile_options(${_test_target} PRIVATE
            $<$<CXX_COMPILER_ID:MSVC>:/UNDEBUG>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-UNDEBUG>
        )
    endforeach()

    set_tests_properties(
        test_core_primitives
        test_backend_contract
        test_event_loop_sim
        test_transport_layer
        test_http_ws_cores
        test_http_ws_adapters
        test_api_compat
        test_facade_e2e
        test_parity_1to1
        test_protocols_v2
        fuzz_corpus_runner
        alloc_and_soak
        test_resilience
        PROPERTIES LABELS "NO_TLS"
    )
    if(KCENON_NETWORK_ENABLE_TLS)
        set_tests_properties(
            test_tls_bio_layer
            test_tls_stream_integration
            test_tls_cert_rotation
            PROPERTIES LABELS "TLS"
        )
    endif()
endif()

if(KCENON_NETWORK_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(NETWORK_BUILD_BENCHMARKS)
    add_executable(bench_runtime
        src/core/crypto_random.cpp
        src/backend/backend_factory.cpp
        src/backend/kqueue_backend.cpp
        src/backend/epoll_backend.cpp
        src/backend/iocp_backend.cpp
        src/transport/stream_conn.cpp
        src/http/http1_parser.cpp
        src/ws/ws_frame.cpp
        tests/bench/bench_runtime.cpp
    )
    target_include_directories(bench_runtime PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/support
    )
    target_compile_features(bench_runtime PRIVATE cxx_std_20)
    if(WIN32)
        target_link_libraries(bench_runtime PRIVATE ws2_32 mswsock bcrypt)
    endif()

    add_executable(bench_protocols
        src/http2/hpack.cpp
        src/http2/h2_connection.cpp
        tests/bench/bench_protocols.cpp
    )
    target_include_directories(bench_protocols PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/support
    )
    target_compile_features(bench_protocols PRIVATE cxx_std_20)

    foreach(_bench_target bench_runtime bench_protocols)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(${_bench_target} PRIVATE -O3 -DNDEBUG -fno-lto -Wall -Wextra -Wpedantic)
            target_link_options(${_bench_target} PRIVATE -fno-lto)
        elseif(MSVC)
            target_compile_options(${_bench_target} PRIVATE /O2 /DNDEBUG)
        endif()
    endforeach()
endif()
