# Executable protocol examples for kcenon_network

add_executable(kcenon_example_tcp_echo tcp_echo.cpp)
target_link_libraries(kcenon_example_tcp_echo PRIVATE kcenon_network_facade)

add_executable(kcenon_example_udp_echo udp_echo.cpp)
target_link_libraries(kcenon_example_udp_echo PRIVATE kcenon_network_facade)

add_executable(kcenon_example_http_server_client http_server_client.cpp)
target_link_libraries(kcenon_example_http_server_client PRIVATE kcenon_network_facade)

add_executable(kcenon_example_websocket_echo websocket_echo.cpp)
target_link_libraries(kcenon_example_websocket_echo PRIVATE kcenon_network_facade)

if(KCENON_NETWORK_ENABLE_TLS)
    add_executable(kcenon_example_tls_echo tls_echo.cpp)
    target_link_libraries(kcenon_example_tls_echo PRIVATE kcenon_network_all OpenSSL::SSL OpenSSL::Crypto)

    add_executable(kcenon_example_http2_server_client http2_server_client.cpp)
    target_link_libraries(kcenon_example_http2_server_client PRIVATE kcenon_network_all OpenSSL::SSL OpenSSL::Crypto)

    add_executable(kcenon_example_grpc_echo grpc_echo.cpp)
    target_link_libraries(kcenon_example_grpc_echo PRIVATE kcenon_network_all OpenSSL::SSL OpenSSL::Crypto)

    add_executable(kcenon_example_quic_echo quic_echo.cpp)
    target_link_libraries(kcenon_example_quic_echo PRIVATE kcenon_network_all OpenSSL::SSL OpenSSL::Crypto)

    add_executable(kcenon_example_http3_server_client http3_server_client.cpp)
    target_link_libraries(kcenon_example_http3_server_client PRIVATE kcenon_network_all OpenSSL::SSL OpenSSL::Crypto)

    add_executable(kcenon_example_dtls_echo dtls_echo.cpp)
    target_link_libraries(kcenon_example_dtls_echo PRIVATE kcenon_network_all OpenSSL::SSL OpenSSL::Crypto)
endif()
