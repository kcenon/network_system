// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public forward declarations inside inline namespace abi (ADR-045 section 1)
#include <kcenon/network/version.h>

namespace kcenon::network {
inline namespace abi {

class execution_env;
class clock_source;
class resolver;
struct transport_security;
struct endpoint_info;

namespace interfaces {
class i_network_component;
class i_session;
class i_protocol_server;
class i_protocol_client;
class connection_observer;
class null_connection_observer;
class callback_adapter;
}  // namespace interfaces

namespace session {
class messaging_session;
class secure_session;
}  // namespace session

namespace http {
struct http_request;
struct http_response;
}  // namespace http

namespace facade {
class tcp_facade;
class udp_facade;
class websocket_facade;
class http_facade;
}  // namespace facade

namespace core {
class messaging_server;
class messaging_client;
class secure_messaging_server;
class secure_messaging_client;
class messaging_udp_server;
class messaging_udp_client;
class messaging_ws_server;
class messaging_ws_client;
class http_client;
class http_server;
class connection_pool;
}  // namespace core

namespace integration {
class thread_pool_interface;
class basic_thread_pool;
}  // namespace integration

}  // namespace abi
}  // namespace kcenon::network
