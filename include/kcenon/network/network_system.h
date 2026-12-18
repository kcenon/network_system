// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public umbrella header (ADR-045 section 4)
// Includes ONLY public headers; zero internal/asio/OpenSSL/OS socket headers.
#include <kcenon/network/adopt.h>
#include <kcenon/network/clock.h>
#include <kcenon/network/compat/legacy_adapters.h>
#include <kcenon/network/core/connection_pool.h>
#include <kcenon/network/core/http_server.h>
#include <kcenon/network/crypto_random.h>
#include <kcenon/network/detail/session/messaging_session.h>
#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/facade/http_facade.h>
#include <kcenon/network/facade/tcp_facade.h>
#include <kcenon/network/facade/udp_facade.h>
#include <kcenon/network/facade/websocket_facade.h>
#include <kcenon/network/fwd.h>
#include <kcenon/network/http/http_types.h>
#include <kcenon/network/integration/thread_integration.h>
#include <kcenon/network/interfaces/connection_observer.h>
#include <kcenon/network/interfaces/i_network_component.h>
#include <kcenon/network/interfaces/i_protocol_client.h>
#include <kcenon/network/interfaces/i_protocol_server.h>
#include <kcenon/network/interfaces/i_session.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/resolver.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>
#include <kcenon/network/version.h>
