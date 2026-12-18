// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Zero-downtime TLS context store (Wave 1-C):
// Holds an immutable SSL_CTX snapshot shared across accepted server connections via
// std::shared_ptr<const tls_context_snapshot>. Hot reloads build and pre-validate a fresh
// SSL_CTX off-lock before atomically swapping it in; existing connections keep their
// snapshot alive until closed, and failed reloads leave the active context untouched.

#include <kcenon/network/export.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct ssl_ctx_st;
using SSL_CTX = struct ssl_ctx_st;

namespace kcenon::network::tls_internal {

struct KCENON_NETWORK_API tls_context_snapshot {
    SSL_CTX* ctx{nullptr};
    transport_security security{transport_security::plaintext()};
    std::vector<std::uint8_t> alpn_wire{};
    std::vector<std::uint8_t> server_ocsp_staple{};
    std::uint64_t generation{0};

    tls_context_snapshot() = default;
    ~tls_context_snapshot();

    tls_context_snapshot(const tls_context_snapshot&) = delete;
    tls_context_snapshot& operator=(const tls_context_snapshot&) = delete;
};

class KCENON_NETWORK_API tls_context_store {
public:
    tls_context_store() = default;
    ~tls_context_store() = default;

    tls_context_store(const tls_context_store&) = delete;
    tls_context_store& operator=(const tls_context_store&) = delete;

    // Build and install the initial server SSL_CTX snapshot.
    [[nodiscard]] void_result load_initial(const transport_security& sec,
                                           runtime_metrics* metrics = nullptr,
                                           const std::string& pem_cert = {},
                                           const std::string& pem_key = {},
                                           const std::string& pem_ca = {});

    // Pre-validate and atomically swap in a new TLS policy while preserving transport_mode.
    // On any error (missing file, corrupt PEM, mismatched key), the previous snapshot remains
    // active and an error result is returned.
    [[nodiscard]] void_result reload(const tls_policy_config& new_policy,
                                     runtime_metrics* metrics = nullptr,
                                     const std::string& pem_cert = {},
                                     const std::string& pem_key = {},
                                     const std::string& pem_ca = {});

    [[nodiscard]] std::shared_ptr<const tls_context_snapshot> current() const;
    [[nodiscard]] std::uint64_t generation() const noexcept {
        return generation_.load(std::memory_order_acquire);
    }

private:
    [[nodiscard]] static result<std::shared_ptr<tls_context_snapshot>> build_server_snapshot(
        const transport_security& sec, std::uint64_t gen, runtime_metrics* metrics,
        const std::string& pem_cert, const std::string& pem_key, const std::string& pem_ca);

    mutable std::mutex mu_;
    std::mutex reload_mu_;
    std::shared_ptr<const tls_context_snapshot> current_;
    std::atomic<std::uint64_t> generation_{0};
};

}  // namespace kcenon::network::tls_internal
